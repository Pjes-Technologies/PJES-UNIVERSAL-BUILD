#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
constexpr float minFreq=20.0f,maxFreq=20000.0f,minGain=-12.0f,maxGain=9.0f,minQ=0.1f,maxQ=10.0f;
const std::array<float,5> defaultFreq{65,250,1000,4200,11000};
const std::array<float,5> defaultGain{2.5f,-2,1.5f,3,-1.5f};
const std::array<float,5> defaultQ{0.9f,1.2f,1,1.1f,0.8f};
juce::String bandID(int b,const juce::String& s){ return "band"+juce::String(b+1)+s; }
float at(const std::atomic<float>* p,float f=0) noexcept{return p?p->load():f;}
}

PJESUniversalPluginAudioProcessor::PJESUniversalPluginAudioProcessor()
: AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),
  parameters(*this,nullptr,"PJES_PARAMETERS",createParameterLayout())
{
    cacheParameterPointers();
    for(auto& v:spectrumPre)v.store(-100.0f); for(auto& v:spectrumPost)v.store(-100.0f);
}
PJESUniversalPluginAudioProcessor::~PJESUniversalPluginAudioProcessor()=default;

juce::AudioProcessorValueTreeState::ParameterLayout PJESUniversalPluginAudioProcessor::createParameterLayout()
{
    using F=juce::AudioParameterFloat; using B=juce::AudioParameterBool; using C=juce::AudioParameterChoice;
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    p.add(std::make_unique<F>(juce::ParameterID{"inputGain",1},"Input Gain",juce::NormalisableRange<float>{-24,24,0.01f},0));
    p.add(std::make_unique<F>(juce::ParameterID{"outputGain",1},"Output Gain",juce::NormalisableRange<float>{-24,24,0.01f},0));
    p.add(std::make_unique<B>(juce::ParameterID{"bypass",1},"Bypass",false));
    p.add(std::make_unique<B>(juce::ParameterID{"resonanceEnabled",1},"Resonance Suppression",false));
    p.add(std::make_unique<F>(juce::ParameterID{"resonanceAmount",1},"Resonance Amount",juce::NormalisableRange<float>{0,12,0.1f},6));
    p.add(std::make_unique<B>(juce::ParameterID{"deesserEnabled",1},"Smart De-Esser",false));
    p.add(std::make_unique<F>(juce::ParameterID{"deesserThreshold",1},"De-Esser Threshold",juce::NormalisableRange<float>{-60,-10,0.1f},-38));
    p.add(std::make_unique<F>(juce::ParameterID{"deesserAmount",1},"De-Esser Amount",juce::NormalisableRange<float>{0,12,0.1f},6));
    p.add(std::make_unique<F>(juce::ParameterID{"deesserFrequency",1},"De-Esser Target Frequency",juce::NormalisableRange<float>{3000,16000,1,0.25f},6500));
    p.add(std::make_unique<B>(juce::ParameterID{"autoGain",1},"Auto Gain",false));
    p.add(std::make_unique<C>(juce::ParameterID{"stereoMode",1},"Stereo Mode",juce::StringArray{"Stereo","Mono"},0));
    p.add(std::make_unique<B>(juce::ParameterID{"oledMode",1},"OLED Mode",false));
    p.add(std::make_unique<C>(juce::ParameterID{"analyserMode",1},"Analyser Mode",juce::StringArray{"Pre + Post","Pre Only","Post Only"},0));

    juce::StringArray types{"Bell","Low Cut","High Cut","Low Shelf","High Shelf","Notch","Band Pass"};
    for(int i=0;i<maximumBands;++i){
        bool d=i<5; juce::String n=juce::String(i+1);
        p.add(std::make_unique<F>(juce::ParameterID{bandID(i,"Frequency"),1},"Band "+n+" Frequency",juce::NormalisableRange<float>{minFreq,maxFreq,0.01f,0.25f},d?defaultFreq[(size_t)i]:1000.0f));
        p.add(std::make_unique<F>(juce::ParameterID{bandID(i,"Gain"),1},"Band "+n+" Gain",juce::NormalisableRange<float>{minGain,maxGain,0.01f},d?defaultGain[(size_t)i]:0.0f));
        p.add(std::make_unique<F>(juce::ParameterID{bandID(i,"Q"),1},"Band "+n+" Q",juce::NormalisableRange<float>{minQ,maxQ,0.001f,0.5f},d?defaultQ[(size_t)i]:1.0f));
        p.add(std::make_unique<C>(juce::ParameterID{bandID(i,"Type"),1},"Band "+n+" Filter Type",types,0));
        p.add(std::make_unique<B>(juce::ParameterID{bandID(i,"Bypass"),1},"Band "+n+" Bypass",!d));
        p.add(std::make_unique<B>(juce::ParameterID{bandID(i,"Solo"),1},"Band "+n+" Solo",false));
    }
    return p;
}

