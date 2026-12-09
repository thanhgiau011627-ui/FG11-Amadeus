#include "AmadeusManager.h"
#include "AICore.h"
#include "AudioDevice.h"
#include "AITools.h"   // AI_MOOD_HOLD_MS
#include "AIConfig.h"

// ============================================================================
// Task mic Live (không chạy trên luồng LVGL)
//
// - Khi WS đã sẵn sàng (setupComplete): bật mic và gửi audio liên tục lên Gemini. Server tự phát hiện
//   người dùng ngừng nói (VAD) rồi trả lời, nên không cần nút bấm.
// - Khi AI đang nói: KHÔNG gửi mic (tránh tiếng vọng từ loa lọt vào mic), chỉ lưu bộ đệm vòng ~160 ms.
//   Nếu mức âm lượng vượt rõ mức vọng của loa trong vài chunk liên tiếp => người dùng nói chen:
//   dừng loa, bỏ phần còn lại của câu trả lời, gửi bộ đệm vòng + tiếp tục gửi mic.
// - Server cũng báo `interrupted` khi nghe thấy tiếng người; AICore xử lý (dừng loa) ở phía nhận.
// ============================================================================

// 1 = chỉ gửi audio khi có tiếng nói (kèm đoạn đệm trước đó) và gửi audioStreamEnd khi ngừng nói.
//     Giảm mạnh lượng gói WS. 0 = gửi liên tục cả lúc im lặng.
#define AMADEUS_SEND_ONLY_SPEECH 1

#define MIC_SETTLE_MS      1000     // chờ WS ổn định sau setupComplete rồi mới bật mic + gửi audio
#define LIVE_CHUNK_BYTES   1024     // 512 mẫu 16-bit = 32 ms ở 16 kHz (AICore tự tách thành 2 gói 512 byte)
#define LIVE_PREROLL       6        // giữ ~192 ms trước lúc bắt đầu nói / nói chen (để không mất đầu câu)

#define VAD_SPEECH_MIN     450      // ngưỡng "người đang nói" tối thiểu (trung bình |mẫu|, thang 0..32767)
#define VAD_SPEECH_FACTOR  2.2f     // ... hoặc nhiễu nền nhân hệ số này, lấy giá trị lớn hơn
#define VAD_HOLD_MS        900      // giữ trạng thái "đang nói" thêm 900 ms sau tiếng cuối
#define VAD_START_FRAMES   3        // cần >= 3 chunk (~96 ms) có tiếng liên tiếp mới coi là bắt đầu nói (lọc tiếng động ngắn)
#define VAD_MIN_VOICED_MS  500      // đoạn nói có tiếng < 500 ms: coi là nhiễu, không chuyển THINK / không chờ trả lời

#define BARGE_IN_ENABLE    1        // 0 = tắt nói chen (AI nói xong mới nghe tiếp)
#define BARGE_MIN_LEVEL    1500     // mức tối thiểu để coi là nói chen
#define BARGE_FACTOR       3.0f     // phải lớn hơn mức vọng loa nhân hệ số này
#define BARGE_FRAMES       4        // liên tiếp 4 chunk (~128 ms) mới tính là nói chen
#define BARGE_WARMUP_MS    400      // 400 ms đầu mỗi lượt AI nói: chỉ học mức vọng, chưa cho nói chen

#define NO_MIC_MS          4000     // toàn số 0 quá 4 giây => báo không có mic

#define NAV_GRACE_MS       1000     // loa phải im liên tục ngần này ms (sau lượt cuối) mới chuyển màn

static volatile uint8_t amadeus_mic_level = 0;   // mức mic 0..100 (UI đọc qua micLevel())

AmadeusManager &AmadeusManager::getInstance() {
    static AmadeusManager instance;
    return instance;
}

void AmadeusManager::start() {
    if (running) return;
    AICore::getInstance().clearMood();                  // phiên Gemini có thể còn mở (nghe nền ở HOME): không thừa hưởng giận/ngại cũ
    AICore::getInstance().beginAudioStreamSession();   // kết nối thật sự do task WS (Core 0) đảm nhiệm
    AICore::getInstance().clearScreenRequest();        // bỏ yêu cầu chuyển màn còn sót từ trước
    AICore::getInstance().discardFinalText();          // bỏ câu chat cũ chưa đọc (màn này dùng phụ đề trực tiếp)
    navSeenMs = navQuietMs = navSpeakSeq = 0;
    running = true;
    muted = false;
    state = AmadeusState::CONNECTING;
    taskAlive = true;                                   // AI_WS_Task sẽ gọi micStep() từ nhịp kế tiếp
}

