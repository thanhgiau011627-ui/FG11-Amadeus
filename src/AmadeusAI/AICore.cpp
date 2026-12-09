#include "AICore.h"
#include "AIConfig.h"
#include "secrets.h"
#include "AITools.h"
#include "WibuGachaEx.h"

#include <time.h>
#include <errno.h>
#include "esp_random.h"
#include "esp_system.h"
#include "esp_heap_caps.h"

#include <ctype.h>
#include "AudioDevice.h"

extern "C" {
#include "lwip/tcp.h"
extern struct tcp_pcb *tcp_active_pcbs;   // khai báo riêng: header công khai không để lộ biến này
}

AICore::AICore() {
    apiKeyCache = "";
    isStreamingAudio = false;   // isStreamingAudio = "van mic" (đang cho phép gửi audio lên server)
}

void AICore::init(const char* apiKey) {
    apiKeyCache = String(apiKey);
    apiKeyCache.trim();
    AIConfig::get().begin();   // đọc cấu hình endpoint/setup từ NVS sớm (trước khi heap bị phân mảnh bởi TLS)
    Serial.println("[AI Core] Initialized successfully.");
}

unsigned char* custom_base64_decode(const char *in, size_t in_len, size_t *out_len) {
    if (mbedtls_base64_decode(NULL, 0, out_len, (const unsigned char*)in, in_len) != MBEDTLS_ERR_BASE64_BUFFER_TOO_SMALL) {
        return NULL;
    }
    unsigned char *out = (unsigned char*)malloc(*out_len);
    if (out == NULL) return NULL;

    if (mbedtls_base64_decode(out, *out_len, out_len, (const unsigned char*)in, in_len) != 0) {
        free(out);
        return NULL;
    }
    return out;
}

String pending_ai_response = "";
volatile bool has_new_ai_response = false;
volatile bool isLiveReady = false;          // CHỈ true sau khi nhận setupComplete
volatile bool live_turn_complete = false;   // AIChatManager::update() đọc cờ này để trả state về IDLE
static bool sessionStarted = false;

// ---- Trạng thái AI đang nói / nói chen (barge-in) ----
static volatile uint32_t aiSpeakUntil = 0;       // millis() tới khi còn coi là "AI đang nói"
static volatile uint8_t ai_voice_level = 0;   // mức giọng AI (đọc qua AICore::voiceLevel())
static volatile bool     playDiscard = false;    // true: bỏ qua audio server gửi tới (đã bị ngắt)
static volatile uint32_t playDiscardSince = 0;

// Gom chữ phiên âm của câu trả lời; chỉ Core 0 (task mạng) ghi biến này.
// Khi turnComplete (hoặc mất kết nối) thì chép sang pending_ai_response và bật cờ cho UI.
static String transcriptAccum = "";

// ---- Phụ đề trực tiếp: UI đọc được ngay từng đoạn chữ, không cần chờ turnComplete ----
// Seqlock: ai_caption_seq lẻ = đang ghi. Chỉ task mạng (Core 0) ghi, UI_Task (Core 1) đọc.
static volatile uint32_t ai_caption_seq = 0;
static char capBuf[AI_CAPTION_MAX];
static size_t capLen = 0;
static bool capFresh = true;   // true: đoạn chữ kế tiếp thuộc lượt trả lời mới -> xóa chữ cũ trước

static void captionAppend(const char* t) {
    size_t add = strlen(t);
    if (add == 0) return;
    if (add > AI_CAPTION_MAX - 1) {                       // đoạn quá dài: chỉ giữ phần cuối (cắt đúng ranh giới UTF-8)
        size_t skip = add - (AI_CAPTION_MAX - 1);
        while (t[skip] && ((uint8_t)t[skip] & 0xC0) == 0x80) skip++;
        t += skip;
        add = strlen(t);
    }
    ai_caption_seq = ai_caption_seq + 1;                  // lẻ: bắt đầu ghi
    __sync_synchronize();
    if (capFresh) { capLen = 0; capFresh = false; }
    if (capLen + add > AI_CAPTION_MAX - 1) {              // đầy: bỏ phần đầu cũ
        size_t drop = capLen + add - (AI_CAPTION_MAX - 1);
        while (drop < capLen && ((uint8_t)capBuf[drop] & 0xC0) == 0x80) drop++;
        if (drop >= capLen) capLen = 0;
        else { memmove(capBuf, capBuf + drop, capLen - drop); capLen -= drop; }
    }
    memcpy(capBuf + capLen, t, add);
    capLen += add;
    capBuf[capLen] = 0;
    __sync_synchronize();
    ai_caption_seq = ai_caption_seq + 1;                  // chẵn: ghi xong
}

bool AICore::readCaption(char *out, size_t outSize, uint32_t *seq) {
    if (!out || outSize == 0) return false;
    for (int tries = 0; tries < 4; tries++) {
        uint32_t s1 = ai_caption_seq;
        if (s1 & 1) continue;                             // đang ghi dở
        __sync_synchronize();
        size_t l = capLen;
        if (l > AI_CAPTION_MAX - 1) l = AI_CAPTION_MAX - 1;
        if (l > outSize - 1) l = outSize - 1;
        memcpy(out, capBuf, l);
        out[l] = 0;
        __sync_synchronize();
        if (s1 == ai_caption_seq) { if (seq) *seq = s1; return true; }
    }
    return false;
}

static void fakeCallFilter(const char* in, char* out, size_t outSz);   // định nghĩa sau khối ai_mood

static void transcriptAdd(const char* t) {
    if (!t || !*t) return;
    char clean[160];
    fakeCallFilter(t, clean, sizeof(clean));              // bắt "(set_expression mood=..)" mà model nói thành chữ
    if (!clean[0]) return;
    captionAppend(clean);                                 // hiện ngay lên màn hình
    if (transcriptAccum.length() < 1500) transcriptAccum += clean;
}
static void transcriptFlush() {
    capFresh = true;                                      // kết thúc một lượt: chữ kế tiếp là lượt mới
    if (transcriptAccum.length() == 0) return;
    pending_ai_response = transcriptAccum;   // gán trước, bật cờ sau
    transcriptAccum = String();
    has_new_ai_response = true;
}

// ==========================================
// WEBSOCKET GEMINI LIVE - CLIENT TỰ VIẾT, ĐỌC THEO LUỒNG (STREAMING)
// ==========================================

static WiFiClientSecure wsClient;
static SemaphoreHandle_t wsMux = NULL;
static volatile bool wsConnected = false;   // TLS + handshake xong
static bool wsEnabled = false;              // true từ beginAudioStreamSession tới closeSession
static uint32_t wsNextTry = 0;
static uint32_t wsLastAppSend = 0;            // lần cuối gửi tin nhắn ứng dụng (text frame) lên server
static int sessionRefs = 0;               // số màn hình đang dùng phiên
static uint32_t wsCloseAt = 0;            // !=0: đang chờ đóng thật (cho màn hình kế tiếp dùng lại phiên)