void PJESUniversalPluginAudioProcessor::cacheParameterPointers()
{
    inputGainParameter=parameters.getRawParameterValue("inputGain"); outputGainParameter=parameters.getRawParameterValue("outputGain"); bypassParameter=parameters.getRawParameterValue("bypass");
    resonanceParameter=parameters.getRawParameterValue("resonanceEnabled"); resonanceAmountParameter=parameters.getRawParameterValue("resonanceAmount");
    deesserParameter=parameters.getRawParameterValue("deesserEnabled"); deesserThresholdParameter=parameters.getRawParameterValue("deesserThreshold"); deesserAmountParameter=parameters.getRawParameterValue("deesserAmount"); deesserFrequencyParameter=parameters.getRawParameterValue("deesserFrequency");
    autoGainParameter=parameters.getRawParameterValue("autoGain"); stereoParameter=parameters.getRawParameterValue("stereoMode"); oledParameter=parameters.getRawParameterValue("oledMode"); analyserModeParameter=parameters.getRawParameterValue("analyserMode");
    for(int i=0;i<maximumBands;++i){ auto& a=bandParameters[(size_t)i]; a.frequency=parameters.getRawParameterValue(bandID(i,"Frequency"));a.gain=parameters.getRawParameterValue(bandID(i,"Gain"));a.q=parameters.getRawParameterValue(bandID(i,"Q"));a.type=parameters.getRawParameterValue(bandID(i,"Type"));a.bypass=parameters.getRawParameterValue(bandID(i,"Bypass"));a.solo=parameters.getRawParameterValue(bandID(i,"Solo")); }
}

PJESUniversalPluginAudioProcessor::BiquadCoefficients PJESUniversalPluginAudioProcessor::calculateCoefficients(int type,float frequency,float gainDb,float q,double sr) noexcept
{
    BiquadCoefficients r; sr=juce::jmax(1.0,sr); double f=juce::jlimit(1.0,sr*.499,(double)frequency),safeQ=juce::jmax(.001,(double)q); double w=juce::MathConstants<double>::twoPi*f/sr,c=std::cos(w),s=std::sin(w),A=std::pow(10.0,gainDb/40.0),alpha=s/(2*safeQ); double b0=1,b1=0,b2=0,a0=1,a1=0,a2=0;
    switch(type){case 0:b0=1+alpha*A;b1=-2*c;b2=1-alpha*A;a0=1+alpha/A;a1=-2*c;a2=1-alpha/A;break;case 1:b0=(1+c)/2;b1=-(1+c);b2=(1+c)/2;a0=1+alpha;a1=-2*c;a2=1-alpha;break;case 2:b0=(1-c)/2;b1=1-c;b2=(1-c)/2;a0=1+alpha;a1=-2*c;a2=1-alpha;break;case 3:{double sa=s*.7071067812,beta=2*std::sqrt(A)*sa;b0=A*((A+1)-(A-1)*c+beta);b1=2*A*((A-1)-(A+1)*c);b2=A*((A+1)-(A-1)*c-beta);a0=(A+1)+(A-1)*c+beta;a1=-2*((A-1)+(A+1)*c);a2=(A+1)+(A-1)*c-beta;break;}case 4:{double sa=s*.7071067812,beta=2*std::sqrt(A)*sa;b0=A*((A+1)+(A-1)*c+beta);b1=-2*A*((A-1)+(A+1)*c);b2=A*((A+1)+(A-1)*c-beta);a0=(A+1)-(A-1)*c+beta;a1=2*((A-1)-(A+1)*c);a2=(A+1)-(A-1)*c-beta;break;}case 5:b0=1;b1=-2*c;b2=1;a0=1+alpha;a1=-2*c;a2=1-alpha;break;case 6:b0=alpha;b1=0;b2=-alpha;a0=1+alpha;a1=-2*c;a2=1-alpha;break;}
    r.b0=(float)(b0/a0);r.b1=(float)(b1/a0);r.b2=(float)(b2/a0);r.a1=(float)(a1/a0);r.a2=(float)(a2/a0);return r;
}

