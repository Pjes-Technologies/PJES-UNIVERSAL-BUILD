const canvas = document.getElementById("spectrum-canvas");
const graph = document.getElementById("eq-graph");
const ctx = canvas.getContext("2d");

const bands = [
    { freq: 65, gain: 2.5, q: 0.9, color: "#C8E636" },
    { freq: 250, gain: -2, q: 1.2, color: "#FF4E4E" },
    { freq: 1000, gain: 1.5, q: 1, color: "#29B6F6" },
    { freq: 4200, gain: 3, q: 1.1, color: "#D54CFF" },
    { freq: 11000, gain: -1.5, q: 0.8, color: "#1DE9B6" }
];

let selectedBand = 0;
let soloBand = -1;
let dragging = false;
let animationFrame = 0;

// REAL-TIME AUDIO ENGINE
let audioContext = null;
let microphoneStream = null;
let mediaSource = null;
let audioAnalyser = null;
let audioFrequencyData = null;
let preAudioAnalyser = null;
let preAudioFrequencyData = null;
let analyzerMode = 'both';
let view3DEnabled = false;
let audioTimeData = null;
let audioSplitter = null;
let audioMonitorGain = null;
let autoGainNode = null;
let autoGainEnabled = false;
let leftAnalyser = null;
let rightAnalyser = null;
let leftTimeData = null;
let rightTimeData = null;
let leftPeakDb = -60;
let rightPeakDb = -60;
let leftPeakTime = 0;
let rightPeakTime = 0;
let audioFilters = [];
let rightAudioFilters = [];
let rightResonanceFilters = [];
let inputSplitter = null;
let audioMerger = null;
let monoInputGain = null;
let monoLeftGain = null;
let monoRightGain = null;
let stereoMode = true;
let audioInputChannels = 1;
let resonanceEnabled = false;
let resonanceDetector = null;
let resonanceFrequencyData = null;
let resonanceFilters = [];
let resonancePeaks = [];
let resonanceLastScan = 0;
let audioEngineRunning = false;


const minFreq = 20;
const maxFreq = 20000;
const minGain = -12;
const maxGain = 9;

function frequencyToX(freq, width) {
    return Math.log(freq / minFreq) /
        Math.log(maxFreq / minFreq) * width;
}

function xToFrequency(x, width) {
    return minFreq * Math.pow(
        maxFreq / minFreq,
        Math.max(0, Math.min(1, x / width))
    );
}

function gainToY(gain, height) {
    return (maxGain - gain) /
        (maxGain - minGain) * height;
}

function yToGain(y, height) {
    return maxGain - (y / height) *
        (maxGain - minGain);
}

function resizeCanvas() {
    const rect = graph.getBoundingClientRect();
    const ratio = window.devicePixelRatio || 1;

    canvas.width = rect.width * ratio;
    canvas.height = rect.height * ratio;

    ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
    draw();
}

// RBJ Audio EQ Cookbook biquad filter mathematics
let EQ_SAMPLE_RATE = 48000;

function getBiquadCoefficients(band, sampleRate = EQ_SAMPLE_RATE) {
    const type = band.type || "Bell";
    const frequency = Math.max(10, Math.min(
        band.freq,
        sampleRate * 0.499
    ));
    const q = Math.max(0.1, Math.min(10, band.q));
    const gain = band.gain;

    const w0 = 2 * Math.PI * frequency / sampleRate;
    const cosW0 = Math.cos(w0);
    const sinW0 = Math.sin(w0);
    const A = Math.pow(10, gain / 40);

    let b0, b1, b2, a0, a1, a2;
    let alpha;

    if (type === "Bell") {
        alpha = sinW0 / (2 * q);

        b0 = 1 + alpha * A;
        b1 = -2 * cosW0;
        b2 = 1 - alpha * A;
        a0 = 1 + alpha / A;
        a1 = -2 * cosW0;
        a2 = 1 - alpha / A;

    } else if (type === "Low Cut") {
        alpha = sinW0 / (2 * q);

        b0 = (1 + cosW0) / 2;
        b1 = -(1 + cosW0);
        b2 = (1 + cosW0) / 2;
        a0 = 1 + alpha;
        a1 = -2 * cosW0;
        a2 = 1 - alpha;

    } else if (type === "High Cut") {
        alpha = sinW0 / (2 * q);

        b0 = (1 - cosW0) / 2;
        b1 = 1 - cosW0;
        b2 = (1 - cosW0) / 2;
        a0 = 1 + alpha;
        a1 = -2 * cosW0;
        a2 = 1 - alpha;

    } else if (type === "Low Shelf" || type === "High Shelf") {
        const shelfAlpha = sinW0 / 2 * Math.sqrt(
            (A + 1 / A) * 0 + 2
        );
        const shelfBeta = 2 * Math.sqrt(A) * shelfAlpha;

        if (type === "Low Shelf") {
            b0 = A * ((A + 1) - (A - 1) * cosW0 + shelfBeta);
            b1 = 2 * A * ((A - 1) - (A + 1) * cosW0);
            b2 = A * ((A + 1) - (A - 1) * cosW0 - shelfBeta);
            a0 = (A + 1) + (A - 1) * cosW0 + shelfBeta;
            a1 = -2 * ((A - 1) + (A + 1) * cosW0);
            a2 = (A + 1) + (A - 1) * cosW0 - shelfBeta;
        } else {
            b0 = A * ((A + 1) + (A - 1) * cosW0 + shelfBeta);
            b1 = -2 * A * ((A - 1) + (A + 1) * cosW0);
            b2 = A * ((A + 1) + (A - 1) * cosW0 - shelfBeta);
            a0 = (A + 1) - (A - 1) * cosW0 + shelfBeta;
            a1 = 2 * ((A - 1) - (A + 1) * cosW0);
            a2 = (A + 1) - (A - 1) * cosW0 - shelfBeta;
        }

    } else if (type === "Notch") {
        alpha = sinW0 / (2 * q);

        b0 = 1;
        b1 = -2 * cosW0;
        b2 = 1;
        a0 = 1 + alpha;
        a1 = -2 * cosW0;
        a2 = 1 - alpha;

    } else if (type === "Band Pass") {
        alpha = sinW0 / (2 * q);

        b0 = alpha;
        b1 = 0;
        b2 = -alpha;
        a0 = 1 + alpha;
        a1 = -2 * cosW0;
        a2 = 1 - alpha;

    } else {
        alpha = sinW0 / (2 * q);

        b0 = 1 + alpha * A;
        b1 = -2 * cosW0;
        b2 = 1 - alpha * A;
        a0 = 1 + alpha / A;
        a1 = -2 * cosW0;
        a2 = 1 - alpha / A;
    }

    return {
        b0: b0 / a0,
        b1: b1 / a0,
        b2: b2 / a0,
        a1: a1 / a0,
        a2: a2 / a0
    };
}

