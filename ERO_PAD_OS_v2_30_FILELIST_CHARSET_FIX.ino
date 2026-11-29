// ==============================================================================
//  OctaPad v2.24 [ERO PAD OS] — Web-based Wireless Sound Manager & Full Settings
//  Dynamic 8-Pad / 10-Pad Layout Select Engine + WebSocket Live Visualizer
//  ESP32-S3 + PCM5102A/UDA1334A + SH1106 OLED
//  [PRODUCTION v2.24.0 - Kit Chains + anti-retrigger fix + round-robin tones + quick-set crosstalk]
// ==============================================================================

#include <Arduino.h>
#include <SD_MMC.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "driver/i2s.h"
#include "USB.h"
#include "USBMIDI.h"
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <ArduinoJson.h>
#include "esp_task_wdt.h"

#define SKIP_ADC2_IN_WEB_MODE 1  // 1 = while Wi-Fi is on, do not read ADC2 pads (GPIO11+), avoids Wi-Fi/ADC2 conflict
#define ENABLE_WS_LIVE 1   // set 0 to test with live pad-hit WebSocket pushes disabled
USBMIDI MIDI; 
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// === Pin Definitions ===
constexpr uint8_t PAD1_PIN   = 1;
constexpr uint8_t PAD2_PIN   = 2;
constexpr uint8_t PAD3_PIN   = 10;
constexpr uint8_t PAD4_PIN   = 11;
constexpr uint8_t PAD5_PIN   = 6;
constexpr uint8_t PAD6_PIN   = 7;
constexpr uint8_t PAD7_PIN   = 8;
constexpr uint8_t PAD8_PIN   = 9;
constexpr uint8_t PAD9_PIN   = 13;
constexpr uint8_t PAD10_PIN  = 14;

const uint8_t PAD_PINS[10] = { PAD1_PIN, PAD2_PIN, PAD3_PIN, PAD4_PIN, PAD5_PIN, PAD6_PIN, PAD7_PIN, PAD8_PIN, PAD9_PIN, PAD10_PIN };
const uint8_t PAD_MIDI_NOTES[10] = { 36, 38, 42, 46, 48, 45, 49, 51, 53, 55 };
const uint8_t MIDI_CHANNEL = 10; 

// === I2S DAC ===
constexpr uint8_t I2S_BCLK_PIN = 15;
constexpr uint8_t I2S_WSEL_PIN = 16;
constexpr uint8_t I2S_DOUT_PIN = 17;
constexpr i2s_port_t I2S_PORT = I2S_NUM_0;

// === SD CARD ===
constexpr uint8_t SD_MMC_CLK_PIN  = 39;
constexpr uint8_t SD_MMC_CMD_PIN  = 38;
constexpr uint8_t SD_MMC_DATA_PIN = 40;

// === OLED Module ===
constexpr uint8_t OLED_SDA_PIN = 21;
constexpr uint8_t OLED_SCL_PIN = 18;

// === Rotary Encoder & Buttons ===
constexpr uint8_t ENC_A_PIN       = 41;
constexpr uint8_t ENC_B_PIN       = 42;
constexpr uint8_t ENC_BTN_PIN     = 45;
constexpr uint8_t BTN_BACK_PIN    = 48;
constexpr uint8_t BTN_KIT_UP_PIN   = 3;
constexpr uint8_t BTN_KIT_DOWN_PIN = 46;

// === SYSTEM SETTINGS ===
enum SysMode { MODE_SAMPLER, MODE_MIDI_OUT, MODE_HYBRID };
enum MenuScreen { 
    SCREEN_MAIN, 
    SCREEN_MENU_LIST, 
    SCREEN_PAD_SENS_SEL,
    SCREEN_PAD_SENS_SET,
    SCREEN_SET_VOL, 
    SCREEN_SET_VELOCITY, 
    SCREEN_SET_MODE, 
    SCREEN_EDIT_PAD_SEL, 
    SCREEN_EDIT_LAYER_SEL, 
    SCREEN_EDIT_WAV_SEL,
    SCREEN_PAD_VOL_SEL,   
    SCREEN_PAD_VOL_SET,
    SCREEN_SET_LAYOUT,
    SCREEN_ADV_PAD_SEL,
    SCREEN_ADV_TUNE_LIST,
    SCREEN_SET_DEBOUNCE, 
    SCREEN_SET_PEAKWIN,   
    SCREEN_SET_CROSSTALK,
    SCREEN_SET_CROSSTALK_LEVEL,
    SCREEN_PAD_FILT_SEL,   
    SCREEN_PAD_FILT_SET,
    SCREEN_PAD_PITCH_SEL,
    SCREEN_PAD_PITCH_SET,
    SCREEN_PAD_PAN_SEL,
    SCREEN_PAD_PAN_SET,
    SCREEN_CHAIN_SEL,
    SCREEN_CHAIN_EDIT,
    SCREEN_CHAIN_MODE,
    SCREEN_WEB_SERVER     
};

constexpr uint32_t SAMPLE_RATE        = 44100;
constexpr uint8_t  I2S_DMA_BUF_COUNT  = 8;
constexpr uint16_t I2S_DMA_BUF_LEN    = 512;
constexpr uint16_t AUDIO_MIX_SAMPLES  = 256;
constexpr uint8_t  MAX_VOICES         = 16;
constexpr uint8_t  MAX_PADS_POSSIBLE  = 10;

#define MY_NAME   "ERO PAD" 

constexpr uint8_t  MIN_KIT            = 1;
constexpr uint16_t MAX_KITS           = 90;
constexpr uint32_t MAX_WAV_SIZE_BYTES = 350 * 1024;
constexpr uint16_t MAX_TONE_INDEX     = 2000;

constexpr uint8_t  MAX_CHAINS         = 8;
constexpr uint8_t  MAX_CHAIN_STEPS    = 16;

// === GLOBAL DATA ARCHITECTURE ===
SemaphoreHandle_t settingsMutex = nullptr;
SemaphoreHandle_t sdMutex = nullptr;

uint16_t padThreshold[MAX_PADS_POSSIBLE] = {150,150,150,150,150,150,150,150,150,150};
float    globalMasterVolume = 0.8f; 
uint8_t  globalFixedVelocity = 124; 
bool     globalDynamicVelocity = false;

uint8_t  kitChains[MAX_CHAINS + 1][MAX_CHAIN_STEPS] = {0};
bool     globalChainModeActive = false;
uint8_t  globalActiveChain = 1;
int8_t   globalChainStepIndex = 0;
SysMode  globalSystemMode = MODE_HYBRID; 
uint8_t  globalPadCount = 8; 

uint16_t padDebounceMs[MAX_PADS_POSSIBLE]     = {100,100,100,100,100,100,100,100,100,100};
uint16_t padPeakWindowMs[MAX_PADS_POSSIBLE]   = {10,10,10,10,10,10,10,10,10,10};
uint16_t padCrosstalkLockMs[MAX_PADS_POSSIBLE] = {4,4,4,4,4,4,4,4,4,4};

constexpr uint8_t CROSSTALK_MATRIX_DEFAULT_PERCENT = 30;
uint8_t crosstalkMatrix[MAX_PADS_POSSIBLE][MAX_PADS_POSSIBLE];

void initDefaultCrosstalkMatrix() {
    for (int i = 0; i < MAX_PADS_POSSIBLE; i++) {
        for (int j = 0; j < MAX_PADS_POSSIBLE; j++) {
            crosstalkMatrix[i][j] = (i == j) ? 0 : CROSSTALK_MATRIX_DEFAULT_PERCENT;
        }
    }
}

uint16_t globalPadLastVelocity[MAX_PADS_POSSIBLE] = {0}; 
uint32_t globalPadHitTime[MAX_PADS_POSSIBLE] = {0};
uint32_t globalMidiNoteOffTime[MAX_PADS_POSSIBLE] = {0};

volatile bool webServerActive = false; 

struct PadLayerAssignment {
    uint16_t layerA_ToneNum; 
    uint16_t layerB_ToneNum; 
    uint8_t  padVolumePercentA; 
    uint8_t  padVolumePercentB; 
    int8_t   padFilterA; 
    int8_t   padFilterB; 
    int8_t   padPitchA;
    int8_t   padPitchB;
    int8_t   padPanA;
    int8_t   padPanB;
    uint8_t  roundRobinEnabled;
    uint16_t rrToneNum[3];
};
PadLayerAssignment kitAssignments[MAX_KITS + 1][MAX_PADS_POSSIBLE];

constexpr size_t KIT_NAME_MAXLEN = 11;
char kitNames[MAX_KITS + 1][KIT_NAME_MAXLEN + 1];
void loadKitNamesFromSD();
void saveKitNamesToSD();
void loadChainsFromSD();
void saveChainsToSD();
int  stepChain(int8_t direction);

String getKitDisplayName(int kitNum) {
    if (kitNum >= MIN_KIT && kitNum <= (int)MAX_KITS && kitNames[kitNum][0] != '\0') return String(kitNames[kitNum]);
    char buf[10]; snprintf(buf, sizeof(buf), "KIT %02d", kitNum); return String(buf);
}

uint8_t calculateDynamicVelocity(uint16_t peak, uint16_t threshold) {
    constexpr uint16_t ADC_CEILING = 4095;
    constexpr uint8_t MIN_VELOCITY = 20; 
    constexpr uint8_t MAX_VELOCITY = 127;
    if (peak <= threshold || threshold >= ADC_CEILING) return MIN_VELOCITY;
    float normalized = (float)(peak - threshold) / (float)(ADC_CEILING - threshold);
    normalized = constrain(normalized, 0.0f, 1.0f);
    float curved = sqrtf(normalized);
    int vel = MIN_VELOCITY + (int)roundf(curved * (float)(MAX_VELOCITY - MIN_VELOCITY));
    return (uint8_t)constrain(vel, 1, 127);
}

#define SYS_CONFIG_VERSION 5
struct SystemConfig {
    uint32_t configVersion;
    uint16_t padThreshold[MAX_PADS_POSSIBLE];
    uint16_t padDebounceMs[MAX_PADS_POSSIBLE];
    uint16_t padPeakWindowMs[MAX_PADS_POSSIBLE];
    uint16_t padCrosstalkLockMs[MAX_PADS_POSSIBLE];
    uint8_t  crosstalkMatrix[MAX_PADS_POSSIBLE][MAX_PADS_POSSIBLE];
    float    masterVolume;
    uint8_t  systemMode;
    uint8_t  fixedVelocity;    
    uint8_t  dynamicVelocity;
};

void saveKitMappingsToSD();
void loadKitMappingsFromSD();
void startWirelessHost();
void stopWirelessHost();
void broadcastWsEvent(const char* type, String payload);

// === AUDIO VOICE ENGINE ===
struct WAVInfo {
    uint32_t sampleRate; uint16_t bitsPerSample; uint16_t numChannels; uint32_t dataOffset; uint32_t dataSize; bool valid;
};

struct PadSampleData {
    uint8_t* pcm = nullptr;
    uint32_t dataSize = 0;
    uint16_t numChannels = 1;
    uint16_t bitsPerSample = 16;
    uint16_t toneNum = 0;
    bool     valid = false;
};

struct Voice {
    const uint8_t* pcm;
    uint32_t dataSize;
    uint16_t numChannels;
    uint16_t bitsPerSample;
    float    padVolFactor;
    int8_t   filterVal;
    float    lastFilteredSampleL;
    float    lastFilteredSampleR;
    float    framePos;
    float    pitchRatio;
    uint32_t totalFrames;
    uint32_t bytesPerFrame;
    float    panGainL;
    float    panGainR;
    bool     active;
};

inline int16_t softClip(int32_t s) {
    if (s > 32767) return 32767;
    if (s < -32768) return -32768;
    return (int16_t)s;
}

class AudioEngine {
public:
    AudioEngine() {
        _currentKit = 1; _ready = false; _voiceMutex = nullptr;
        _previewVoiceIdx = -1;
        for (int i = 0; i < MAX_VOICES; i++) { _voices[i].active = false; _voices[i].pcm = nullptr; }
    }

    bool begin() {
        _voiceMutex = xSemaphoreCreateMutex();
        if (!_voiceMutex) return false;
        if (!_initI2S()) return false;
        xTaskCreatePinnedToCore(audioTask, "AudioTask", 8192, this, 5, nullptr, 0);
        return true;
    }

