#ifndef AMADEUS_MANAGER_H
#define AMADEUS_MANAGER_H

#include "FgPlatform.h"

// Trạng thái Live để giao diện hiển thị (AmadeusScreen chỉ đọc, không tự xử lý gì)
enum class AmadeusState : int8_t {
    CONNECTING = 0,   // đang nối WS / chờ setupComplete
    LISTEN,           // mic mở, đang nghe
    USER,             // phát hiện người dùng đang nói
    THINK,            // người dùng vừa ngừng nói, chờ AI trả lời
    TALK,             // AI đang nói
    MUTED,            // người dùng tắt mic
    NOMIC             // không có tín hiệu mic
};

// Backend của màn hình Amadeus Live: phiên WS, task mic, phát hiện nói/ngừng, nói chen, cờ tắt mic.
// Giao diện chỉ gọi start()/stop() và đọc trạng thái.
#ifndef AMADEUS_INTRO_TTL_MS
#define AMADEUS_INTRO_TTL_MS 30000
#endif

class AmadeusManager {
public:
    static AmadeusManager& getInstance();

    void start();                       // mở phiên WS + chạy task mic (gọi nhiều lần vẫn an toàn)
    void startListen(const char *key);  // phiên NGHE NỀN: Gemini im lặng, nghe đúng key thì gọi open_screen(amadeus) (UIManager dùng)
    void stop();                        // dừng task mic + đóng phiên WS
    bool isRunning() const { return running; }

    // ---- Trạng thái & điều khiển ----
    AmadeusState getState() const { return state; }
    bool isMuted() const { return muted; }
    void setMuted(bool m) { muted = m; }
    void toggleMuted() { muted = !muted; }

    // ---- Dữ liệu cho giao diện đọc (màn hình KHÔNG gọi thẳng AICore) ----
    uint8_t  micLevel() const;          // mức mic 0..100 (làm mượt)
    uint8_t  voiceLevel() const;        // mức giọng AI đang phát 0..100
    uint32_t toolDoneSeq() const;       // đổi giá trị khi AI vừa gọi xong một tool (trừ set_expression)
    int      expression() const;        // chỉ số biểu cảm hiện tại (AMADEUS_MOOD_LIST); tự về 0 sau AI_MOOD_HOLD_MS
    uint32_t captionSeq() const;        // phụ đề trực tiếp: đổi mỗi khi có chữ mới (0 = chưa từng có)
    bool     readCaption(char *out, size_t outSize, uint32_t *seq);   // chữ AI đang nói, cập nhật từng đoạn

    // Xếp một câu để gửi cho Gemini MỘT LẦN ngay khi phiên sẵn sàng (vd SummonScreen: luật Wibu vừa rút, sau đó mở màn AMADEUS).
    // Gọi từ UI trước/trong lúc mở phiên; quá AMADEUS_INTRO_TTL_MS mà chưa gửi được thì bỏ. Sao chép chuỗi (heap tạm, tự giải phóng).
    void     queueIntro(const char *text);

    // Gói setup JSON đang dùng để nối Gemini (mặc định dựng từ secrets.h + AITools.h, hoặc bản đã lưu NVS) và phiên bản của nó
    String   setupJson();
    uint32_t setupVersion();

    // AI gọi open_screen: trả về chỉ số (từ 1) trong AMADEUS_SCREEN_LIST khi ĐÃ TỚI LÚC chuyển
    // (AI nói xong câu đáp, không cắt ngang giọng); 0 = chưa. Gọi mỗi tick từ UI; màn hình tự đổi chỉ số -> AppScreenType.
    int      pollScreenSwitch();

    // Một bước vòng mic (đọc 1 chunk, VAD, gửi). CHỈ gọi từ AI_WS_Task, mỗi nhịp 20 ms (TaskManager).
    void     micStep();

private:
    AmadeusManager() = default;
    AmadeusManager(const AmadeusManager &) = delete;
    AmadeusManager &operator=(const AmadeusManager &) = delete;

    volatile bool running = false;       // true từ start() tới stop()
    volatile bool taskAlive = false;     // task mic còn sống
    volatile AmadeusState state = AmadeusState::CONNECTING;
    volatile bool muted = false;

    // Trạng thái chờ chuyển màn (chỉ UI_Task đụng vào)
    uint32_t navSeenMs = 0;     // lúc thấy yêu cầu lần đầu
    uint32_t navQuietMs = 0;    // lần cuối thấy AI còn đang phát tiếng
    uint32_t navSpeakSeq = 0;   // giá trị turnSeq vào lần cuối thấy AI phát tiếng

    // Câu xếp hàng cho Gemini (UI ghi, AI_WS_Task đọc: trao đổi con trỏ trong vùng găng)
    char    *introText = nullptr;
    uint32_t introAt = 0;
    portMUX_TYPE introMux = portMUX_INITIALIZER_UNLOCKED;

    void setState(AmadeusState s);   // đổi trạng thái và in log khi có thay đổi
};

#endif