// Phiên NGHE NỀN (UIManager mở ở một số màn hình): cùng mic + WS nhưng Gemini im lặng, loa tắt, chỉ chờ nghe đúng key
// rồi gọi open_screen(amadeus). Đóng bằng stop() như phiên thường.
void AmadeusManager::startListen(const char *key) {
    if (running) return;
    AICore::getInstance().setListenKey(key);   // phải đặt trước start(): kết nối thật do task WS làm sau đó
    start();
}

void AmadeusManager::queueIntro(const char *text) {
    if (!text || !*text) return;
    size_t n = strlen(text);
    char *p = (char *)malloc(n + 1);
    if (!p) return;
    memcpy(p, text, n + 1);
    portENTER_CRITICAL(&introMux);
    char *old = introText;
    introText = p;
    introAt = millis();
    portEXIT_CRITICAL(&introMux);
    free(old);
}

void AmadeusManager::stop() {
    if (!running) return;
    running = false;
    uint32_t t0 = millis();
    while (taskAlive && (millis() - t0) < 1500) vTaskDelay(pdMS_TO_TICKS(10));
    AICore::getInstance().discardFinalText();          // Amadeus không đọc câu đầy đủ: bỏ để màn chat kế tiếp không hiện lại câu cũ
    AICore::getInstance().closeSession();
    AICore::getInstance().clearMood();                  // rời màn: biểu cảm không được giữ lại cho lần vào sau
}

uint32_t AmadeusManager::toolDoneSeq() const { return AICore::getInstance().toolDoneSeq(); }

uint8_t AmadeusManager::micLevel() const { return amadeus_mic_level; }

uint8_t AmadeusManager::voiceLevel() const { return AICore::getInstance().voiceLevel(); }

int AmadeusManager::expression() const {
#if AI_MOOD_HOLD
    uint32_t age = 0;
    int m = AICore::getInstance().mood(&age);
    return (age <= AI_MOOD_HOLD_MS) ? m : 0;
#else
    return AICore::getInstance().mood(nullptr);
#endif
}

String AmadeusManager::setupJson() { return AIConfig::get().setupFrame(); }

uint32_t AmadeusManager::setupVersion() { return AIConfig::get().version(); }

uint32_t AmadeusManager::captionSeq() const { return AICore::getInstance().captionSeq(); }

bool AmadeusManager::readCaption(char *out, size_t outSize, uint32_t *seq) {
    return AICore::getInstance().readCaption(out, outSize, seq);
}

// Chuyển màn theo yêu cầu của AI mà không cắt giọng.
// Gemini thường kết thúc lượt ngay sau tool call (turnComplete), rồi sau khi nhận toolResponse mới nói tiếp ở lượt kế.
// Nên chỉ chuyển khi đã có turnComplete SAU lần cuối nghe thấy tiếng VÀ loa im liên tục >= NAV_GRACE_MS
// (đủ để lượt kế bắt đầu nói thì bộ đếm im bị đặt lại). Dự phòng: quá 20 s, hoặc mất kết nối quá 1,5 s thì chuyển luôn.
int AmadeusManager::pollScreenSwitch() {
    AICore &ai = AICore::getInstance();
    int req = ai.screenRequest();
    if (!req) { navSeenMs = 0; return 0; }

    uint32_t now = millis();
    if (!navSeenMs) { navSeenMs = now; navQuietMs = now; navSpeakSeq = ai.screenRequestTurn(); }
    if (ai.isAiSpeaking()) { navQuietMs = now; navSpeakSeq = ai.turnSeq(); }

    bool turnDone = (ai.turnSeq() != navSpeakSeq);
    uint32_t waited = now - navSeenMs;
    if ((turnDone && (now - navQuietMs) > NAV_GRACE_MS) || waited > 20000 || (!ai.isConnected() && waited > 1500)) {
        ai.clearScreenRequest();
        navSeenMs = navQuietMs = navSpeakSeq = 0;
        return req;
    }
    return 0;
}