    bool loadKit(int kitNumber) {
        if (kitNumber < MIN_KIT || kitNumber > MAX_KITS) return false;
        _ready = false;

        if (xSemaphoreTake(_voiceMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
            for (int i = 0; i < MAX_VOICES; i++) _deactivateVoice(_voices[i]);
            xSemaphoreGive(_voiceMutex);
        }

        for (int pad = 0; pad < MAX_PADS_POSSIBLE; pad++) {
            if (_padInfoA[pad].pcm) { free(_padInfoA[pad].pcm); _padInfoA[pad].pcm = nullptr; }
            if (_padInfoB[pad].pcm) { free(_padInfoB[pad].pcm); _padInfoB[pad].pcm = nullptr; }
            for (int s = 0; s < 3; s++) {
                if (_padInfoRR[pad][s].pcm) { free(_padInfoRR[pad][s].pcm); _padInfoRR[pad][s].pcm = nullptr; }
            }
            _rrIndex[pad] = 0;
        }

        uint8_t activePads = 8;
        if (xSemaphoreTake(settingsMutex, pdMS_TO_TICKS(10)) == pdTRUE) { activePads = globalPadCount; xSemaphoreGive(settingsMutex); }

        for (int pad = 0; pad < activePads; pad++) {
            uint16_t tA = kitAssignments[kitNumber][pad].layerA_ToneNum;
            _padInfoA[pad] = PadSampleData{};
            if (tA > 0) {
                char path[30]; snprintf(path, sizeof(path), "/SAMPLES/%04d.WAV", tA);
                if (_loadWAVFile(path, _padInfoA[pad])) { _padInfoA[pad].toneNum = tA; _padInfoA[pad].valid = true; }
            }
            uint16_t tB = kitAssignments[kitNumber][pad].layerB_ToneNum;
            _padInfoB[pad] = PadSampleData{};
            if (tB > 0) {
                char path[30]; snprintf(path, sizeof(path), "/SAMPLES/%04d.WAV", tB);
                if (_loadWAVFile(path, _padInfoB[pad])) { _padInfoB[pad].toneNum = tB; _padInfoB[pad].valid = true; }
            }
            if (kitAssignments[kitNumber][pad].roundRobinEnabled) {
                for (int s = 0; s < 3; s++) {
                    uint16_t tRR = kitAssignments[kitNumber][pad].rrToneNum[s];
                    _padInfoRR[pad][s] = PadSampleData{};
                    if (tRR > 0) {
                        char path[30]; snprintf(path, sizeof(path), "/SAMPLES/%04d.WAV", tRR);
                        if (_loadWAVFile(path, _padInfoRR[pad][s])) { _padInfoRR[pad][s].toneNum = tRR; _padInfoRR[pad][s].valid = true; }
                    }
                }
            }
        }
        _currentKit = kitNumber; _ready = true; return true;
    }

    void triggerPad(uint8_t padIndex) {
        if (webServerActive) return; 
        uint8_t activePads = 8;
        if (xSemaphoreTake(settingsMutex, 0) == pdTRUE) { activePads = globalPadCount; xSemaphoreGive(settingsMutex); }
        if (padIndex >= activePads || !_ready) return;
        if (xSemaphoreTake(_voiceMutex, pdMS_TO_TICKS(5)) != pdTRUE) return;

        float padGainA = (float)kitAssignments[_currentKit][padIndex].padVolumePercentA / 100.0f;
        float padGainB = (float)kitAssignments[_currentKit][padIndex].padVolumePercentB / 100.0f;
        int8_t filtA = kitAssignments[_currentKit][padIndex].padFilterA;
        int8_t filtB = kitAssignments[_currentKit][padIndex].padFilterB;
        int8_t pitchA = kitAssignments[_currentKit][padIndex].padPitchA;
        int8_t pitchB = kitAssignments[_currentKit][padIndex].padPitchB;
        int8_t panA = kitAssignments[_currentKit][padIndex].padPanA;
        int8_t panB = kitAssignments[_currentKit][padIndex].padPanB;

        if (kitAssignments[_currentKit][padIndex].roundRobinEnabled) {
            bool played = false;
            for (int tries = 0; tries < 3; tries++) {
                uint8_t slot = _rrIndex[padIndex];
                _rrIndex[padIndex] = (_rrIndex[padIndex] + 1) % 3;
                PadSampleData &rr = _padInfoRR[padIndex][slot];
                if (rr.valid && rr.pcm && rr.dataSize > 0) {
                    _startVoice(rr, padGainA, filtA, pitchA, panA);
                    played = true;
                    break;
                }
            }
            if (played) {
                xSemaphoreGive(_voiceMutex);
                return;
            }
            // Round-robin enabled වුවද valid sample එකක් නොමැති නම් Layer A/B වෙත Fallback වේ.
        }

        if (_padInfoA[padIndex].valid && _padInfoA[padIndex].pcm && _padInfoA[padIndex].dataSize > 0)
            _startVoice(_padInfoA[padIndex], padGainA, filtA, pitchA, panA);
        if (_padInfoB[padIndex].valid && _padInfoB[padIndex].pcm && _padInfoB[padIndex].dataSize > 0)
            _startVoice(_padInfoB[padIndex], padGainB, filtB, pitchB, panB);

        xSemaphoreGive(_voiceMutex);
    }

    void playPreviewWAV(uint16_t toneNum, int8_t currentFiltVal, int8_t pitchVal = 0, int8_t panVal = 0) {
        if (toneNum == 0) return;
        char path[30]; snprintf(path, sizeof(path), "/SAMPLES/%04d.WAV", toneNum);
        PadSampleData info;
        if (!_loadWAVFile(path, info)) return;
        info.toneNum = toneNum; info.valid = true;

        if (xSemaphoreTake(_voiceMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            if (_previewVoiceIdx >= 0 && _previewVoiceIdx < MAX_VOICES) {
                _deactivateVoice(_voices[_previewVoiceIdx]);
            }
            if (_previewSample.pcm) { free(_previewSample.pcm); _previewSample.pcm = nullptr; }
            _previewSample = info;
            _previewVoiceIdx = _startVoice(_previewSample, 1.0f, currentFiltVal, pitchVal, panVal);
            xSemaphoreGive(_voiceMutex);
        }
    }

    static void audioTask(void* param) {
        AudioEngine* eng = (AudioEngine*)param;
        static int16_t mixBuf[AUDIO_MIX_SAMPLES * 2];
        size_t written = 0;
        for (;;) {
            if (webServerActive) {
                // v2.28: web mode = no sampler playback; send silence and always yield so Wi-Fi/IDLE tasks run
                memset(mixBuf, 0, sizeof(mixBuf));
                i2s_write(I2S_PORT, mixBuf, sizeof(mixBuf), &written, pdMS_TO_TICKS(50));
                vTaskDelay(pdMS_TO_TICKS(2));
                continue;
            }
            eng->_mixVoices(mixBuf, AUDIO_MIX_SAMPLES);
            i2s_write(I2S_PORT, mixBuf, sizeof(mixBuf), &written, portMAX_DELAY);
        }
    }

private:
    Voice    _voices[MAX_VOICES];
    PadSampleData _previewSample;
    PadSampleData _padInfoA[MAX_PADS_POSSIBLE];
    PadSampleData _padInfoB[MAX_PADS_POSSIBLE];
    PadSampleData _padInfoRR[MAX_PADS_POSSIBLE][3];
    uint8_t _rrIndex[MAX_PADS_POSSIBLE] = {0};
    int      _previewVoiceIdx;
    volatile int _currentKit; volatile bool _ready; SemaphoreHandle_t _voiceMutex;

    void _deactivateVoice(Voice& v) {
        v.active = false; v.framePos = 0.0f;
    }

    int _startVoice(const PadSampleData& info, float padVol, int8_t filterValue, int8_t pitchSemitones = 0, int8_t panValue = 0) {
        if (!info.pcm || info.dataSize == 0) return -1;
        int slot = -1;
        for (int i = 0; i < MAX_VOICES; i++) { if (!_voices[i].active) { slot = i; break; } }
        if (slot < 0) {
            uint32_t maxPct = 0; int oldest = 0;
            for (int i = 0; i < MAX_VOICES; i++) {
                uint32_t pct = _voices[i].totalFrames > 0 ? (uint32_t)(_voices[i].framePos * 100.0f / _voices[i].totalFrames) : 0;
                if (pct > maxPct) { maxPct = pct; oldest = i; }
            }
            slot = oldest;
        }
        Voice& v = _voices[slot];
        v.pcm = info.pcm; v.dataSize = info.dataSize;
        v.numChannels = info.numChannels; v.bitsPerSample = info.bitsPerSample;
        v.padVolFactor = padVol; v.filterVal = filterValue;
        v.lastFilteredSampleL = 0.0f; v.lastFilteredSampleR = 0.0f;

        v.bytesPerFrame = (info.bitsPerSample == 16 ? 2u : 1u) * (info.numChannels == 2 ? 2u : 1u);
        v.totalFrames = (v.bytesPerFrame > 0) ? (info.dataSize / v.bytesPerFrame) : 0;
        v.framePos = 0.0f;
        v.pitchRatio = powf(2.0f, constrain((int)pitchSemitones, -12, 12) / 12.0f);

        float panNorm = constrain((int)panValue, -100, 100) / 100.0f;
        v.panGainL = (panNorm >= 0.0f) ? (1.0f - panNorm) : 1.0f;
        v.panGainR = (panNorm <= 0.0f) ? (1.0f + panNorm) : 1.0f;

        v.active = (v.totalFrames > 1);
        return slot;
    }

    bool _initI2S() {
        i2s_config_t cfg = {
            .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX), .sample_rate = SAMPLE_RATE, .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
            .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT, .communication_format = I2S_COMM_FORMAT_STAND_I2S, .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
            .dma_buf_count = I2S_DMA_BUF_COUNT, .dma_buf_len = I2S_DMA_BUF_LEN, .use_apll = true, .tx_desc_auto_clear = true, .fixed_mclk = 0
        };
        i2s_pin_config_t pins = { .mck_io_num = I2S_PIN_NO_CHANGE, .bck_io_num = I2S_BCLK_PIN, .ws_io_num = I2S_WSEL_PIN, .data_out_num = I2S_DOUT_PIN, .data_in_num = I2S_PIN_NO_CHANGE };
        if (i2s_driver_install(I2S_PORT, &cfg, 0, nullptr) != ESP_OK) return false;
        i2s_set_pin(I2S_PORT, &pins); i2s_zero_dma_buffer(I2S_PORT); return true;
    }

    WAVInfo _parseWAV(uint8_t* data, uint32_t fileSize) {
        WAVInfo info = {}; if (memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0) return info;
        uint32_t offset = 12;
        while (offset + 8 <= fileSize && offset < 1024) {
            char id[5] = {}; memcpy(id, data + offset, 4); uint32_t sz = *(uint32_t*)(data + offset + 4);
            if (strcmp(id, "fmt ") == 0) {
                info.numChannels = *(uint16_t*)(data + offset + 10); info.sampleRate = *(uint32_t*)(data + offset + 12); info.bitsPerSample = *(uint16_t*)(data + offset + 22);
            } else if (strcmp(id, "data") == 0) {
                info.dataOffset = offset + 8; info.dataSize = sz; info.valid = (info.sampleRate > 0); return info;
            }
            offset += 8 + sz; if (sz & 1) offset++;
        }
        return info;
    }

    bool _loadWAVFile(const char* path, PadSampleData& outInfo) {
        outInfo = PadSampleData{};
        bool ok = false;
        if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
            if (SD_MMC.exists(path)) {
                File f = SD_MMC.open(path, FILE_READ);
                if (f) {
                    uint32_t fileSize = f.size();
                    uint8_t header[1024];
                    size_t headLen = (fileSize > 1024) ? 1024 : fileSize;
                    size_t headRead = f.read(header, headLen);
                    if (headRead == headLen) {
                        WAVInfo info = _parseWAV(header, (uint32_t)headRead);
                        if (info.valid && info.dataSize > 0 && info.dataSize <= MAX_WAV_SIZE_BYTES) {
                            uint8_t* buf = (uint8_t*)ps_malloc(info.dataSize);
                            if (buf) {
                                if (f.seek(info.dataOffset)) {
                                    size_t got = f.read(buf, info.dataSize);
                                    if (got == info.dataSize) {
                                        outInfo.pcm = buf; outInfo.dataSize = info.dataSize;
                                        outInfo.numChannels = info.numChannels; outInfo.bitsPerSample = info.bitsPerSample;
                                        ok = true;
                                    } else {
                                        free(buf);
                                        Serial.printf("[Audio] Short read loading sample: %s\n", path);
                                    }
                                } else {
                                    free(buf);
                                }
                            } else {
                                Serial.printf("[Audio] PSRAM alloc failed for sample: %s\n", path);
                            }
                        }
                    }
                    f.close();
                }
            } else {
                Serial.printf("[Audio] Missing sample: %s\n", path);
            }
            xSemaphoreGive(sdMutex);
        }
        return ok;
    }

    void _mixVoices(int16_t* out, int stereoSamples) {
        memset(out, 0, stereoSamples * 2 * sizeof(int16_t));
        SysMode currentMode = MODE_HYBRID; float currentVol = 0.8f;
        if (xSemaphoreTake(settingsMutex, 0) == pdTRUE) { currentMode = globalSystemMode; currentVol = globalMasterVolume; xSemaphoreGive(settingsMutex); }
        if (currentMode == MODE_MIDI_OUT) return;
        if (xSemaphoreTake(_voiceMutex, 0) != pdTRUE) return;

        for (int v = 0; v < MAX_VOICES; v++) {
            Voice& voice = _voices[v]; if (!voice.active) continue;

            for (int s = 0; s < stereoSamples; s++) {
                uint32_t frame0 = (uint32_t)voice.framePos;
                if (frame0 + 1 >= voice.totalFrames) {
                    _deactivateVoice(voice);
                    break;
                }
                float frac = voice.framePos - (float)frame0;

                int16_t l0, r0, l1, r1;
                _readFrame(voice, frame0, l0, r0);
                _readFrame(voice, frame0 + 1, l1, r1);
                float fL = l0 + ((float)(l1 - l0) * frac);
                float fR = r0 + ((float)(r1 - r0) * frac);

                int16_t sampleL, sampleR;
                if (voice.filterVal < 0) { 
                    float alpha = 1.0f - (abs(voice.filterVal) * 0.018f);
                    alpha = constrain(alpha, 0.05f, 0.95f);
                    float filteredL = (alpha * fL) + ((1.0f - alpha) * voice.lastFilteredSampleL);
                    float filteredR = (alpha * fR) + ((1.0f - alpha) * voice.lastFilteredSampleR);
                    voice.lastFilteredSampleL = filteredL; voice.lastFilteredSampleR = filteredR;
                    sampleL = (int16_t)filteredL; sampleR = (int16_t)filteredR;
                } 
                else if (voice.filterVal > 0) { 
                    float alpha = voice.filterVal * 0.015f;
                    alpha = constrain(alpha, 0.02f, 0.85f);
                    float lpfL = ((1.0f - alpha) * fL) + (alpha * voice.lastFilteredSampleL);
                    float lpfR = ((1.0f - alpha) * fR) + (alpha * voice.lastFilteredSampleR);
                    voice.lastFilteredSampleL = lpfL; voice.lastFilteredSampleR = lpfR;
                    sampleL = (int16_t)(fL - lpfL); sampleR = (int16_t)(fR - lpfR);
                }
                else {
                    sampleL = (int16_t)fL; sampleR = (int16_t)fR;
                }

                int32_t scaledL = (int32_t)(sampleL * currentVol * voice.padVolFactor * voice.panGainL);
                int32_t scaledR = (int32_t)(sampleR * currentVol * voice.padVolFactor * voice.panGainR);
                out[s*2]   = softClip((int32_t)out[s*2]   + scaledL);
                out[s*2+1] = softClip((int32_t)out[s*2+1] + scaledR);

                voice.framePos += voice.pitchRatio;
            }
        }
        xSemaphoreGive(_voiceMutex);
    }

    inline void _readFrame(const Voice& v, uint32_t frameIndex, int16_t& outL, int16_t& outR) {
        uint32_t byteOffset = frameIndex * v.bytesPerFrame;
        if (v.bitsPerSample == 16) {
            uint8_t loL = v.pcm[byteOffset], hiL = v.pcm[byteOffset + 1];
            outL = (int16_t)((hiL << 8) | loL);
            if (v.numChannels == 2) {
                uint8_t loR = v.pcm[byteOffset + 2], hiR = v.pcm[byteOffset + 3];
                outR = (int16_t)((hiR << 8) | loR);
            } else {
                outR = outL;
            }
        } else {
            outL = ((int16_t)v.pcm[byteOffset] - 128) * 256;
            outR = (v.numChannels == 2) ? (((int16_t)v.pcm[byteOffset + 1] - 128) * 256) : outL;
        }
    }
};

extern AudioEngine audioEngine; 

// === PERSISTENT STORAGE MEMORY MANAGEMENT ===
void loadKitMappingsFromSD() {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    initDefaultCrosstalkMatrix();
    for (int k = 1; k <= MAX_KITS; k++) {
        for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
            kitAssignments[k][p].layerA_ToneNum = p + 1; 
            kitAssignments[k][p].layerB_ToneNum = 0; 
            kitAssignments[k][p].padVolumePercentA = 100; 
            kitAssignments[k][p].padVolumePercentB = 100; 
            kitAssignments[k][p].padFilterA = 0; 
            kitAssignments[k][p].padFilterB = 0; 
            kitAssignments[k][p].padPitchA = 0;
            kitAssignments[k][p].padPitchB = 0;
            kitAssignments[k][p].padPanA = 0;
            kitAssignments[k][p].padPanB = 0;
            kitAssignments[k][p].roundRobinEnabled = 0;
            kitAssignments[k][p].rrToneNum[0] = 0;
            kitAssignments[k][p].rrToneNum[1] = 0;
            kitAssignments[k][p].rrToneNum[2] = 0;
        }
    }
    
    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        if (SD_MMC.exists("/LAYOUT_CONFIG.DAT")) {
            File lf = SD_MMC.open("/LAYOUT_CONFIG.DAT", FILE_READ);
            if (lf) { lf.read((uint8_t*)&globalPadCount, sizeof(globalPadCount)); lf.close(); }
        }

        if (SD_MMC.exists("/SYS_CONFIG.DAT")) {
            File sf = SD_MMC.open("/SYS_CONFIG.DAT", FILE_READ);
            if (sf) {
                SystemConfig sc;
                size_t bytesRead = sf.read((uint8_t*)&sc, sizeof(sc));
                if (bytesRead >= sizeof(SystemConfig) && sc.configVersion == SYS_CONFIG_VERSION) {
                    for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
                        padThreshold[p] = constrain((int)sc.padThreshold[p], 100, 4095);
                        padDebounceMs[p] = constrain((int)sc.padDebounceMs[p], 10, 300);
                        padPeakWindowMs[p] = constrain((int)sc.padPeakWindowMs[p], 2, 30);
                        padCrosstalkLockMs[p] = constrain((int)sc.padCrosstalkLockMs[p], 2, 150);
                    }
                    for (int i = 0; i < MAX_PADS_POSSIBLE; i++)
                        for (int j = 0; j < MAX_PADS_POSSIBLE; j++)
                            crosstalkMatrix[i][j] = (i == j) ? 0 : constrain((int)sc.crosstalkMatrix[i][j], 0, 100);
                    globalMasterVolume = sc.masterVolume;
                    globalSystemMode = (SysMode)sc.systemMode;
                    globalFixedVelocity = sc.fixedVelocity; 
                    globalDynamicVelocity = (sc.dynamicVelocity != 0);
                }
                sf.close();
            }
        }

        if (SD_MMC.exists("/KITS_V23.DAT")) {
            File f = SD_MMC.open("/KITS_V23.DAT", FILE_READ); 
            if (f) { f.read((uint8_t*)kitAssignments, sizeof(kitAssignments)); f.close(); }
        }
        xSemaphoreGive(sdMutex);
    }
    xSemaphoreGive(settingsMutex);
}

