#pragma once
#include <Arduino.h>

// ERO PAD OS web interface.
// Kept in a separate header so ArduinoDroid's .ino dependency scanner
// does not mistake JavaScript function/async declarations for C++ code.
const char index_html[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="manifest" href="./manifest.json">
<link rel="apple-touch-icon" href="./icon-192.png">
<meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<meta name="application-name" content="ERO PAD OS">
<meta name="theme-color" content="#0e0f13">
<link rel="icon" type="image/svg+xml" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Crect width='64' height='64' rx='13' fill='%230e0f13'/%3E%3Cpath d='M15 14h34v8H24v7h21v8H24v7h25v8H15z' fill='%236fb3ff'/%3E%3C/svg%3E">
<meta name="theme-color" content="#0e0f13">
<title>ERO PAD OS v2.25</title>
<style>
    :root {
        --bg: #0e0f13;
        --panel: #171922;
        --panel2: #1e212c;
        --border: #2a2d3a;
        --accent: #6fb3ff;
        --accent2: #ffb347;
        --accent-grad: linear-gradient(135deg, #6fb3ff, #9ecfff);
        --blue: #3ea6ff;
        --green: #33d17a;
        --red: #ff5c5c;
        --purple: #a86bff;
        --text: #eef0f5;
        --text-dim: #8b8fa3;
    }
    * { box-sizing: border-box; }
    body {
        font-family: 'Segoe UI', system-ui, Arial, sans-serif;
        background: radial-gradient(circle at top, #191b24 0%, #0b0c10 70%);
        color: var(--text);
        margin: 0;
        padding: 0;
        min-height: 100vh;
    }
    .app { max-width: 720px; margin: 0 auto; padding: 18px 16px 40px; }
    .hero {
        text-align: center;
        padding: 22px 10px 18px;
    }
    .hero h1 {
        margin: 0;
        font-size: 26px;
        font-weight: 800;
        letter-spacing: 0.5px;
        background: var(--accent-grad);
        -webkit-background-clip: text;
        background-clip: text;
        color: transparent;
    }
    .hero p { margin: 4px 0 0; color: var(--text-dim); font-size: 13px; }

    .tabs {
        display: flex;
        gap: 6px;
        background: var(--panel);
        border: 1px solid var(--border);
        border-radius: 14px;
        padding: 6px;
        margin-bottom: 18px;
        overflow-x: auto;
    }
    .tab-btn {
        flex: 1 0 auto;
        white-space: nowrap;
        background: transparent;
        color: var(--text-dim);
        border: none;
        padding: 10px 12px;
        border-radius: 10px;
        font-size: 13px;
        font-weight: 600;
        cursor: pointer;
        transition: 0.2s;
    }
    .tab-btn.active {
        background: var(--accent-grad);
        color: #1a1200;
    }

    .tab-panel { display: none; animation: fadein 0.25s ease; }
    .tab-panel.active { display: block; }
    @keyframes fadein { from { opacity: 0; transform: translateY(4px); } to { opacity: 1; transform: translateY(0); } }

    .card {
        background: var(--panel);
        border: 1px solid var(--border);
        border-radius: 16px;
        padding: 18px;
        margin-bottom: 16px;
        box-shadow: 0 8px 24px rgba(0,0,0,0.25);
    }
    .card h2 {
        font-size: 15px;
        margin: 0 0 14px;
        color: var(--accent2);
        display: flex;
        align-items: center;
        gap: 8px;
    }
    .card h2 .dot { width: 8px; height: 8px; border-radius: 50%; background: var(--accent-grad); display: inline-block; }

    canvas { background: #0b0c10; border-radius: 12px; border: 1px solid var(--border); width: 100%; height: 130px; display: block; }

    .btn {
        background: var(--accent-grad);
        color: #1a1200;
        border: none;
        padding: 12px 18px;
        font-size: 14px;
        font-weight: 700;
        border-radius: 10px;
        cursor: pointer;
        width: 100%;
        transition: 0.15s;
    }
    .btn:active { transform: scale(0.98); }
    .btn-outline {
        background: transparent;
        color: var(--text);
        border: 1px solid var(--border);
    }
    .btn-blue { background: var(--blue); color: #06202f; }
    .btn-green { background: var(--green); color: #063017; }
    .btn-purple { background: var(--purple); color: #1b0838; }
    .btn-red { background: var(--red); color: #350404; }
    .btn-sm { padding: 7px 10px; font-size: 12px; width: auto; border-radius: 8px; }

    .file-input { display: none; }
    .status { margin-top: 12px; font-weight: 600; font-size: 13px; text-align: center; min-height: 16px; }

    .settings-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 12px; }
    .field { display: flex; flex-direction: column; gap: 5px; }
    .checkbox-field { flex-direction: row; align-items: center; gap: 8px; }
    .checkbox-field label { display: flex; align-items: center; gap: 8px; font-size: 13px; }
    .checkbox-field input[type="checkbox"] { width: 18px; height: 18px; flex-shrink: 0; }
    .field label { font-size: 11px; color: var(--text-dim); font-weight: 600; text-transform: uppercase; letter-spacing: 0.4px; }
    .field input, .field select {
        background: var(--panel2);
        border: 1px solid var(--border);
        color: var(--text);
        padding: 9px 10px;
        border-radius: 9px;
        font-size: 14px;
        width: 100%;
    }
    .field input:focus, .field select:focus { outline: none; border-color: var(--accent); }

    .pad-grid { display: grid; grid-template-columns: repeat(2, 1fr); gap: 12px; }
    .pad-card { background: var(--panel2); border: 1px solid var(--border); border-radius: 12px; padding: 12px; }
    .pad-card h4 {
        margin: 0 0 10px; font-size: 13px; color: var(--accent2);
        border-bottom: 1px solid var(--border); padding-bottom: 6px;
        display: flex; justify-content: space-between; align-items: center;
    }
    .layer-label { font-size: 10px; color: var(--blue); font-weight: 700; text-transform: uppercase; margin: 8px 0 4px; letter-spacing: 0.5px; }
    .mini-row { display: flex; gap: 6px; margin-bottom: 6px; }
    .mini-row .field { flex: 1; }
    .mini-row input { padding: 6px 8px; font-size: 12px; }
    .mini-row label { font-size: 9px; }

    .file-row {
        display: flex; align-items: center; justify-content: space-between;
        background: var(--panel2); border: 1px solid var(--border);
        border-radius: 10px; padding: 10px 12px; margin-bottom: 8px;
    }
    .file-row .fname { font-size: 13px; font-weight: 600; }
    .file-row .fsize { font-size: 11px; color: var(--text-dim); margin-left: 8px; }
    .file-empty { text-align: center; color: var(--text-dim); font-size: 13px; padding: 20px 0; }

    .footer { text-align: center; font-size: 11px; color: var(--text-dim); margin-top: 20px; }
    .connection-panel {
        background: linear-gradient(145deg, rgba(30,33,44,.98), rgba(19,21,30,.98));
        border: 1px solid var(--border);
        border-radius: 14px;
        padding: 13px 14px;
        margin: 0 0 18px;
        box-shadow: 0 6px 18px rgba(0,0,0,.18);
    }
    .connection-main { display:flex; align-items:center; gap:10px; }
    .connection-led { width:11px; height:11px; border-radius:50%; flex:0 0 11px; background:#8b8fa3; box-shadow:0 0 0 4px rgba(139,143,163,.12); }
    .connection-led.online { background:#33d17a; box-shadow:0 0 0 4px rgba(51,209,122,.13); }
    .connection-led.waiting { background:#ffb347; box-shadow:0 0 0 4px rgba(255,179,71,.13); }
    .connection-led.offline { background:#ff5c5c; box-shadow:0 0 0 4px rgba(255,92,92,.13); }
    .connection-copy { min-width:0; flex:1; }
    .connection-title { font-size:14px; font-weight:800; letter-spacing:.2px; color:var(--text); }
    .connection-detail { font-size:11px; line-height:1.45; color:var(--text-dim); margin-top:3px; }
    .connection-badge { font-size:10px; font-weight:800; letter-spacing:.5px; padding:6px 9px; border-radius:999px; background:#292c37; color:var(--text-dim); white-space:nowrap; }
    .connection-badge.online { background:rgba(51,209,122,.14); color:#33d17a; }
    .connection-badge.waiting { background:rgba(255,179,71,.14); color:#ffb347; }
    .connection-badge.offline { background:rgba(255,92,92,.14); color:#ff7777; }
    .connection-grid { display:grid; grid-template-columns:repeat(3,1fr); gap:7px; margin-top:12px; }
    .connection-item { background:rgba(10,12,18,.42); border:1px solid var(--border); border-radius:9px; padding:8px; min-width:0; }
    .connection-item span { display:block; font-size:9px; color:var(--text-dim); line-height:1.3; }
    .connection-item strong { display:block; margin-top:4px; font-size:11px; color:var(--text); overflow-wrap:anywhere; }
    .connection-action { display:none; margin-top:11px; }
    .connection-action.visible { display:block; }
    @media (max-width:420px) {
        .connection-grid { grid-template-columns:1fr; }
        .connection-item { display:flex; justify-content:space-between; align-items:center; gap:8px; }
        .connection-item strong { margin-top:0; text-align:right; }
    }

</style>
</head>
<body>
<div class="app">
    <div class="hero">
        <h1>ERO PAD OS</h1>
        <p>v2.25 PWA — Wireless Sound & Settings Center</p>
    </div>

    <section class="connection-panel" id="connectionPanel" aria-live="polite">
        <div class="connection-main">
            <span class="connection-led waiting" id="connectionLed"></span>
            <div class="connection-copy">
                <div class="connection-title" id="connectionTitle">CHECKING ESP32 CONNECTION...</div>
                <div class="connection-detail" id="connectionDetail">Checking the board and live control link.</div>
            </div>
            <span class="connection-badge waiting" id="connectionBadge">CHECKING</span>
        </div>
        <div class="connection-grid">
            <div class="connection-item"><span>PHONE ↔ BOARD</span><strong id="phoneBoardState">Checking</strong></div>
            <div class="connection-item"><span>ESP32 API</span><strong id="apiConnectionState">Checking</strong></div>
            <div class="connection-item"><span>LIVE WEBSOCKET</span><strong id="wsConnectionState">Checking</strong></div>
        </div>
        <div class="connection-action" id="connectionAction">
            <button class="btn btn-blue" type="button" onclick="openEsp32ControlPage()">OPEN ESP32 CONTROL (192.168.4.1)</button>
        </div>
        <div class="connection-action" id="pwaInstallAction">
            <button class="btn btn-blue" id="pwaInstallButton" type="button">INSTALL ERO PAD APP</button>
        </div>
    </section>

    <div class="tabs">
        <button class="tab-btn active" onclick="showTab('dash')">Dashboard</button>
        <button class="tab-btn" onclick="showTab('settings')">Settings</button>
        <button class="tab-btn" onclick="showTab('sounds')">Sounds</button>
        <button class="tab-btn" onclick="showTab('files')">Files</button>
        <button class="tab-btn" onclick="showTab('backup')">Backup</button>
    </div>

    <!-- DASHBOARD TAB -->
    <div id="tab-dash" class="tab-panel active">
        <div class="card">
            <h2><span class="dot"></span>Kit Chains (Live)</h2>
            <p style="font-size:12px; color:var(--text-dim); margin-top:-6px;">Step through a saved kit playlist -- works like a wireless footswitch. When Chain Mode is active, the hardware Kit Up/Down buttons step the chain too, instead of the raw kit number.</p>
            <div class="mini-row">
                <div class="field"><label>Chain (1-8)</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="chainNumSelector" min="1" max="8" value="1" onchange="loadChainForEditing()"></div>
                <div class="field checkbox-field"><label><input type="checkbox" id="chainModeToggle" onchange="toggleChainMode()"> Chain Mode Active</label></div>
            </div>
            <div class="field"><label>Steps (kit numbers, in order, comma-separated)</label><input type="text" inputmode="numeric" id="chainStepsInput" placeholder="1,5,12,20"></div>
            <div style="margin-top:8px; display:flex; gap:8px;">
                <button class="btn btn-outline" onclick="loadChainForEditing()">Reload</button>
                <button class="btn btn-green" onclick="saveChainSteps()">Save Steps</button>
            </div>
            <div style="margin-top:14px; display:flex; gap:8px;">
                <button class="btn btn-blue" style="flex:1;" onclick="chainStep(-1)">&#9664; Prev Kit</button>
                <button class="btn btn-blue" style="flex:1;" onclick="chainStep(1)">Next Kit &#9654;</button>
            </div>
            <div id="chainStatus" class="status"></div>
        </div>
        <div class="card">
            <h2><span class="dot"></span>Live Piezo Visualizer</h2>
            <canvas id="visCanvas"></canvas>
        </div>
    </div>

    <!-- SETTINGS TAB -->
    <div id="tab-settings" class="tab-panel">
        <div class="card">
            <h2><span class="dot"></span>Pad Calibration (per-pad)</h2>
            <p style="font-size:12px; color:var(--text-dim); margin-top:-6px;">Threshold, Debounce, Peak Window and Crosstalk Lock are all tunable per pad — helpful for roll/bounce technique on some pads and crosstalk isolation on others.</p>
            <div class="pad-grid" id="calibration-container"></div>
        </div>
        <div class="card">
            <h2><span class="dot"></span>System Settings</h2>
            <div class="settings-grid">
                <div class="field"><label>Master Volume %</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="s_masterVolume" min="0" max="100"></div>
                <div class="field"><label>Fixed MIDI Velocity</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="s_fixedVelocity" min="1" max="127"></div>
                <div class="field checkbox-field"><label><input type="checkbox" id="s_dynamicVelocity"> Dynamic Velocity (peak-driven, ignores the fixed number above)</label></div>
                <div class="field"><label>System Mode</label>
                    <select id="s_systemMode">
                        <option value="0">Sampler (SD)</option>
                        <option value="1">MIDI Out (USB)</option>
                        <option value="2">Hybrid</option>
                    </select>
                </div>
                <div class="field"><label>Pad Layout</label>
                    <select id="s_padCount"><option value="8">8 Pads</option><option value="10">10 Pads</option></select>
                </div>
            </div>
            <div style="margin-top:14px;"><button class="btn" onclick="saveSettings()">Save System Settings</button></div>
            <div id="settingsStatus" class="status"></div>
        </div>
        <div class="card">
            <h2><span class="dot"></span>Crosstalk Matrix (Trigger Engine)</h2>
            <p style="font-size:12px; color:var(--text-dim); margin-top:-6px;">Row = the pad being checked, column = the other pad it's compared against. Value = how big a % of the column pad's peak this row pad needs to reach, within its Crosstalk Lock window, to count as a genuine hit instead of bleed-through. 0 = never reject (use for pads that never bleed into each other on your hardware). Hit pads one at a time and watch the Live Visualizer on the Dashboard tab to find which pairs actually bleed -- distance on the pad layout does NOT reliably predict this on a rigid/plastic base.</p>
            <div class="card" style="background:var(--panel2); margin:14px 0; padding:14px;">
                <h3 style="margin:0 0 8px; color:var(--accent); font-size:14px;">Roland-Style Crosstalk Cancel Level</h3>
                <p style="font-size:12px; color:var(--text-dim); margin:0 0 12px;">Choose one pad and apply a 50%, 60%, 70% or 80% level to that pad's matrix row. This matches the OLED Crosstalk Level control. Other pads' rows are not changed.</p>
                <div class="settings-grid" style="align-items:end;">
                    <div class="field">
                        <label for="ctLevelPad">Select Pad</label>
                        <select id="ctLevelPad"></select>
                    </div>
                    <div class="field">
                        <label for="ctLevelValue">Crosstalk Level</label>
                        <select id="ctLevelValue">
                            <option value="50">50%</option>
                            <option value="60">60%</option>
                            <option value="70">70%</option>
                            <option value="80">80%</option>
                        </select>
                    </div>
                </div>
                <div style="margin-top:12px;">
                    <button class="btn btn-blue" onclick="applyCrosstalkLevelToSelectedPad()">Apply Level to Selected Pad & Save</button>
                </div>
                <div id="ctLevelStatus" class="status"></div>
            </div>
            <div style="display:flex; align-items:center; gap:10px; flex-wrap:wrap; margin:12px 0;">
                <label style="font-size:12px; color:var(--text-dim);">QUICK SET (30-100%, applies to every box below)</label>
                <input type="number" inputmode="numeric" pattern="[0-9]*" id="ctmQuickValue" min="30" max="100" value="30" style="width:70px; text-align:center; background:#0b0c10; border:1px solid var(--border); border-radius:6px; color:var(--text); padding:8px 4px;">
                <button class="btn" onclick="applyCrosstalkToAll()">Set All Pads & Save</button>
            </div>
            <div id="matrix-container" style="overflow-x:auto;"></div>
            <div style="margin-top:14px; display:flex; gap:10px; flex-wrap:wrap;">
                <button class="btn" onclick="saveCrosstalkMatrix()">Save Crosstalk Matrix</button>
                <button class="btn btn-outline" onclick="resetCrosstalkMatrix()">Reset All to 30%</button>
            </div>
            <div id="matrixStatus" class="status"></div>
        </div>
    </div>

    <!-- SOUNDS TAB -->
    <div id="tab-sounds" class="tab-panel">
        <div class="card">
            <h2><span class="dot"></span>Kit Selector</h2>
            <p style="font-size:12px; color:var(--text-dim); margin-top:-6px;">The Pad Sound Matrix below always edits ONE kit -- whichever number is loaded here. This also switches the kit playing live on the device (same as pressing the hardware Kit Up/Down buttons).</p>
            <div class="mini-row">
                <div class="field"><label>Kit Number (1-90)</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="kitSelector" min="1" max="90" value="1"></div>
                <button class="btn btn-blue" onclick="loadKitFromSelector()" style="align-self:flex-end;">Load Kit</button>
            </div>
            <div class="mini-row" style="margin-top:10px;">
                <div class="field"><label>Kit Name (optional, max 11 chars)</label><input type="text" id="kitNameInput" maxlength="11" placeholder="e.g. Congo, Dholki, Bongo"></div>
                <button class="btn btn-outline" onclick="saveKitName()" style="align-self:flex-end;">Save Name</button>
            </div>
            <div id="kitSelectorStatus" class="status"></div>
        </div>

        <div class="card">
            <h2><span class="dot"></span>Upload WAV Sample</h2>
            <form id="uploadForm">
                <input class="file-input" type="file" id="file" name="file" accept=".wav" onchange="uploadFileBtn()">
                <button type="button" class="btn btn-blue" onclick="document.getElementById('file').click()">Select WAV File</button>
            </form>
            <div id="uploadStatus" class="status" style="color:var(--text-dim);">No file uploading...</div>
        </div>

        <div class="card">
            <h2><span class="dot"></span>Pad Sound Matrix</h2>
            <p style="font-size:12px; color:var(--text-dim); margin-top:-6px;">Tap a tone or filter field to hear it instantly on your phone. Tone fields show a pick-list of the WAV files actually on your SD card -- start typing or tap the field to see it.</p>
            <div class="pad-grid" id="pads-container"></div>
            <datalist id="sdToneList"></datalist>
            <div style="margin-top:16px;"><button class="btn btn-green" onclick="saveAssignments()">Save All Assignments</button></div>
            <div id="saveStatus" class="status"></div>
        </div>
    </div>

    <!-- FILES TAB -->
    <div id="tab-files" class="tab-panel">
        <div class="card">
            <h2><span class="dot"></span>SD Card Samples</h2>
            <div style="margin-bottom:12px;"><button class="btn btn-outline" onclick="loadFileList()">Refresh List</button></div>
            <div id="fileListContainer"><div class="file-empty">Loading...</div></div>
            <div id="fileStatus" class="status"></div>
        </div>
    </div>

    <!-- BACKUP TAB -->
    <div id="tab-backup" class="tab-panel">
        <div class="card">
            <h2><span class="dot"></span>JSON Config Management</h2>
            <button type="button" class="btn btn-blue" onclick="window.location.href='/backup-json'">Download JSON Backup</button>
            <div style="margin-top:12px;">
                <input class="file-input" type="file" id="jsonFile" accept=".json" onchange="restoreJson()">
                <button type="button" class="btn btn-purple" onclick="document.getElementById('jsonFile').click()">Restore JSON Config</button>
            </div>
            <div id="jsonStatus" class="status"></div>
        </div>
    </div>

    <p class="footer">ERO Pad OS v2.25 PWA — ESP32-S3 Firmware v2.24</p>
</div>

<script>
    function showTab(name) {
        document.querySelectorAll('.tab-panel').forEach(el => el.classList.remove('active'));
        document.querySelectorAll('.tab-btn').forEach(el => el.classList.remove('active'));
        document.getElementById('tab-' + name).classList.add('active');
        event.currentTarget.classList.add('active');
        if (name === 'files') loadFileList();
        if (name === 'sounds') populateSdToneList();
    }

    let calContainer = document.getElementById('calibration-container');
    for (let i = 1; i <= 10; i++) {
        calContainer.innerHTML += `
            <div class="pad-card">
                <h4>PAD ${i}</h4>
                <div class="mini-row">
                    <div class="field"><label>Threshold</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="p${i}th" min="200" max="2000"></div>
                    <div class="field"><label>Debounce ms</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="p${i}db" min="10" max="300"></div>
                </div>
                <div class="mini-row">
                    <div class="field"><label>Peak Win ms</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="p${i}pw" min="2" max="30"></div>
                    <div class="field"><label>Crosstalk ms</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="p${i}ct" min="5" max="150"></div>
                </div>
            </div>
        `;
    }

    let container = document.getElementById('pads-container');
    for (let i = 1; i <= 10; i++) {
        container.innerHTML += `
            <div class="pad-card">
                <h4>PAD ${i}</h4>
                <div class="layer-label">Layer A</div>
                <div class="mini-row">
                    <div class="field"><label>Tone</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="p${i}a" min="0" max="2000" placeholder="0" list="sdToneList" onchange="previewToneFromPad(${i}, 'a')"></div>
                    <div class="field"><label>Vol %</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="p${i}va" min="0" max="100" placeholder="100"></div>
                    <div class="field"><label>Filt</label><input type="number" inputmode="numeric" id="p${i}fa" min="-50" max="50" placeholder="0" onchange="previewToneFromPad(${i}, 'a')"></div>
                </div>
                <div class="layer-label">Layer B</div>
                <div class="mini-row">
                    <div class="field"><label>Tone</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="p${i}b" min="0" max="2000" placeholder="0" list="sdToneList" onchange="previewToneFromPad(${i}, 'b')"></div>
                    <div class="field"><label>Vol %</label><input type="number" inputmode="numeric" pattern="[0-9]*" id="p${i}vb" min="0" max="100" placeholder="100"></div>
                    <div class="field"><label>Filt</label><input type="number" inputmode="numeric" id="p${i}fb" min="-50" max="50" placeholder="0" onchange="previewToneFromPad(${i}, 'b')"></div>
                </div>
            </div>
        `;
    }

    const ESP32_HOST = "192.168.4.1";
    const isEsp32ControlPage = (location.hostname === ESP32_HOST);
    let ws = null;
    let wsIsConnected = false;
    let apiIsConnected = false;
    let wsReconnectTimer = null;
    let apiMonitorTimer = null;

    function setConnectionText(id, value) {
        const el = document.getElementById(id);
        if (el) el.textContent = value;
    }

    function updateConnectionPanel() {
        const led = document.getElementById("connectionLed");
        const badge = document.getElementById("connectionBadge");
        const title = document.getElementById("connectionTitle");
        const detail = document.getElementById("connectionDetail");
        const action = document.getElementById("connectionAction");
        if (!led || !badge || !title || !detail) return;

        led.className = "connection-led";
        badge.className = "connection-badge";
        if (!isEsp32ControlPage) {
            led.classList.add("waiting");
            badge.classList.add("waiting");
            title.textContent = "GITHUB PAGES PREVIEW";
            detail.textContent = "This HTTPS page cannot directly control the ESP32 HTTP/Wi-Fi service. Connect to ERO_PAD_WIFI, then open the board's local address.";
            badge.textContent = "PREVIEW";
            setConnectionText("phoneBoardState", "Not verified");
            setConnectionText("apiConnectionState", "Not connected");
            setConnectionText("wsConnectionState", "Not connected");
            if (action) action.classList.add("visible");
            return;
        }

        if (action) action.classList.remove("visible");
        setConnectionText("phoneBoardState", apiIsConnected ? "Board reachable" : "Not reachable");
        setConnectionText("apiConnectionState", apiIsConnected ? "ONLINE" : "OFFLINE");
        setConnectionText("wsConnectionState", wsIsConnected ? "CONNECTED" : "DISCONNECTED");

        if (apiIsConnected && wsIsConnected) {
            led.classList.add("online");
            badge.classList.add("online");
            title.textContent = "ESP32 BOARD CONNECTED";
            detail.textContent = "Your phone can reach ERO_PAD_WIFI and the live WebSocket link is active.";
            badge.textContent = "ONLINE";
        } else if (apiIsConnected || wsIsConnected) {
            led.classList.add("waiting");
            badge.classList.add("waiting");
            title.textContent = "ESP32 FOUND — CONNECTING LIVE LINK";
            detail.textContent = "The board is reachable. Waiting for both the API and live WebSocket connection.";
            badge.textContent = "CONNECTING";
        } else {
            led.classList.add("offline");
            badge.classList.add("offline");
            title.textContent = "ESP32 BOARD NOT REACHABLE";
            detail.textContent = "Connect your phone to ERO_PAD_WIFI (password: 12345678) and open http://192.168.4.1/.";
            badge.textContent = "OFFLINE";
        }
    }

    function openEsp32ControlPage() {
        window.location.href = "http://" + ESP32_HOST + "/";
    }

    async function checkEsp32Api() {
        if (!isEsp32ControlPage) return;
        try {
            const response = await fetch("/get-current-kit?_=" + Date.now(), {
                method: "GET",
                cache: "no-store"
            });
            if (!response.ok) throw new Error("HTTP " + response.status);
            const kitText = (await response.text()).trim();
            if (!/^\d+$/.test(kitText)) throw new Error("Unexpected board response");
            apiIsConnected = true;
        } catch (error) {
            apiIsConnected = false;
        }
        updateConnectionPanel();
    }

    function connectEsp32WebSocket() {
        if (!isEsp32ControlPage) return;
        try {
            const wsProtocol = location.protocol === "https:" ? "wss:" : "ws:";
            ws = new WebSocket(wsProtocol + "//" + location.host + "/ws");
            ws.onopen = function() {
                wsIsConnected = true;
                updateConnectionPanel();
            };
            ws.onmessage = function(event) {
                try {
                    const data = JSON.parse(event.data);
                    if (data.type === "PAD_HIT" && Number.isInteger(data.pad) && data.pad >= 0 && data.pad < 10) {
                        padPeaks[data.pad] = data.peak;
                        padTriggers[data.pad] = 10;
                    }
                } catch (error) {
                    // Ignore malformed live packets; keep the connection alive.
                }
            };
            ws.onerror = function() {
                wsIsConnected = false;
                updateConnectionPanel();
            };
            ws.onclose = function() {
                wsIsConnected = false;
                updateConnectionPanel();
                if (wsReconnectTimer) clearTimeout(wsReconnectTimer);
                wsReconnectTimer = setTimeout(connectEsp32WebSocket, 2500);
            };
        } catch (error) {
            wsIsConnected = false;
            updateConnectionPanel();
            if (wsReconnectTimer) clearTimeout(wsReconnectTimer);
            wsReconnectTimer = setTimeout(connectEsp32WebSocket, 2500);
        }
    }

    function startConnectionMonitor() {
        if (!isEsp32ControlPage) {
            updateConnectionPanel();
            return;
        }
        updateConnectionPanel();
        checkEsp32Api();
        connectEsp32WebSocket();
        if (apiMonitorTimer) clearInterval(apiMonitorTimer);
        apiMonitorTimer = setInterval(checkEsp32Api, 5000);
    }

    let padPeaks = new Array(10).fill(0);
    let padTriggers = new Array(10).fill(0);
    let canvas = document.getElementById('visCanvas');
    let ctx = canvas.getContext('2d');
    function renderVisualizer() {
        canvas.width = canvas.clientWidth; canvas.height = canvas.clientHeight;
        ctx.clearRect(0, 0, canvas.width, canvas.height);
        let barWidth = (canvas.width / 10) - 6;
        for (let i = 0; i < 10; i++) {
            let x = i * (barWidth + 6) + 3;
            let h = (padPeaks[i] / 4095) * (canvas.height - 30);
            let y = canvas.height - h - 20;
            ctx.fillStyle = padTriggers[i] > 0 ? "#ff7a1a" : "#3ea6ff";
            ctx.fillRect(x, y, barWidth, h);
            if (padPeaks[i] > 0) padPeaks[i] = Math.max(0, padPeaks[i] - 150);
            if (padTriggers[i] > 0) padTriggers[i]--;
            ctx.fillStyle = "#8b8fa3"; ctx.font = "10px Arial";
            ctx.fillText("P" + (i + 1), x + (barWidth / 4), canvas.height - 5);
        }
        requestAnimationFrame(renderVisualizer);
    }
    renderVisualizer();

    function populateSdToneList() {
        fetch('/list-files').then(r => r.json()).then(data => {
            let dl = document.getElementById('sdToneList');
            dl.innerHTML = '';
            (data.files || []).forEach(f => {
                let m = f.name.match(/(\d+)\.WAV$/i);
                if (!m) return;
                let opt = document.createElement('option');
                opt.value = parseInt(m[1], 10);
                opt.label = f.name;
                dl.appendChild(opt);
            });
        }).catch(() => {});
    }

    function loadKitFromSelector() {
        let kitNum = parseInt(document.getElementById('kitSelector').value, 10);
        if (!kitNum || kitNum < 1 || kitNum > 90) { alert('Enter a kit number between 1 and 90.'); return; }
        let status = document.getElementById('kitSelectorStatus');
        status.innerHTML = 'Loading Kit ' + kitNum + '...'; status.style.color = '#ffb347';
        fetch('/select-kit?kit=' + kitNum).then(r => r.text()).then(() => {
            status.innerHTML = 'Kit ' + kitNum + ' loaded -- now editing this kit.'; status.style.color = '#33d17a';
            fetchAssignmentsForCurrentKit();
            fetchKitNameForSelector();
        }).catch(() => { status.innerHTML = 'Failed to switch kit.'; status.style.color = '#ff5c5c'; });
    }

    function fetchKitNameForSelector() {
        let kitNum = parseInt(document.getElementById('kitSelector').value, 10) || 1;
        fetch('/get-kit-name?kit=' + kitNum).then(r => r.text()).then(name => {
            document.getElementById('kitNameInput').value = name;
        });
    }

    function saveKitName() {
        let kitNum = parseInt(document.getElementById('kitSelector').value, 10) || 1;
        let name = document.getElementById('kitNameInput').value.trim();
        let status = document.getElementById('kitSelectorStatus');
        status.innerHTML = 'Saving name...'; status.style.color = '#ffb347';
        fetch('/save-kit-name?kit=' + kitNum + '&name=' + encodeURIComponent(name)).then(r => r.text()).then(() => {
            status.innerHTML = name ? `Kit ${kitNum} renamed to "${name}".` : `Kit ${kitNum} name cleared.`;
            status.style.color = '#33d17a';
        }).catch(() => { status.innerHTML = 'Failed to save name.'; status.style.color = '#ff5c5c'; });
    }

    function fetchAssignmentsForCurrentKit() {
        let kitNum = parseInt(document.getElementById('kitSelector').value, 10) || 1;
        fetch('/get-assignments?kit=' + kitNum).then(r => r.json()).then(data => {
            for (let i = 1; i <= 10; i++) {
                document.getElementById(`p${i}a`).value = data[`p${i}a`] || 0;
                document.getElementById(`p${i}b`).value = data[`p${i}b`] || 0;
                document.getElementById(`p${i}va`).value = data[`p${i}va`] ?? 100;
                document.getElementById(`p${i}vb`).value = data[`p${i}vb`] ?? 100;
                document.getElementById(`p${i}fa`).value = data[`p${i}fa`] ?? 0;
                document.getElementById(`p${i}fb`).value = data[`p${i}fb`] ?? 0;
            }
        });
    }

    function loadChainForEditing() {
        let n = parseInt(document.getElementById('chainNumSelector').value, 10) || 1;
        fetch('/get-chain?chain=' + n).then(r => r.json()).then(data => {
            document.getElementById('chainStepsInput').value = (data.steps || []).filter(v => v > 0).join(',');
        });
    }

    function saveChainSteps() {
        let n = parseInt(document.getElementById('chainNumSelector').value, 10) || 1;
        let raw = document.getElementById('chainStepsInput').value.trim();
        let steps = raw.length ? raw.split(',').map(s => parseInt(s.trim(), 10)).filter(v => !isNaN(v) && v > 0) : [];
        let status = document.getElementById('chainStatus');
        status.innerHTML = 'Saving...'; status.style.color = '#ffb347';
        fetch('/save-chain?chain=' + n + '&steps=' + steps.join(',')).then(r => r.text()).then(() => {
            status.innerHTML = 'Chain ' + n + ' saved (' + steps.length + ' steps).'; status.style.color = '#33d17a';
        }).catch(() => { status.innerHTML = 'Save failed.'; status.style.color = '#ff5c5c'; });
    }

    function toggleChainMode() {
        let on = document.getElementById('chainModeToggle').checked;
        let n = parseInt(document.getElementById('chainNumSelector').value, 10) || 1;
        fetch('/set-chain-mode?on=' + (on ? 1 : 0) + '&chain=' + n);
    }

    function chainStep(dir) {
        let status = document.getElementById('chainStatus');
        fetch('/chain-step?dir=' + dir).then(r => r.text()).then(kit => {
            status.innerHTML = 'Now playing Kit ' + kit + '.'; status.style.color = '#33d17a';
        }).catch(() => { status.innerHTML = 'Step failed -- check connection.'; status.style.color = '#ff5c5c'; });
    }

    window.onload = function() {
        startConnectionMonitor();
        if (!isEsp32ControlPage) {
            // GitHub Pages is a secure HTTPS preview, not the ESP32 control origin.
            // Browser mixed-content rules prevent its page from calling the ESP32 HTTP/WS API.
            return;
        }
        populateSdToneList();
        fetch('/get-chain-mode').then(r => r.json()).then(data => {
            document.getElementById('chainModeToggle').checked = !!data.active;
            document.getElementById('chainNumSelector').value = data.chain;
            loadChainForEditing();
        });
        fetch('/get-current-kit').then(r => r.text()).then(k => {
            document.getElementById('kitSelector').value = k;
            fetchAssignmentsForCurrentKit();
            fetchKitNameForSelector();
        });
        fetch('/get-settings').then(r => r.json()).then(data => {
            for (let i = 1; i <= 10; i++) {
                document.getElementById(`p${i}th`).value = data.padThreshold?.[i - 1] ?? 600;
                document.getElementById(`p${i}db`).value = data.padDebounceMs?.[i - 1] ?? 100;
                document.getElementById(`p${i}pw`).value = data.padPeakWindowMs?.[i - 1] ?? 10;
                document.getElementById(`p${i}ct`).value = data.padCrosstalkLockMs?.[i - 1] ?? 4;
            }
            document.getElementById('s_masterVolume').value = Math.round(data.masterVolume * 100);
            document.getElementById('s_fixedVelocity').value = data.fixedVelocity;
            document.getElementById('s_dynamicVelocity').checked = !!data.dynamicVelocity;
            document.getElementById('s_systemMode').value = data.systemMode;
            document.getElementById('s_padCount').value = data.padCount;
            padCount = data.padCount;
            loadCrosstalkMatrix();
        });
    };

    let padCount = 8;
    const MATRIX_DIM = 10;

    function syncCrosstalkLevelPadOptions() {
        const select = document.getElementById('ctLevelPad');
        if (!select) return;
        const previous = parseInt(select.value, 10) || 1;
        select.innerHTML = '';
        for (let i = 1; i <= padCount; i++) {
            const option = document.createElement('option');
            option.value = String(i);
            option.textContent = 'PAD ' + i;
            select.appendChild(option);
        }
        select.value = String(Math.min(previous, padCount));
    }

    function buildMatrixGrid(values) {
        let n = padCount;
        syncCrosstalkLevelPadOptions();
        let html = '<table style="border-collapse:collapse; font-size:12px;"><tr><td></td>';
        for (let c = 0; c < n; c++) html += `<td style="padding:4px; text-align:center; color:var(--text-dim);">P${c + 1}</td>`;
        html += '</tr>';
        for (let r = 0; r < n; r++) {
            html += `<tr><td style="padding:4px; color:var(--text-dim);">P${r + 1}</td>`;
            for (let c = 0; c < n; c++) {
                if (r === c) {
                    html += `<td style="padding:2px;"><input disabled value="—" style="width:42px; text-align:center; background:transparent; border:1px solid var(--border); border-radius:6px; color:var(--text-dim); padding:5px 2px;"></td>`;
                } else {
                    let v = values[r * MATRIX_DIM + c] ?? 30;
                    html += `<td style="padding:2px;"><input type="number" inputmode="numeric" pattern="[0-9]*" min="0" max="100" id="ctm_${r}_${c}" value="${v}" style="width:42px; text-align:center; background:#0b0c10; border:1px solid var(--border); border-radius:6px; color:var(--text); padding:5px 2px;"></td>`;
                }
            }
            html += '</tr>';
        }
        html += '</table>';
        document.getElementById('matrix-container').innerHTML = html;
    }

    function loadCrosstalkMatrix() {
        fetch('/get-crosstalk-matrix').then(r => r.json()).then(data => {
            padCount = data.padCount || 8;
            buildMatrixGrid(data.matrix || []);
        });
    }

    function saveCrosstalkMatrix(statusElementId = "matrixStatus") {
        let matrix = new Array(MATRIX_DIM * MATRIX_DIM).fill(0);
        for (let r = 0; r < padCount; r++) {
            for (let c = 0; c < padCount; c++) {
                if (r === c) continue;
                let el = document.getElementById(`ctm_${r}_${c}`);
                matrix[r * MATRIX_DIM + c] = el ? parseInt(el.value) || 0 : 30;
            }
        }
        let status = document.getElementById(statusElementId);
        if (status) { status.innerHTML = "Saving..."; status.style.color = "#ffb347"; }
        fetch('/save-crosstalk-matrix', {
            method: 'POST', headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ matrix })
        }).then(r => {
            if (!r.ok) throw new Error("HTTP " + r.status);
            return r.text();
        }).then(() => {
            if (status) { status.innerHTML = "Crosstalk Matrix Saved!"; status.style.color = "#33d17a"; }
        }).catch(error => {
            if (status) { status.innerHTML = "Save failed: " + error.message; status.style.color = "#ff5c5c"; }
        });
    }

    function applyCrosstalkLevelToSelectedPad() {
        const pad = parseInt(document.getElementById('ctLevelPad').value, 10) - 1;
        const level = parseInt(document.getElementById('ctLevelValue').value, 10);
        const status = document.getElementById('ctLevelStatus');

        if (!Number.isInteger(pad) || pad < 0 || pad >= padCount ||
            ![50, 60, 70, 80].includes(level)) {
            status.innerHTML = "Select a valid pad and level.";
            status.style.color = "#ff5c5c";
            return;
        }

        for (let other = 0; other < padCount; other++) {
            if (other === pad) continue;
            const cell = document.getElementById(`ctm_${pad}_${other}`);
            if (cell) cell.value = level;
        }

        status.innerHTML = `Applying ${level}% to PAD ${pad + 1}...`;
        status.style.color = "#ffb347";
        saveCrosstalkMatrix("ctLevelStatus");
    }

    function resetCrosstalkMatrix() {
        for (let r = 0; r < padCount; r++) {
            for (let c = 0; c < padCount; c++) {
                if (r === c) continue;
                let el = document.getElementById(`ctm_${r}_${c}`);
                if (el) el.value = 30;
            }
        }
    }

    function applyCrosstalkToAll() {
        let v = parseInt(document.getElementById('ctmQuickValue').value);
        if (isNaN(v)) v = 30;
        v = Math.max(30, Math.min(100, v));
        for (let r = 0; r < padCount; r++) {
            for (let c = 0; c < padCount; c++) {
                if (r === c) continue;
                let el = document.getElementById(`ctm_${r}_${c}`);
                if (el) el.value = v;
            }
        }
        saveCrosstalkMatrix();
    }

    let previewDebounceTimer = null;
    let phoneAudio = new Audio();
    function previewToneFromPad(padIndex, layer) {
        clearTimeout(previewDebounceTimer);
        previewDebounceTimer = setTimeout(() => {
            let toneVal = document.getElementById(`p${padIndex}${layer}`).value;
            let filtVal = document.getElementById(`p${padIndex}f${layer}`).value;
            if (!toneVal || toneVal == 0) return;
            fetch(`/preview-tone?tone=${toneVal}&filter=${filtVal || 0}`);
            phoneAudio.pause();
            phoneAudio.src = `/get-wav?tone=${toneVal}&t=${Date.now()}`;
            phoneAudio.play().catch(() => {});
        }, 250);
    }

    function saveSettings() {
        let params = new URLSearchParams();
        for (let i = 1; i <= 10; i++) {
            params.append(`p${i}th`, document.getElementById(`p${i}th`).value);
            params.append(`p${i}db`, document.getElementById(`p${i}db`).value);
            params.append(`p${i}pw`, document.getElementById(`p${i}pw`).value);
            params.append(`p${i}ct`, document.getElementById(`p${i}ct`).value);
        }
        params.append('masterVolume', (parseFloat(document.getElementById('s_masterVolume').value) / 100).toFixed(2));
        params.append('fixedVelocity', document.getElementById('s_fixedVelocity').value);
        params.append('dynamicVelocity', document.getElementById('s_dynamicVelocity').checked ? '1' : '0');
        params.append('systemMode', document.getElementById('s_systemMode').value);
        params.append('padCount', document.getElementById('s_padCount').value);
        let status = document.getElementById('settingsStatus');
        status.innerHTML = "Saving..."; status.style.color = "#ffb347";
        fetch('/save-settings?' + params.toString()).then(r => r.text()).then(() => {
            status.innerHTML = "Settings Saved!"; status.style.color = "#33d17a";
        });
    }

    function uploadFileBtn() {
        let fileInput = document.getElementById('file');
        if (fileInput.files.length === 0) return;
        let file = fileInput.files[0];
        let formData = new FormData(); formData.append("file", file, file.name);
        let status = document.getElementById('uploadStatus');
        status.innerHTML = "Uploading " + file.name + "..."; status.style.color = "#ffb347";
        fetch('/upload', { method: 'POST', body: formData }).then(r => r.text()).then(() => {
            status.innerHTML = "Uploaded: " + file.name; status.style.color = "#33d17a";
        }).catch(() => { status.innerHTML = "Upload Failed!"; status.style.color = "#ff5c5c"; });
    }

    function saveAssignments() {
        let kitNum = parseInt(document.getElementById('kitSelector').value, 10) || 1;
        let params = new URLSearchParams();
        params.append('kit', kitNum);
        for (let i = 1; i <= 10; i++) {
            params.append(`p${i}a`, document.getElementById(`p${i}a`).value);
            params.append(`p${i}b`, document.getElementById(`p${i}b`).value);
            params.append(`p${i}va`, document.getElementById(`p${i}va`).value);
            params.append(`p${i}vb`, document.getElementById(`p${i}vb`).value);
            params.append(`p${i}fa`, document.getElementById(`p${i}fa`).value);
            params.append(`p${i}fb`, document.getElementById(`p${i}fb`).value);
        }
        let status = document.getElementById('saveStatus');
        status.innerHTML = "Saving..."; status.style.color = "#ffb347";
        fetch('/save-assignments?' + params.toString()).then(r => r.text()).then(() => {
            status.innerHTML = "Saved! Pads updated instantly."; status.style.color = "#33d17a";
        });
    }

    function loadFileList() {
        let listEl = document.getElementById('fileListContainer');
        listEl.innerHTML = '<div class="file-empty">Loading...</div>';
        let controller = new AbortController();
        let timeoutId = setTimeout(() => controller.abort(), 30000);
        fetch('/list-files', { signal: controller.signal }).then(r => { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); }).then(data => {
            clearTimeout(timeoutId);
            if (!data.files || data.files.length === 0) {
                listEl.innerHTML = '<div class="file-empty">No sample files on SD card yet.</div>';
                return;
            }
            listEl.innerHTML = '';
            if (data.truncated) {
                let notice = document.createElement('div');
                notice.className = 'file-empty';
                notice.style.color = '#ffb347';
                notice.innerHTML = `Showing first ${data.shown} files -- more exist on the SD card but were left out to protect device memory. Use the Tone field's pick-list (Sounds tab) to reach tone numbers beyond this list.`;
                listEl.appendChild(notice);
            }
            data.files.forEach(f => {
                let sizeKb = (f.size / 1024).toFixed(1);
                let row = document.createElement('div');
                row.className = 'file-row';
                row.innerHTML = `<div><span class="fname">${f.name}</span><span class="fsize">${sizeKb} KB</span></div>
                    <button class="btn btn-red btn-sm" onclick="deleteFile('${f.name}')">Delete</button>`;
                listEl.appendChild(row);
            });
        }).catch(() => {
            clearTimeout(timeoutId);
            listEl.innerHTML = '<div class="file-empty">Could not load file list -- the SD card is busy or the list is taking too long. <button class="btn btn-outline btn-sm" onclick="loadFileList()">Retry</button></div>';
        });
    }

    function deleteFile(name) {
        if (!confirm(`Delete ${name} from the SD card? This cannot be undone.`)) return;
        let status = document.getElementById('fileStatus');
        status.innerHTML = "Deleting..."; status.style.color = "#ffb347";
        fetch('/delete-file?name=' + encodeURIComponent(name)).then(r => r.text()).then(() => {
            status.innerHTML = "Deleted " + name; status.style.color = "#33d17a";
            loadFileList();
        });
    }

    function restoreJson() {
        let fileInput = document.getElementById('jsonFile');
        if (fileInput.files.length === 0) return;
        let file = fileInput.files[0];
        let formData = new FormData(); formData.append("file", file, file.name);
        let status = document.getElementById('jsonStatus');
        status.innerHTML = "Restoring..."; status.style.color = "#ffb347";
        fetch('/restore-json', { method: 'POST', body: formData }).then(r => r.text()).then(() => {
            status.innerHTML = "Restored! Reloading..."; status.style.color = "#33d17a";
            setTimeout(() => location.reload(), 1000);
        });
    }
</script>

<script>
(function () {
    const isGitHubPages = location.hostname.endsWith("github.io");
    const installButton = document.getElementById("pwaInstallButton");
    const installAction = document.getElementById("pwaInstallAction");
    let deferredInstallPrompt = null;

    if (isGitHubPages && "serviceWorker" in navigator) {
        window.addEventListener("load", function () {
            navigator.serviceWorker.register("./sw.js", { scope: "./" })
                .catch(function (error) {
                    console.warn("ERO PAD service worker registration failed:", error);
                });
        });
    }

    window.addEventListener("beforeinstallprompt", function (event) {
        event.preventDefault();
        deferredInstallPrompt = event;
        if (installAction) installAction.classList.add("visible");
    });

    if (installButton) {
        installButton.addEventListener("click", async function () {
            if (!deferredInstallPrompt) return;
            deferredInstallPrompt.prompt();
            await deferredInstallPrompt.userChoice;
            deferredInstallPrompt = null;
            if (installAction) installAction.classList.remove("visible");
        });
    }

    window.addEventListener("appinstalled", function () {
        deferredInstallPrompt = null;
        if (installAction) installAction.classList.remove("visible");
        console.info("ERO PAD OS PWA installed.");
    });
})();
</script>

</body>
</html>
)rawhtml";
