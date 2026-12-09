#ifndef AI_CORE_H
#define AI_CORE_H

#include "FgPlatform.h"
#include <WiFiClientSecure.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <mbedtls/base64.h>

// Câu trả lời đầy đủ (chữ phiên âm) khi hết lượt, dành cho màn hình chat (Amadeus dùng phụ đề trực tiếp readCaption()).
extern String pending_ai_response;
extern volatile bool has_new_ai_response;

// Dung lượng bộ đệm phụ đề trực tiếp (byte). Bên đọc nên cấp buffer >= giá trị này.
#define AI_CAPTION_MAX 256

// ============================================================================
// AICore = tầng mạng + giao thức Gemini Live (WebSocket/TLS tự viết).
// Việc của nó: nối phiên, gửi audio/text, nhận và phát audio, xử lý tool call.
// KHÔNG biết gì về giao diện. Màn hình KHÔNG gọi thẳng AICore: đi qua AmadeusManager.
// Cấu hình tool/biểu cảm/màn hình AI được mở: AITools.h. Prompt/model: secrets.h.
// ============================================================================
class AICore {
private:
    AICore();
    ~AICore() = default;

    String       apiKeyCache;
    bool         isStreamingAudio;
    TaskHandle_t aiTaskHandle = nullptr;

public:
    static AICore& getInstance() {
        static AICore instance;
        return instance;
    }

    // ---- Khởi tạo & vòng lặp mạng ----
    void init(const char* apiKey);
    void pollWebSocket();               // gọi liên tục từ ĐÚNG MỘT task (AI_WS_Task)

    // ---- Phiên (đếm tham chiếu theo màn hình dùng phiên) ----
    void beginAudioStreamSession();
    void closeSession();                // đóng thật sau 3 s nếu không ai dùng lại
    bool isConnected();                 // TLS xong + setupComplete

    // ---- Gửi lên server ----
    void sendTextMessage(const String& text);
    void startAudioStreaming();         // mở van mic
    void sendAudioChunk(const uint8_t* data, size_t len);
    void sendAudioChunkWait(const uint8_t* data, size_t len);   // như trên nhưng khi hàng đợi đầy thì xả bớt ngay; CHỈ gọi từ AI_WS_Task
    void stopAudioStreaming();          // đóng van mic (không đóng WS)

    // ---- Phát loa / trạng thái nói ----
    bool    isAiSpeaking();
    void    discardPlayback();             // người dùng nói chen: bỏ phần còn lại của câu trả lời
    uint8_t voiceLevel();               // mức giọng AI đang phát, 0..100 (làm mượt)

    // ---- Kết quả tool call / lượt trả lời, để UI đọc (task mạng ghi, UI chỉ đọc) ----
    int      mood(uint32_t* ageMs = nullptr);   // chỉ số biểu cảm (AMADEUS_MOOD_LIST); ageMs = tuổi lệnh gần nhất
    int      screenRequest();           // 0 = không có, n = phần tử thứ n (từ 1) của AMADEUS_SCREEN_LIST
    uint32_t toolDoneSeq();             // đếm số tool call (trừ set_expression) đã xử lý xong; đổi giá trị = vừa có tool xong
    uint32_t screenRequestTurn();       // giá trị turnSeq() lúc nhận yêu cầu chuyển màn
    void     clearScreenRequest();
    void     clearMood();                       // về calm ngay (vào/ra màn Amadeus không thừa hưởng biểu cảm cũ)
    uint32_t turnSeq();                 // số lượt trả lời đã kết thúc (turnComplete)
    void     setListenKey(const char* key);

    // ---- Phụ đề trực tiếp: cập nhật ngay từng đoạn chữ server gửi (không đợi hết câu) ----
    uint32_t captionSeq();              // đổi mỗi khi có chữ mới; 0 = chưa từng có
    bool     readCaption(char* out, size_t outSize, uint32_t* seq);   // false nếu đang bị ghi dở: thử lại tick sau

    // Câu trả lời đầy đủ cho màn chat (pending_ai_response/has_new_ai_response): bỏ câu chưa ai đọc.
    // Màn Amadeus không đọc câu này (dùng phụ đề trực tiếp) nên gọi khi vào/ra màn để chat không hiện lại câu cũ.
    void     discardFinalText();
};

#endif