void saveKitMappingsToSD() {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
    File f = SD_MMC.open("/KITS_V23.DAT", FILE_WRITE);
    if (f) { f.write((uint8_t*)kitAssignments, sizeof(kitAssignments)); f.close(); }
    
    File lf = SD_MMC.open("/LAYOUT_CONFIG.DAT", FILE_WRITE);
    if (lf) { lf.write((uint8_t*)&globalPadCount, sizeof(globalPadCount)); lf.close(); }

    File sf = SD_MMC.open("/SYS_CONFIG.DAT", FILE_WRITE);
    if (sf) {
        SystemConfig sc;
        sc.configVersion = SYS_CONFIG_VERSION;
        for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
            sc.padThreshold[p] = padThreshold[p];
            sc.padDebounceMs[p] = padDebounceMs[p];
            sc.padPeakWindowMs[p] = padPeakWindowMs[p];
            sc.padCrosstalkLockMs[p] = padCrosstalkLockMs[p];
        }
        for (int i = 0; i < MAX_PADS_POSSIBLE; i++)
            for (int j = 0; j < MAX_PADS_POSSIBLE; j++)
                sc.crosstalkMatrix[i][j] = crosstalkMatrix[i][j];
        sc.masterVolume = globalMasterVolume;
        sc.systemMode = (uint8_t)globalSystemMode;
        sc.fixedVelocity = globalFixedVelocity; 
        sc.dynamicVelocity = globalDynamicVelocity ? 1 : 0;
        sf.write((uint8_t*)&sc, sizeof(sc));
        sf.close();
    }
    xSemaphoreGive(sdMutex);
    }
    xSemaphoreGive(settingsMutex);
}

void loadKitNamesFromSD() {
    for (int k = 0; k <= (int)MAX_KITS; k++) kitNames[k][0] = '\0';
    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        if (SD_MMC.exists("/KITNAMES.DAT")) {
            File f = SD_MMC.open("/KITNAMES.DAT", FILE_READ);
            if (f) { f.read((uint8_t*)kitNames, sizeof(kitNames)); f.close(); }
        }
        xSemaphoreGive(sdMutex);
    }
    for (int k = 0; k <= (int)MAX_KITS; k++) kitNames[k][KIT_NAME_MAXLEN] = '\0';
}
void saveKitNamesToSD() {
    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        File f = SD_MMC.open("/KITNAMES.DAT", FILE_WRITE);
        if (f) { f.write((uint8_t*)kitNames, sizeof(kitNames)); f.close(); }
        xSemaphoreGive(sdMutex);
    }
}

void loadChainsFromSD() {
    memset(kitChains, 0, sizeof(kitChains));
    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        if (SD_MMC.exists("/CHAINS.DAT")) {
            File f = SD_MMC.open("/CHAINS.DAT", FILE_READ);
            if (f) { f.read((uint8_t*)kitChains, sizeof(kitChains)); f.close(); }
        }
        xSemaphoreGive(sdMutex);
    }
}
void saveChainsToSD() {
    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        File f = SD_MMC.open("/CHAINS.DAT", FILE_WRITE);
        if (f) { f.write((uint8_t*)kitChains, sizeof(kitChains)); f.close(); }
        xSemaphoreGive(sdMutex);
    }
}

int stepChain(int8_t direction) {
    uint8_t chain = constrain((int)globalActiveChain, 1, (int)MAX_CHAINS);
    int validSteps[MAX_CHAIN_STEPS]; int count = 0;
    for (int s = 0; s < MAX_CHAIN_STEPS; s++) {
        if (kitChains[chain][s] != 0) validSteps[count++] = s;
    }
    if (count == 0) return -1;
    int curPos = 0;
    for (int i = 0; i < count; i++) { if (validSteps[i] == globalChainStepIndex) { curPos = i; break; } }
    curPos = ((curPos + direction) % count + count) % count;
    globalChainStepIndex = validSteps[curPos];
    return kitChains[chain][globalChainStepIndex];
}

// === PIEZO HANDLER ===
struct PadState { 
    bool hit; 
    uint16_t peakValue; 
    uint32_t lastHitTime; 
    bool waitingPeak; 
    uint16_t peakTracked; 
    uint32_t peakStartMs; 
    uint16_t lastHitPeak;
};

constexpr uint32_t HARD_MASK_MS = 3;
constexpr float ADAPTIVE_CEILING_CAP_MULTIPLIER = 2.5f;
constexpr float ADAPTIVE_DECAY_FLOOR_PERCENT = 0.35f;

class PiezoHandler {
public:
    void begin() { 
        for (int i = 0; i < MAX_PADS_POSSIBLE; i++) { 
            analogSetPinAttenuation(PAD_PINS[i], ADC_11db); 
            _pads[i] = {}; 
        } 
    }
    
    void scan() {
        uint32_t now = millis(); 
        uint16_t localThreshold[MAX_PADS_POSSIBLE];
        uint16_t localDebounce[MAX_PADS_POSSIBLE];
        uint16_t localPeakWin[MAX_PADS_POSSIBLE];
        uint16_t localCrosstalk[MAX_PADS_POSSIBLE];
        static uint8_t localMatrix[MAX_PADS_POSSIBLE][MAX_PADS_POSSIBLE];
        uint8_t activePads = 8;
        
        if (xSemaphoreTake(settingsMutex, 0) == pdTRUE) { 
            for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
                localThreshold[p] = padThreshold[p];
                localDebounce[p] = padDebounceMs[p];
                localPeakWin[p] = padPeakWindowMs[p];
                localCrosstalk[p] = padCrosstalkLockMs[p];
            }
            memcpy(localMatrix, crosstalkMatrix, sizeof(localMatrix));
            activePads = globalPadCount; 
            xSemaphoreGive(settingsMutex); 
        } else {
            for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
                localThreshold[p] = 600; localDebounce[p] = 100; localPeakWin[p] = 10; localCrosstalk[p] = 4;
            }
        }
        
        for (int i = 0; i < activePads; i++) { 
#if SKIP_ADC2_IN_WEB_MODE
            if (webServerActive && PAD_PINS[i] >= 11) { _pads[i].hit = false; continue; }
#endif
            uint16_t val = analogRead(PAD_PINS[i]); 
            _pads[i].hit = false;
            
            uint16_t currentDebounce = localDebounce[i];
            uint16_t currentPeakWin = localPeakWin[i];
            uint32_t sinceLastHit = now - _pads[i].lastHitTime;

            if (_pads[i].lastHitTime > 0 && sinceLastHit < HARD_MASK_MS) continue;

            uint16_t th = localThreshold[i];
            if (_pads[i].lastHitTime > 0 && sinceLastHit < currentDebounce && _pads[i].lastHitPeak > th) {
                uint16_t cappedStartPeak = min((uint32_t)_pads[i].lastHitPeak, (uint32_t)(th * ADAPTIVE_CEILING_CAP_MULTIPLIER));
                uint16_t decayFloor = max((uint32_t)th, (uint32_t)(cappedStartPeak * ADAPTIVE_DECAY_FLOOR_PERCENT));
                float decayProgress = (float)sinceLastHit / (float)currentDebounce;
                uint16_t adaptiveCeiling = decayFloor + (uint16_t)((cappedStartPeak - decayFloor) * (1.0f - decayProgress));
                if (adaptiveCeiling > th) th = adaptiveCeiling;
            }
            
            if (!_pads[i].waitingPeak) {
                if (val >= th) { 
                    _pads[i].waitingPeak = true; 
                    _pads[i].peakTracked = val; 
                    _pads[i].peakStartMs = now; 
                }
            } else {
                if (val > _pads[i].peakTracked) _pads[i].peakTracked = val;
                
                if ((now - _pads[i].peakStartMs) >= currentPeakWin) { 
                    _pads[i].peakValue = _pads[i].peakTracked; 
                    _pads[i].waitingPeak = false; 
                    _pads[i].peakTracked = 0;
                    
                    uint16_t myCrosstalkWindow = localCrosstalk[i];
                    uint16_t maxPeakInWindow = 0; int aggressor = -1;
                    for (int p = 0; p < activePads; p++) {
                        if (p != i && (now - _pads[p].lastHitTime) < myCrosstalkWindow) {
                            if (_pads[p].peakValue > maxPeakInWindow) {
                                maxPeakInWindow = _pads[p].peakValue;
                                aggressor = p;
                            }
                        }
                    }
                    
                    bool looksLikeWeakBleed = false;
                    if (aggressor >= 0) {
                        uint8_t pct = localMatrix[i][aggressor];
                        if (pct > 0) {
                            float ratio = pct / 100.0f;
                            looksLikeWeakBleed = (float)_pads[i].peakValue < ratio * (float)maxPeakInWindow;
                        }
                    }

                    if (looksLikeWeakBleed) {
                        _pads[i].peakValue = 0; 
                    } else {
                        _pads[i].hit = true; 
                        _pads[i].lastHitTime = now; 
                        _pads[i].lastHitPeak = _pads[i].peakValue;
                    }
                }
            }
        }
    }
    
    bool wasHit(uint8_t pad) { return pad < MAX_PADS_POSSIBLE ? _pads[pad].hit : false; }
    uint16_t getPeak(uint8_t pad) { return pad < MAX_PADS_POSSIBLE ? _pads[pad].peakValue : 0; }
    
private:
    PadState _pads[MAX_PADS_POSSIBLE]; 
};

// === INTERFACE GRAPHICS ENGINE ===
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL_PIN, OLED_SDA_PIN);

#include "web_ui.h"

class UIHandler {
public:
    UIHandler() : _currentKit(1), _padActive(0), _btnUpPrev(HIGH), _btnDownPrev(HIGH), _btnBackPrev(HIGH), _btnEncPrev(HIGH), _encLastA(0), _encAccum(0), _currentScreen(SCREEN_MAIN), _menuIdx(0), _menuScrollWinStart(0), _selectedEditPad(0), _selectedLayer(0), _selectedToneNum(1), _selectedPadVolPercent(100), _btnUpPressedTime(0), _btnDownPressedTime(0), _lastScrollTime(0), _isUpLongPress(false), _isDownLongPress(false), _advMenuIdx(0), _lastToneChangeTime(0), _previewTriggered(false), _selectedPadFiltVal(0), _selectedPadPitchVal(0), _selectedPadPanVal(0), _selectedChainStep(0) {}
    
