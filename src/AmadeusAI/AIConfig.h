#pragma once

#include "FgPlatform.h"
#include <FS.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// Cấu hình endpoint + gói setup của Gemini Live, KHÔNG cứng trong code.
//
// Nguồn (ưu tiên từ trên xuống):
//   1. Lệnh nạp lúc chạy: loadFromJson() / loadFromFile() / lệnh Serial "cfg ..." (lưu vào NVS nếu persist=true)
//   2. NVS (Preferences, namespace "aicfg") - giữ qua lần khởi động
//   3. Giá trị mặc định biên dịch sẵn (đúng như bản cũ), dùng khi chưa nạp gì
//
// Định dạng JSON (mọi trường đều TÙY CHỌN, trường nào có thì ghi đè trường đó):
// {
//   "url":  "wss://generativelanguage.googleapis.com/ws/....BidiGenerateContent?key={KEY}",   // hoặc tách host/port/path
//   "host": "generativelanguage.googleapis.com",
//   "port": 443,
//   "path": "/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent?key={KEY}",
//   "origin": "file://",
//   "api_key": "....",            // bỏ trống thì dùng key đã đưa vào AICore::init()
//   "keepalive_ms": 90000,        // 5000..110000
//   "setup": { "setup": { "model": "...", ... } }   // gói setup; có thể chỉ đưa phần bên trong {"model":...}, code tự bọc "setup"
// }
// "{KEY}" trong path/url được thay bằng API key lúc kết nối.
//
// Thay đổi có hiệu lực ở LẦN KẾT NỐI KẾ TIẾP; nếu đang kết nối, AICore tự ngắt và nối lại bằng cấu hình mới.
class AIConfig {
public:
    // Chu kỳ keepalive mặc định (ms). ĐỔI Ở ĐÂY: dùng cho giá trị khởi tạo, RESET, và ô trống trên màn hình AI.
    static const uint32_t DEF_KEEPALIVE_MS = 90000;
    static AIConfig &get();

    void begin();                                   // đọc NVS (gọi nhiều lần vẫn an toàn; AICore::init() tự gọi)

    // Nạp cấu hình. Sai định dạng thì KHÔNG đổi gì và trả false (lý do ở *err nếu có).
    bool loadFromJson(const char *json, bool persist = true, String *err = nullptr);
    bool loadFromFile(fs::FS &fs, const char *path, bool persist = true, String *err = nullptr);
    void resetToDefaults(bool persist = true);      // bỏ cấu hình đã lưu, về mặc định

    String toJson(bool hideKey = true);             // cấu hình hiện tại (che API key mặc định)

    // Lệnh Serial: "cfg show" | "cfg reset" | "cfg set <json>" | "cfg file <đường dẫn>"
    // Trả true nếu dòng này là lệnh cfg (đã xử lý). Gắn vào chỗ đọc Serial của bạn.
    bool handleCommand(const String &line);
    void setFileSystem(fs::FS *f) { fileSystem = f; }   // để "cfg file ..." đọc được (ví dụ &SD)
    void setFileLock(SemaphoreHandle_t m) { fileLock = m; }   // khóa dùng chung khi truy cập thẻ (SDManager gọi hộ)

    // ---- Đọc cấu hình (trả bản sao, an toàn giữa các task) ----
    String host();
    uint16_t port();
    String origin();
    String setupFrame();                            // text frame setup hoàn chỉnh: {"setup":{...}}
    String buildPath(const String &fallbackKey);    // path đã thay {KEY}
    bool keyAvailable(const String &fallbackKey);   // false nếu path cần {KEY} mà không có key nào
    String pathTemplate();                          // path gốc, còn nguyên {KEY} (để hiển thị/sửa)
    String apiKeyRaw();                             // API key đã lưu trong cấu hình ("" nếu dùng key của AICore::init)

    // ---- Sửa từng phần (dùng cho màn hình cấu hình); sai thì không đổi gì ----
    bool setBasics(const String &host, uint16_t port, const String &path, const String &apiKey,
                   uint32_t keepaliveMs, bool persist = true, String *err = nullptr);
    bool setSetupText(const String &text, bool persist = true, String *err = nullptr);   // {"setup":{...}} hoặc phần trong

    // ---- Các trường "cần thiết" của gói setup (hàm tĩnh, thao tác trên chuỗi, không đụng cấu hình đang chạy) ----
    // Chỉ sửa model, system prompt, giọng và bật/tắt phiên âm lời nói vào; mọi phần khác của setup (tools, ...) giữ nguyên.
    struct SetupFields {
        String model;
        String systemPrompt;
        String voice;                 // tên giọng Gemini (ví dụ "Kore"); rỗng = mặc định của model
        bool inputTranscription = false;
        String thinkingLevel;         // generationConfig.thinkingConfig.thinkingLevel (ví dụ "low", "high"); rỗng = không đặt
        String output;                // generationConfig.responseModalities[0] ("AUDIO"/"TEXT"); rỗng = AUDIO
    };
    // ---- Phiên bản API nằm trong path ("...generativelanguage.v1beta.GenerativeService..."): đọc / đổi riêng ----
    static String pathVersion(const String &path);                                   // "v1beta"; rỗng nếu path không có dạng đó
    static bool setPathVersion(const String &path, const String &ver, String &out, String *err = nullptr);
    static bool parseSetupFields(const String &setupFrame, SetupFields &out);
    static bool patchSetupFields(const String &setupFrame, const SetupFields &f, String &out, String *err = nullptr);

    // ---- Thẻ nhớ (hoặc FS bất kỳ): file JSON cấu hình ----
    static const char *sdPath() { return "/ai_config.json"; }
    bool hasFileSystem() const { return fileSystem != nullptr; }
    bool saveToFile(fs::FS &fs, const char *path, String *err = nullptr);   // ghi JSON đầy đủ (có API key), qua file tạm
    bool saveToSd(String *err = nullptr);                                   // = saveToFile(*fileSystem, sdPath())
    bool loadFromSd(String *err = nullptr);                                 // đọc sdPath() rồi áp dụng + lưu NVS
    uint32_t keepaliveMs();
    uint32_t version();                             // tăng mỗi khi cấu hình đổi

private:
    AIConfig() = default;
    void ensure();
    void setDefaults();
    bool persistAll();
    static bool parseUrl(const String &url, String &host, uint16_t &port, String &path, String *err);
    static bool normalizeSetup(const String &in, String &out, String *err);

    bool inited = false;
    SemaphoreHandle_t mtx = NULL;
    fs::FS *fileSystem = nullptr;
    SemaphoreHandle_t fileLock = NULL;
    volatile uint32_t ver = 1;

    String cHost, cPath, cOrigin, cKey, cSetup;
    uint16_t cPort = 443;
    uint32_t cKeepalive = DEF_KEEPALIVE_MS;
};