// Endpoint, đường dẫn, Origin, gói setup và chu kỳ keepalive lấy từ AIConfig (NVS/file/lệnh Serial), không cứng trong code.
static String wsApiKey;                    // API key từ AICore::init() (cấu hình có thể ghi đè bằng "api_key")
static uint32_t wsCfgVersion = 0;          // phiên bản cấu hình đã dùng cho kết nối hiện tại

// Kết quả tool call / lượt trả lời cho UI. Task mạng (Core 0) CHỈ ghi; UI đọc qua các hàm AICore::mood()/screenRequest()/...
static volatile int ai_mood = 0;
static volatile uint32_t ai_mood_ms = 0;
static volatile int ai_screen_req = 0;
static volatile uint32_t ai_turn_seq = 0;
static volatile uint32_t ai_screen_req_turn = 0;
static volatile int ai_persona_pending = -1;   // set_persona: vai muốn đổi, áp dụng khi hết lượt trả lời (đổi ngay sẽ cắt ngang lời tạm biệt)
static volatile uint32_t ai_tool_seq = 0;        // tăng mỗi khi một tool (KHÔNG phải set_expression) vừa chạy xong: UI nháy một mắt

// ---- Chế độ NGHE NỀN (do UIManager mở ở một số màn hình): Gemini im lặng, loa tắt, chỉ gọi open_screen(amadeus) khi nghe đúng key ----
static volatile bool listenMode = false;
static char listenKey[48] = {0};

// Model đôi khi "đọc" lời gọi hàm thành chữ: "(set_expression mood=angry)". Bắt lấy, áp biểu cảm, bỏ khỏi phụ đề.
static bool fakeOpen = false;            // đang trong dấu ngoặc "(set_expression ..." chưa đóng (chữ bị cắt thành nhiều đoạn)
static char fakeBuf[48];
static size_t fakeLen = 0;
static void fakeApply() {
    fakeBuf[fakeLen] = 0;
    const char *p = strstr(fakeBuf, "mood=");
    if (p) {
        p += 5;
        char name[16];
        size_t n = 0;
        while (*p && n < sizeof(name) - 1 && ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))) name[n++] = (char)tolower((unsigned char)*p++);
        name[n] = 0;
        if (n) {
            ai_mood = aiMoodIndex(name);
            ai_mood_ms = millis();
        }
    }
    fakeLen = 0;
    fakeOpen = false;
}
static void fakeCallFilter(const char* in, char* out, size_t outSz) {
    size_t o = 0;
    for (const char* p = in; *p && o < outSz - 1; p++) {
        if (fakeOpen) {
            if (fakeLen < sizeof(fakeBuf) - 1) fakeBuf[fakeLen++] = *p;
            if (*p == ')') fakeApply();
            continue;
        }
        if (*p == '(' && strncmp(p + 1, "set_expression", 14) == 0) { fakeOpen = true; fakeLen = 0; fakeBuf[fakeLen++] = '('; continue; }
        out[o++] = *p;
    }
    out[o] = 0;
}

static bool wsLock(uint32_t ms) {
    if (!wsMux) return false;
    return xSemaphoreTake(wsMux, pdMS_TO_TICKS(ms)) == pdTRUE;
}
static void wsUnlock() { xSemaphoreGive(wsMux); }

// Phát PCM 24 kHz mono ra loa. Chỉ gọi khi ĐANG giữ khóa WS (trong lúc xử lý frame).
// Nhả khóa trong lúc phát (loa chặn vài chục ms mỗi lần) để luồng gửi mic vẫn gửi được khi người dùng
// nói chen. Trong lúc nhả khóa không đụng vào socket nên an toàn.
static void aqDrain(int maxN);
static void sessionTeardown();
static void livePlay(const uint8_t* pcm, size_t len) {
    if (listenMode) return;                  // nghe nền: không phát tiếng
    if (sessionRefs <= 0) return;            // đang giữ phiên chờ màn hình kế tiếp: không phát tiếng
    if (playDiscard) {
        if ((uint32_t)(millis() - playDiscardSince) > 2500) playDiscard = false;   // chống kẹt cờ
        else return;
    }
    if (!pcm || len < 2) return;

    size_t smp = len / 2;
    int peak = 0;
    for (size_t i = 0; i < smp; i += 2) {
        int v = (int16_t)(pcm[2 * i] | (pcm[2 * i + 1] << 8));
        if (v < 0) v = -v;
        if (v > peak) peak = v;
    }
    int apct = (peak > 200) ? (int)((peak - 200) * 100 / 14000) : 0;
    if (apct > 100) apct = 100;
    if (apct >= ai_voice_level) ai_voice_level = (uint8_t)apct;
    else ai_voice_level = (uint8_t)((ai_voice_level * 7) / 10);

    aiSpeakUntil = millis() + 450;
    wsUnlock();
    // Phát từng lát ~20 ms (960 byte) và xả hàng đợi mic giữa các lát: trước đây một gói audio dài làm task poll
    // đứng ~1 s nên mic không được gửi và nói chen không có tác dụng. Cùng một task nên ghi TLS vẫn an toàn.
    {
        const size_t SLICE = 960;
        size_t total = len & ~(size_t)1, off = 0;
        while (off < total) {
            if (playDiscard) break;          // nói chen cục bộ: bỏ phần còn lại ngay
            size_t n = total - off < SLICE ? total - off : SLICE;
            AudioDevice::getInstance().writeSpeakerAudio24kMono(pcm + off, n);
            off += n;
            if (wsConnected && isLiveReady) aqDrain(2);
        }
    }
    xSemaphoreTake(wsMux, portMAX_DELAY);
    if (playDiscard) aiSpeakUntil = 0;   // bị ngắt đúng lúc đang phát
}

static void aqReset();   // định nghĩa ở phần hàng đợi audio phía dưới

// Gọi khi đang giữ khóa
static void wsDrop(const char* why) {
    transcriptFlush();                   // không để mất phần chữ đã nhận dở
    aiSpeakUntil = 0;
    playDiscard = false;
    wsClient.stop();
    wsConnected = false;
    isLiveReady = false;
    aqReset();                           // bỏ audio cũ còn xếp hàng
    live_turn_complete = true;           // để AIChatManager về IDLE
    wsNextTry = millis() + 2000;         // tự kết nối lại sau 2 giây
    Serial.printf("[AICore WS] Disconnected (%s)\n", why);
}