    bool begin() {
        pinMode(BTN_KIT_UP_PIN, INPUT_PULLUP); pinMode(BTN_KIT_DOWN_PIN, INPUT_PULLUP); pinMode(BTN_BACK_PIN, INPUT_PULLUP); pinMode(ENC_BTN_PIN, INPUT_PULLUP); pinMode(ENC_A_PIN, INPUT_PULLUP); pinMode(ENC_B_PIN, INPUT_PULLUP);
        _encLastA = digitalRead(ENC_A_PIN); u8g2.begin(); return true;
    }
    void showSplash() {
        u8g2.clearBuffer(); u8g2.drawFrame(0, 0, 128, 64); u8g2.setFont(u8g2_font_ncenB14_tr); u8g2.drawStr(18, 28, "OctaPad"); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(10, 44, "ERO DSP FILTER"); u8g2.drawStr(24, 57, "ESP32-S3 v2.24"); u8g2.sendBuffer(); delay(1200);
    }
    void showMain() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(0, 8, MY_NAME); 
        char kitStr[8]; snprintf(kitStr, sizeof(kitStr), "%02d/90", _currentKit); u8g2.drawStr(92, 8, kitStr); 
        u8g2.drawLine(0, 10, 127, 10); u8g2.setFont(u8g2_font_5x7_tr);
        xSemaphoreTake(settingsMutex, portMAX_DELAY); SysMode sm = globalSystemMode; uint8_t padsActiveCount = globalPadCount; xSemaphoreGive(settingsMutex);
        if(sm == MODE_SAMPLER) u8g2.drawStr(0, 18, "MODE: SAMPLER"); else if(sm == MODE_MIDI_OUT) u8g2.drawStr(0, 18, "MODE: MIDI OUT"); else u8g2.drawStr(0, 18, "MODE: HYBRID OS");
        u8g2.setFont(u8g2_font_ncenB14_tr); String buf = getKitDisplayName(_currentKit); u8g2.drawStr((128 - u8g2.getStrWidth(buf.c_str())) / 2, 34, buf.c_str());
        u8g2.setFont(u8g2_font_5x8_tr);
        if (padsActiveCount == 8) {
            for (int i = 0; i < 8; i++) {
                int x = 2 + (i % 4) * 32; int y = 39 + (i / 4) * 12;
                if ((_padActive >> i) & 1) { u8g2.drawBox(x, y, 28, 11); u8g2.setDrawColor(0); } else { u8g2.drawFrame(x, y, 28, 11); u8g2.setDrawColor(1); }
                char num[3]; snprintf(num, sizeof(num), "P%d", i + 1); u8g2.drawStr(x + 7, y + 9, num); u8g2.setDrawColor(1);
            }
        } else { 
            for (int i = 0; i < 10; i++) {
                int x = 2 + (i % 5) * 25; int y = 39 + (i / 5) * 12;
                if ((_padActive >> i) & 1) { u8g2.drawBox(x, y, 22, 11); u8g2.setDrawColor(0); } else { u8g2.drawFrame(x, y, 22, 11); u8g2.setDrawColor(1); }
                char num[4]; snprintf(num, sizeof(num), "%d", i + 1); u8g2.drawStr(x + (22 - u8g2.getStrWidth(num))/2, y + 9, num); u8g2.setDrawColor(1);
            }
        }
        u8g2.sendBuffer();
    }
    void showMenuList() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 9, "--- SETTINGS ---"); u8g2.drawLine(0, 11, 127, 11);
        const int totalItems = 14; 
        const char* menuItems[totalItems] = { "1. Pad Sensitivity", "2. Master Volume", "3. MIDI Velocity", "4. System Mode", "5. Edit Pad Tone", "6. Pad Volume", "7. Pad Layout", "8. Advanced Tune", "9. Pad Filter", "10. Wireless Setup", "11. Pad Pitch/Tune", "12. Pad Pan", "13. Kit Chains", "14. Chain Mode" }; 
        if (_menuIdx < _menuScrollWinStart) { _menuScrollWinStart = _menuIdx; } else if (_menuIdx >= _menuScrollWinStart + 3) { _menuScrollWinStart = _menuIdx - 2; }
        for (int i = 0; i < 3; i++) {
            int itemActualIdx = _menuScrollWinStart + i; if (itemActualIdx >= totalItems) break;
            int yPos = 26 + (i * 15); 
            if (itemActualIdx == _menuIdx) { u8g2.drawBox(0, yPos - 11, 128, 15); u8g2.setDrawColor(0); } else { u8g2.setDrawColor(1); }
            u8g2.drawStr(5, yPos, menuItems[itemActualIdx]); u8g2.setDrawColor(1);
        }
        u8g2.sendBuffer();
    }
    
    void showWebServerScreen() {
        u8g2.clearBuffer();
        u8g2.drawFrame(0, 0, 128, 64);
        u8g2.setFont(u8g2_font_6x10_tr);
        u8g2.drawStr(12, 15, "WEB MANAGEMENT");
        u8g2.drawLine(4, 18, 124, 18);
        u8g2.setFont(u8g2_font_5x8_tr);
        u8g2.drawStr(8, 30, "SSID: ERO_PAD_WIFI");
        u8g2.drawStr(8, 41, "IP  : 192.168.4.1");
        u8g2.setFont(u8g2_font_5x7_tr);
        u8g2.drawStr(8, 55, "Press BACK to normal play");
        u8g2.sendBuffer();
    }

    void showPadSensSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "PAD SENSITIVITY"); u8g2.drawLine(0, 13, 127, 13); u8g2.setFont(u8g2_font_6x12_tr); char padStr[25]; snprintf(padStr, sizeof(padStr), "SELECT PAD: %d", _selectedEditPad + 1); u8g2.drawStr((128 - u8g2.getStrWidth(padStr))/2, 42, padStr); u8g2.sendBuffer();
    }

    void showPadSensSet() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr);
        char title[24]; snprintf(title, sizeof(title), "PAD %d THRESHOLD", _selectedEditPad + 1);
        u8g2.drawStr(5, 10, title); u8g2.drawLine(0, 13, 127, 13);
        xSemaphoreTake(settingsMutex, portMAX_DELAY); uint16_t currentThresh = padThreshold[_selectedEditPad]; xSemaphoreGive(settingsMutex);
        char valStr[10]; snprintf(valStr, sizeof(valStr), "%d", currentThresh); u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr(15, 52, valStr);
        u8g2.drawFrame(60, 42, 62, 10); u8g2.drawBox(61, 43, constrain(map(currentThresh, 200, 2000, 0, 60), 0, 60), 8); u8g2.sendBuffer();
    }

    void showSetVol() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "[SETTINGS] > VOL"); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 32, "Master Volume:");
        xSemaphoreTake(settingsMutex, portMAX_DELAY); int volPercent = (int)(globalMasterVolume * 100.0f); xSemaphoreGive(settingsMutex);
        char valStr[10]; snprintf(valStr, sizeof(valStr), "%d %%", volPercent); u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr(15, 52, valStr);
        u8g2.drawFrame(60, 42, 62, 10); u8g2.drawBox(61, 43, constrain(map(volPercent, 0, 100, 0, 60), 0, 60), 8); u8g2.sendBuffer();
    }
    void showSetVelocity() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "[SETTINGS] > VELOCITY"); u8g2.drawLine(0, 13, 127, 13);
        xSemaphoreTake(settingsMutex, portMAX_DELAY); uint8_t currentVel = globalFixedVelocity; bool dynOn = globalDynamicVelocity; xSemaphoreGive(settingsMutex);
        u8g2.drawStr(10, 24, "Encoder Click: Toggle Mode");
        if (dynOn) {
            u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr(8, 44, "MODE: DYNAMIC");
            u8g2.setFont(u8g2_font_5x8_tr); u8g2.drawStr(10, 58, "Velocity follows hit strength");
        } else {
            u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(10, 34, "MODE: FIXED");
            char valStr[10]; snprintf(valStr, sizeof(valStr), "%d", currentVel); u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr(15, 56, valStr);
            u8g2.drawFrame(60, 46, 62, 10); u8g2.drawBox(61, 47, constrain(map(currentVel, 1, 127, 0, 60), 0, 60), 8);
        }
        u8g2.sendBuffer();
    }
    void showSetMode() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "[SETTINGS] > SYS MODE"); u8g2.drawLine(0, 13, 127, 13);
        xSemaphoreTake(settingsMutex, portMAX_DELAY); SysMode sm = globalSystemMode; xSemaphoreGive(settingsMutex);
        const char* modes[3] = { "  SAMPLER (SD Card)", "  MIDI OUT (USB Only)", "  HYBRID (Dual Play)" };
        for(int i=0; i<3; i++) {
            int y = 28 + (i * 12); if(i == (int)sm) { u8g2.drawBox(0, y - 9, 128, 11); u8g2.setDrawColor(0); u8g2.drawStr(2, y, ">"); } else u8g2.setDrawColor(1);
            u8g2.drawStr(6, y, modes[i]); u8g2.setDrawColor(1);
        }
        u8g2.sendBuffer();
    }
    void showEditPadSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "SELECT TARGET PAD"); u8g2.drawLine(0, 13, 127, 13);
        char padStr[15]; snprintf(padStr, sizeof(padStr), "> PAD %d <", _selectedEditPad + 1); u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr(24, 46, padStr); u8g2.sendBuffer();
    }
    void showEditLayerSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "SELECT TARGET LAYER"); u8g2.drawLine(0, 13, 127, 13);
        const char* layers[2] = { " Layer A (Primary)", " Layer B (Secondary mixed)" };
        for(int i=0; i<2; i++) {
            int y = 32 + (i * 15); if(i == _selectedLayer) { u8g2.drawBox(0, y - 10, 128, 14); u8g2.setDrawColor(0); } else u8g2.setDrawColor(1);
            u8g2.drawStr(5, y, layers[i]); u8g2.setDrawColor(1);
        }
        u8g2.sendBuffer();
    }
    void showEditWavSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr);
        char title[30]; snprintf(title, sizeof(title), "PAD %d - LAYER %c", _selectedEditPad + 1, (_selectedLayer == 0) ? 'A' : 'B');
        u8g2.drawStr(5, 10, title); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 28, "Set Tone Number:");
        u8g2.setFont(u8g2_font_ncenB14_tr); char tStr[20]; if (_selectedToneNum == 0) snprintf(tStr, sizeof(tStr), "--- (EMPTY)"); else snprintf(tStr, sizeof(tStr), "TONE %04d.WAV", _selectedToneNum);
        u8g2.drawStr(10, 52, tStr); u8g2.sendBuffer();
    }
    void showPadVolSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "PAD INDIVIDUAL VOL"); u8g2.drawLine(0, 13, 127, 13); u8g2.setFont(u8g2_font_6x12_tr); char padStr[25]; snprintf(padStr, sizeof(padStr), "SELECT PAD: %d", _selectedEditPad + 1); int textWidth = u8g2.getStrWidth(padStr); int xPos = (128 - textWidth) / 2; u8g2.drawStr(xPos, 42, padStr); u8g2.sendBuffer();
    }
    void showPadVolSet() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr);
        char title[30]; snprintf(title, sizeof(title), "PAD %d L%c VOL ADJUST", _selectedEditPad + 1, (_selectedLayer == 0) ? 'A' : 'B');
        u8g2.drawStr(5, 10, title); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 26, "Encoder Click: Change Layer");
        u8g2.setFont(u8g2_font_ncenB14_tr); char valStr[12]; snprintf(valStr, sizeof(valStr), "%d %%", _selectedPadVolPercent); u8g2.drawStr(15, 52, valStr);
        u8g2.drawFrame(75, 42, 48, 10); u8g2.drawBox(76, 43, constrain(map(_selectedPadVolPercent, 0, 100, 0, 46), 0, 46), 8); u8g2.sendBuffer();
    }
    void showPadFiltSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "PAD REALTIME FILTER"); u8g2.drawLine(0, 13, 127, 13); u8g2.setFont(u8g2_font_6x12_tr); char padStr[25]; snprintf(padStr, sizeof(padStr), "SELECT PAD: %d", _selectedEditPad + 1); u8g2.drawStr((128 - u8g2.getStrWidth(padStr))/2, 42, padStr); u8g2.sendBuffer();
    }
    void showPadFiltSet() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr);
        char title[30]; snprintf(title, sizeof(title), "PAD %d L%c DSP FILTER", _selectedEditPad + 1, (_selectedLayer == 0) ? 'A' : 'B');
        u8g2.drawStr(5, 10, title); u8g2.drawLine(0, 13, 127, 13);
        
        u8g2.setFont(u8g2_font_5x8_tr);
        if (_selectedPadFiltVal == 0) u8g2.drawStr(10, 26, "Type: BYPASS (Normal)");
        else if (_selectedPadFiltVal < 0) u8g2.drawStr(10, 26, "Type: LOW-PASS (Heavy/Bass)");
        else u8g2.drawStr(10, 26, "Type: HIGH-PASS (Crisp/Thin)");
        
        u8g2.setFont(u8g2_font_ncenB14_tr); char valStr[15];
        snprintf(valStr, sizeof(valStr), "%d", _selectedPadFiltVal); u8g2.drawStr(15, 52, valStr);
        
        u8g2.drawFrame(60, 42, 62, 10);
        int barWidth = map(_selectedPadFiltVal, -50, 50, 0, 58);
        u8g2.drawBox(62, 44, barWidth, 6);
        u8g2.sendBuffer();
    }
    void showPadPitchSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "PAD PITCH / TUNE"); u8g2.drawLine(0, 13, 127, 13); u8g2.setFont(u8g2_font_6x12_tr); char padStr[25]; snprintf(padStr, sizeof(padStr), "SELECT PAD: %d", _selectedEditPad + 1); u8g2.drawStr((128 - u8g2.getStrWidth(padStr))/2, 42, padStr); u8g2.sendBuffer();
    }
    void showPadPitchSet() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr);
        char title[30]; snprintf(title, sizeof(title), "PAD %d L%c PITCH/TUNE", _selectedEditPad + 1, (_selectedLayer == 0) ? 'A' : 'B');
        u8g2.drawStr(5, 10, title); u8g2.drawLine(0, 13, 127, 13);

        u8g2.setFont(u8g2_font_5x8_tr);
        if (_selectedPadPitchVal == 0) u8g2.drawStr(10, 26, "Normal Pitch (no shift)");
        else if (_selectedPadPitchVal > 0) u8g2.drawStr(10, 26, "Higher / Thinner");
        else u8g2.drawStr(10, 26, "Lower / Deeper");

        u8g2.setFont(u8g2_font_ncenB14_tr); char valStr[8];
        snprintf(valStr, sizeof(valStr), "%+d", _selectedPadPitchVal);
        u8g2.drawStr(15, 52, valStr);

        u8g2.drawFrame(60, 42, 62, 10);
        int barWidth = map(_selectedPadPitchVal, -12, 12, 0, 58);
        u8g2.drawBox(62, 44, barWidth, 6);
        u8g2.sendBuffer();
    }
    void showPadPanSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "PAD PAN (L/R)"); u8g2.drawLine(0, 13, 127, 13); u8g2.setFont(u8g2_font_6x12_tr); char padStr[25]; snprintf(padStr, sizeof(padStr), "SELECT PAD: %d", _selectedEditPad + 1); u8g2.drawStr((128 - u8g2.getStrWidth(padStr))/2, 42, padStr); u8g2.sendBuffer();
    }
    void showPadPanSet() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr);
        char title[30]; snprintf(title, sizeof(title), "PAD %d L%c PAN", _selectedEditPad + 1, (_selectedLayer == 0) ? 'A' : 'B');
        u8g2.drawStr(5, 10, title); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 24, "Encoder Click: Change Layer");

        constexpr int trackX = 14, trackW = 100, trackY = 40;
        u8g2.setFont(u8g2_font_5x8_tr);
        u8g2.drawStr(2, trackY + 3, "L"); u8g2.drawStr(122, trackY + 3, "R");
        u8g2.drawLine(trackX, trackY, trackX + trackW, trackY);
        u8g2.drawLine(trackX, trackY - 3, trackX, trackY + 3);
        u8g2.drawLine(trackX + trackW, trackY - 3, trackX + trackW, trackY + 3);
        u8g2.drawLine(trackX + trackW / 2, trackY - 2, trackX + trackW / 2, trackY + 2);

        int thumbX = trackX + map(_selectedPadPanVal, -100, 100, 0, trackW);
        u8g2.drawBox(thumbX - 3, trackY - 5, 6, 10);

        u8g2.setFont(u8g2_font_ncenB10_tr); char valStr[12];
        if (_selectedPadPanVal == 0) snprintf(valStr, sizeof(valStr), "CENTER");
        else if (_selectedPadPanVal < 0) snprintf(valStr, sizeof(valStr), "L %d", -_selectedPadPanVal);
        else snprintf(valStr, sizeof(valStr), "R %d", _selectedPadPanVal);
        u8g2.drawStr((128 - u8g2.getStrWidth(valStr)) / 2, 58, valStr);
        u8g2.sendBuffer();
    }
    void showChainSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "KIT CHAINS"); u8g2.drawLine(0, 13, 127, 13);
        char title[20]; snprintf(title, sizeof(title), "Chain %d / %d", globalActiveChain, MAX_CHAINS);
        u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr((128 - u8g2.getStrWidth(title)) / 2, 34, title);

        char preview[40] = ""; int written = 0; bool any = false;
        for (int s = 0; s < MAX_CHAIN_STEPS && written < 5; s++) {
            if (kitChains[globalActiveChain][s] == 0) continue;
            char part[8]; snprintf(part, sizeof(part), written == 0 ? "%d" : ">%d", kitChains[globalActiveChain][s]);
            strncat(preview, part, sizeof(preview) - strlen(preview) - 1);
            written++; any = true;
        }
        u8g2.setFont(u8g2_font_6x10_tr);
        u8g2.drawStr((128 - u8g2.getStrWidth(any ? preview : "(empty)")) / 2, 50, any ? preview : "(empty)");
        u8g2.drawStr(5, 62, "Click: Edit steps");
        u8g2.sendBuffer();
    }
    void showChainEdit() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr);
        char title[24]; snprintf(title, sizeof(title), "Chain %d - Step %d/%d", globalActiveChain, _selectedChainStep + 1, MAX_CHAIN_STEPS);
        u8g2.drawStr(5, 10, title); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 26, "Encoder Click: Next Step");

        uint8_t val = kitChains[globalActiveChain][_selectedChainStep];
        u8g2.setFont(u8g2_font_ncenB14_tr); char valStr[14];
        if (val == 0) snprintf(valStr, sizeof(valStr), "-- (unused)");
        else snprintf(valStr, sizeof(valStr), "Kit %d", val);
        u8g2.drawStr((128 - u8g2.getStrWidth(valStr)) / 2, 50, valStr);
        u8g2.sendBuffer();
    }
    void showChainMode() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "CHAIN MODE"); u8g2.drawLine(0, 13, 127, 13);
        char sub[20]; snprintf(sub, sizeof(sub), "Active Chain: %d", globalActiveChain);
        u8g2.drawStr(10, 26, sub);
        u8g2.setFont(u8g2_font_ncenB14_tr);
        const char* stateStr = globalChainModeActive ? "ON" : "OFF";
        u8g2.drawStr((128 - u8g2.getStrWidth(stateStr)) / 2, 52, stateStr);
        u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(10, 62, "Encoder Click: Toggle");
        u8g2.sendBuffer();
    }
    void showSetLayout() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "[SETTINGS] > LAYOUT"); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 28, "Select Pad Layout:");
        xSemaphoreTake(settingsMutex, portMAX_DELAY); uint8_t currentCount = globalPadCount; xSemaphoreGive(settingsMutex);
        u8g2.setFont(u8g2_font_ncenB14_tr); char layoutStr[15]; snprintf(layoutStr, sizeof(layoutStr), "%d PADS MODE", currentCount);
        u8g2.drawStr(15, 50, layoutStr); u8g2.sendBuffer();
    }
    void showAdvPadSel() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 10, "ADV TUNE: SELECT PAD"); u8g2.drawLine(0, 13, 127, 13); u8g2.setFont(u8g2_font_6x12_tr); char padStr[25]; snprintf(padStr, sizeof(padStr), "PAD: %d", _selectedEditPad + 1); u8g2.drawStr((128 - u8g2.getStrWidth(padStr))/2, 42, padStr); u8g2.sendBuffer();
    }
    void showAdvTuneList() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); char hdr[24]; snprintf(hdr, sizeof(hdr), "-- PAD %d ADV TUNE --", _selectedEditPad + 1); u8g2.drawStr(2, 9, hdr); u8g2.drawLine(0, 11, 127, 11);
        const char* advItems[4] = { "1. Debounce (ms)", "2. Peak Window(ms)", "3. Crosstalk Lock(ms)", "4. CT Level (50-80%)" };
        for (int i = 0; i < 4; i++) { int yPos = 18 + (i * 11); if (i == _advMenuIdx) { u8g2.drawBox(0, yPos - 8, 128, 11); u8g2.setDrawColor(0); } else { u8g2.setDrawColor(1); } u8g2.drawStr(5, yPos, advItems[i]); u8g2.setDrawColor(1); }
        u8g2.sendBuffer();
    }
    void showSetDebounce() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); char hdr[24]; snprintf(hdr, sizeof(hdr), "PAD %d > DEBOUNCE", _selectedEditPad + 1); u8g2.drawStr(5, 10, hdr); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 30, "Debounce Time:");
        xSemaphoreTake(settingsMutex, portMAX_DELAY); uint16_t currentDeb = padDebounceMs[_selectedEditPad]; xSemaphoreGive(settingsMutex);
        char valStr[15]; snprintf(valStr, sizeof(valStr), "%d ms", currentDeb); u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr(15, 52, valStr);
        u8g2.drawFrame(70, 42, 52, 10); u8g2.drawBox(71, 43, constrain(map(currentDeb, 10, 300, 0, 50), 0, 50), 8); u8g2.sendBuffer();
    }
    void showSetPeakWin() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); char hdr[24]; snprintf(hdr, sizeof(hdr), "PAD %d > PEAK WINDOW", _selectedEditPad + 1); u8g2.drawStr(5, 10, hdr); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 30, "Peak Track Window:");
        xSemaphoreTake(settingsMutex, portMAX_DELAY); uint16_t currentPeak = padPeakWindowMs[_selectedEditPad]; xSemaphoreGive(settingsMutex);
        char valStr[15]; snprintf(valStr, sizeof(valStr), "%d ms", currentPeak); u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr(15, 52, valStr);
        u8g2.drawFrame(70, 42, 52, 10); u8g2.drawBox(71, 43, constrain(map(currentPeak, 2, 30, 0, 50), 0, 50), 8); u8g2.sendBuffer();
    }
    void showSetCrosstalk() {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_6x10_tr); char hdr[24]; snprintf(hdr, sizeof(hdr), "PAD %d > CROSSTALK", _selectedEditPad + 1); u8g2.drawStr(5, 10, hdr); u8g2.drawLine(0, 13, 127, 13); u8g2.drawStr(10, 30, "Crosstalk Reject:");
        xSemaphoreTake(settingsMutex, portMAX_DELAY); uint16_t currentCross = padCrosstalkLockMs[_selectedEditPad]; xSemaphoreGive(settingsMutex);
        char valStr[15]; snprintf(valStr, sizeof(valStr), "%d ms", currentCross); u8g2.setFont(u8g2_font_ncenB12_tr); u8g2.drawStr(15, 52, valStr);
        u8g2.drawFrame(70, 42, 52, 10); u8g2.drawBox(71, 43, constrain(map(currentCross, 2, 150, 0, 50), 0, 50), 8); u8g2.sendBuffer();
    }

    uint8_t getPadCrosstalkLevel(uint8_t pad) {
        uint16_t total = 0;
        uint8_t count = 0;
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        uint8_t activeCount = (uint8_t)constrain((int)globalPadCount, 1, MAX_PADS_POSSIBLE);
        if (pad < activeCount) {
            for (uint8_t other = 0; other < activeCount; other++) {
                if (other == pad) continue;
                total += crosstalkMatrix[pad][other];
                count++;
            }
        }
        xSemaphoreGive(settingsMutex);

        if (count == 0) return CROSSTALK_MATRIX_DEFAULT_PERCENT;
        uint16_t average = (total + (count / 2)) / count;
        return (uint8_t)constrain((int)(((average + 5) / 10) * 10), 0, 100);
    }

    void showSetCrosstalkLevel() {
        u8g2.clearBuffer();
        u8g2.setFont(u8g2_font_6x10_tr);
        char hdr[24];
        snprintf(hdr, sizeof(hdr), "PAD %d > CT LEVEL", _selectedEditPad + 1);
        u8g2.drawStr(5, 10, hdr);
        u8g2.drawLine(0, 13, 127, 13);
        u8g2.drawStr(8, 28, "CROSSTALK CANCEL");
        uint8_t level = getPadCrosstalkLevel(_selectedEditPad);
        char valStr[12];
        snprintf(valStr, sizeof(valStr), "%u%%", (unsigned)level);
        u8g2.setFont(u8g2_font_ncenB14_tr);
        u8g2.drawStr(15, 51, valStr);
        u8g2.setFont(u8g2_font_5x7_tr);
        u8g2.drawStr(61, 54, "TURN: 50 60 70 80");
        u8g2.sendBuffer();
    }
    void showLoading(int kitNum) { u8g2.clearBuffer(); u8g2.drawFrame(0, 0, 128, 64); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(35, 22, "Loading..."); u8g2.setFont(u8g2_font_ncenB14_tr); String buf = getKitDisplayName(kitNum); u8g2.drawStr((128 - u8g2.getStrWidth(buf.c_str())) / 2, 48, buf.c_str()); u8g2.sendBuffer(); }
    void showError(const char* msg) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_ncenB10_tr); u8g2.drawStr(30, 20, "! ERROR !"); u8g2.setFont(u8g2_font_6x10_tr); u8g2.drawStr(5, 40, msg); u8g2.sendBuffer(); }

    int update() {
        int encoderChange = 0; int stateKitAction = 0; bool upNow = digitalRead(BTN_KIT_UP_PIN); bool downNow = digitalRead(BTN_KIT_DOWN_PIN); bool backNow = digitalRead(BTN_BACK_PIN); bool pshNow = digitalRead(ENC_BTN_PIN); uint32_t currentMillis = millis();
        int8_t encA = digitalRead(ENC_A_PIN); 
        
        if (encA != _encLastA) { 
            if (digitalRead(ENC_B_PIN) != encA) { _encAccum++; } else { _encAccum--; }
            _encLastA = encA; 
            if (_encAccum >= 2) { encoderChange = +1; _encAccum = 0; } 
            else if (_encAccum <= -2) { encoderChange = -1; _encAccum = 0; } 
        }
        
        if (_currentScreen != SCREEN_MAIN && _currentScreen != SCREEN_EDIT_WAV_SEL) {
            if (_btnUpPrev == HIGH && upNow == LOW) { encoderChange = +1; }
            if (_btnDownPrev == HIGH && downNow == LOW) { encoderChange = -1; }
        }

        int kitBtnToneChange = 0;
        if (_currentScreen == SCREEN_EDIT_WAV_SEL) {
            if (upNow == LOW) { if (_btnUpPrev == HIGH) { _btnUpPressedTime = currentMillis; _isUpLongPress = false; kitBtnToneChange = +1; } else if (!_isUpLongPress && (currentMillis - _btnUpPressedTime >= 400)) { _isUpLongPress = true; _lastScrollTime = currentMillis; } if (_isUpLongPress && (currentMillis - _lastScrollTime >= 60)) { kitBtnToneChange = +1; _lastScrollTime = currentMillis; } }
            if (downNow == LOW) { if (_btnDownPrev == HIGH) { _btnDownPressedTime = currentMillis; _isDownLongPress = false; kitBtnToneChange = -1; } else if (!_isDownLongPress && (currentMillis - _btnDownPressedTime >= 400)) { _isDownLongPress = true; _lastScrollTime = currentMillis; } if (_isDownLongPress && (currentMillis - _lastScrollTime >= 60)) { kitBtnToneChange = -1; _lastScrollTime = currentMillis; } }
        }
        
        uint8_t activePadsCount = 8;
        if (xSemaphoreTake(settingsMutex, 0) == pdTRUE) { activePadsCount = globalPadCount; xSemaphoreGive(settingsMutex); }

        switch (_currentScreen) {
            case SCREEN_MAIN: 
                if (_btnUpPrev == HIGH && upNow == LOW) stateKitAction = +1; 
                if (_btnDownPrev == HIGH && downNow == LOW) stateKitAction = -1; 
                if (encoderChange != 0) stateKitAction = encoderChange; 
                if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_MENU_LIST; _menuIdx = 0; _menuScrollWinStart = 0; } 
                break;

            case SCREEN_MENU_LIST: 
                if (encoderChange != 0) _menuIdx = constrain(_menuIdx + encoderChange, 0, 13); 
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MAIN; 
                if (_btnEncPrev == HIGH && pshNow == LOW) { 
                    if (_menuIdx == 0) { _currentScreen = SCREEN_PAD_SENS_SEL; _selectedEditPad = 0; } 
                    if (_menuIdx == 1) _currentScreen = SCREEN_SET_VOL; 
                    if (_menuIdx == 2) _currentScreen = SCREEN_SET_VELOCITY; 
                    if (_menuIdx == 3) _currentScreen = SCREEN_SET_MODE; 
                    if (_menuIdx == 4) { _currentScreen = SCREEN_EDIT_PAD_SEL; _selectedEditPad = 0; } 
                    if (_menuIdx == 5) { _currentScreen = SCREEN_PAD_VOL_SEL; _selectedEditPad = 0; } 
                    if (_menuIdx == 6) _currentScreen = SCREEN_SET_LAYOUT; 
                    if (_menuIdx == 7) { _currentScreen = SCREEN_ADV_PAD_SEL; _selectedEditPad = 0; } 
                    if (_menuIdx == 8) { _currentScreen = SCREEN_PAD_FILT_SEL; _selectedEditPad = 0; } 
                    if (_menuIdx == 9) { _currentScreen = SCREEN_WEB_SERVER; startWirelessHost(); } 
                    if (_menuIdx == 10) { _currentScreen = SCREEN_PAD_PITCH_SEL; _selectedEditPad = 0; }
                    if (_menuIdx == 11) { _currentScreen = SCREEN_PAD_PAN_SEL; _selectedEditPad = 0; }
                    if (_menuIdx == 12) { _currentScreen = SCREEN_CHAIN_SEL; _selectedChainStep = 0; }
                    if (_menuIdx == 13) { _currentScreen = SCREEN_CHAIN_MODE; }
                } 
                break;
            
            case SCREEN_PAD_SENS_SEL: 
                if (encoderChange != 0) _selectedEditPad = constrain(_selectedEditPad + encoderChange, 0, activePadsCount - 1); 
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST; 
                if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_PAD_SENS_SET; } 
                break;
            case SCREEN_PAD_SENS_SET: 
                if (encoderChange != 0) { 
                    xSemaphoreTake(settingsMutex, portMAX_DELAY); 
                    padThreshold[_selectedEditPad] = constrain((int)padThreshold[_selectedEditPad] + (encoderChange * 50), 200, 2000); 
                    xSemaphoreGive(settingsMutex); 
                } 
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_PAD_SENS_SEL; 
                if (_btnEncPrev == HIGH && pshNow == LOW) { saveKitMappingsToSD(); _currentScreen = SCREEN_PAD_SENS_SEL; } 
                break;
            case SCREEN_SET_VOL: if (encoderChange != 0) { xSemaphoreTake(settingsMutex, portMAX_DELAY); globalMasterVolume = constrain(globalMasterVolume + (encoderChange * 0.05f), 0.0f, 1.0f); xSemaphoreGive(settingsMutex); } if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST; if (_btnEncPrev == HIGH && pshNow == LOW) { saveKitMappingsToSD(); _currentScreen = SCREEN_MENU_LIST; } break;
            
            case SCREEN_SET_VELOCITY: 
                if (encoderChange != 0) { 
                    xSemaphoreTake(settingsMutex, portMAX_DELAY); 
                    if (!globalDynamicVelocity) globalFixedVelocity = constrain((int)globalFixedVelocity + encoderChange, 1, 127); 
                    xSemaphoreGive(settingsMutex); 
                } 
                if (_btnBackPrev == HIGH && backNow == LOW) { saveKitMappingsToSD(); _currentScreen = SCREEN_MENU_LIST; } 
                if (_btnEncPrev == HIGH && pshNow == LOW) { 
                    xSemaphoreTake(settingsMutex, portMAX_DELAY); 
                    globalDynamicVelocity = !globalDynamicVelocity; 
                    xSemaphoreGive(settingsMutex); 
                } 
                break;
                
            case SCREEN_SET_MODE: if (encoderChange != 0) { xSemaphoreTake(settingsMutex, portMAX_DELAY); int cm = (int)globalSystemMode + encoderChange; if(cm < 0) cm = 2; if(cm > 2) cm = 0; globalSystemMode = (SysMode)cm; xSemaphoreGive(settingsMutex); } if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST; if (_btnEncPrev == HIGH && pshNow == LOW) { saveKitMappingsToSD(); _currentScreen = SCREEN_MENU_LIST; } break;
            case SCREEN_EDIT_PAD_SEL: if (encoderChange != 0) _selectedEditPad = constrain(_selectedEditPad + encoderChange, 0, activePadsCount - 1); if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST; if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_EDIT_LAYER_SEL; _selectedLayer = 0; } break;
            case SCREEN_EDIT_LAYER_SEL: if (encoderChange != 0) _selectedLayer = constrain(_selectedLayer + encoderChange, 0, 1); if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_EDIT_PAD_SEL; if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_EDIT_WAV_SEL; _selectedToneNum = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].layerA_ToneNum : kitAssignments[_currentKit][_selectedEditPad].layerB_ToneNum; _previewTriggered = false; } break;
            
            case SCREEN_EDIT_WAV_SEL: 
                if (encoderChange != 0 || kitBtnToneChange != 0) { 
                    int prevTone = _selectedToneNum;
                    if (encoderChange != 0) _selectedToneNum = constrain((int)_selectedToneNum + encoderChange, 0, MAX_TONE_INDEX); 
                    if (kitBtnToneChange != 0) _selectedToneNum = constrain((int)_selectedToneNum + kitBtnToneChange, 0, MAX_TONE_INDEX); 
                    if (_selectedToneNum != prevTone) { _lastToneChangeTime = currentMillis; _previewTriggered = false; }
                } 
                if (!_previewTriggered && (currentMillis - _lastToneChangeTime >= 200)) {
                    int8_t activeFilt = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padFilterA : kitAssignments[_currentKit][_selectedEditPad].padFilterB;
                    audioEngine.playPreviewWAV(_selectedToneNum, activeFilt);
                    _previewTriggered = true; 
                }
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_EDIT_LAYER_SEL; 
                if (_btnEncPrev == HIGH && pshNow == LOW) { 
                    if (_selectedLayer == 0) kitAssignments[_currentKit][_selectedEditPad].layerA_ToneNum = _selectedToneNum; else kitAssignments[_currentKit][_selectedEditPad].layerB_ToneNum = _selectedToneNum; 
                    saveKitMappingsToSD(); stateKitAction = 99; _currentScreen = SCREEN_EDIT_PAD_SEL; 
                } 
                break;

            case SCREEN_PAD_VOL_SEL: if (encoderChange != 0) _selectedEditPad = constrain(_selectedEditPad + encoderChange, 0, activePadsCount - 1); if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST; if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_PAD_VOL_SET; _selectedLayer = 0; _selectedPadVolPercent = kitAssignments[_currentKit][_selectedEditPad].padVolumePercentA; } break;
            case SCREEN_PAD_VOL_SET: if (encoderChange != 0) { _selectedPadVolPercent = constrain((int)_selectedPadVolPercent + (encoderChange * 5), 0, 100); if (_selectedLayer == 0) kitAssignments[_currentKit][_selectedEditPad].padVolumePercentA = _selectedPadVolPercent; else kitAssignments[_currentKit][_selectedEditPad].padVolumePercentB = _selectedPadVolPercent; } if (_btnEncPrev == HIGH && pshNow == LOW) { _selectedLayer = (_selectedLayer == 0) ? 1 : 0; _selectedPadVolPercent = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padVolumePercentA : kitAssignments[_currentKit][_selectedEditPad].padVolumePercentB; } if (_btnBackPrev == HIGH && backNow == LOW) { saveKitMappingsToSD(); _currentScreen = SCREEN_PAD_VOL_SEL; } break;
            
            case SCREEN_PAD_FILT_SEL: 
                if (encoderChange != 0) _selectedEditPad = constrain(_selectedEditPad + encoderChange, 0, activePadsCount - 1); 
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST; 
                if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_PAD_FILT_SET; _selectedLayer = 0; _selectedPadFiltVal = kitAssignments[_currentKit][_selectedEditPad].padFilterA; } 
                break;
                
            case SCREEN_PAD_FILT_SET: 
                if (encoderChange != 0) { 
                    _selectedPadFiltVal = constrain((int)_selectedPadFiltVal + encoderChange, -50, 50); 
                    if (_selectedLayer == 0) kitAssignments[_currentKit][_selectedEditPad].padFilterA = _selectedPadFiltVal; 
                    else kitAssignments[_currentKit][_selectedEditPad].padFilterB = _selectedPadFiltVal;
                    uint16_t currentTone = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].layerA_ToneNum : kitAssignments[_currentKit][_selectedEditPad].layerB_ToneNum;
                    audioEngine.playPreviewWAV(currentTone, _selectedPadFiltVal);
                } 
                if (_btnEncPrev == HIGH && pshNow == LOW) { 
                    _selectedLayer = (_selectedLayer == 0) ? 1 : 0; 
                    _selectedPadFiltVal = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padFilterA : kitAssignments[_currentKit][_selectedEditPad].padFilterB; 
                } 
                if (_btnBackPrev == HIGH && backNow == LOW) { saveKitMappingsToSD(); stateKitAction = 99; _currentScreen = SCREEN_PAD_FILT_SEL; } 
                break;

            case SCREEN_PAD_PITCH_SEL:
                if (encoderChange != 0) _selectedEditPad = constrain(_selectedEditPad + encoderChange, 0, activePadsCount - 1);
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST;
                if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_PAD_PITCH_SET; _selectedLayer = 0; _selectedPadPitchVal = kitAssignments[_currentKit][_selectedEditPad].padPitchA; }
                break;

            case SCREEN_PAD_PITCH_SET:
                if (encoderChange != 0) {
                    _selectedPadPitchVal = constrain((int)_selectedPadPitchVal + encoderChange, -12, 12);
                    if (_selectedLayer == 0) kitAssignments[_currentKit][_selectedEditPad].padPitchA = _selectedPadPitchVal;
                    else kitAssignments[_currentKit][_selectedEditPad].padPitchB = _selectedPadPitchVal;
                    uint16_t currentTone = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].layerA_ToneNum : kitAssignments[_currentKit][_selectedEditPad].layerB_ToneNum;
                    int8_t currentFilt = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padFilterA : kitAssignments[_currentKit][_selectedEditPad].padFilterB;
                    int8_t currentPan = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padPanA : kitAssignments[_currentKit][_selectedEditPad].padPanB;
                    audioEngine.playPreviewWAV(currentTone, currentFilt, _selectedPadPitchVal, currentPan);
                }
                if (_btnEncPrev == HIGH && pshNow == LOW) {
                    _selectedLayer = (_selectedLayer == 0) ? 1 : 0;
                    _selectedPadPitchVal = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padPitchA : kitAssignments[_currentKit][_selectedEditPad].padPitchB;
                }
                if (_btnBackPrev == HIGH && backNow == LOW) { saveKitMappingsToSD(); stateKitAction = 99; _currentScreen = SCREEN_PAD_PITCH_SEL; }
                break;

            case SCREEN_PAD_PAN_SEL:
                if (encoderChange != 0) _selectedEditPad = constrain(_selectedEditPad + encoderChange, 0, activePadsCount - 1);
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST;
                if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_PAD_PAN_SET; _selectedLayer = 0; _selectedPadPanVal = kitAssignments[_currentKit][_selectedEditPad].padPanA; }
                break;

            case SCREEN_PAD_PAN_SET:
                if (encoderChange != 0) {
                    _selectedPadPanVal = constrain((int)_selectedPadPanVal + (encoderChange * 5), -100, 100);
                    if (_selectedLayer == 0) kitAssignments[_currentKit][_selectedEditPad].padPanA = _selectedPadPanVal;
                    else kitAssignments[_currentKit][_selectedEditPad].padPanB = _selectedPadPanVal;
                    uint16_t currentTone = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].layerA_ToneNum : kitAssignments[_currentKit][_selectedEditPad].layerB_ToneNum;
                    int8_t currentFilt = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padFilterA : kitAssignments[_currentKit][_selectedEditPad].padFilterB;
                    int8_t currentPitch = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padPitchA : kitAssignments[_currentKit][_selectedEditPad].padPitchB;
                    audioEngine.playPreviewWAV(currentTone, currentFilt, currentPitch, _selectedPadPanVal);
                }
                if (_btnEncPrev == HIGH && pshNow == LOW) {
                    _selectedLayer = (_selectedLayer == 0) ? 1 : 0;
                    _selectedPadPanVal = (_selectedLayer == 0) ? kitAssignments[_currentKit][_selectedEditPad].padPanA : kitAssignments[_currentKit][_selectedEditPad].padPanB;
                }
                if (_btnBackPrev == HIGH && backNow == LOW) { saveKitMappingsToSD(); stateKitAction = 99; _currentScreen = SCREEN_PAD_PAN_SEL; }
                break;

            case SCREEN_CHAIN_SEL:
                if (encoderChange != 0) {
                    xSemaphoreTake(settingsMutex, portMAX_DELAY);
                    globalActiveChain = constrain((int)globalActiveChain + encoderChange, 1, (int)MAX_CHAINS);
                    xSemaphoreGive(settingsMutex);
                }
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST;
                if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_CHAIN_EDIT; _selectedChainStep = 0; }
                break;

            case SCREEN_CHAIN_EDIT:
                if (encoderChange != 0) {
                    xSemaphoreTake(settingsMutex, portMAX_DELAY);
                    int cur = (int)kitChains[globalActiveChain][_selectedChainStep];
                    kitChains[globalActiveChain][_selectedChainStep] = (uint8_t)constrain(cur + encoderChange, 0, (int)MAX_KITS);
                    xSemaphoreGive(settingsMutex);
                }
                if (_btnEncPrev == HIGH && pshNow == LOW) { _selectedChainStep = (_selectedChainStep + 1) % MAX_CHAIN_STEPS; }
                if (_btnBackPrev == HIGH && backNow == LOW) { saveChainsToSD(); _currentScreen = SCREEN_CHAIN_SEL; }
                break;

            case SCREEN_CHAIN_MODE:
                if (_btnBackPrev == HIGH && backNow == LOW) { saveChainsToSD(); _currentScreen = SCREEN_MENU_LIST; }
                if (_btnEncPrev == HIGH && pshNow == LOW) {
                    xSemaphoreTake(settingsMutex, portMAX_DELAY);
                    globalChainModeActive = !globalChainModeActive;
                    xSemaphoreGive(settingsMutex);
                }
                break;

            case SCREEN_SET_LAYOUT: if (encoderChange != 0) { xSemaphoreTake(settingsMutex, portMAX_DELAY); globalPadCount = (globalPadCount == 8) ? 10 : 8; xSemaphoreGive(settingsMutex); } if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST; if (_btnEncPrev == HIGH && pshNow == LOW) { saveKitMappingsToSD(); stateKitAction = 99; _currentScreen = SCREEN_MENU_LIST; } break;
            case SCREEN_ADV_PAD_SEL:
                if (encoderChange != 0) _selectedEditPad = constrain(_selectedEditPad + encoderChange, 0, activePadsCount - 1);
                if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_MENU_LIST;
                if (_btnEncPrev == HIGH && pshNow == LOW) { _currentScreen = SCREEN_ADV_TUNE_LIST; _advMenuIdx = 0; }
                break;
            case SCREEN_ADV_TUNE_LIST: if (encoderChange != 0) _advMenuIdx = constrain(_advMenuIdx + encoderChange, 0, 3); if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_ADV_PAD_SEL; if (_btnEncPrev == HIGH && pshNow == LOW) { if (_advMenuIdx == 0) _currentScreen = SCREEN_SET_DEBOUNCE; if (_advMenuIdx == 1) _currentScreen = SCREEN_SET_PEAKWIN; if (_advMenuIdx == 2) _currentScreen = SCREEN_SET_CROSSTALK; if (_advMenuIdx == 3) _currentScreen = SCREEN_SET_CROSSTALK_LEVEL; } break;
            case SCREEN_SET_DEBOUNCE: if (encoderChange != 0) { xSemaphoreTake(settingsMutex, portMAX_DELAY); padDebounceMs[_selectedEditPad] = constrain((int)padDebounceMs[_selectedEditPad] + (encoderChange * 5), 10, 300); xSemaphoreGive(settingsMutex); } if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_ADV_TUNE_LIST; if (_btnEncPrev == HIGH && pshNow == LOW) { saveKitMappingsToSD(); _currentScreen = SCREEN_ADV_TUNE_LIST; } break;
            case SCREEN_SET_PEAKWIN: if (encoderChange != 0) { xSemaphoreTake(settingsMutex, portMAX_DELAY); padPeakWindowMs[_selectedEditPad] = constrain((int)padPeakWindowMs[_selectedEditPad] + encoderChange, 2, 30); xSemaphoreGive(settingsMutex); } if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_ADV_TUNE_LIST; if (_btnEncPrev == HIGH && pshNow == LOW) { saveKitMappingsToSD(); _currentScreen = SCREEN_ADV_TUNE_LIST; } break;
            case SCREEN_SET_CROSSTALK: if (encoderChange != 0) { xSemaphoreTake(settingsMutex, portMAX_DELAY); padCrosstalkLockMs[_selectedEditPad] = constrain((int)padCrosstalkLockMs[_selectedEditPad] + encoderChange, 2, 150); xSemaphoreGive(settingsMutex); } if (_btnBackPrev == HIGH && backNow == LOW) _currentScreen = SCREEN_ADV_TUNE_LIST; if (_btnEncPrev == HIGH && pshNow == LOW) { saveKitMappingsToSD(); _currentScreen = SCREEN_ADV_TUNE_LIST; } break;
            case SCREEN_SET_CROSSTALK_LEVEL:
                if (encoderChange != 0) {
                    int currentLevel = (int)getPadCrosstalkLevel(_selectedEditPad);
                    int nextLevel = currentLevel;
                    if (encoderChange > 0) {
                        nextLevel = (currentLevel < 50) ? 50 : min(80, currentLevel + 10);
                    } else {
                        nextLevel = (currentLevel > 80) ? 80 : max(50, currentLevel - 10);
                    }

                    xSemaphoreTake(settingsMutex, portMAX_DELAY);
                    uint8_t activeCount = (uint8_t)constrain((int)globalPadCount, 1, MAX_PADS_POSSIBLE);
                    if (_selectedEditPad < activeCount) {
                        for (uint8_t other = 0; other < activeCount; other++) {
                            if (other != _selectedEditPad) {
                                crosstalkMatrix[_selectedEditPad][other] = (uint8_t)nextLevel;
                            }
                        }
                    }
                    xSemaphoreGive(settingsMutex);
                }
                if (_btnBackPrev == HIGH && backNow == LOW) {
                    _currentScreen = SCREEN_ADV_TUNE_LIST;
                }
                if (_btnEncPrev == HIGH && pshNow == LOW) {
                    saveKitMappingsToSD();
                    _currentScreen = SCREEN_ADV_TUNE_LIST;
                }
                break;
            
            case SCREEN_WEB_SERVER:
                if (_btnBackPrev == HIGH && backNow == LOW) {
                    stopWirelessHost();
                    stateKitAction = 99; 
                    _currentScreen = SCREEN_MENU_LIST;
                }
                break;
        }
        _btnUpPrev = upNow; _btnDownPrev = downNow; _btnBackPrev = backNow; _btnEncPrev = pshNow; return stateKitAction;
    }

    void refreshRender() {
        switch (_currentScreen) {
            case SCREEN_MAIN: showMain(); break; case SCREEN_MENU_LIST: showMenuList(); break; case SCREEN_PAD_SENS_SEL: showPadSensSel(); break; case SCREEN_PAD_SENS_SET: showPadSensSet(); break; case SCREEN_SET_VOL: showSetVol(); break; case SCREEN_SET_VELOCITY: showSetVelocity(); break; 
            case SCREEN_SET_MODE: showSetMode(); break; case SCREEN_EDIT_PAD_SEL: showEditPadSel(); break; case SCREEN_EDIT_LAYER_SEL: showEditLayerSel(); break; case SCREEN_EDIT_WAV_SEL: showEditWavSel(); break;
            case SCREEN_PAD_VOL_SEL: showPadVolSel(); break; case SCREEN_PAD_VOL_SET: showPadVolSet(); break; case SCREEN_SET_LAYOUT: showSetLayout(); break;
            case SCREEN_ADV_PAD_SEL: showAdvPadSel(); break; case SCREEN_ADV_TUNE_LIST: showAdvTuneList(); break; case SCREEN_SET_DEBOUNCE: showSetDebounce(); break; case SCREEN_SET_PEAKWIN: showSetPeakWin(); break; case SCREEN_SET_CROSSTALK: showSetCrosstalk(); break; case SCREEN_SET_CROSSTALK_LEVEL: showSetCrosstalkLevel(); break; 
            case SCREEN_PAD_FILT_SEL: showPadFiltSel(); break; case SCREEN_PAD_FILT_SET: showPadFiltSet(); break; 
            case SCREEN_PAD_PITCH_SEL: showPadPitchSel(); break; case SCREEN_PAD_PITCH_SET: showPadPitchSet(); break;
            case SCREEN_PAD_PAN_SEL: showPadPanSel(); break; case SCREEN_PAD_PAN_SET: showPadPanSet(); break;
            case SCREEN_CHAIN_SEL: showChainSel(); break; case SCREEN_CHAIN_EDIT: showChainEdit(); break; case SCREEN_CHAIN_MODE: showChainMode(); break;
            case SCREEN_WEB_SERVER: showWebServerScreen(); break; 
        }
    }
    MenuScreen getCurrentScreen() const { return _currentScreen; }
    void setKit(int k) { _currentKit = k; }
    int getKit() const { return _currentKit; }
    void setPadActive(uint8_t pad) { _padActive |= (1 << pad); }
    void clearPadActive() { _padActive = 0; }