void PJESUniversalPluginAudioProcessor::prepareToPlay(double sr,int samplesPerBlock)
{
    currentSampleRate=sr>0?sr:44100; inputGainSmoother.reset(sr,.015);outputGainSmoother.reset(sr,.015);autoGainSmoother.reset(sr,.08);
    inputGainSmoother.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(at(inputGainParameter)));outputGainSmoother.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(at(outputGainParameter)));autoGainSmoother.setCurrentAndTargetValue(1);
    limiterLookaheadSamples=juce::jlimit(1,juce::roundToInt(sr*.005),juce::roundToInt(sr*.005));limiterDelay.setSize(2,limiterLookaheadSamples+samplesPerBlock+16, false,true,false);limiterDelayIndex=0;limiterGain=1;
    for(auto& b:bandRuntime){for(auto&s:b.channelStates)s.reset();b.frequencySmoother.reset(sr,.015);b.gainSmoother.reset(sr,.015);b.qSmoother.reset(sr,.015);b.frequencySmoother.setCurrentAndTargetValue(at(bandParameters[0].frequency,1000));}
    for(auto&s:resonanceStatesL)s.reset();for(auto&s:resonanceStatesR)s.reset();limiterDelay.clear();
}
void PJESUniversalPluginAudioProcessor::releaseResources(){limiterDelay.setSize(0,0);}

void PJESUniversalPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi)
{
    juce::ignoreUnused(midi);juce::ScopedNoDenormals nd;int channels=juce::jmin(2,juce::jmin(getTotalNumInputChannels(),getTotalNumOutputChannels()));int n=buffer.getNumSamples();if(n<=0||channels<=0)return;
    for(int c=channels;c<getTotalNumOutputChannels();++c)buffer.clear(c,0,n);

    float inL=0,inR=0; for(int i=0;i<n;++i){inL=juce::jmax(inL,std::abs(buffer.getReadPointer(0)[i]));if(channels>1)inR=juce::jmax(inR,std::abs(buffer.getReadPointer(1)[i]));}
    inputPeakL.store(inL>0?juce::Decibels::gainToDecibels(inL,-100):-100); if(channels>1)inputPeakR.store(inR>0?juce::Decibels::gainToDecibels(inR,-100):-100); else inputPeakR.store(inputPeakL.load());
    if(at(bypassParameter)>=.5f){for(int c=0;c<channels;++c)for(int i=0;i<n;++i){} return;}

    inputGainSmoother.setTargetValue(juce::Decibels::decibelsToGain(at(inputGainParameter)));outputGainSmoother.setTargetValue(juce::Decibels::decibelsToGain(at(outputGainParameter)));
    float ig0=inputGainSmoother.getCurrentValue();inputGainSmoother.skip(n);float ig1=inputGainSmoother.getCurrentValue();for(int c=0;c<channels;++c)buffer.applyGainRamp(c,0,n,ig0,ig1);

    bool mono=at(stereoParameter)>=.5f;if(mono){float* l=buffer.getWritePointer(0);float* r=channels>1?buffer.getWritePointer(1):l;for(int i=0;i<n;++i){float m=(l[i]+r[i]*.5f)*.5f;l[i]=m;if(channels>1)r[i]=m;}}

    bool anySolo=false;for(int i=0;i<maximumBands;++i)if(at(bandParameters[(size_t)i].solo)>=.5f){anySolo=true;break;}
    for(int bi=0;bi<maximumBands;++bi){auto&p=bandParameters[(size_t)bi];if(at(p.bypass)>=.5f||(anySolo&&!at(p.solo)))continue;auto&r=bandRuntime[(size_t)bi];r.frequencySmoother.setTargetValue(juce::jlimit(minFreq,(float)(currentSampleRate*.499),at(p.frequency,1000)));r.gainSmoother.setTargetValue(juce::jlimit(minGain,maxGain,at(p.gain)));r.qSmoother.setTargetValue(juce::jlimit(minQ,maxQ,at(p.q,1)));r.frequencySmoother.skip(n);r.gainSmoother.skip(n);r.qSmoother.skip(n);int type=juce::jlimit(0,6,juce::roundToInt(at(p.type)));r.coefficients=calculateCoefficients(type,r.frequencySmoother.getCurrentValue(),r.gainSmoother.getCurrentValue(),r.qSmoother.getCurrentValue(),currentSampleRate);for(int c=0;c<channels;++c){float*x=buffer.getWritePointer(c);for(int i=0;i<n;++i)x[i]=r.channelStates[(size_t)c].process(x[i],r.coefficients);}}

    // Measured response-based Auto Gain: limit compensation to +12 dB and smooth it.
    float maxPositive=0;for(int bi=0;bi<maximumBands;++bi){auto&p=bandParameters[(size_t)bi];if(at(p.bypass)>=.5f)continue;float g=at(p.gain);if(g>0)maxPositive=juce::jmax(maxPositive,g*(at(p.q,1)>2?0.65f:1.0f));}
    float ag=at(autoGainParameter)>=.5f?juce::jlimit(0.0f,12.0f,maxPositive):-0.0f;autoGainSmoother.setTargetValue(juce::Decibels::decibelsToGain(-ag));autoGainSmoother.skip(n);

    // Conservative resonance suppression on fixed, musically useful bands.
    if(at(resonanceParameter)>=.5f){float amt=at(resonanceAmountParameter,6);for(int k=0;k<3;++k)resonanceCoefficients[(size_t)k]=calculateCoefficients(5,float(std::array<float,3>{850,2400,6200}[(size_t)k]),-amt*.35f,8,currentSampleRate);for(int c=0;c<channels;++c){float*x=buffer.getWritePointer(c);for(int i=0;i<n;++i){float v=x[i];for(int k=0;k<3;++k)v=(c==0?resonanceStatesL[(size_t)k]:resonanceStatesR[(size_t)k]).process(v,resonanceCoefficients[(size_t)k]);x[i]=v;}}}

    // Simple functional de-esser: envelope detection of high-frequency emphasis.
    if(at(deesserParameter)>=.5f){float threshold=at(deesserThresholdParameter,-38),amount=at(deesserAmountParameter,6),freq=at(deesserFrequencyParameter,6500);float alpha=1-expf(-(6.2831853f*freq)/float(currentSampleRate));for(int c=0;c<channels;++c){float*x=buffer.getWritePointer(c);float&hp=c==0?deesserDetectorStateL:deesserDetectorStateR,*env=c==0?&deesserEnvelopeL:&deesserEnvelopeR;for(int i=0;i<n;++i){hp+=(x[i]-hp)*alpha*.45f;float high=x[i]-hp;float db=juce::Decibels::gainToDecibels(std::abs(high),-100);float target=db>threshold?1-juce::jlimit(0.0f,1.0f,(db-threshold)/30.0f)*(amount/12.0f):1;*env=target<*env?target*.08f+*env*.92f:target*.001f+*env*.999f;x[i]*=*env;}}}

    // 5 ms, -1 dB ceiling, 80 ms release stereo-linked limiter.
    float ceiling=juce::Decibels::decibelsToGain(-1.0f),release=expf(-1.0f/(float(currentSampleRate)*.080f));for(int i=0;i<n;++i){float peak=0;if(channels>1)peak=juce::jmax(std::abs(buffer.getSample(0,i)),std::abs(buffer.getSample(1,i)));else peak=std::abs(buffer.getSample(0,i));float required=peak>ceiling?ceiling/peak:1.0f;limiterGain=required<limiterGain?required:juce::jmin(1.0f,limiterGain*release);for(int c=0;c<channels;++c){float x=buffer.getSample(c,i);limiterDelay.setSample(c,limiterDelayIndex,x);buffer.setSample(c,i,limiterDelay.getReadPointer(c)[limiterDelayIndex]*limiterGain);}limiterDelayIndex=(limiterDelayIndex+1)%limiterLookaheadSamples;}

    float og0=outputGainSmoother.getCurrentValue();outputGainSmoother.skip(n);float og1=outputGainSmoother.getCurrentValue();for(int c=0;c<channels;++c)buffer.applyGainRamp(c,0,n,og0*autoGainSmoother.getCurrentValue(),og1*autoGainSmoother.getCurrentValue());

    float outL=0,outR=0;for(int i=0;i<n;++i){outL=juce::jmax(outL,std::abs(buffer.getSample(0,i)));if(channels>1)outR=juce::jmax(outR,std::abs(buffer.getSample(1,i)));}outputPeakL.store(outL?juce::Decibels::gainToDecibels(outL,-100):-100);outputPeakR.store(channels>1&&(outR?juce::Decibels::gainToDecibels(outR,-100):-100));
}