static bool wsReadExact(uint8_t* buf, size_t n, uint32_t timeoutMs) {
    size_t got = 0;
    uint32_t t0 = millis();
    while (got < n) {
        int avail = wsClient.available();
        if (avail > 0) {
            size_t want = n - got;
            if ((size_t)avail < want) want = (size_t)avail;
            int r = wsClient.read(buf + got, want);
            if (r > 0) { got += (size_t)r; t0 = millis(); continue; }
        }
        if (!wsClient.connected() && wsClient.available() <= 0) return false;
        if (millis() - t0 > timeoutMs) return false;
        vTaskDelay(1);
    }
    return true;
}

// Chỗ trống còn lại trong bộ đệm gửi TCP tới cổng 443 (byte). Đọc thô, không khóa tcpip (chỉ để quyết định có gọi write hay không).
// Trả UINT32_MAX nếu không tìm thấy kết nối ESTABLISHED.
static uint32_t tcpSendRoom() {
    for (struct tcp_pcb* pcb = tcp_active_pcbs; pcb != NULL; pcb = pcb->next) {
        if (pcb->remote_port == 443 && pcb->state == ESTABLISHED) return (uint32_t)pcb->snd_buf;
    }
    return 0xFFFFFFFFu;
}

// Ghi hết buffer, chịu được ghi một phần / tạm thời 0 byte (TCP đầy). Chỉ coi là lỗi khi kết nối chết hoặc quá 1.5 s.
// KHÔNG gọi write() khi bộ đệm TCP đã gần đầy: write TLS bị chặn tới 30 s (socket timeout của thư viện) nếu bên kia ngừng ACK,
// treo cả task poll. Chờ tối đa 1.5 s rồi báo lỗi để kết nối lại nhanh.
static bool wsWriteAll(const uint8_t* p, size_t n) {
    uint32_t t0 = millis();
    while (n > 0) {
        if (tcpSendRoom() < (uint32_t)n + 80) {          // 80: chừa phần đệm bản ghi TLS (header + tag)
            if (!wsClient.connected() || millis() - t0 > 1500) {
                return false;
            }
            vTaskDelay(2);
            continue;
        }
        size_t w = wsClient.write(p, n);
        if (w > 0) { p += w; n -= w; t0 = millis(); continue; }
        if (!wsClient.connected() || millis() - t0 > 1500) return false;
        vTaskDelay(2);
    }
    return true;
}

// Gửi 1 frame (client phải mask). Gọi khi đang giữ khóa.
static bool wsSendFrameLocked(uint8_t opcode, const uint8_t* data, size_t len) {
    static uint8_t tx[1024];
    uint8_t mask[4];
    esp_fill_random(mask, 4);

    size_t h = 0;
    tx[h++] = 0x80 | opcode;
    if (len < 126) {
        tx[h++] = 0x80 | (uint8_t)len;
    } else if (len < 65536) {
        tx[h++] = 0x80 | 126;
        tx[h++] = (uint8_t)(len >> 8);
        tx[h++] = (uint8_t)(len & 0xFF);
    } else {
        tx[h++] = 0x80 | 127;
        for (int i = 7; i >= 0; i--) tx[h++] = (uint8_t)(((uint64_t)len >> (8 * i)) & 0xFF);
    }
    memcpy(tx + h, mask, 4);
    h += 4;

    size_t first = len;
    if (first > sizeof(tx) - h) first = sizeof(tx) - h;
    for (size_t i = 0; i < first; i++) tx[h + i] = data[i] ^ mask[i & 3];
    if (!wsWriteAll(tx, h + first)) return false;

    size_t off = first;
    while (off < len) {
        size_t n = len - off;
        if (n > sizeof(tx)) n = sizeof(tx);
        for (size_t i = 0; i < n; i++) tx[i] = data[off + i] ^ mask[(off + i) & 3];
        if (!wsWriteAll(tx, n)) return false;
        off += n;
    }
    if (opcode == 0x1) wsLastAppSend = millis();
    return true;
}

static bool wsSendFrame(uint8_t opcode, const uint8_t* data, size_t len, uint32_t lockMs) {
    if (!wsConnected) return false;
    if (!wsLock(lockMs)) return false;
    bool ok = wsConnected && wsSendFrameLocked(opcode, data, len);
    if (!ok && wsConnected) {
        char eb[100] = {0};
        int ec = wsClient.lastError(eb, sizeof(eb));
        Serial.printf("[AICore WS] send fail TLS=%d (%s)\n", ec, eb);
        wsDrop("send failed");
    }
    wsUnlock();
    return ok;
}

// Gói setup cho chế độ NGHE NỀN: nhỏ gọn, chỉ có tool open_screen(amadeus) và prompt "người nghe im lặng" chứa key.
// Tên model lấy từ gói setup đang dùng (khỏi parse cả gói, đỡ tốn heap). Trả "" nếu lỗi -> dùng gói thường.
static String buildListenSetup(const String& frame) {
    String model;
    int i = frame.indexOf("\"model\"");
    if (i >= 0) {
        int a = frame.indexOf('"', frame.indexOf(':', i) + 1);
        int b = a >= 0 ? frame.indexOf('"', a + 1) : -1;
        if (a >= 0 && b > a) model = frame.substring(a + 1, b);
    }
#ifdef AMADEUS_MODEL
    if (model.length() == 0) model = AMADEUS_MODEL;
#endif
    if (model.length() == 0) return String();

    char prompt[512];
    snprintf(prompt, sizeof(prompt),
        "You are a silent voice-command listener, not a conversation partner. NEVER speak and never write any text. "
        "The only thing you do: if the user says the phrase \"%s\" (accept close pronunciations, accents and transcription variants of it), "
        "immediately call open_screen with screen=amadeus. Ignore everything else and do nothing.", listenKey);

    DynamicJsonDocument d(1536);
    JsonObject su = d.createNestedObject("setup");
    su["model"] = model;
    su.createNestedObject("generationConfig").createNestedArray("responseModalities").add("AUDIO");
    su.createNestedObject("inputAudioTranscription");
    su.createNestedObject("systemInstruction").createNestedArray("parts").createNestedObject()["text"] = prompt;
    JsonObject fd = su.createNestedArray("tools").createNestedObject().createNestedArray("functionDeclarations").createNestedObject();
    fd["name"] = "open_screen";
    fd["description"] = "Open a screen of the device.";
    JsonObject par = fd.createNestedObject("parameters");
    par["type"] = "OBJECT";
    JsonObject sc = par.createNestedObject("properties").createNestedObject("screen");
    sc["type"] = "STRING";
    sc.createNestedArray("enum").add("amadeus");
    par.createNestedArray("required").add("screen");
    if (d.overflowed()) return String();
    String out;
    serializeJson(d, out);
    return out;
}