private:
    int _currentKit; uint16_t _padActive; bool _btnUpPrev, _btnDownPrev, _btnBackPrev, _btnEncPrev; int8_t _encLastA; int _encAccum; MenuScreen _currentScreen; int _menuIdx; int _menuScrollWinStart; int _selectedEditPad; int _selectedLayer; uint16_t _selectedToneNum; uint8_t _selectedPadVolPercent;
    uint32_t _btnUpPressedTime; uint32_t _btnDownPressedTime; uint32_t _lastScrollTime; bool _isUpLongPress; bool _isDownLongPress;
    int _advMenuIdx; 
    uint32_t _lastToneChangeTime; bool _previewTriggered;
    int8_t  _selectedPadFiltVal; 
    int8_t  _selectedPadPitchVal;
    int8_t  _selectedPadPanVal;
    int8_t  _selectedChainStep;
};

// === INTER-CORE INSTANCES ===
AudioEngine audioEngine; PiezoHandler piezo; UIHandler ui;

void broadcastWsEvent(const char* type, String payload) {
    // v2.26: rate-limited + only when a client can accept data (prevents queue/heap overflow & reboot)
    static uint32_t lastSend = 0;
    uint32_t now = millis();
    if (now - lastSend < 15) return;
    #if !ENABLE_WS_LIVE
    return;
    #endif
    if (ws.count() == 0 || !ws.availableForWriteAll()) return;
    lastSend = now;
    String json = "{\"type\":\"" + String(type) + "\"," + payload + "}";
    ws.textAll(json);
}