void AmadeusManager::setState(AmadeusState s) {
    if (state == s) return;
    state = s;
}

// ---- Trạng thái vòng mic: chạy TỪNG BƯỚC trong AI_WS_Task (cùng task với socket, giống AIChat), không còn task riêng ----
namespace {
uint8_t *buf = NULL, *ring = NULL;
size_t ringLen[LIVE_PREROLL] = {0};
int ringHead = 0;     // vị trí ghi kế tiếp
int ringCount = 0;
bool micOn = false;
bool valveOpen = false;   // van audio của AICore đang mở
bool wasSpeaking = false;
bool userTalking = false;
bool awaitReply = false;
float noise = 200.0f;     // ước lượng nhiễu nền
float echo = 0.0f;        // mức vọng của loa vào mic khi AI đang nói
int bargeCount = 0;
int voiceRun = 0;                 // số chunk có tiếng liên tiếp
uint32_t talkStartMs = 0;         // lúc bắt đầu đoạn nói hiện tại
uint32_t voicedMs = 0;            // tổng thời lượng chunk có tiếng trong đoạn nói
uint32_t speakStartMs = 0;
uint32_t lastVoiceMs = 0;
uint32_t awaitSince = 0;
uint32_t lastNonZeroMs = 0;
uint32_t readySince = 0;          // thời điểm WS vừa sẵn sàng (chờ ổn định trước khi bật mic)
uint32_t allocSince = 0;
bool micInit = false;
bool allocWarned = false;
}