function getBiquadMagnitude(coefficients, frequency, sampleRate = EQ_SAMPLE_RATE) {
    const w = 2 * Math.PI * frequency / sampleRate;
    const cosW = Math.cos(w);
    const sinW = Math.sin(w);
    const cos2W = Math.cos(2 * w);
    const sin2W = Math.sin(2 * w);

    const numeratorReal =
        coefficients.b0 + coefficients.b1 * cosW +
        coefficients.b2 * cos2W;
    const numeratorImag =
        -coefficients.b1 * sinW -
        coefficients.b2 * sin2W;

    const denominatorReal =
        1 + coefficients.a1 * cosW +
        coefficients.a2 * cos2W;
    const denominatorImag =
        -coefficients.a1 * sinW -
        coefficients.a2 * sin2W;

    const numeratorPower =
        numeratorReal ** 2 + numeratorImag ** 2;
    const denominatorPower =
        denominatorReal ** 2 + denominatorImag ** 2;

    return Math.sqrt(
        numeratorPower / Math.max(denominatorPower, 1e-20)
    );
}

function responseAt(freq) {
    let totalGain = 0;
    const sampleRate = audioContext?.sampleRate || EQ_SAMPLE_RATE;

    for (let index = 0; index < bands.length; index++) {
        const band = bands[index];

        if (band.bypassed) continue;
        if (soloBand !== -1 && index !== soloBand) continue;

        const coefficients = getBiquadCoefficients(band, sampleRate);
        const magnitude = getBiquadMagnitude(
            coefficients,
            freq,
            sampleRate
        );

        totalGain += 20 * Math.log10(
            Math.max(magnitude, 1e-10)
        );
    }

    return totalGain;
}

function calculateAutoGainCompensation() {
    let maximumBoost = 0;

    for (let index = 0; index < 96; index++) {
        const position = index / 95;
        const frequency = 25 * Math.pow(18000 / 25, position);

        maximumBoost = Math.max(
            maximumBoost,
            responseAt(frequency)
        );
    }

    return Math.min(12, Math.max(0, maximumBoost));
}

function updateAutoGainCompensation() {
    if (!autoGainNode || !audioContext) return;

    const compensationDb = autoGainEnabled
        ? calculateAutoGainCompensation()
        : 0;

    const targetGain = Math.pow(10, -compensationDb / 20);

    autoGainNode.gain.setTargetAtTime(
        targetGain,
        audioContext.currentTime,
        0.08
    );
}

function drawGrid(width, height) {
    ctx.strokeStyle = "rgba(255,255,255,0.07)";
    ctx.lineWidth = 1;

    const frequencies = [
        20, 50, 100, 200, 500,
        1000, 2000, 5000, 10000, 20000
    ];

    for (const freq of frequencies) {
        const x = frequencyToX(freq, width);
        ctx.beginPath();
        ctx.moveTo(x, 0);
        ctx.lineTo(x, height);
        ctx.stroke();
    }

    for (let gain = -12; gain <= 9; gain += 3) {
        const y = gainToY(gain, height);
        ctx.beginPath();
        ctx.moveTo(0, y);
        ctx.lineTo(width, y);
        ctx.stroke();
    }
}