// CORS Headers Injector for GitHub External PWA Client
void addCORSHeaders(AsyncWebServerResponse *response) {
    response->addHeader("Access-Control-Allow-Origin", "*");
    response->addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    response->addHeader("Access-Control-Allow-Headers", "*");
}

void startWirelessHost() {
    webServerActive = true;
    {   // v2.28: watchdog must not reboot the board while serving web requests
        esp_task_wdt_config_t wc = { .timeout_ms = 30000, .idle_core_mask = 0, .trigger_panic = false };
        esp_task_wdt_reconfigure(&wc);
    }
    WiFi.mode(WIFI_AP);
    WiFi.setSleep(false); // Fix Wi-Fi Disconnect / AP Auto Cut-off Issue
    WiFi.softAP("ERO_PAD_WIFI", "12345678", 1, 0, 2);
    WiFi.setTxPower(WIFI_POWER_8_5dBm); // v2.26: lower TX current peaks -> no brown-out reboot when phone joins
    
    ws.onEvent([](AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {});
    server.addHandler(&ws);

    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse_P(200, "text/html; charset=utf-8", index_html);
        addCORSHeaders(response); request->send(response);
    });

    server.on("/get-assignments", HTTP_GET, [](AsyncWebServerRequest *request) {
        String json = "{";
        int targetKit = ui.getKit();
        if (request->hasParam("kit")) targetKit = constrain(request->getParam("kit")->value().toInt(), MIN_KIT, (int)MAX_KITS);
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        for (int i = 0; i < MAX_PADS_POSSIBLE; i++) {
            json += "\"p" + String(i + 1) + "a\":" + String(kitAssignments[targetKit][i].layerA_ToneNum) + ",";
            json += "\"p" + String(i + 1) + "b\":" + String(kitAssignments[targetKit][i].layerB_ToneNum) + ",";
            json += "\"p" + String(i + 1) + "va\":" + String(kitAssignments[targetKit][i].padVolumePercentA) + ",";
            json += "\"p" + String(i + 1) + "vb\":" + String(kitAssignments[targetKit][i].padVolumePercentB) + ",";
            json += "\"p" + String(i + 1) + "fa\":" + String(kitAssignments[targetKit][i].padFilterA) + ",";
            json += "\"p" + String(i + 1) + "fb\":" + String(kitAssignments[targetKit][i].padFilterB) + ",";
            json += "\"p" + String(i + 1) + "rre\":" + String(kitAssignments[targetKit][i].roundRobinEnabled) + ",";
            json += "\"p" + String(i + 1) + "rr1\":" + String(kitAssignments[targetKit][i].rrToneNum[0]) + ",";
            json += "\"p" + String(i + 1) + "rr2\":" + String(kitAssignments[targetKit][i].rrToneNum[1]) + ",";
            json += "\"p" + String(i + 1) + "rr3\":" + String(kitAssignments[targetKit][i].rrToneNum[2]);
            if (i < MAX_PADS_POSSIBLE - 1) json += ",";
        }
        xSemaphoreGive(settingsMutex);
        json += "}";
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
        addCORSHeaders(response); request->send(response);
    });

    server.on("/save-assignments", HTTP_GET, [](AsyncWebServerRequest *request) {
        int targetKit = ui.getKit();
        if (request->hasParam("kit")) targetKit = constrain(request->getParam("kit")->value().toInt(), MIN_KIT, (int)MAX_KITS);
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        for (int i = 0; i < MAX_PADS_POSSIBLE; i++) {
            String argA = "p" + String(i + 1) + "a";
            String argB = "p" + String(i + 1) + "b";
            String argVA = "p" + String(i + 1) + "va";
            String argVB = "p" + String(i + 1) + "vb";
            String argFA = "p" + String(i + 1) + "fa";
            String argFB = "p" + String(i + 1) + "fb";
            if (request->hasParam(argA)) kitAssignments[targetKit][i].layerA_ToneNum = request->getParam(argA)->value().toInt();
            if (request->hasParam(argB)) kitAssignments[targetKit][i].layerB_ToneNum = request->getParam(argB)->value().toInt();
            if (request->hasParam(argVA)) kitAssignments[targetKit][i].padVolumePercentA = constrain(request->getParam(argVA)->value().toInt(), 0, 100);
            if (request->hasParam(argVB)) kitAssignments[targetKit][i].padVolumePercentB = constrain(request->getParam(argVB)->value().toInt(), 0, 100);
            if (request->hasParam(argFA)) kitAssignments[targetKit][i].padFilterA = constrain(request->getParam(argFA)->value().toInt(), -50, 50);
            if (request->hasParam(argFB)) kitAssignments[targetKit][i].padFilterB = constrain(request->getParam(argFB)->value().toInt(), -50, 50);
            String argRRE = "p" + String(i + 1) + "rre";
            String argRR1 = "p" + String(i + 1) + "rr1";
            String argRR2 = "p" + String(i + 1) + "rr2";
            String argRR3 = "p" + String(i + 1) + "rr3";
            if (request->hasParam(argRRE)) kitAssignments[targetKit][i].roundRobinEnabled = request->getParam(argRRE)->value().toInt() ? 1 : 0;
            if (request->hasParam(argRR1)) kitAssignments[targetKit][i].rrToneNum[0] = request->getParam(argRR1)->value().toInt();
            if (request->hasParam(argRR2)) kitAssignments[targetKit][i].rrToneNum[1] = request->getParam(argRR2)->value().toInt();
            if (request->hasParam(argRR3)) kitAssignments[targetKit][i].rrToneNum[2] = request->getParam(argRR3)->value().toInt();
        }
        xSemaphoreGive(settingsMutex);
        saveKitMappingsToSD();
        audioEngine.loadKit(targetKit);
        ui.setKit(targetKit);
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    });

    server.on("/select-kit", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!request->hasParam("kit")) { AsyncWebServerResponse *response = request->beginResponse(400, "text/plain", "Missing kit"); addCORSHeaders(response); request->send(response); return; }
        int kitNum = constrain(request->getParam("kit")->value().toInt(), MIN_KIT, (int)MAX_KITS);
        ui.showLoading(kitNum);
        audioEngine.loadKit(kitNum);
        ui.setKit(kitNum);
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    });

    server.on("/get-current-kit", HTTP_GET, [](AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", String(ui.getKit()));
        addCORSHeaders(response); request->send(response);
    });

    server.on("/get-chain", HTTP_GET, [](AsyncWebServerRequest *request) {
        int chainNum = 1;
        if (request->hasParam("chain")) chainNum = constrain(request->getParam("chain")->value().toInt(), 1, (int)MAX_CHAINS);
        String json = "{\"steps\":[";
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        for (int s = 0; s < MAX_CHAIN_STEPS; s++) {
            json += String(kitChains[chainNum][s]);
            if (s < MAX_CHAIN_STEPS - 1) json += ",";
        }
        xSemaphoreGive(settingsMutex);
        json += "]}";
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
        addCORSHeaders(response); request->send(response);
    });

    server.on("/save-chain", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!request->hasParam("chain")) { AsyncWebServerResponse *response = request->beginResponse(400, "text/plain", "Missing chain"); addCORSHeaders(response); request->send(response); return; }
        int chainNum = constrain(request->getParam("chain")->value().toInt(), 1, (int)MAX_CHAINS);
        String stepsStr = request->hasParam("steps") ? request->getParam("steps")->value() : "";
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        for (int s = 0; s < MAX_CHAIN_STEPS; s++) kitChains[chainNum][s] = 0;
        int stepIdx = 0, startPos = 0;
        while (stepIdx < MAX_CHAIN_STEPS && startPos <= (int)stepsStr.length()) {
            int commaPos = stepsStr.indexOf(',', startPos);
            String piece = (commaPos == -1) ? stepsStr.substring(startPos) : stepsStr.substring(startPos, commaPos);
            piece.trim();
            if (piece.length() > 0) kitChains[chainNum][stepIdx++] = (uint8_t)constrain(piece.toInt(), 0, (int)MAX_KITS);
            if (commaPos == -1) break;
            startPos = commaPos + 1;
        }
        xSemaphoreGive(settingsMutex);
        saveChainsToSD();
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    });

    server.on("/get-chain-mode", HTTP_GET, [](AsyncWebServerRequest *request) {
        String json = "{\"active\":" + String(globalChainModeActive ? "true" : "false") + ",\"chain\":" + String(globalActiveChain) + "}";
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
        addCORSHeaders(response); request->send(response);
    });

    server.on("/set-chain-mode", HTTP_GET, [](AsyncWebServerRequest *request) {
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        if (request->hasParam("on")) globalChainModeActive = (request->getParam("on")->value().toInt() != 0);
        if (request->hasParam("chain")) globalActiveChain = constrain(request->getParam("chain")->value().toInt(), 1, (int)MAX_CHAINS);
        xSemaphoreGive(settingsMutex);
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    });

    server.on("/chain-step", HTTP_GET, [](AsyncWebServerRequest *request) {
        int dir = 1;
        if (request->hasParam("dir")) dir = (request->getParam("dir")->value().toInt() < 0) ? -1 : 1;
        int stepped = stepChain((int8_t)dir);
        if (stepped > 0) { ui.showLoading(stepped); audioEngine.loadKit(stepped); ui.setKit(stepped); }
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", String(stepped > 0 ? stepped : ui.getKit()));
        addCORSHeaders(response); request->send(response);
    });

    server.on("/get-kit-name", HTTP_GET, [](AsyncWebServerRequest *request) {
        int kitNum = ui.getKit();
        if (request->hasParam("kit")) kitNum = constrain(request->getParam("kit")->value().toInt(), MIN_KIT, (int)MAX_KITS);
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", String(kitNames[kitNum]));
        addCORSHeaders(response); request->send(response);
    });

    server.on("/save-kit-name", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!request->hasParam("kit")) { AsyncWebServerResponse *response = request->beginResponse(400, "text/plain", "Missing kit"); addCORSHeaders(response); request->send(response); return; }
        int kitNum = constrain(request->getParam("kit")->value().toInt(), MIN_KIT, (int)MAX_KITS);
        String nm = request->hasParam("name") ? request->getParam("name")->value() : "";
        nm.trim();
        if (nm.length() > KIT_NAME_MAXLEN) nm = nm.substring(0, KIT_NAME_MAXLEN);
        strncpy(kitNames[kitNum], nm.c_str(), KIT_NAME_MAXLEN);
        kitNames[kitNum][KIT_NAME_MAXLEN] = '\0';
        saveKitNamesToSD();
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    });

    server.on("/preview-tone", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!request->hasParam("tone")) { AsyncWebServerResponse *response = request->beginResponse(400, "text/plain", "Missing tone"); addCORSHeaders(response); request->send(response); return; }
        uint16_t toneNum = request->getParam("tone")->value().toInt();
        int8_t filterVal = 0;
        if (request->hasParam("filter")) filterVal = request->getParam("filter")->value().toInt();
        audioEngine.playPreviewWAV(toneNum, filterVal);
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    });

    server.on("/get-settings", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument doc;
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        JsonArray thArr = doc["padThreshold"].to<JsonArray>();
        JsonArray dbArr = doc["padDebounceMs"].to<JsonArray>();
        JsonArray pwArr = doc["padPeakWindowMs"].to<JsonArray>();
        JsonArray ctArr = doc["padCrosstalkLockMs"].to<JsonArray>();
        for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
            thArr.add(padThreshold[p]);
            dbArr.add(padDebounceMs[p]);
            pwArr.add(padPeakWindowMs[p]);
            ctArr.add(padCrosstalkLockMs[p]);
        }
        doc["masterVolume"] = globalMasterVolume;
        doc["fixedVelocity"] = globalFixedVelocity;
        doc["dynamicVelocity"] = globalDynamicVelocity ? 1 : 0;
        doc["systemMode"] = (int)globalSystemMode;
        doc["padCount"] = globalPadCount;
        xSemaphoreGive(settingsMutex);
        String jsonResponse;
        serializeJson(doc, jsonResponse);
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", jsonResponse);
        addCORSHeaders(response); request->send(response);
    });

    server.on("/save-settings", HTTP_GET, [](AsyncWebServerRequest *request) {
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
            String kTh = "p" + String(p + 1) + "th";
            String kDb = "p" + String(p + 1) + "db";
            String kPw = "p" + String(p + 1) + "pw";
            String kCt = "p" + String(p + 1) + "ct";
            if (request->hasParam(kTh)) padThreshold[p] = constrain(request->getParam(kTh)->value().toInt(), 200, 2000);
            if (request->hasParam(kDb)) padDebounceMs[p] = constrain(request->getParam(kDb)->value().toInt(), 10, 300);
            if (request->hasParam(kPw)) padPeakWindowMs[p] = constrain(request->getParam(kPw)->value().toInt(), 2, 30);
            if (request->hasParam(kCt)) padCrosstalkLockMs[p] = constrain(request->getParam(kCt)->value().toInt(), 2, 150);
        }
        if (request->hasParam("masterVolume")) globalMasterVolume = constrain(request->getParam("masterVolume")->value().toFloat(), 0.0f, 1.0f);
        if (request->hasParam("fixedVelocity")) globalFixedVelocity = constrain(request->getParam("fixedVelocity")->value().toInt(), 1, 127);
        if (request->hasParam("dynamicVelocity")) globalDynamicVelocity = (request->getParam("dynamicVelocity")->value().toInt() != 0);
        if (request->hasParam("systemMode")) {
            int sm = request->getParam("systemMode")->value().toInt();
            if (sm >= 0 && sm <= 2) globalSystemMode = (SysMode)sm;
        }
        if (request->hasParam("padCount")) {
            int pc = request->getParam("padCount")->value().toInt();
            globalPadCount = (pc == 10) ? 10 : 8;
        }
        xSemaphoreGive(settingsMutex);
        saveKitMappingsToSD();
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    });

    server.on("/get-crosstalk-matrix", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument doc;
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        JsonArray m = doc["matrix"].to<JsonArray>();
        for (int i = 0; i < MAX_PADS_POSSIBLE; i++)
            for (int j = 0; j < MAX_PADS_POSSIBLE; j++)
                m.add(crosstalkMatrix[i][j]);
        doc["padCount"] = globalPadCount;
        xSemaphoreGive(settingsMutex);
        String jsonResponse;
        serializeJson(doc, jsonResponse);
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", jsonResponse);
        addCORSHeaders(response); request->send(response);
    });

    server.on("/save-crosstalk-matrix", HTTP_POST, [](AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    }, nullptr, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
        static String jsonBuf;
        if (index == 0) jsonBuf = "";
        jsonBuf.concat((const char*)data, len);
        if (index + len == total) {
            JsonDocument doc;
            if (!deserializeJson(doc, jsonBuf) && doc["matrix"].is<JsonArray>()) {
                JsonArray m = doc["matrix"];
                xSemaphoreTake(settingsMutex, portMAX_DELAY);
                int idx = 0;
                for (int i = 0; i < MAX_PADS_POSSIBLE; i++) {
                    for (int j = 0; j < MAX_PADS_POSSIBLE; j++) {
                        if ((size_t)idx < m.size()) {
                            crosstalkMatrix[i][j] = (i == j) ? 0 : constrain(m[idx].as<int>(), 0, 100);
                        }
                        idx++;
                    }
                }
                xSemaphoreGive(settingsMutex);
                saveKitMappingsToSD();
            }
        }
    });

    // JSON Backup Route
    server.on("/backup-json", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument doc;
        xSemaphoreTake(settingsMutex, portMAX_DELAY);
        JsonArray thArr = doc["padThreshold"].to<JsonArray>();
        JsonArray dbArr = doc["padDebounceMs"].to<JsonArray>();
        JsonArray pwArr = doc["padPeakWindowMs"].to<JsonArray>();
        JsonArray ctArr = doc["padCrosstalkLockMs"].to<JsonArray>();
        for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
            thArr.add(padThreshold[p]);
            dbArr.add(padDebounceMs[p]);
            pwArr.add(padPeakWindowMs[p]);
            ctArr.add(padCrosstalkLockMs[p]);
        }
        doc["masterVolume"] = globalMasterVolume;
        doc["systemMode"] = (int)globalSystemMode;
        doc["padCount"] = globalPadCount;
        doc["fixedVelocity"] = globalFixedVelocity;
        doc["dynamicVelocity"] = globalDynamicVelocity ? 1 : 0;
        JsonArray ctmArr = doc["crosstalkMatrix"].to<JsonArray>();
        for (int i = 0; i < MAX_PADS_POSSIBLE; i++)
            for (int j = 0; j < MAX_PADS_POSSIBLE; j++)
                ctmArr.add(crosstalkMatrix[i][j]);

        JsonArray kits = doc["kits"].to<JsonArray>();
        for (int k = 1; k <= MAX_KITS; k++) {
            JsonObject kitObj = kits.add<JsonObject>();
            kitObj["id"] = k;
            if (kitNames[k][0] != '\0') kitObj["name"] = kitNames[k];
            JsonArray pads = kitObj["pads"].to<JsonArray>();
            for (int p = 0; p < MAX_PADS_POSSIBLE; p++) {
                JsonObject padObj = pads.add<JsonObject>();
                padObj["la"] = kitAssignments[k][p].layerA_ToneNum;
                padObj["lb"] = kitAssignments[k][p].layerB_ToneNum;
                padObj["va"] = kitAssignments[k][p].padVolumePercentA;
                padObj["vb"] = kitAssignments[k][p].padVolumePercentB;
                padObj["fa"] = kitAssignments[k][p].padFilterA;
                padObj["fb"] = kitAssignments[k][p].padFilterB;
                padObj["pta"] = kitAssignments[k][p].padPitchA;
                padObj["ptb"] = kitAssignments[k][p].padPitchB;
                padObj["pna"] = kitAssignments[k][p].padPanA;
                padObj["pnb"] = kitAssignments[k][p].padPanB;
                padObj["rre"] = kitAssignments[k][p].roundRobinEnabled;
                padObj["rr1"] = kitAssignments[k][p].rrToneNum[0];
                padObj["rr2"] = kitAssignments[k][p].rrToneNum[1];
                padObj["rr3"] = kitAssignments[k][p].rrToneNum[2];
            }
        }
        xSemaphoreGive(settingsMutex);

        String jsonResponse;
        serializeJson(doc, jsonResponse);
        
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", jsonResponse);
        response->addHeader("Content-Disposition", "attachment; filename=ERO_PAD_CONFIG.json");
        addCORSHeaders(response); request->send(response);
    });

    // JSON Restore Route
    server.on("/restore-json", HTTP_POST, [](AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCORSHeaders(response); request->send(response);
    }, [](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
        static String jsonBuf;
        if (index == 0) jsonBuf = "";
        for (size_t i = 0; i < len; i++) jsonBuf += (char)data[i];
        
        if (final) {
            JsonDocument doc;
            DeserializationError err = deserializeJson(doc, jsonBuf);
            if (!err) {
                xSemaphoreTake(settingsMutex, portMAX_DELAY);
                if (doc["padThreshold"].is<JsonArray>()) {
                    JsonArray thArr = doc["padThreshold"];
                    int p = 0;
                    for (JsonVariant v : thArr) {
                        if (p >= MAX_PADS_POSSIBLE) break;
                        padThreshold[p] = constrain(v.as<int>(), 200, 2000);
                        p++;
                    }
                } else if (doc["threshold"]) {
                    uint16_t oldTh = doc["threshold"];
                    for (int p = 0; p < MAX_PADS_POSSIBLE; p++) padThreshold[p] = oldTh;
                    if (doc["pad10Threshold"]) padThreshold[9] = doc["pad10Threshold"];
                }
                if (doc["padDebounceMs"].is<JsonArray>()) {
                    JsonArray a = doc["padDebounceMs"]; int p = 0;
                    for (JsonVariant v : a) { if (p >= MAX_PADS_POSSIBLE) break; padDebounceMs[p] = constrain(v.as<int>(), 10, 300); p++; }
                } else if (doc["debounceMs"]) {
                    uint16_t old = doc["debounceMs"];
                    for (int p = 0; p < MAX_PADS_POSSIBLE; p++) padDebounceMs[p] = old;
                }
                if (doc["padPeakWindowMs"].is<JsonArray>()) {
                    JsonArray a = doc["padPeakWindowMs"]; int p = 0;
                    for (JsonVariant v : a) { if (p >= MAX_PADS_POSSIBLE) break; padPeakWindowMs[p] = constrain(v.as<int>(), 2, 30); p++; }
                } else if (doc["peakWindowMs"]) {
                    uint16_t old = doc["peakWindowMs"];
                    for (int p = 0; p < MAX_PADS_POSSIBLE; p++) padPeakWindowMs[p] = old;
                }
                if (doc["padCrosstalkLockMs"].is<JsonArray>()) {
                    JsonArray a = doc["padCrosstalkLockMs"]; int p = 0;
                    for (JsonVariant v : a) { if (p >= MAX_PADS_POSSIBLE) break; padCrosstalkLockMs[p] = constrain(v.as<int>(), 2, 150); p++; }
                } else if (doc["crosstalkLockMs"]) {
                    uint16_t old = doc["crosstalkLockMs"];
                    for (int p = 0; p < MAX_PADS_POSSIBLE; p++) padCrosstalkLockMs[p] = old;
                }
                if (doc["crosstalkMatrix"].is<JsonArray>()) {
                    JsonArray a = doc["crosstalkMatrix"]; int idx = 0;
                    for (JsonVariant v : a) {
                        if (idx >= MAX_PADS_POSSIBLE * MAX_PADS_POSSIBLE) break;
                        int i = idx / MAX_PADS_POSSIBLE, j = idx % MAX_PADS_POSSIBLE;
                        crosstalkMatrix[i][j] = (i == j) ? 0 : constrain(v.as<int>(), 0, 100);
                        idx++;
                    }
                }
                if (doc["masterVolume"]) globalMasterVolume = doc["masterVolume"];
                if (doc["systemMode"]) globalSystemMode = (SysMode)doc["systemMode"].as<int>();
                if (doc["padCount"]) globalPadCount = doc["padCount"];
                if (doc["fixedVelocity"]) globalFixedVelocity = doc["fixedVelocity"];
                if (doc["dynamicVelocity"].is<int>()) globalDynamicVelocity = (doc["dynamicVelocity"].as<int>() != 0);

                JsonArray kits = doc["kits"];
                for (JsonObject kitObj : kits) {
                    int k = kitObj["id"];
                    if (k >= 1 && k <= MAX_KITS) {
                        if (kitObj["name"].is<const char*>()) {
                            String nm = kitObj["name"].as<const char*>();
                            nm.trim();
                            if (nm.length() > KIT_NAME_MAXLEN) nm = nm.substring(0, KIT_NAME_MAXLEN);
                            strncpy(kitNames[k], nm.c_str(), KIT_NAME_MAXLEN);
                            kitNames[k][KIT_NAME_MAXLEN] = '\0';
                        }
                        JsonArray pads = kitObj["pads"];
                        int p = 0;
                        for (JsonObject padObj : pads) {
                            if (p < MAX_PADS_POSSIBLE) {
                                kitAssignments[k][p].layerA_ToneNum = padObj["la"];
                                kitAssignments[k][p].layerB_ToneNum = padObj["lb"];
                                kitAssignments[k][p].padVolumePercentA = padObj["va"];
                                kitAssignments[k][p].padVolumePercentB = padObj["vb"];
                                kitAssignments[k][p].padFilterA = padObj["fa"];
                                kitAssignments[k][p].padFilterB = padObj["fb"];
                                kitAssignments[k][p].padPitchA = padObj["pta"].is<int>() ? padObj["pta"].as<int>() : 0;
                                kitAssignments[k][p].padPitchB = padObj["ptb"].is<int>() ? padObj["ptb"].as<int>() : 0;
                                kitAssignments[k][p].padPanA = padObj["pna"].is<int>() ? padObj["pna"].as<int>() : 0;
                                kitAssignments[k][p].padPanB = padObj["pnb"].is<int>() ? padObj["pnb"].as<int>() : 0;
                                kitAssignments[k][p].roundRobinEnabled = padObj["rre"].is<int>() ? padObj["rre"].as<int>() : 0;
                                kitAssignments[k][p].rrToneNum[0] = padObj["rr1"].is<int>() ? padObj["rr1"].as<int>() : 0;
                                kitAssignments[k][p].rrToneNum[1] = padObj["rr2"].is<int>() ? padObj["rr2"].as<int>() : 0;
                                kitAssignments[k][p].rrToneNum[2] = padObj["rr3"].is<int>() ? padObj["rr3"].as<int>() : 0;
                            }
                            p++;
                        }
                    }
                }
                xSemaphoreGive(settingsMutex);
                saveKitMappingsToSD();
                saveKitNamesToSD();
            }
        }
    });

    server.on("/list-files", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument doc;
        JsonArray files = doc["files"].to<JsonArray>();
        constexpr int MAX_FILES_LISTED = 500;
        constexpr size_t MIN_FREE_HEAP_BYTES = 20000;
        bool truncated = false;
        if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
            if (SD_MMC.exists("/SAMPLES")) {
                File dir = SD_MMC.open("/SAMPLES");
                File entry = dir.openNextFile();
                int count = 0;
                while (entry) {
                    if (count >= MAX_FILES_LISTED || ESP.getFreeHeap() < MIN_FREE_HEAP_BYTES) {
                        truncated = true;
                        entry.close();
                        break;
                    }
                    if ((count & 15) == 15) vTaskDelay(1);   // v2.30: let other tasks/watchdog run during long SD listings
                    count++;
                    if (!entry.isDirectory()) {
                        JsonObject f = files.add<JsonObject>();
                        String nm = String(entry.name());
                        int slash = nm.lastIndexOf('/');
                        if (slash >= 0) nm = nm.substring(slash + 1);
                        f["name"] = nm;
                        f["size"] = entry.size();
                    }
                    entry.close();
                    entry = dir.openNextFile();
                }
                dir.close();
            }
            xSemaphoreGive(sdMutex);
        } else {
            AsyncWebServerResponse *busy = request->beginResponse(503, "text/plain", "SD busy");
            addCORSHeaders(busy); request->send(busy); return;
        }
        doc["truncated"] = truncated;
        doc["shown"] = (int)files.size();
        String jsonResponse;
        serializeJson(doc, jsonResponse);
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", jsonResponse);
        addCORSHeaders(response); request->send(response);
    });

    server.on("/delete-file", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!request->hasParam("name")) { AsyncWebServerResponse *response = request->beginResponse(400, "text/plain", "Missing name"); addCORSHeaders(response); request->send(response); return; }
        String nm = request->getParam("name")->value();
        nm.replace("/", ""); nm.replace("\\", ""); nm.replace("..", "");
        String path = "/SAMPLES/" + nm;
        bool existed = false, removed = false;
        if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
            existed = SD_MMC.exists(path);
            if (existed) removed = SD_MMC.remove(path);
            xSemaphoreGive(sdMutex);
        }
        AsyncWebServerResponse *response;
        if (existed) {
            response = request->beginResponse(200, "text/plain", removed ? "Deleted" : "Delete Failed");
        } else {
            response = request->beginResponse(404, "text/plain", "Not Found");
        }
        addCORSHeaders(response); request->send(response);
    });

    server.on("/get-wav", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (!request->hasParam("tone")) { AsyncWebServerResponse *response = request->beginResponse(400, "text/plain", "Missing tone"); addCORSHeaders(response); request->send(response); return; }
        uint16_t toneNum = request->getParam("tone")->value().toInt();
        char path[30]; snprintf(path, sizeof(path), "/SAMPLES/%04d.WAV", toneNum);
        if (!SD_MMC.exists(path)) { AsyncWebServerResponse *response = request->beginResponse(404, "text/plain", "Not Found"); addCORSHeaders(response); request->send(response); return; }
        AsyncWebServerResponse *response = request->beginResponse(SD_MMC, path, "audio/wav");
        addCORSHeaders(response); request->send(response);
    });

    server.on("/upload", HTTP_POST, [](AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "Upload Complete");
        addCORSHeaders(response); request->send(response);
    }, [](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
        static File uploadFile;
        if (index == 0) {
            if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
                if (!SD_MMC.exists("/SAMPLES")) SD_MMC.mkdir("/SAMPLES");
                String path = filename;
                if (!path.startsWith("/SAMPLES/") && !path.startsWith("SAMPLES/")) {
                    if (path.startsWith("/")) path = "/SAMPLES" + path;
                    else path = "/SAMPLES/" + path;
                }
                uploadFile = SD_MMC.open(path, FILE_WRITE);
                xSemaphoreGive(sdMutex);
            }
        }
        if (uploadFile) {
            if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
                uploadFile.write(data, len);
                xSemaphoreGive(sdMutex);
            }
        }
        if (final) {
            if (uploadFile) {
                if (xSemaphoreTake(sdMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
                    uploadFile.close();
                    xSemaphoreGive(sdMutex);
                }
            }
        }
    });

    server.begin();
}