// Kết nối TLS + handshake + gửi setup. Gọi khi đang giữ khóa.
static bool wsConnectLocked() {
    vTaskDelay(pdMS_TO_TICKS(150));                 // chờ task SmartHome tự hủy xong
    wsClient.setInsecure();
    wsClient.setNoDelay(true);
    wsClient.setHandshakeTimeout(10);   // giây: tránh kẹt lâu ở "Connecting..." khi heap phân mảnh
    wsClient.setTimeout(6);   // giây: PHẢI đặt TRƯỚC connect() mới có tác dụng; ghi TLS kẹt thì bỏ sau 6 giây (mặc định 30)
    AIConfig &cfg = AIConfig::get();
    String cfgHost = cfg.host();
    uint16_t cfgPort = cfg.port();
    String wsPath = cfg.buildPath(wsApiKey);
    wsCfgVersion = cfg.version();
    if (!wsClient.connect(cfgHost.c_str(), cfgPort)) {
        char eb[100] = {0};
        int ec = wsClient.lastError(eb, sizeof(eb));
        Serial.printf("[AICore WS] connect loi TLS=%d (%s) wifi=%d\n", ec, eb, (int)WiFi.status());
        Serial.printf("[AICore] connect fail: heap=%u maxAlloc=%u min=%u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
        return false;
    }

    uint8_t keyRaw[16];
    esp_fill_random(keyRaw, sizeof(keyRaw));
    char key[40];
    size_t olen = 0;
    mbedtls_base64_encode((unsigned char*)key, sizeof(key) - 1, &olen, keyRaw, sizeof(keyRaw));
    key[olen] = 0;

    String req = "GET " + wsPath + " HTTP/1.1\r\n";
    req += "Host: " + cfgHost + ":" + String(cfgPort) + "\r\n";
    req += "Connection: Upgrade\r\n";
    req += "Upgrade: websocket\r\n";
    req += "Sec-WebSocket-Version: 13\r\n";
    req += "Sec-WebSocket-Key: " + String(key) + "\r\n";
    req += "Origin: " + cfg.origin() + "\r\n";
    req += "User-Agent: arduino-WebSocket-Client\r\n\r\n";
    wsClient.print(req);

    // Đọc từng byte tới hết header để không nuốt nhầm frame đầu tiên
    String resp;
    uint32_t t0 = millis();
    while (millis() - t0 < 8000) {
        if (wsClient.available() > 0) {
            int c = wsClient.read();
            if (c < 0) continue;
            resp += (char)c;
            if (resp.endsWith("\r\n\r\n")) break;
            if (resp.length() > 1500) break;
        } else {
            if (!wsClient.connected()) break;
            vTaskDelay(1);
        }
    }
    if (!resp.startsWith("HTTP/1.1 101")) {
        int eol = resp.indexOf('\r');
        String first = eol > 0 ? resp.substring(0, eol) : resp.substring(0, 60);
        Serial.print("[AICore WS] Handshake lỗi: "); Serial.println(first);
        wsClient.stop();
        return false;
    }

    wsConnected = true;
    isLiveReady = false;
    String setupFrame = cfg.setupFrame();
    if (listenMode) {
        String lf = buildListenSetup(setupFrame);
        if (lf.length()) setupFrame = lf;
        else Serial.println("[AICore WS] Không dựng được gói setup nghe nền, dùng gói thường");
    }
    if (!wsSendFrameLocked(0x1, (const uint8_t*)setupFrame.c_str(), setupFrame.length())) {
        wsDrop("setup send failed");
        return false;
    }
    return true;
}

// --------- Message nhỏ (<= 2047 byte): đệm cả message rồi parse bằng ArduinoJson ---------
static char msgBuf[2048];

static void handleLiveMessage(char* payload, size_t length) {
    StaticJsonDocument<512> filter;
    filter["setupComplete"] = true;
    filter["toolCall"]["functionCalls"][0]["id"] = true;
    filter["toolCall"]["functionCalls"][0]["name"] = true;
    filter["toolCall"]["functionCalls"][0]["args"]["mood"] = true;
    filter["toolCall"]["functionCalls"][0]["args"]["screen"] = true;
    filter["toolCall"]["functionCalls"][0]["args"]["action"] = true;
    filter["toolCall"]["functionCalls"][0]["args"]["amount"] = true;
    filter["toolCall"]["functionCalls"][0]["args"]["name"] = true;
    filter["serverContent"]["outputTranscription"]["text"] = true;
    filter["serverContent"]["inputTranscription"]["text"] = true;
    filter["serverContent"]["interrupted"] = true;
    filter["serverContent"]["turnComplete"] = true;
    filter["serverContent"]["modelTurn"]["parts"][0]["inlineData"]["data"] = true;

    DynamicJsonDocument doc(1536);
    DeserializationError err = deserializeJson(doc, payload, length, DeserializationOption::Filter(filter));
    if (err) {
        Serial.printf("[AICore WS] JSON parse lỗi (%s), len=%u\n", err.c_str(), (unsigned)length);
        return;
    }

    if (doc.containsKey("setupComplete")) {
        isLiveReady = true;
    }

    // AI gọi hàm đổi biểu cảm: ghi lại rồi PHẢI trả toolResponse, nếu không model đứng chờ
    JsonArray calls = doc["toolCall"]["functionCalls"];
    for (JsonObject fc : calls) {
        const char* name = fc["name"] | "";
        const char* id = fc["id"] | "";
        // Kết quả THẬT trả cho model (JSON gọn, chuỗi hằng nên không cần escape)
        char result[160] = "{\"result\":\"ok\"}";
        if (strcmp(name, "set_expression") == 0) {
            const char* mood = fc["args"]["mood"] | "calm";
            ai_mood = aiMoodIndex(mood);
            ai_mood_ms = millis();
        } else if (strcmp(name, "open_screen") == 0) {
            const char* scr = fc["args"]["screen"] | "";
            int req = aiScreenReqFromName(scr);
            ai_screen_req_turn = ai_turn_seq;
            ai_screen_req = req;
            if (req == 0) snprintf(result, sizeof(result), "{\"error\":\"unknown_screen\"}");
        } else if (strcmp(name, "give_tokens") == 0) {
            // Tặng tokens gacha: tối đa WIBU_AI_TOKENS_MAX mỗi lần, một lần mỗi lượt trả lời. Chỉ đưa vào hàng đợi (UI_Task áp dụng).
            static uint32_t lastGiveTurn = 0xFFFFFFFFu;
            int amount = fc["args"]["amount"] | 0;
            if (amount < 1) {
                snprintf(result, sizeof(result), "{\"error\":\"invalid_amount\"}");
            } else if (lastGiveTurn == (uint32_t)ai_turn_seq) {
                snprintf(result, sizeof(result), "{\"error\":\"already_given_this_turn\"}");
            } else {
                if (amount > WIBU_AI_TOKENS_MAX) amount = WIBU_AI_TOKENS_MAX;
                lastGiveTurn = (uint32_t)ai_turn_seq;
                WibuGachaEx::postTokens(amount);
                snprintf(result, sizeof(result), "{\"result\":\"ok\",\"given\":%d}", amount);
            }
        } else if (strcmp(name, "set_persona") == 0) {
            int pi = Persona::indexOf(fc["args"]["name"] | "");
            if (pi < 0) {
                snprintf(result, sizeof(result), "{\"error\":\"unknown_character\"}");
            } else if (pi == Persona::current()) {
                snprintf(result, sizeof(result), "{\"result\":\"already_connected\"}");
            } else {
                ai_persona_pending = pi;
                snprintf(result, sizeof(result), "{\"result\":\"ok\",\"note\":\"switching after this reply; say a very short goodbye\"}");
            }
        } else if (strcmp(name, "tv_control") == 0) {
            // Không chặn AI_WS_Task: TvCtrlerEx chạy ở task nền riêng (tìm TV, ghép đôi, gửi lệnh)
            TvCtrlerEx &tv = TvCtrlerEx::getInstance();
            TvAction ta = TvCtrlerEx::actionFromName(fc["args"]["action"] | "");
            const char *prev = TvCtrlerEx::resultName(tv.lastResult());   // kết quả lệnh TRƯỚC, đọc trước khi request() ghi đè
            if (ta == TvAction::NONE) {
                snprintf(result, sizeof(result), "{\"error\":\"unknown_action\"}");
            } else if (tv.request(ta)) {
                // Lệnh chạy nền, có thể mất tới ~45 s nếu TV phải bật: báo "started" chứ không khẳng định đã xong
                snprintf(result, sizeof(result),
                         "{\"result\":\"started\",\"note\":\"running in background, may take up to 45 seconds; do not repeat\",\"previous\":\"%s\"}", prev);
            } else if (tv.busy()) {
                snprintf(result, sizeof(result), "{\"result\":\"busy\",\"note\":\"previous TV command still running\"}");
            } else {
                snprintf(result, sizeof(result), "{\"error\":\"tv_unavailable\",\"note\":\"no wifi or task start failed\"}");
            }
        }
        if (strcmp(name, "set_expression") != 0) ai_tool_seq = ai_tool_seq + 1;
        char resp[384];
        int rn = snprintf(resp, sizeof(resp),
            "{\"toolResponse\":{\"functionResponses\":[{\"id\":\"%s\",\"name\":\"%s\",\"response\":%s}]}}",
            id, name, result);
        if (rn > 0 && rn < (int)sizeof(resp)) wsSendFrameLocked(0x1, (const uint8_t*)resp, (size_t)rn);
    }

    JsonObject sc = doc["serverContent"];
    if (sc.isNull()) return;


    const char* tr = sc["outputTranscription"]["text"];
    if (tr) {
        transcriptAdd(tr);
    }

    if (sc["interrupted"] | false) {
        playDiscard = false;                    // audio cũ đã hết, câu trả lời mới được phép phát
        aiSpeakUntil = 0;
        AudioDevice::getInstance().flushSpeaker();
        transcriptFlush();
    }

    JsonArray parts = sc["modelTurn"]["parts"];
    for (JsonObject part : parts) {
        const char* b64 = part["inlineData"]["data"];
        if (!b64) continue;
        size_t decodedLen = 0;
        unsigned char* pcm = custom_base64_decode(b64, strlen(b64), &decodedLen);
        if (pcm && decodedLen > 1) livePlay(pcm, decodedLen);
        if (pcm) free(pcm);
    }

    if (sc["turnComplete"] | false) {
        transcriptFlush();
        ai_turn_seq+=1;
        if (!playDiscard) aiSpeakUntil = millis() + 350;   // đuôi âm thanh còn trong bộ đệm loa
        playDiscard = false;
        live_turn_complete = true;
        if (ai_persona_pending >= 0) {                    // đổi vai sau khi AI nói xong: AIConfig tăng version -> poll kế tiếp nối lại phiên
            int pi = ai_persona_pending;
            ai_persona_pending = -1;
            Persona::apply(pi);
        }
    }
}

// --------- Message lớn (audio): quét theo luồng, giải mã base64 và phát loa ngay ---------
enum StState { ST_SEARCH, ST_AFTER_KEY, ST_B64 };
static StState st = ST_SEARCH;
static uint8_t win[6];          // cửa sổ trượt để nhận ra  "data"
static bool esc = false;
static uint8_t b64q[4];
static uint8_t b64n = 0;
static uint8_t pcmBuf[512];     // 256 mẫu 16-bit
static size_t pcmLen = 0;
static char tail[640];          // phần đuôi message (sau audio) để đọc transcription/turnComplete
static size_t tailLen = 0;
static bool seenData = false;

static inline int b64val(uint8_t c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static void pcmFlush() {
    size_t n = pcmLen & ~(size_t)1;
    if (n) livePlay(pcmBuf, n);
    pcmLen = 0;
}
static inline void pcmPush(uint8_t b) {
    pcmBuf[pcmLen++] = b;
    if (pcmLen == sizeof(pcmBuf)) pcmFlush();
}

static void b64Add(uint8_t c) {
    if (c == '=') {                      // padding: chốt nhóm hiện tại
        if (b64n == 2) {
            pcmPush((uint8_t)((b64q[0] << 2) | (b64q[1] >> 4)));
        } else if (b64n == 3) {
            pcmPush((uint8_t)((b64q[0] << 2) | (b64q[1] >> 4)));
            pcmPush((uint8_t)((b64q[1] << 4) | (b64q[2] >> 2)));
        }
        b64n = 0;
        return;
    }
    int v = b64val(c);
    if (v < 0) return;
    b64q[b64n++] = (uint8_t)v;
    if (b64n == 4) {
        pcmPush((uint8_t)((b64q[0] << 2) | (b64q[1] >> 4)));
        pcmPush((uint8_t)((b64q[1] << 4) | (b64q[2] >> 2)));
        pcmPush((uint8_t)((b64q[2] << 6) | b64q[3]));
        b64n = 0;
    }
}

static void b64Finish() {               // base64 không padding
    if (b64n == 2) {
        pcmPush((uint8_t)((b64q[0] << 2) | (b64q[1] >> 4)));
    } else if (b64n == 3) {
        pcmPush((uint8_t)((b64q[0] << 2) | (b64q[1] >> 4)));
        pcmPush((uint8_t)((b64q[1] << 4) | (b64q[2] >> 2)));
    }
    b64n = 0;
    pcmFlush();
}

static void streamBegin() {
    st = ST_SEARCH;
    memset(win, 0, sizeof(win));
    esc = false;
    b64n = 0;
    pcmLen = 0;
    tailLen = 0;
    seenData = false;
}

static void streamFeed(const uint8_t* data, size_t n) {
    for (size_t i = 0; i < n; i++) {
        uint8_t c = data[i];
        switch (st) {
            case ST_SEARCH:
                memmove(win, win + 1, 5);
                win[5] = c;
                if (memcmp(win, "\"data\"", 6) == 0) {
                    st = ST_AFTER_KEY;
                } else if (seenData && tailLen < sizeof(tail) - 1) {
                    tail[tailLen++] = (char)c;
                }
                break;

            case ST_AFTER_KEY:   // bỏ khoảng trắng và dấu ':' (server gửi JSON dạng "data": "...")
                if (c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == ':') break;
                if (c == '"') {
                    st = ST_B64;
                    b64n = 0;
                    esc = false;
                } else {
                    st = ST_SEARCH;
                    memset(win, 0, sizeof(win));
                }
                break;

            case ST_B64:
                if (esc) {
                    esc = false;
                    if (c == '/') b64Add('/');
                    break;
                }
                if (c == '\\') { esc = true; break; }
                if (c == '"') {
                    b64Finish();
                    seenData = true;
                    st = ST_SEARCH;
                    memset(win, 0, sizeof(win));
                    break;
                }
                b64Add(c);
                break;
        }
    }
}

// Tìm giá trị chuỗi sau khóa, vd key = "\"text\"" (chịu được khoảng trắng quanh dấu ':')
static bool jsonStringAfter(const char* buf, const char* key, char* out, size_t outSz) {
    const char* p = strstr(buf, key);
    if (!p) return false;
    p += strlen(key);
    while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t' || *p == ':') p++;
    if (*p != '"') return false;
    p++;
    size_t o = 0;
    while (*p && *p != '"' && o < outSz - 1) {
        if (*p == '\\' && p[1]) p++;
        out[o++] = *p++;
    }
    out[o] = 0;
    return true;
}

static bool jsonTrueAfter(const char* buf, const char* key) {
    const char* p = strstr(buf, key);
    if (!p) return false;
    p += strlen(key);
    while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t' || *p == ':') p++;
    return strncmp(p, "true", 4) == 0;
}

static void streamEnd() {
    if (st == ST_B64) {          // message kết thúc giữa chừng trong chuỗi audio
        b64Finish();
        st = ST_SEARCH;
    }
    tail[tailLen] = 0;

    char text[160];
    if (jsonStringAfter(tail, "\"text\"", text, sizeof(text))) {
        transcriptAdd(text);
    }
    if (jsonTrueAfter(tail, "\"interrupted\"")) {
    }
    if (jsonTrueAfter(tail, "\"turnComplete\"")) {
        transcriptFlush();
        ai_turn_seq+=1;
        if (!playDiscard) aiSpeakUntil = millis() + 350;
        playDiscard = false;
        live_turn_complete = true;
    }
}

// Đọc và xử lý đúng 1 frame. Gọi khi đang giữ khóa. Trả false nếu lỗi đọc.
static bool wsProcessOneFrameLocked() {
    static uint8_t rx[1024];
    static bool bufMode = false;

    uint8_t h2[2];
    if (!wsReadExact(h2, 2, 5000)) return false;
    bool fin = (h2[0] & 0x80) != 0;
    uint8_t op = h2[0] & 0x0F;
    bool masked = (h2[1] & 0x80) != 0;
    uint64_t plen = h2[1] & 0x7F;
    if (plen == 126) {
        uint8_t e[2];
        if (!wsReadExact(e, 2, 5000)) return false;
        plen = ((uint32_t)e[0] << 8) | e[1];
    } else if (plen == 127) {
        uint8_t e[8];
        if (!wsReadExact(e, 8, 5000)) return false;
        plen = 0;
        for (int i = 0; i < 8; i++) plen = (plen << 8) | e[i];
    }
    uint8_t mask[4] = {0, 0, 0, 0};
    if (masked && !wsReadExact(mask, 4, 5000)) return false;

    // --- Frame điều khiển: close / ping / pong ---
    if (op >= 0x8) {
        if (plen > 125) return false;
        uint8_t cp[125];
        size_t n = (size_t)plen;
        if (n && !wsReadExact(cp, n, 5000)) return false;
        if (masked) for (size_t i = 0; i < n; i++) cp[i] ^= mask[i & 3];

        if (op == 0x8) {
            unsigned code = n >= 2 ? (((unsigned)cp[0] << 8) | cp[1]) : 1005;
            Serial.printf("[AICore WS] Server gửi close: code=%u reason=%.*s\n",
                          code, n > 2 ? (int)(n - 2) : 0, n > 2 ? (const char*)(cp + 2) : "");
            wsSendFrameLocked(0x8, cp, n >= 2 ? 2 : 0);
            wsDrop("server close");
        } else if (op == 0x9) {
            wsSendFrameLocked(0xA, cp, n);     // trả pong
        }
        return true;
    }

    // --- Frame dữ liệu (text/binary/continuation) ---
    if (op != 0) {   // bắt đầu message mới
        if (fin && plen <= sizeof(msgBuf) - 1) {
            bufMode = true;
        } else {
            bufMode = false;
            streamBegin();
        }
    }

    if (bufMode) {
        size_t n = (size_t)plen;
        if (n && !wsReadExact((uint8_t*)msgBuf, n, 5000)) return false;
        if (masked) for (size_t i = 0; i < n; i++) msgBuf[i] ^= mask[i & 3];
        msgBuf[n] = 0;
        handleLiveMessage(msgBuf, n);
        return true;
    }

    uint64_t remaining = plen;
    size_t off = 0;
    while (remaining > 0) {
        size_t n = remaining > sizeof(rx) ? sizeof(rx) : (size_t)remaining;
        if (!wsReadExact(rx, n, 5000)) return false;
        if (masked) for (size_t i = 0; i < n; i++) rx[i] ^= mask[(off + i) & 3];
        streamFeed(rx, n);
        remaining -= n;
        off += n;
    }
    if (fin) streamEnd();
    return true;
}

// ==========================================
// API công khai của AICore
// ==========================================

// Phải được gọi liên tục từ ĐÚNG MỘT task/loop (thay cho webSocket.loop() cũ)
// Khoảng gửi keepalive khi không có audio/text (server đóng phiên sau ~120 s im lặng)

static void aqDrain(int maxN);

void AICore::pollWebSocket() {
    if (!wsEnabled || !wsMux) return;

    // Đang giữ phiên 2 s sau khi rời màn hình (cho màn kế tiếp dùng lại): hết hạn / rớt mạng / có người dùng lại
    if (wsCloseAt) {
        if (sessionRefs > 0) wsCloseAt = 0;
        else if (!wsConnected || (int32_t)(millis() - wsCloseAt) >= 0) {
            wsCloseAt = 0;
            sessionTeardown();
            return;
        }
    }

    if (!wsConnected) {
        isStreamingAudio = false;   // mất kết nối: đóng van mic, manager sẽ mở lại khi có tiếng nói
        if ((int32_t)(millis() - wsNextTry) < 0) return;
        if (!wsLock(200)) return;
        Serial.println("[AICore WS] Connecting...");
        if (!wsConnectLocked()) {
            wsClient.stop();
            wsNextTry = millis() + 5000;
            Serial.println("[AICore WS] Kết nối thất bại, thử lại sau 5 giây.");
        }
        wsUnlock();
        return;
    }

    aqDrain(6);   // đẩy audio mic đang chờ (ghi TLS luôn nằm trong task poll)

    // Server Gemini Live đóng phiên (mã 1008 "client inactivity") sau ~2 phút nếu client không gửi gì.
    // Ping WS không tính. Khi không có audio/text thì gửi 1 đoạn im lặng 20 ms để giữ phiên.
    {
        if (isLiveReady && (millis() - wsLastAppSend) > AIConfig::get().keepaliveMs()) {
            wsLastAppSend = millis();                 // đặt trước: lỗi cũng không lặp lại liên tục
            static const uint8_t sil[320] = {0};      // 160 mẫu 16-bit = 10 ms ở 16 kHz
            static unsigned char enc[((sizeof(sil) + 2) / 3) * 4 + 4];
            static char json[sizeof(enc) + 96];
            size_t olen = 0;
            if (mbedtls_base64_encode(enc, sizeof(enc) - 1, &olen, sil, sizeof(sil)) == 0) {
                enc[olen] = 0;
                int jl = snprintf(json, sizeof(json),
                    "{\"realtimeInput\":{\"audio\":{\"data\":\"%s\",\"mimeType\":\"audio/pcm;rate=16000\"}}}", (char*)enc);
                if (jl > 0) wsSendFrame(0x1, (const uint8_t*)json, (size_t)jl, 20);
            }
        }
    }

    // Giữ kết nối sống + phát hiện sớm kết nối "chết ngầm": ping mỗi 3 giây
    {
        static uint32_t lastPing = 0;
        if (isLiveReady && millis() - lastPing > 3000) {
            lastPing = millis();
            if (!wsSendFrame(0x9, NULL, 0, 20)) Serial.println("[AICore WS] ping fail");
        }
    }
    // Khóa theo TỪNG frame (không giữ qua nhiều frame) để luồng gửi mic chen vào được
    for (int frames = 0; frames < 8; frames++) {
        if (!wsLock(5)) return;   // đang có bên gửi giữ khóa
        if (wsConnected && AIConfig::get().version() != wsCfgVersion) {
            Serial.println("[AICore WS] Cấu hình đổi, ngắt để nối lại bằng cấu hình mới");
            wsDrop("config changed");
            wsUnlock();
            return;
        }
        bool more = wsConnected && wsClient.available() > 0;
        if (more) {
            if (!wsProcessOneFrameLocked()) {
                if (wsConnected) {
                    char eb[100] = {0};
                    int ec = wsClient.lastError(eb, sizeof(eb));
                    Serial.printf("[AICore WS] read fail TLS=%d (%s)\n", ec, eb);
                    wsDrop("read error/timeout");
                }
                wsUnlock();
                return;
            }
        } else if (wsConnected && !wsClient.connected() && wsClient.available() <= 0) {
            wsDrop("connection lost");
        }
        wsUnlock();
        if (!more) return;
        vTaskDelay(1);   // nhường khóa cho bên gửi
    }
}

void AICore::beginAudioStreamSession() {
    sessionRefs++;
    bool pendingClose = wsCloseAt != 0;
    wsCloseAt = 0;   // huỷ yêu cầu đóng đang chờ: dùng lại phiên Gemini đang giữ
    if (pendingClose && listenMode) sessionTeardown();   // phiên nghe nền cần gói setup riêng: không dùng lại phiên cũ
    Serial.printf("[AICore] begin session: heap=%u maxAlloc=%u min=%u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
    if (sessionStarted) return;

    AIConfig::get().begin();
    if (!AIConfig::get().keyAvailable(apiKeyCache)) {
        Serial.println("[AICore Stream ERROR] API Key is EMPTY! Please call AICore::init(key) first!");
        return;
    }


    WiFi.setSleep(false);   // modem sleep hay làm trễ/rớt kết nối stream
    if (!wsMux) wsMux = xSemaphoreCreateMutex();
    wsApiKey = apiKeyCache;
    wsNextTry = 0;
    wsEnabled = true;
    sessionStarted = true;
    isStreamingAudio = false;   // van mic đóng cho tới khi bấm MIC
}

// Đóng thật phần socket/phiên (gọi từ task poll sau thời gian giữ, hoặc ngay khi không giữ được)
static void sessionTeardown() {
    wsEnabled = false;
    isLiveReady = false;
    sessionStarted = false;
    if (wsMux && wsLock(1000)) {
        if (wsConnected) {
            const uint8_t closeCode[2] = {0x03, 0xE8};
            wsSendFrameLocked(0x8, closeCode, 2);
        }
        wsClient.stop();
        wsConnected = false;
        wsUnlock();
    }
    aqReset();
    wsApiKey = String();
}

// Rời màn hình: giữ phiên Gemini thêm 2 s để màn kế tiếp (vd Amadeus <-> AIChat) dùng lại, khỏi nối lại từ đầu
void AICore::closeSession() {
    if (sessionRefs > 0) sessionRefs--;
    if (sessionRefs > 0) return;
    isStreamingAudio = false;
    bool wasListen = listenMode;
    listenMode = false;                 // chế độ nghe nền chỉ sống trong một phiên
    listenKey[0] = 0;
    ai_mood = 0;                        // phiên sau không thừa hưởng biểu cảm (giận...) của phiên trước
    aiSpeakUntil = 0;
    playDiscard = false;
    transcriptAccum = String();
    pending_ai_response = String();
    has_new_ai_response = false;
    ai_voice_level = 0;
    aqReset();
    if (wasListen || !wsConnected || !wsEnabled) {
        wsCloseAt = 0;
        sessionTeardown();              // nghe nền / chưa nối xong: đóng ngay
    } else {
        wsCloseAt = (millis() + 2000) | 1;
    }
}

void AICore::sendTextMessage(const String& text) {
    if (!isConnected() || text.length() == 0) {
        Serial.println("[AICore WS] Chưa setupComplete hoặc text rỗng, bỏ qua sendTextMessage.");
        return;
    }

    DynamicJsonDocument doc(text.length() + 128);
    doc["realtimeInput"]["text"] = text;

    String jsonPayload;
    serializeJson(doc, jsonPayload);
    if (!wsSendFrame(0x1, (const uint8_t*)jsonPayload.c_str(), jsonPayload.length(), 500)) {
        Serial.println("[AICore WS] Gửi text thất bại.");
    }
}

// Bật chế độ nghe nền cho phiên SẮP mở: gọi TRƯỚC beginAudioStreamSession() (AmadeusManager::startListen làm việc này).
// closeSession() tự tắt chế độ này.
void AICore::setListenKey(const char* key) {
    if (!key || !key[0]) { listenMode = false; listenKey[0] = 0; return; }
    strlcpy(listenKey, key, sizeof(listenKey));
    for (char* p = listenKey; *p; p++) if (*p == '"' || *p == '\\') *p = ' ';   // key đưa vào prompt: bỏ ký tự gây vỡ chuỗi
    listenMode = true;
}

// Mở van mic
void AICore::startAudioStreaming() {
    if (!isConnected()) {
        Serial.println("[AICore Stream] WS chưa sẵn sàng, không mở van mic.");
        return;
    }
    isStreamingAudio = true;
}

// Mic task chỉ xếp audio vào hàng đợi; việc mã hóa + ghi TLS làm trong task poll (Core 0),
// để MỌI thao tác trên WiFiClientSecure chạy cùng một task (stack lớn), không ghi TLS từ task mic.
#define AQ_SLOTS 8
#define AQ_SLOT_BYTES 512
static uint8_t aqData[AQ_SLOTS][AQ_SLOT_BYTES];
static uint16_t aqLen[AQ_SLOTS];
static volatile uint8_t aqHead = 0, aqTail = 0;      // ghi tại head, đọc tại tail
static portMUX_TYPE aqMux = portMUX_INITIALIZER_UNLOCKED;

static void aqClear() {
    portENTER_CRITICAL(&aqMux);
    aqHead = 0;
    aqTail = 0;
    portEXIT_CRITICAL(&aqMux);
}
static void aqReset() { aqClear(); }

static void aqPush(const uint8_t* data, size_t len) {
    while (len > 0) {
        size_t n = len > AQ_SLOT_BYTES ? AQ_SLOT_BYTES : len;
        portENTER_CRITICAL(&aqMux);
        uint8_t next = (aqHead + 1) % AQ_SLOTS;
        bool full = (next == aqTail);
        if (next != aqTail) {                        // đầy thì bỏ gói mới
            memcpy(aqData[aqHead], data, n);
            aqLen[aqHead] = (uint16_t)n;
            aqHead = next;
        }
        portEXIT_CRITICAL(&aqMux);
        data += n;
        len -= n;
    }
}

// Gọi từ task poll. Gửi tối đa maxN gói.
static void aqDrain(int maxN) {
    static uint8_t tmp[AQ_SLOT_BYTES];
    static unsigned char enc[((AQ_SLOT_BYTES + 2) / 3) * 4 + 4];
    static char json[sizeof(enc) + 96];
    for (int i = 0; i < maxN; i++) {
        size_t len = 0;
        portENTER_CRITICAL(&aqMux);
        if (aqTail != aqHead) {
            len = aqLen[aqTail];
            memcpy(tmp, aqData[aqTail], len);
            aqTail = (aqTail + 1) % AQ_SLOTS;
        }
        portEXIT_CRITICAL(&aqMux);
        if (len == 0) return;
        if (!isLiveReady) continue;                  // chưa sẵn sàng / đã rớt: bỏ gói

        size_t olen = 0;
        if (mbedtls_base64_encode(enc, sizeof(enc) - 1, &olen, tmp, len) != 0) continue;
        enc[olen] = 0;
        int jl = snprintf(json, sizeof(json),
            "{\"realtimeInput\":{\"audio\":{\"data\":\"%s\",\"mimeType\":\"audio/pcm;rate=16000\"}}}", (char*)enc);
        if (jl <= 0) continue;
        if (!wsSendFrame(0x1, (const uint8_t*)json, (size_t)jl, 20)) {   // mất khóa/ rớt: dừng lượt này
            return;
        }
    }
}

void AICore::sendAudioChunk(const uint8_t* data, size_t len) {
    if (!isStreamingAudio || !isLiveReady || len == 0) return;
    aqPush(data, len);
}

// Đẩy bộ đệm đầu câu (6 chunk = 12 gói) cùng lúc sẽ tràn hàng đợi 8 gói và mất đúng phần mới nhất: khi đầy thì xả bớt ngay.
// CHỈ gọi từ task poll WS (AI_WS_Task): chính nó xả hàng đợi và ghi TLS.
void AICore::sendAudioChunkWait(const uint8_t* data, size_t len) {
    if (!isStreamingAudio || !isLiveReady || len == 0) return;
    while (len > 0) {
        size_t n = len > AQ_SLOT_BYTES ? AQ_SLOT_BYTES : len;
        for (int w = 0; w < 4; w++) {
            portENTER_CRITICAL(&aqMux);
            bool room = ((aqHead + 1) % AQ_SLOTS) != aqTail;
            portEXIT_CRITICAL(&aqMux);
            if (room || !wsConnected || !isLiveReady) break;
            aqDrain(2);
        }
        aqPush(data, n);
        data += n;
        len -= n;
    }
}

// Đóng van mic (KHÔNG đóng WS)
void AICore::stopAudioStreaming() {
    if (!isStreamingAudio) return;
    isStreamingAudio = false;
    aqClear();

    if (isLiveReady) {
        const char* msg = "{\"realtimeInput\":{\"audioStreamEnd\":true}}";
        wsSendFrame(0x1, (const uint8_t*)msg, strlen(msg), 200);
    }
}

// ---- Kết quả cho UI (đọc từ UI_Task) ----
int AICore::mood(uint32_t* ageMs) {
    if (ageMs) *ageMs = (uint32_t)(millis() - ai_mood_ms);
    return ai_mood;
}
void AICore::clearMood() { ai_mood = 0; ai_mood_ms = 0; }
int AICore::screenRequest() { return ai_screen_req; }
uint32_t AICore::screenRequestTurn() { return ai_screen_req_turn; }
void AICore::clearScreenRequest() { ai_screen_req = 0; }
uint32_t AICore::turnSeq() { return ai_turn_seq; }
uint32_t AICore::toolDoneSeq() { return ai_tool_seq; }
uint8_t AICore::voiceLevel() { return ai_voice_level; }
uint32_t AICore::captionSeq() { return ai_caption_seq; }

void AICore::discardFinalText() {
    has_new_ai_response = false;
    pending_ai_response = String();
}

bool AICore::isConnected() {
    return wsConnected && isLiveReady;
}

// AI đang phát tiếng (kể cả đuôi âm thanh còn trong bộ đệm loa)
bool AICore::isAiSpeaking() {
    return (int32_t)(aiSpeakUntil - millis()) > 0;
}

// Người dùng nói chen: bỏ phần audio còn lại của câu trả lời, dừng loa ngay.
// Cờ playDiscard tự tắt khi server gửi interrupted/turnComplete (hoặc sau 2,5 giây).
void AICore::discardPlayback() {
    playDiscardSince = millis();
    playDiscard = true;
    aiSpeakUntil = 0;
    ai_voice_level = 0;
    AudioDevice::getInstance().flushSpeaker();
}