function drawSpectrum(width, height, time) {
    updateResonanceSuppression(performance.now());

    function drawDepthTrails(points, color) {
        if (!view3DEnabled || points.length < 2) return;

        const layers = 6;

        // Draw distant perspective copies behind the main spectrum.
        for (let layer = layers; layer >= 1; layer--) {
            const depth = layer / layers;
            const perspective = depth * 0.22;

            ctx.beginPath();

            points.forEach((point, index) => {
                const x = point.x + (width * 0.5 - point.x) * perspective;
                const y = point.y - height * perspective * 0.48;

                if (index === 0) ctx.moveTo(x, y);
                else ctx.lineTo(x, y);
            });

            ctx.strokeStyle = color;
            ctx.globalAlpha = 0.035 + (1 - depth) * 0.10;
            ctx.lineWidth = 1;
            ctx.stroke();
        }

        // Frequency ribs connect the foreground curve to the depth layers.
        ctx.beginPath();

        for (let index = 0; index < points.length; index += 9) {
            const point = points[index];
            const x = point.x + (width * 0.5 - point.x) * 0.22;
            const y = point.y - height * 0.22 * 0.48;

            ctx.moveTo(point.x, point.y);
            ctx.lineTo(x, y);
        }

        ctx.strokeStyle = color;
        ctx.globalAlpha = 0.16;
        ctx.lineWidth = 0.7;
        ctx.stroke();
        ctx.globalAlpha = 1;
    }

    function drawCurve(data, analyser, color, fillColor) {
        if (!data || !analyser) return;

        analyser.getFloatFrequencyData(data);

        const sampleRate = audioContext?.sampleRate || EQ_SAMPLE_RATE;
        const binWidth = sampleRate / analyser.fftSize;
        const points = [];

        for (let x = 0; x <= width; x += 3) {
            const freq = xToFrequency(x, width);
            const bin = Math.max(
                1,
                Math.min(
                    data.length - 1,
                    Math.round(freq / binWidth)
                )
            );

            const db = data[bin];
            const level = Math.max(0, Math.min(1, (db + 100) / 80));

            points.push({
                x,
                y: height * (1 - level)
            });
        }

        if (!points.length) return;

        drawDepthTrails(points, color);

        ctx.beginPath();
        ctx.moveTo(points[0].x, points[0].y);

        for (let i = 1; i < points.length; i++) {
            ctx.lineTo(points[i].x, points[i].y);
        }

        ctx.lineTo(width, height);
        ctx.lineTo(0, height);
        ctx.closePath();

        const gradient = ctx.createLinearGradient(0, 0, 0, height);
        gradient.addColorStop(0, fillColor);
        gradient.addColorStop(1, "rgba(0,0,0,0.005)");

        ctx.fillStyle = gradient;
        ctx.fill();

        ctx.beginPath();
        ctx.moveTo(points[0].x, points[0].y);

        for (let i = 1; i < points.length; i++) {
            ctx.lineTo(points[i].x, points[i].y);
        }

        ctx.strokeStyle = color;
        ctx.lineWidth = 1.7;
        ctx.stroke();
    }

    if (
        audioEngineRunning &&
        audioAnalyser &&
        audioFrequencyData &&
        preAudioAnalyser &&
        preAudioFrequencyData
    ) {
        if (analyzerMode === "both" || analyzerMode === "pre") {
            drawCurve(
                preAudioFrequencyData,
                preAudioAnalyser,
                "#FFB74D",
                "rgba(255,183,77,0.16)"
            );
        }

        if (analyzerMode === "both" || analyzerMode === "post") {
            drawCurve(
                audioFrequencyData,
                audioAnalyser,
                "#29B6F6",
                "rgba(41,182,246,0.20)"
            );
        }

        return;
    }

    const points = [];

    for (let x = 0; x <= width; x += 3) {
        const freq = xToFrequency(x, width);
        const position = Math.log(freq);
        const movement = Math.sin(position * 3 + time * 0.001) * 7;
        const detail = Math.sin(position * 8 + time * 0.002) * 4;
        const peaks =
            Math.exp(-Math.pow((x - width * 0.27) / 65, 2)) * 35 +
            Math.exp(-Math.pow((x - width * 0.68) / 90, 2)) * 27;

        points.push({
            x,
            y: height * 0.79 - peaks - movement - detail
        });
    }

    drawDepthTrails(points, "rgba(41,182,246,0.85)");

    ctx.beginPath();
    ctx.moveTo(points[0].x, points[0].y);

    for (let i = 1; i < points.length; i++) {
        ctx.lineTo(points[i].x, points[i].y);
    }

    ctx.lineTo(width, height);
    ctx.lineTo(0, height);
    ctx.closePath();

    const gradient = ctx.createLinearGradient(0, 0, 0, height);
    gradient.addColorStop(0, "rgba(41,182,246,0.30)");
    gradient.addColorStop(1, "rgba(41,182,246,0.015)");

    ctx.fillStyle = gradient;
    ctx.fill();

    ctx.beginPath();
    ctx.moveTo(points[0].x, points[0].y);

    for (let i = 1; i < points.length; i++) {
        ctx.lineTo(points[i].x, points[i].y);
    }

    ctx.strokeStyle = "rgba(41,182,246,0.75)";
    ctx.lineWidth = 1.5;
    ctx.stroke();
}

const analyzerModeButton = document.getElementById("analyzer-mode");

if (analyzerModeButton) {
    const analyzerModes = ["both", "pre", "post"];

    analyzerModeButton.addEventListener("click", () => {
        const currentIndex = analyzerModes.indexOf(analyzerMode);
        analyzerMode = analyzerModes[(currentIndex + 1) % analyzerModes.length];

        const labels = {
            both: "ANALYZER: PRE + POST",
            pre: "ANALYZER: PRE",
            post: "ANALYZER: POST"
        };

        analyzerModeButton.textContent = labels[analyzerMode];
        analyzerModeButton.classList.toggle("active", analyzerMode !== "both");
        analyzerModeButton.setAttribute("aria-pressed", String(analyzerMode !== "both"));

        draw();
    });

    analyzerModeButton.setAttribute("aria-pressed", "false");
}
const view3DButton = document.getElementById("view-3d");

if (view3DButton) {
    view3DButton.addEventListener("click", () => {
        view3DEnabled = !view3DEnabled;

        view3DButton.classList.toggle("active", view3DEnabled);
        view3DButton.setAttribute("aria-pressed", String(view3DEnabled));
        view3DButton.textContent = view3DEnabled ? "2D VIEW" : "3D VIEW";

        draw();
    });

    view3DButton.setAttribute("aria-pressed", "false");
}