// Gọi từ AI_WS_Task mỗi nhịp 20 ms (TaskManager). Mỗi lần đọc tối đa một chunk mic rồi trả về.
void AmadeusManager::micStep() {
    if (!taskAlive) return;                 // chưa start() hoặc đã dọn xong
    AICore &ai = AICore::getInstance();
    AudioDevice &audio = AudioDevice::getInstance();

    if (!running) {                         // stop() yêu cầu dừng: dọn ngay trong task này (tránh tranh chấp với mic/socket)
        if (micOn) { audio.stopMicStream(); ai.stopAudioStreaming(); micOn = false; }
        free(buf);
        free(ring);
        buf = ring = NULL;
        micInit = false;
        allocSince = 0;
        taskAlive = false;
        return;
    }

    // Câu xếp hàng (luật Wibu...): gửi một lần khi phiên đã setupComplete, quá hạn thì bỏ
    if (introText) {
        bool expired = (int32_t)(millis() - introAt) > (int32_t)AMADEUS_INTRO_TTL_MS;
        if (expired || ai.isConnected()) {
            portENTER_CRITICAL(&introMux);
            char *t = introText;
            introText = nullptr;
            portEXIT_CRITICAL(&introMux);
            if (t) {
                if (!expired) ai.sendTextMessage(String(t));
                free(t);
            }
        }
    }

    if (!micInit) {
        // Heap có thể đang bị TLS handshake chiếm tạm thời: thử lại mỗi bước (log cảnh báo sau ~6 giây)
        if (!allocSince) { allocSince = millis(); allocWarned = false; }
        if (!buf || !ring) {
            free(buf);
            free(ring);
            buf  = (uint8_t *)malloc(LIVE_CHUNK_BYTES);
            ring = (uint8_t *)malloc(LIVE_PREROLL * LIVE_CHUNK_BYTES);
            if (!buf || !ring) {
                free(buf);
                free(ring);
                buf = ring = NULL;
                if (millis() - allocSince > 6000) {
                    if (!allocWarned) { allocWarned = true; Serial.println("[Amadeus] Không đủ RAM cho bộ đệm mic"); }
                    setState(AmadeusState::NOMIC);
                }
                return;
            }
        }
        for (int i = 0; i < LIVE_PREROLL; i++) ringLen[i] = 0;
        ringHead = ringCount = 0;
        micOn = valveOpen = wasSpeaking = userTalking = awaitReply = false;
        noise = 200.0f;
        echo = 0.0f;
        bargeCount = voiceRun = 0;
        talkStartMs = voicedMs = speakStartMs = lastVoiceMs = awaitSince = 0;
        lastNonZeroMs = readySince = millis();
        micInit = true;
        allocSince = 0;
    }

    // ---- Chưa kết nối: tắt mic, chờ ----
    if (!ai.isConnected()) {
        if (micOn) { audio.stopMicStream(); micOn = false; }
        valveOpen = false;
        ringCount = 0;
        bargeCount = 0;
        wasSpeaking = false;
        amadeus_mic_level = 0;
        setState(AmadeusState::CONNECTING);
        readySince = millis();
        return;
    }

    // ---- Người dùng tắt mic (chạm vào ảnh) ----
    if (muted) {
        if (micOn) { audio.stopMicStream(); ai.stopAudioStreaming(); micOn = false; }
        valveOpen = false;
        ringCount = 0;
        bargeCount = 0;
        wasSpeaking = false;
        setState(ai.isAiSpeaking() ? AmadeusState::TALK : AmadeusState::MUTED);
        return;
    }

    if (!micOn && (millis() - readySince) < MIC_SETTLE_MS) {
        return;
    }

    if (!micOn) {
        audio.startMicStream();
#if !AMADEUS_SEND_ONLY_SPEECH
        ai.startAudioStreaming();
        valveOpen = true;
#endif
        micOn = true;
        lastNonZeroMs = millis();
    }

    // ---- Đọc 1 chunk mic (đã là PCM 16-bit mono 16 kHz) ----
    size_t got = 0;

    if (!audio.readMicBuffer(buf, LIVE_CHUNK_BYTES, &got) || got < 2) {
        return;
    }
    size_t n = got / 2;
    int32_t sum = 0;
    int peak = 0;
    for (size_t i = 0; i < n; i++) {
        int v = (int16_t)(buf[2 * i] | (buf[2 * i + 1] << 8));
        if (v < 0) v = -v;
        sum += v;
        if (v > peak) peak = v;
    }
    float level = (float)sum / (float)n;
    int vpct = (peak > 180) ? (int)((peak - 180) * 100 / 3000) : 0;
    if (vpct > 100) vpct = 100;
    if (vpct >= amadeus_mic_level) amadeus_mic_level = (uint8_t)vpct;
    else amadeus_mic_level = (uint8_t)((amadeus_mic_level * 7) / 10);

    uint32_t now = millis();
    if (peak > 0) lastNonZeroMs = now;

    // ---- AI đang nói ----
    if (ai.isAiSpeaking()) {
        if (!wasSpeaking) {
            speakStartMs = now;
            echo = level;
            bargeCount = 0;
            ringCount = 0;
            awaitReply = false;
            userTalking = false;
#if AMADEUS_SEND_ONLY_SPEECH
            if (valveOpen) { ai.stopAudioStreaming(); valveOpen = false; }
#endif
        }
        bool barged = false;
#if BARGE_IN_ENABLE
        if ((now - speakStartMs) < BARGE_WARMUP_MS) {
            // 400 ms đầu: chỉ học mức vọng của loa, chưa cho phép nói chen
            echo = echo * 0.7f + level * 0.3f;
            bargeCount = 0;
        } else {
            float thr = echo * BARGE_FACTOR;
            if (thr < BARGE_MIN_LEVEL) thr = BARGE_MIN_LEVEL;
            if (level > thr) {
                bargeCount++;
                echo += (level - echo) * 0.02f;    // loa to dần thì mức vọng tăng rất chậm theo
            } else {
                bargeCount = 0;
                echo = echo * 0.9f + level * 0.1f; // học dần mức vọng của loa
            }
            if (bargeCount >= BARGE_FRAMES) barged = true;
        }
#endif
        if (barged) {
            ai.discardPlayback();

            if (!valveOpen) { ai.startAudioStreaming(); valveOpen = true; }

            // gửi phần đệm trước lúc nói chen, theo thứ tự cũ -> mới
            int start = (ringHead - ringCount + LIVE_PREROLL) % LIVE_PREROLL;
            for (int i = 0; i < ringCount; i++) {
                int idx = (start + i) % LIVE_PREROLL;
                ai.sendAudioChunkWait(ring + (size_t)idx * LIVE_CHUNK_BYTES, ringLen[idx]);
            }
            ringCount = 0;
            bargeCount = 0;
            ai.sendAudioChunk(buf, got);

            userTalking = true;
            lastVoiceMs = now;
            wasSpeaking = false;
            setState(AmadeusState::USER);
            return;
        }

        // Không gửi: chỉ lưu vào bộ đệm vòng
        memcpy(ring + (size_t)ringHead * LIVE_CHUNK_BYTES, buf, got);
        ringLen[ringHead] = got;
        ringHead = (ringHead + 1) % LIVE_PREROLL;
        if (ringCount < LIVE_PREROLL) ringCount++;

        wasSpeaking = true;
        setState(AmadeusState::TALK);
        return;
    }

    // ---- Nghe tự do ----
    if (wasSpeaking) {            // AI vừa nói xong: bỏ bộ đệm cũ (chứa tiếng vọng)
        wasSpeaking = false;
        ringCount = 0;
        bargeCount = 0;
    }

    // Phát hiện người nói
    float speechThr = noise * VAD_SPEECH_FACTOR;
    if (speechThr < VAD_SPEECH_MIN) speechThr = VAD_SPEECH_MIN;
    bool rawVoice = level > speechThr;
    if (rawVoice) voiceRun++; else if (!userTalking) voiceRun = 0;
    bool voice = rawVoice && (userTalking || voiceRun >= VAD_START_FRAMES);
    if (voice) {
        if (!userTalking) { talkStartMs = now; voicedMs = 0; }
        lastVoiceMs = now;
        userTalking = true;
        voicedMs += 32;
    } else if (rawVoice) {
        // chưa đủ số chunk liên tiếp: giữ vào bộ đệm vòng, chưa mở van
    } else {
        noise = noise * 0.98f + level * 0.02f;     // chỉ học nhiễu nền khi không có tiếng nói
        if (noise > 2000.0f) noise = 2000.0f;
    }

    if (state != AmadeusState::NOMIC) {            // không có mic (toàn số 0) thì không gửi gì
#if AMADEUS_SEND_ONLY_SPEECH
        if (voice && !valveOpen) {
            // Bắt đầu nói: mở van, gửi bộ đệm vòng (đầu câu) theo thứ tự cũ -> mới
            ai.startAudioStreaming();
            valveOpen = true;
            int start = (ringHead - ringCount + LIVE_PREROLL) % LIVE_PREROLL;
            for (int i = 0; i < ringCount; i++) {
                int idx = (start + i) % LIVE_PREROLL;
                ai.sendAudioChunkWait(ring + (size_t)idx * LIVE_CHUNK_BYTES, ringLen[idx]);
            }
            ringCount = 0;
        }
        if (valveOpen) {
            ai.sendAudioChunk(buf, got);
        } else {
            // Đang im lặng: chỉ lưu bộ đệm vòng, không gửi
            memcpy(ring + (size_t)ringHead * LIVE_CHUNK_BYTES, buf, got);
            ringLen[ringHead] = got;
            ringHead = (ringHead + 1) % LIVE_PREROLL;
            if (ringCount < LIVE_PREROLL) ringCount++;
        }
#else
        ai.sendAudioChunk(buf, got);   // gửi liên tục (kể cả lúc yên lặng)
#endif
    }

    if (userTalking && (now - lastVoiceMs) > VAD_HOLD_MS) {
        userTalking = false;
        voiceRun = 0;
        bool real = voicedMs >= VAD_MIN_VOICED_MS;
        awaitReply = real;                          // quá ngắn = nhiễu: không chờ trả lời
        awaitSince = now;
#if AMADEUS_SEND_ONLY_SPEECH
        if (valveOpen) { ai.stopAudioStreaming(); valveOpen = false; }   // gửi audioStreamEnd: server trả lời ngay
#endif
    }
    if (awaitReply && (now - awaitSince) > 12000) awaitReply = false;

    if (now - lastNonZeroMs > NO_MIC_MS) setState(AmadeusState::NOMIC);
    else if (userTalking) setState(AmadeusState::USER);
    else if (awaitReply) setState(AmadeusState::THINK);
    else setState(AmadeusState::LISTEN);

}
