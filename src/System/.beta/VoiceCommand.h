#pragma once
// ============================================================================
// VoiceCommand.h - Nghe MỘT command key bằng giọng nói (offline) để điều khiển UI.
//
// Hoạt động: task nền đọc mic (AudioDevice, 16 kHz mono) -> VcEngine (VoiceCmdEngine.h) tách câu + so khớp DTW với mẫu bạn đã thu.
// Command key = 3 lần bạn đọc từ khóa (vd "Amadeus", "mở menu"), lưu vào flash (NVS). Đổi key = thu lại: startEnroll().
// Ngoài ra có kênh CHỮ (text) cho trường hợp nơi khác đã có bản STT (vd phiên Gemini trả transcript): setTextKey()/matchText().
//
// QUAN TRỌNG - MIC DÙNG CHUNG: AudioDevice chỉ có MỘT luồng mic. Trước khi AmadeusManager/AIChat bật mic phải gọi
//   VoiceCommand::getInstance().pause();   (chờ task nhả mic)   và gọi resume() khi họ xong.
//
// Dùng ở UI:
//   VoiceCommand &vc = VoiceCommand::getInstance();
//   vc.begin();                       // một lần lúc khởi động (sớm, trước TLS): nạp key từ flash + tạo task
//   if (vc.poll()) { ...phát hiện command key: làm việc UI... }     // trong tick(): trả true MỘT lần mỗi lần nghe được
//   vc.startEnroll();  rồi theo dõi vc.enrollState()/enrollTake()/enrollError()   // đổi key
// ============================================================================
#include <Arduino.h>
#include "VoiceCmdEngine.h"

class VoiceCommand {
public:
    enum State { OFF = 0, LISTEN, CAPTURE, ENROLL };
    enum EnrollState { EN_IDLE = 0, EN_WAIT, EN_TAKE_OK, EN_DONE, EN_FAIL };

    static VoiceCommand &getInstance();

    bool begin();                                   // nạp cấu hình + tạo task. Gọi một lần. false nếu không tạo được task
    void setEnabled(bool on);                       // tắt: task TỰ HỦY để trả ~4,4 KB heap (Amadeus/AI Chat cần cho TLS); bật lại thì tạo lại                       // bật/tắt nghe (tắt thì nhả mic)
    bool enabled() const { return en; }
    bool pause(uint32_t waitMs = 500);              // tắt nghe VÀ chờ tới khi task đã nhả mic (true nếu đã nhả)
    void resume() { setEnabled(true); }
    void wake();                                    // bật nghe + tạo lại task nếu đã tự hủy

    // ---- Command key bằng giọng ----
    bool hasKey() const { return mdl.count > 0; }
    bool startEnroll();                             // thu lại key (3 lần). false nếu chưa begin()/đang thu
    void cancelEnroll();
    EnrollState enrollState() const { return enState; }
    int  enrollTake() const { return enTake; }      // đã thu xong mấy lần (0..3)
    const char *enrollMsg() const { return enMsg; } // lý do khi EN_FAIL / gợi ý khi chưa nhận được lần thu
    bool clearKey();                                // xóa key khỏi flash
    void setSensitivity(int pct, bool persist = true);   // 0..100 (mặc định 50): cao = dễ nhận hơn nhưng dễ nhận nhầm
    int  sensitivity() const { return sens; }

    // ---- Ghi key bằng GIỮ NÚT (push-to-talk): pttBegin() khi nhấn, pttEnd() khi nhả; mỗi lần nhả thêm 1 mẫu (tối đa 3, lần thứ 4 làm lại từ đầu).
    //      Có >= 1 mẫu là đã dùng được; 3 mẫu thì ngưỡng được hiệu chỉnh tốt nhất. Kết quả lấy bằng pttResult() (một lần) ----
    void pttBegin();
    void pttEnd();
    bool pttResult(bool *ok);                       // true MỘT lần sau mỗi lần nhả nút; *ok = mẫu được nhận
    int  keyTakes() const { return mdl.count; }     // số mẫu đang có (0..3)
    const char *pttMsg() const { return pMsg; }     // lý do khi mẫu bị từ chối

    // ---- Kết quả nghe ----
    bool     poll();                                // true MỘT lần sau mỗi lần nghe đúng command key
    uint32_t detections() const { return nDet; }
    float    lastDistance() const { return lastDist; }
    uint8_t  level() const { return lvl; }          // mức mic 0..100 (cho thanh hiển thị)
    State    state() const { return st; }

    // ---- Command key dạng CHỮ (cho STT ở nơi khác) ----
    bool        setTextKey(const char *key);        // lưu flash; nhận chữ thường/hoa, bỏ dấu câu; nullptr/"" = xóa
    const char *textKey() const { return txtKey; }
    bool        matchText(const char *transcript) const;   // transcript có chứa textKey (không phân biệt hoa/thường, bỏ dấu câu)?

private:
    VoiceCommand() {}
    static void taskEntry(void *arg);
    void run();
    void handleUtterance(int r);
    bool loadModel();
    bool saveModel();
    void finishEnroll();
    void finishPtt(int len);

    VcEngine engine;
    VcModel  mdl;
    volatile bool en = true;
    volatile bool owned = false;                    // task đang giữ mic
    volatile bool running = false;
    volatile bool hit = false;
    volatile State st = OFF;
    volatile uint32_t nDet = 0;
    volatile float lastDist = 0;
    volatile uint8_t lvl = 0;
    volatile int sens = 50;
    uint32_t lastHitMs = 0;

    volatile bool taskAlive = false;
    portMUX_TYPE  mux = portMUX_INITIALIZER_UNLOCKED;
    bool createTask();
    volatile bool pReq = false;                     // có yêu cầu ghi mới (kể cả nhấn rất nhanh)
    volatile bool pWant = false;                    // UI đang giữ nút
    bool pActive = false;                           // task đang ghi
    volatile bool pDone = false, pOk = false;
    char pMsg[40] = "";

    volatile bool enReq = false, enCancel = false;
    volatile EnrollState enState = EN_IDLE;
    volatile int enTake = 0;
    char enMsg[40] = "";
    char txtKey[48] = "";
};