function drawResponse(width, height) {
    ctx.beginPath();

    for (let x = 0; x <= width; x += 2) {
        const freq = xToFrequency(x, width);
        const gain = responseAt(freq);
        const y = gainToY(gain, height);

        if (x === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
    }

    ctx.strokeStyle = "#FFD54F";
    ctx.lineWidth = 2.5;
    ctx.shadowColor = "rgba(255,213,79,0.55)";
    ctx.shadowBlur = 10;
    ctx.stroke();
    ctx.shadowBlur = 0;
}

function drawBands(width, height) {
    bands.forEach((band, index) => {
        const x = frequencyToX(band.freq, width);
        const y = gainToY(band.gain, height);

        ctx.beginPath();
        ctx.arc(x, y, index === selectedBand ? 8 : 6, 0, Math.PI * 2);
        ctx.fillStyle = band.color;
        ctx.shadowColor = band.color;
        ctx.shadowBlur = 14;
        ctx.fill();
        ctx.shadowBlur = 0;

        ctx.beginPath();
        ctx.arc(x, y, index === selectedBand ? 12 : 9, 0, Math.PI * 2);
        ctx.strokeStyle = band.color;
        ctx.globalAlpha = 0.65;
        ctx.lineWidth = 1;
        ctx.stroke();
        ctx.globalAlpha = 1;
    });
}


function updateOutputMeters() {
    const leftMeter = document.getElementById("meter-left");
    const rightMeter = document.getElementById("meter-right");
    const meterValue = document.querySelector(".meter-value");

    const now = performance.now();

    function measure(analyser, data) {
        if (!audioEngineRunning || !analyser || !data) {
            return { rmsDb: -60, peakDb: -60 };
        }

        analyser.getFloatTimeDomainData(data);

        let sum = 0;
        let peak = 0;

        for (const sample of data) {
            sum += sample * sample;
            peak = Math.max(peak, Math.abs(sample));
        }

        const rms = Math.sqrt(sum / data.length);

        return {
            rmsDb: 20 * Math.log10(Math.max(rms, 0.000001)),
            peakDb: 20 * Math.log10(Math.max(peak, 0.000001))
        };
    }

    const left = measure(leftAnalyser, leftTimeData);
    const right = measure(rightAnalyser, rightTimeData);

    if (now - leftPeakTime > 1200 || left.peakDb > leftPeakDb) {
        leftPeakDb = left.peakDb;
        leftPeakTime = now;
    }

    if (now - rightPeakTime > 1200 || right.peakDb > rightPeakDb) {
        rightPeakDb = right.peakDb;
        rightPeakTime = now;
    }

    const leftLevel = Math.max(0, Math.min(100, ((left.rmsDb + 60) / 60) * 100));
    const rightLevel = Math.max(0, Math.min(100, ((right.rmsDb + 60) / 60) * 100));

    const leftPeakLevel = Math.max(0, Math.min(100, ((leftPeakDb + 60) / 60) * 100));
    const rightPeakLevel = Math.max(0, Math.min(100, ((rightPeakDb + 60) / 60) * 100));

    leftMeter.style.setProperty("--meter-level", `${leftLevel}%`);
    rightMeter.style.setProperty("--meter-level", `${rightLevel}%`);

    leftMeter.style.setProperty("--peak-level", `${leftPeakLevel}%`);
    rightMeter.style.setProperty("--peak-level", `${rightPeakLevel}%`);

    meterValue.textContent =
        `L ${left.rmsDb.toFixed(1)} / R ${right.rmsDb.toFixed(1)} dB`;
}

function draw(time = 0) {
    const width = graph.clientWidth;
    const height = graph.clientHeight;

    if (!width || !height) return;

    ctx.clearRect(0, 0, width, height);
    drawGrid(width, height);
    drawSpectrum(width, height, time);
    updateOutputMeters();
    drawResponse(width, height);
    drawBands(width, height);

}

function animate(time = 0) {
    draw(time);
    animationFrame = requestAnimationFrame(animate);
}

const filterTypeSelect = document.getElementById("filter-type");

filterTypeSelect.addEventListener("change", () => {
    const band = bands[selectedBand];
    if (!band) return;

    band.type = filterTypeSelect.value;
    syncAudioFilters();
    draw();
});

const soloButton = document.getElementById("band-solo");
const bypassButton = document.getElementById("band-bypass");
const deleteButton = document.getElementById("band-delete");

soloButton.addEventListener("click", () => {
    soloBand = soloBand === selectedBand ? -1 : selectedBand;
    updateBandDisplay();
    draw();
});

bypassButton.addEventListener("click", () => {
    const band = bands[selectedBand];
    if (!band) return;

    band.bypassed = !band.bypassed;
    updateBandDisplay();
    draw();
});

deleteButton.addEventListener("click", () => {
    if (bands.length <= 1) return;

    bands.splice(selectedBand, 1);

    if (soloBand === selectedBand) {
        soloBand = -1;
    } else if (soloBand > selectedBand) {
        soloBand--;
    }

    selectedBand = Math.min(selectedBand, bands.length - 1);

    updateBandDisplay();
    draw();
});

function updateBandDisplay() {
    const band = bands[selectedBand];
    if (!band) return;

    filterTypeSelect.value = band.type || "Bell";

    soloButton.classList.toggle("active", soloBand === selectedBand);
    soloButton.setAttribute("aria-pressed", String(soloBand === selectedBand));

    bypassButton.classList.toggle("active", !!band.bypassed);
    bypassButton.setAttribute("aria-pressed", String(!!band.bypassed));

    document.getElementById("selected-band").textContent =
        `BAND ${String(selectedBand + 1).padStart(2, "0")}`;

    document.getElementById("frequency-value").textContent =
        band.freq >= 1000
            ? `${(band.freq / 1000).toFixed(2)} kHz`
            : `${Math.round(band.freq)} Hz`;

    document.getElementById("gain-value").textContent =
        `${band.gain.toFixed(1)} dB`;

    document.getElementById("q-value").textContent =
        band.q.toFixed(2);

    const frequencyPosition =
        Math.log(band.freq / 20) / Math.log(20000 / 20);

    const gainPosition = (band.gain + 12) / 21;

    const qPosition =
        Math.log(band.q / 0.1) / Math.log(10 / 0.1);

    document.getElementById("frequency-knob")
        .style.setProperty("--knob-angle", `${-135 + frequencyPosition * 270}deg`);

    document.getElementById("gain-knob")
        .style.setProperty("--knob-angle", `${-135 + gainPosition * 270}deg`);

    document.getElementById("q-knob")
        .style.setProperty("--knob-angle", `${-135 + qPosition * 270}deg`);

    document.getElementById("frequency-knob")
        .style.setProperty("--arc-progress", `${frequencyPosition * 270}deg`);

    document.getElementById("gain-knob")
        .style.setProperty("--arc-progress", `${gainPosition * 270}deg`);

    document.getElementById("q-knob")
        .style.setProperty("--arc-progress", `${qPosition * 270}deg`);

    syncAudioFilters();
}


const resonanceToggle = document.querySelector(".resonance-toggle");

resonanceToggle.addEventListener("click", () => {
    resonanceEnabled = !resonanceEnabled;

    resonanceToggle.classList.toggle("active", resonanceEnabled);
    resonanceToggle.setAttribute("aria-pressed", String(resonanceEnabled));

    if (!resonanceEnabled) {
        resonancePeaks = [];

        if (audioContext) {
            resonanceFilters.forEach(filter => {
                filter.gain.setTargetAtTime(
                    0,
                    audioContext.currentTime,
                    0.06
                );
            });
        }
    }

    resonanceToggle.textContent = resonanceEnabled
        ? "SUPPRESSION ON"
        : "RESONANCE SUPPRESSION";
});

const audioStartButton = document.getElementById("audio-start");
const engineStatus = document.getElementById("engine-status");
const autoGainButton = document.getElementById("auto-gain");

autoGainButton.addEventListener("click", () => {
    autoGainEnabled = !autoGainEnabled;

    autoGainButton.classList.toggle("active", autoGainEnabled);
    autoGainButton.setAttribute("aria-pressed", String(autoGainEnabled));

    updateAutoGainCompensation();
});


const oledModeButton = document.getElementById("oled-mode");
const eqApp = document.getElementById("app");

if (oledModeButton && eqApp) {
    oledModeButton.addEventListener("click", () => {
        const oledEnabled = eqApp.classList.toggle("oled-mode");

        oledModeButton.classList.toggle("active", oledEnabled);
        oledModeButton.setAttribute("aria-pressed", String(oledEnabled));
    });

    oledModeButton.setAttribute("aria-pressed", "false");
}

const stereoModeButton = document.getElementById("stereo-mode");

function updateStereoModeDisplay() {
    if (!stereoModeButton) return;

    stereoModeButton.textContent = stereoMode ? "STEREO" : "MONO";
    stereoModeButton.classList.toggle("active", stereoMode);
    stereoModeButton.setAttribute("aria-pressed", String(stereoMode));
}

if (stereoModeButton) {
    stereoModeButton.addEventListener("click", () => {
        stereoMode = !stereoMode;
        updateStereoModeDisplay();

        if (audioEngineRunning) {
            rebuildAudioFilters();
            engineStatus.textContent =
                `ENGINE ACTIVE · ${stereoMode ? "STEREO" : "MONO"} · ${Math.round(EQ_SAMPLE_RATE / 1000)} kHz`;
        }
    });
}

updateStereoModeDisplay();

const filterTypeMap = {
    "Bell": "peaking",
    "Low Cut": "highpass",
    "High Cut": "lowpass",
    "Low Shelf": "lowshelf",
    "High Shelf": "highshelf",
    "Notch": "notch",
    "Band Pass": "bandpass"
};

function syncAudioFilters() {
    if (!audioEngineRunning || !audioContext) return;

    if (
        audioFilters.length !== bands.length ||
        rightAudioFilters.length !== bands.length
    ) {
        rebuildAudioFilters();
        return;
    }

    bands.forEach((band, index) => {
        const isAudible =
            !band.bypassed &&
            (soloBand === -1 || soloBand === index);

        const filterType = isAudible
            ? (filterTypeMap[band.type || "Bell"] || "peaking")
            : "allpass";

        [audioFilters[index], rightAudioFilters[index]].forEach(filter => {
            filter.type = filterType;

            filter.frequency.setTargetAtTime(
                Math.min(band.freq, audioContext.sampleRate * 0.49),
                audioContext.currentTime,
                0.015
            );

            filter.Q.setTargetAtTime(
                Math.max(0.1, band.q),
                audioContext.currentTime,
                0.015
            );

            filter.gain.setTargetAtTime(
                band.gain,
                audioContext.currentTime,
                0.015
            );
        });
    });

    updateAutoGainCompensation();
}

function updateResonanceSuppression(now = performance.now()) {
    if (
        !resonanceEnabled ||
        !resonanceDetector ||
        !resonanceFrequencyData ||
        !audioContext
    ) return;

    if (now - resonanceLastScan < 100) return;
    resonanceLastScan = now;

    resonanceDetector.getFloatFrequencyData(resonanceFrequencyData);

    const binWidth = audioContext.sampleRate / resonanceDetector.fftSize;
    const candidates = [];

    for (let bin = 20; bin < resonanceFrequencyData.length - 20; bin++) {
        const frequency = bin * binWidth;

        if (frequency < 120 || frequency > 12000) continue;

        const level = resonanceFrequencyData[bin];

        if (
            level < -55 ||
            level <= resonanceFrequencyData[bin - 1] ||
            level <= resonanceFrequencyData[bin + 1]
        ) continue;

        let surrounding = 0;
        let count = 0;

        for (let offset = 6; offset <= 18; offset += 2) {
            surrounding += resonanceFrequencyData[bin - offset];
            surrounding += resonanceFrequencyData[bin + offset];
            count += 2;
        }

        const prominence = level - surrounding / count;

        if (prominence >= 7) {
            candidates.push({ frequency, prominence });
        }
    }

    candidates.sort((a, b) => b.prominence - a.prominence);

    for (const candidate of candidates.slice(0, 8)) {
        const existing = resonancePeaks.find(peak =>
            Math.abs(Math.log2(candidate.frequency / peak.frequency)) < 0.08
        );

        if (existing) {
            existing.frequency = candidate.frequency;
            existing.prominence = candidate.prominence;
            existing.hits++;
            existing.lastSeen = now;
        } else {
            resonancePeaks.push({
                frequency: candidate.frequency,
                prominence: candidate.prominence,
                hits: 1,
                lastSeen: now
            });
        }
    }

    resonancePeaks = resonancePeaks
        .filter(peak => now - peak.lastSeen < 350)
        .sort((a, b) => b.prominence - a.prominence)
        .slice(0, 3);

    [resonanceFilters, rightResonanceFilters].forEach(channelFilters => {
        channelFilters.forEach((filter, index) => {
            const peak = resonancePeaks[index];
            const active = peak && peak.hits >= 3;

            filter.frequency.setTargetAtTime(
                active ? peak.frequency : 1000,
                audioContext.currentTime,
                0.04
            );

            filter.Q.setTargetAtTime(
                10,
                audioContext.currentTime,
                0.04
            );

            filter.gain.setTargetAtTime(
                active
                    ? -Math.min(9, Math.max(0, (peak.prominence - 5) * 1.1))
                    : 0,
                audioContext.currentTime,
                0.06
            );
        });
    });
}

function rebuildAudioFilters() {
    if (!audioEngineRunning || !audioContext || !mediaSource) return;

    try {
        const oldNodes = [
            ...audioFilters,
            ...rightAudioFilters,
            ...resonanceFilters,
            ...rightResonanceFilters,
            inputSplitter,
            audioMerger,
            monoInputGain,
            monoLeftGain,
            monoRightGain,
            resonanceDetector,
            preAudioAnalyser,
            audioAnalyser,
            audioSplitter,
            leftAnalyser,
            rightAnalyser,
            audioMonitorGain,
            autoGainNode
        ];

        mediaSource.disconnect();

        oldNodes.forEach(node => {
            if (node) {
                try { node.disconnect(); } catch (_) {}
            }
        });

        inputSplitter = null;
        audioMerger = null;
        monoInputGain = null;
        monoLeftGain = null;
        monoRightGain = null;

        audioFilters = bands.map(() => audioContext.createBiquadFilter());
        rightAudioFilters = bands.map(() => audioContext.createBiquadFilter());

        rightResonanceFilters = Array.from({ length: 3 }, () => {
            const filter = audioContext.createBiquadFilter();
            filter.type = "peaking";
            filter.frequency.value = 1000;
            filter.Q.value = 10;
            filter.gain.value = 0;
            return filter;
        });

        resonanceFilters = Array.from({ length: 3 }, () => {
            const filter = audioContext.createBiquadFilter();
            filter.type = "peaking";
            filter.frequency.value = 1000;
            filter.Q.value = 10;
            filter.gain.value = 0;
            return filter;
        });

        const leftInput = audioFilters[0];
        const rightInput = rightAudioFilters[0];

        preAudioAnalyser = audioContext.createAnalyser();
        preAudioAnalyser.fftSize = 2048;
        preAudioAnalyser.smoothingTimeConstant = 0.8;

        preAudioFrequencyData = new Float32Array(
            preAudioAnalyser.frequencyBinCount
        );

        // PRE analyzer taps the raw input before any EQ processing.
        mediaSource.connect(preAudioAnalyser);

        audioInputChannels =
            microphoneStream.getAudioTracks()[0].getSettings().channelCount || 1;

        if (stereoMode && audioInputChannels >= 2) {
            inputSplitter = audioContext.createChannelSplitter(2);
            mediaSource.connect(inputSplitter);
            inputSplitter.connect(leftInput, 0);
            inputSplitter.connect(rightInput, 1);
        } else if (stereoMode) {
            mediaSource.connect(leftInput);
            mediaSource.connect(rightInput);
        } else {
            monoInputGain = audioContext.createGain();
            monoInputGain.gain.value = 1;
            monoInputGain.channelCount = 1;
            monoInputGain.channelCountMode = "explicit";
            monoInputGain.channelInterpretation = "discrete";

            if (audioInputChannels >= 2) {
                inputSplitter = audioContext.createChannelSplitter(2);

                monoLeftGain = audioContext.createGain();
                monoRightGain = audioContext.createGain();

                monoLeftGain.gain.value = 0.5;
                monoRightGain.gain.value = 0.5;

                mediaSource.connect(inputSplitter);
                inputSplitter.connect(monoLeftGain, 0);
                inputSplitter.connect(monoRightGain, 1);

                monoLeftGain.connect(monoInputGain);
                monoRightGain.connect(monoInputGain);
            } else {
                mediaSource.connect(monoInputGain);
            }

            monoInputGain.connect(leftInput);
            monoInputGain.connect(rightInput);
        }

        function connectFilterChain(filters) {
            for (let index = 0; index < filters.length - 1; index++) {
                filters[index].connect(filters[index + 1]);
            }

            return filters[filters.length - 1];
        }

        const leftEqEnd = connectFilterChain(audioFilters);
        const rightEqEnd = connectFilterChain(rightAudioFilters);

        // Both channels contribute to shared resonance detection.
        resonanceDetector = audioContext.createAnalyser();
        resonanceDetector.fftSize = 8192;
        resonanceDetector.smoothingTimeConstant = 0.75;

        resonanceFrequencyData = new Float32Array(
            resonanceDetector.frequencyBinCount
        );

        leftEqEnd.connect(resonanceDetector);
        rightEqEnd.connect(resonanceDetector);

        function connectResonanceChain(input, filters) {
            input.connect(filters[0]);

            for (let index = 0; index < filters.length - 1; index++) {
                filters[index].connect(filters[index + 1]);
            }

            return filters[filters.length - 1];
        }

        const leftResonanceEnd = connectResonanceChain(
            leftEqEnd,
            resonanceFilters
        );

        const rightResonanceEnd = connectResonanceChain(
            rightEqEnd,
            rightResonanceFilters
        );

        // Recombine the independently processed channels.
        audioMerger = audioContext.createChannelMerger(2);

        leftResonanceEnd.connect(audioMerger, 0, 0);
        rightResonanceEnd.connect(audioMerger, 0, 1);

        autoGainNode = audioContext.createGain();
        autoGainNode.gain.value = 1;

        audioMerger.connect(autoGainNode);

        audioAnalyser = audioContext.createAnalyser();
        audioAnalyser.fftSize = 2048;
        audioAnalyser.smoothingTimeConstant = 0.8;

        audioFrequencyData = new Float32Array(
            audioAnalyser.frequencyBinCount
        );

        audioTimeData = new Float32Array(audioAnalyser.fftSize);

        autoGainNode.connect(audioAnalyser);

        audioSplitter = audioContext.createChannelSplitter(2);
        audioAnalyser.connect(audioSplitter);

        audioSplitter.connect(leftAnalyser, 0);
        audioSplitter.connect(rightAnalyser, 1);

        audioMonitorGain = audioContext.createGain();
        audioMonitorGain.gain.value = 0;

        audioAnalyser.connect(audioMonitorGain);
        audioMonitorGain.connect(audioContext.destination);

        resonancePeaks = [];
        resonanceLastScan = 0;

        syncAudioFilters();

    } catch (error) {
        console.error("Could not rebuild stereo EQ filters:", error);
        throw error;
    }
}
async function startAudioEngine() {
    if (audioEngineRunning) return;

    const AudioContextClass =
        window.AudioContext || window.webkitAudioContext;

    if (!AudioContextClass || !navigator.mediaDevices?.getUserMedia) {
        engineStatus.textContent = "AUDIO NOT SUPPORTED";
        return;
    }

    audioStartButton.disabled = true;
    audioStartButton.textContent = "STARTING...";
    engineStatus.textContent = "REQUESTING MICROPHONE";

    try {
        microphoneStream = await navigator.mediaDevices.getUserMedia({
            audio: {
                echoCancellation: false,
                noiseSuppression: false,
                autoGainControl: false
            }
        });

        audioContext = new AudioContextClass();
        await audioContext.resume();

        EQ_SAMPLE_RATE = audioContext.sampleRate;

        mediaSource = audioContext.createMediaStreamSource(microphoneStream);

        leftAnalyser = audioContext.createAnalyser();
        rightAnalyser = audioContext.createAnalyser();

        leftAnalyser.fftSize = 2048;
        rightAnalyser.fftSize = 2048;

        leftTimeData = new Float32Array(leftAnalyser.fftSize);
        rightTimeData = new Float32Array(rightAnalyser.fftSize);

        leftPeakDb = -60;
        rightPeakDb = -60;
        leftPeakTime = 0;
        rightPeakTime = 0;

        audioEngineRunning = true;
        rebuildAudioFilters();

        audioStartButton.textContent = "STOP AUDIO";
        engineStatus.textContent =
            `ENGINE ACTIVE · ${stereoMode ? "STEREO" : "MONO"} · ${Math.round(EQ_SAMPLE_RATE / 1000)} kHz`;

        draw();
    } catch (error) {
        console.error("Audio engine could not start:", error);

        if (microphoneStream) {
            microphoneStream.getTracks().forEach(track => track.stop());
        }

        if (audioContext) {
            await audioContext.close().catch(() => {});
        }

        microphoneStream = null;
        audioContext = null;
        mediaSource = null;
        audioAnalyser = null;
        audioFrequencyData = null;
        if (preAudioAnalyser) preAudioAnalyser.disconnect();
        preAudioAnalyser = null;
        preAudioFrequencyData = null;
        audioTimeData = null;
        audioSplitter = null;
        audioMonitorGain = null;
        if (autoGainNode) autoGainNode.disconnect();
        autoGainNode = null;

        rightAudioFilters.forEach(filter => filter.disconnect());
        rightAudioFilters = [];
        rightResonanceFilters.forEach(filter => filter.disconnect());
        rightResonanceFilters = [];

        [inputSplitter, audioMerger, monoInputGain, monoLeftGain, monoRightGain]
            .forEach(node => {
                if (node) {
                    try { node.disconnect(); } catch (_) {}
                }
            });

        inputSplitter = null;
        audioMerger = null;
        monoInputGain = null;
        monoLeftGain = null;
        monoRightGain = null;

        leftAnalyser = null;
        rightAnalyser = null;
        leftTimeData = null;
        rightTimeData = null;
        audioFilters = [];
        resonanceFilters.forEach(filter => filter.disconnect());
        resonanceFilters = [];

        if (resonanceDetector) resonanceDetector.disconnect();
        resonanceDetector = null;
        resonanceFrequencyData = null;
        resonancePeaks = [];
        resonanceLastScan = 0;

        audioEngineRunning = false;
        EQ_SAMPLE_RATE = 48000;

        audioStartButton.textContent = "START AUDIO";
        engineStatus.textContent =
            error.name === "NotAllowedError"
                ? "MICROPHONE ACCESS DENIED"
                : "AUDIO ENGINE ERROR";
    } finally {
        audioStartButton.disabled = false;
    }
}

async function stopAudioEngine() {
    audioEngineRunning = false;

    if (mediaSource) mediaSource.disconnect();

    audioFilters.forEach(filter => filter.disconnect());
    rightAudioFilters.forEach(filter => filter.disconnect());
    resonanceFilters.forEach(filter => filter.disconnect());
    rightResonanceFilters.forEach(filter => filter.disconnect());

    [
        inputSplitter,
        audioMerger,
        monoInputGain,
        monoLeftGain,
        monoRightGain
    ].forEach(node => {
        if (node) {
            try { node.disconnect(); } catch (_) {}
        }
    });

    if (resonanceDetector) resonanceDetector.disconnect();

    if (preAudioAnalyser) preAudioAnalyser.disconnect();
    if (audioAnalyser) audioAnalyser.disconnect();
    if (audioSplitter) audioSplitter.disconnect();
    if (leftAnalyser) leftAnalyser.disconnect();
    if (rightAnalyser) rightAnalyser.disconnect();
    if (audioMonitorGain) audioMonitorGain.disconnect();
    if (autoGainNode) autoGainNode.disconnect();

    if (microphoneStream) {
        microphoneStream.getTracks().forEach(track => track.stop());
    }

    if (audioContext) {
        await audioContext.close().catch(() => {});
    }

    audioContext = null;
    microphoneStream = null;
    mediaSource = null;
    audioAnalyser = null;
    audioFrequencyData = null;
    preAudioAnalyser = null;
    preAudioFrequencyData = null;
    audioTimeData = null;
    audioSplitter = null;
    audioMonitorGain = null;
    autoGainNode = null;

    audioFilters = [];
    rightAudioFilters = [];
    resonanceFilters = [];
    rightResonanceFilters = [];

    inputSplitter = null;
    audioMerger = null;
    monoInputGain = null;
    monoLeftGain = null;
    monoRightGain = null;

    leftAnalyser = null;
    rightAnalyser = null;
    leftTimeData = null;
    rightTimeData = null;
    audioFilters = [];
    resonanceFilters = [];
    resonanceDetector = null;
    resonanceFrequencyData = null;
    resonancePeaks = [];
    resonanceLastScan = 0;

    leftPeakDb = -60;
    rightPeakDb = -60;
    leftPeakTime = 0;
    rightPeakTime = 0;

    audioStartButton.textContent = "START AUDIO";
    engineStatus.textContent = "ENGINE READY";
    EQ_SAMPLE_RATE = 48000;

    draw();
}

audioStartButton.addEventListener("click", () => {
    if (audioEngineRunning) {
        stopAudioEngine();
    } else {
        startAudioEngine();
    }
});

function pointerPosition(event) {
    const rect = graph.getBoundingClientRect();
    return {
        x: event.clientX - rect.left,
        y: event.clientY - rect.top
    };
}

function findBand(position) {
    const width = graph.clientWidth;
    const height = graph.clientHeight;

    return bands.findIndex(band => {
        const x = frequencyToX(band.freq, width);
        const y = gainToY(band.gain, height);
        return Math.hypot(position.x - x, position.y - y) < 18;
    });
}

canvas.addEventListener("pointerdown", event => {
    const position = pointerPosition(event);
    const found = findBand(position);

    if (found !== -1) {
        selectedBand = found;
        dragging = true;
        canvas.setPointerCapture(event.pointerId);
        updateBandDisplay();
        draw();
    }
});

canvas.addEventListener("pointermove", event => {
    if (!dragging) return;

    const position = pointerPosition(event);
    const band = bands[selectedBand];

    band.freq = xToFrequency(position.x, graph.clientWidth);
    band.gain = Math.max(-12, Math.min(9,
        yToGain(position.y, graph.clientHeight)));

    updateBandDisplay();
});

canvas.addEventListener("pointerup", () => {
    dragging = false;
});

canvas.addEventListener("pointercancel", () => {
    dragging = false;
});

canvas.addEventListener("dblclick", event => {
    if (bands.length >= 8) return;

    const position = pointerPosition(event);
    const colors = [
        "#C8E636", "#FF4E4E", "#29B6F6",
        "#D54CFF", "#7C4DFF", "#1DE9B6"
    ];

    bands.push({
        freq: xToFrequency(position.x, graph.clientWidth),
        gain: Math.max(-12, Math.min(9,
            yToGain(position.y, graph.clientHeight))),
        q: 1,
        color: colors[bands.length % colors.length]
    });

    selectedBand = bands.length - 1;
    updateBandDisplay();
});

window.addEventListener("resize", resizeCanvas);

updateBandDisplay();
resizeCanvas();

if (!animationFrame) {
    animationFrame = requestAnimationFrame(animate);
}

// ANALOG KNOB INTERACTIONS
const knobControls = [
    {
        id: "frequency-knob",
        min: 20,
        max: 20000,
        change: (band, delta) => {
            band.freq = Math.max(20, Math.min(20000,
                band.freq * Math.pow(2, delta / 75)));
        },
        set: (band, value) => band.freq = value
    },
    {
        id: "gain-knob",
        min: -12,
        max: 9,
        change: (band, delta) => {
            band.gain = Math.max(-12, Math.min(9,
                band.gain + delta * 0.14));
        },
        set: (band, value) => band.gain = value
    },
    {
        id: "q-knob",
        min: 0.1,
        max: 10,
        change: (band, delta) => {
            band.q = Math.max(0.1, Math.min(10,
                band.q * Math.pow(2, delta / 90)));
        },
        set: (band, value) => band.q = value
    }
];

knobControls.forEach(control => {
    const knob = document.getElementById(control.id);
    if (!knob) return;

    knob.tabIndex = 0;
    knob.setAttribute("role", "slider");

    let lastY = 0;

    knob.addEventListener("pointerdown", event => {
        lastY = event.clientY;
        knob.setPointerCapture(event.pointerId);
    });

    knob.addEventListener("pointermove", event => {
        if (!knob.hasPointerCapture(event.pointerId)) return;

        const delta = lastY - event.clientY;
        lastY = event.clientY;

        const band = bands[selectedBand];
        if (!band) return;

        control.change(band, delta);
        updateBandDisplay();
        draw();
    });

    knob.addEventListener("wheel", event => {
        event.preventDefault();

        const band = bands[selectedBand];
        if (!band) return;

        control.change(band, event.deltaY > 0 ? -1 : 1);
        updateBandDisplay();
        draw();
    }, { passive: false });

    knob.addEventListener("keydown", event => {
        const band = bands[selectedBand];
        if (!band) return;

        const steps = {
            ArrowUp: 1,
            ArrowRight: 1,
            ArrowDown: -1,
            ArrowLeft: -1
        };

        if (event.key === "Home") {
            control.set(band, control.min);
        } else if (event.key === "End") {
            control.set(band, control.max);
        } else if (steps[event.key]) {
            control.change(band, steps[event.key] * 3);
        } else {
            return;
        }

        event.preventDefault();
        updateBandDisplay();
        draw();
    });
});
