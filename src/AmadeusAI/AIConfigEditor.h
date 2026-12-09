#pragma once
// AIConfigEditor (AmadeusAI): "bản nháp" cấu hình AI cho màn hình Config, KHÔNG đụng LVGL.
// Giữ host/path/key/keepalive/ver + gói setup (nguồn duy nhất), các trường rút ra từ setup
// (model, voice, prompt, ASR in, thinking, output), kiểm tra/vá trường, áp dụng vào AIConfig,
// lưu/nạp thẻ SD, reset. ConfigScreen chỉ hiển thị và gọi hàm ở đây.
//
// Mã trường: 0 Host | 1 Path | 2 API key | 3 Keepalive | 4 Raw setup | 5 Model | 6 Voice |
//            7 Prompt | 8 ASR in (bật/tắt) | 9 Thinking | 10 Output | 11 API ver (v1beta...)

#include "FgPlatform.h"
#include "AIConfig.h"

class AIConfigEditor {
public:
    enum Field : int {
        F_HOST = 0, F_PATH, F_KEY, F_KEEPALIVE, F_RAW, F_MODEL, F_VOICE, F_PROMPT,
        F_ASR, F_THINKING, F_OUTPUT, F_VERSION, FIELD_COUNT
    };

    // Thông tin trường (cho giao diện)
    static const char *fieldName(int id);      // tên đầy đủ (tiêu đề bảng sửa)
    static const char *fieldShort(int id);     // tên ngắn (nhãn dòng/ô)
    static bool isToggle(int id)    { return id == F_ASR; }
    static bool isMultiline(int id) { return id == F_RAW || id == F_PROMPT; }
    static bool isSecret(int id)    { return id == F_KEY; }
    static bool isNumeric(int id)   { return id == F_KEEPALIVE; }
    static int  maxLen(int id)      { return isMultiline(id) ? 3500 : 200; }

    // Bản nháp
    void load();                                // nạp từ AIConfig hiện hành
    String summary(int id) const;               // chữ hiển thị 1 dòng (đã che khóa, cắt gọn)
    String text(int id) const;                  // nội dung để đưa vào ô sửa
    bool commit(int id, const String &txt, String *err);   // kiểm tra + ghi vào bản nháp
    bool toggle(int id, String *err);           // chỉ cho trường bật/tắt (ASR in)

    // Hành động
    bool apply(String *err);                    // bản nháp -> AIConfig (lưu NVS, AICore nối lại)
    bool saveSd(String *err);                   // apply + /ai_config.json
    bool loadSd(String *err);                   // SD -> AIConfig, rồi nạp lại bản nháp
    void reset();                               // về mặc định (không đụng file SD), nạp lại bản nháp
    bool sdReady() const;                       // cờ nhớ, không đụng bus SD

private:
    String host, path, key, ka, setup;
    AIConfig::SetupFields f;

    void syncFields();
    bool patch(const AIConfig::SetupFields &nf, String *err);
};