void stopWirelessHost() {
    webServerActive = false;
    {
        esp_task_wdt_config_t wc = { .timeout_ms = 5000, .idle_core_mask = 3, .trigger_panic = true };
        esp_task_wdt_reconfigure(&wc);
    }
    server.end();
    WiFi.softAPdisconnect(true);
}

void piezoTask(void* param) {
    piezo.begin();
    for (;;) {
        piezo.scan();
        uint32_t now = millis();
        xSemaphoreTake(settingsMutex, portMAX_DELAY); 
        SysMode currentMode = globalSystemMode; 
        uint8_t activePads = globalPadCount; 
        uint8_t currentVel = globalFixedVelocity; 
        bool dynamicVelOn = globalDynamicVelocity;
        xSemaphoreGive(settingsMutex);
        
        if (!webServerActive) {
            for (int i = 0; i < activePads; i++) {
                if (globalMidiNoteOffTime[i] > 0 && (now - globalMidiNoteOffTime[i] >= 15)) {
                    MIDI.noteOff(PAD_MIDI_NOTES[i], 0, MIDI_CHANNEL);
                    globalMidiNoteOffTime[i] = 0;
                }

                if (piezo.wasHit(i)) {
                    uint16_t peakValue = piezo.getPeak(i);
                    if (currentMode == MODE_SAMPLER || currentMode == MODE_HYBRID) audioEngine.triggerPad(i);
                    if (currentMode == MODE_MIDI_OUT || currentMode == MODE_HYBRID) {
                        uint8_t hitVel = dynamicVelOn ? calculateDynamicVelocity(peakValue, padThreshold[i]) : currentVel;
                        MIDI.noteOn(PAD_MIDI_NOTES[i], hitVel, MIDI_CHANNEL); 
                        globalMidiNoteOffTime[i] = now; 
                    } 
                    xSemaphoreTake(settingsMutex, portMAX_DELAY); 
                    globalPadLastVelocity[i] = peakValue; 
                    globalPadHitTime[i] = now; 
                    xSemaphoreGive(settingsMutex);
                    ui.setPadActive(i);

                    broadcastWsEvent("PAD_HIT", "\"pad\":" + String(i) + ",\"peak\":" + String(peakValue));
                }
            }
        } else {
            for (int i = 0; i < activePads; i++) {
                if (piezo.wasHit(i)) {
                    uint16_t peakValue = piezo.getPeak(i);
                    broadcastWsEvent("PAD_HIT", "\"pad\":" + String(i) + ",\"peak\":" + String(peakValue));
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

void uiTask(void* param) {
    for (;;) {
        int change = ui.update();
        if (ws.count() > 0) {
            ws.cleanupClients();
        }
        if (change != 0) {
            int liveKit = ui.getKit();
            if (change == 99) { ui.showLoading(liveKit); audioEngine.loadKit(liveKit); }
            else if (ui.getCurrentScreen() == SCREEN_MAIN) {
                int newKit;
                bool chainOn;
                xSemaphoreTake(settingsMutex, portMAX_DELAY); chainOn = globalChainModeActive; xSemaphoreGive(settingsMutex);
                if (chainOn && (change == 1 || change == -1)) {
                    int stepped = stepChain((int8_t)change);
                    newKit = (stepped > 0) ? stepped : liveKit;
                } else {
                    newKit = constrain(liveKit + change, MIN_KIT, MAX_KITS);
                }
                if (newKit != liveKit) { ui.showLoading(newKit); audioEngine.loadKit(newKit); ui.setKit(newKit); }
            }
        }
        static uint32_t lastRefresh = 0;
        if (millis() - lastRefresh > 30) { ui.refreshRender(); ui.clearPadActive(); lastRefresh = millis(); }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void setup() {
    Serial.begin(115200); MIDI.begin(); USB.begin();
    settingsMutex = xSemaphoreCreateMutex(); if (!settingsMutex) while(1);
    sdMutex = xSemaphoreCreateMutex(); if (!sdMutex) while(1);
    if (!psramFound()) while (1) delay(500);

    Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN); ui.begin(); ui.showSplash();
    {   // v2.27 DIAGNOSTIC: show why the board last restarted
        esp_reset_reason_t rr = esp_reset_reason();
        const char* rs = "UNKNOWN";
        switch (rr) {
            case ESP_RST_POWERON:  rs = "RST: POWER ON"; break;
            case ESP_RST_SW:       rs = "RST: SOFTWARE"; break;
            case ESP_RST_PANIC:    rs = "RST: CRASH(PANIC)"; break;
            case ESP_RST_INT_WDT:  rs = "RST: INT WDT"; break;
            case ESP_RST_TASK_WDT: rs = "RST: TASK WDT"; break;
            case ESP_RST_WDT:      rs = "RST: OTHER WDT"; break;
            case ESP_RST_BROWNOUT: rs = "RST: BROWNOUT"; break;
            case ESP_RST_USB:      rs = "RST: USB"; break;
            default: break;
        }
        ui.showError(rs); delay(3000);
    }
    SD_MMC.setPins(SD_MMC_CLK_PIN, SD_MMC_CMD_PIN, SD_MMC_DATA_PIN);
    if (!SD_MMC.begin("/sdcard", true)) { ui.showError("SD Card Error!"); while (1) delay(500); }

    loadKitMappingsFromSD();
    loadKitNamesFromSD();
    loadChainsFromSD();
    if (!audioEngine.begin()) { ui.showError("Audio Error!"); while (1) delay(500); }

    ui.showLoading(1); audioEngine.loadKit(1); ui.setKit(1); ui.showMain();
    xTaskCreatePinnedToCore(piezoTask, "PiezoTask", 8192, nullptr, 4, nullptr, 1);
    xTaskCreatePinnedToCore(uiTask, "UITask", 8192, nullptr, 2, nullptr, 1);
}

void loop() { vTaskDelay(portMAX_DELAY); }