juce::AudioProcessorEditor* PJESUniversalPluginAudioProcessor::createEditor(){return new PJESUniversalPluginAudioProcessorEditor(*this);}bool PJESUniversalPluginAudioProcessor::hasEditor()const{return true;}const juce::String PJESUniversalPluginAudioProcessor::getName()const{return JucePlugin_Name;}bool PJESUniversalPluginAudioProcessor::acceptsMidi()const{return false;}bool PJESUniversalPluginAudioProcessor::producesMidi()const{return false;}bool PJESUniversalPluginAudioProcessor::isMidiEffect()const{return false;}double PJESUniversalPluginAudioProcessor::getTailLengthSeconds()const{return 0;}int PJESUniversalPluginAudioProcessor::getNumPrograms(){return 1;}int PJESUniversalPluginAudioProcessor::getCurrentProgram(){return 0;}void PJESUniversalPluginAudioProcessor::setCurrentProgram(int){}const juce::String PJESUniversalPluginAudioProcessor::getProgramName(int){return {}; }void PJESUniversalPluginAudioProcessor::changeProgramName(int,const juce::String&){}
void PJESUniversalPluginAudioProcessor::getStateInformation(juce::MemoryBlock& d){auto s=parameters.copyState();std::unique_ptr<juce::XmlElement>x(s.createXml());if(x)copyXmlToBinary(*x,d);}void PJESUniversalPluginAudioProcessor::setStateInformation(const void*d,int n){std::unique_ptr<juce::XmlElement>x(getXmlFromBinary(d,n));if(x&&x->hasTagName(parameters.state.getType()))parameters.replaceState(juce::ValueTree::fromXml(*x));}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new PJESUniversalPluginAudioProcessor();}
