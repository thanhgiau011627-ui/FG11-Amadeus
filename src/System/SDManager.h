#pragma once

#include "FgPlatform.h"
#include <FS.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// Quản lý thẻ nhớ SD (ESP32-2432S028 "CYD": SD nằm trên bus VSPI mặc định, TFT dùng HSPI nên không đụng nhau).
// Chân mặc định của CYD: SCK 18, MISO 19, MOSI 23, CS 5. Đổi bằng build_flags nếu board khác, ví dụ:
//   -DSD_PIN_CS=5 -DSD_PIN_SCK=18 -DSD_PIN_MISO=19 -DSD_PIN_MOSI=23 -DSD_FREQ_HZ=20000000
#define SD_PIN_CS   5
#define SD_PIN_SCK  18
#define SD_PIN_MISO 19
#define SD_PIN_MOSI 23
#define SD_FREQ_HZ  20000000

class SDManager {
public:
    static SDManager &getInstance();

    // Gắn thẻ. Gọi sớm lúc khởi động (trước MusicPlayer). Gọi lại nhiều lần vẫn an toàn.
    // Nếu nơi khác đã SD.begin() trước đó thì dùng luôn, không khởi tạo lại.
    // Thành công thì tự đăng ký FS + khóa bus với AIConfig (để trang AI đọc/ghi /ai_config.json).
    bool begin();

    bool cachedMounted() const { return mounted; }   // chỉ đọc cờ nhớ, KHÔNG đụng bus SD (dùng cho thanh trạng thái)
    bool isMounted();                  // thẻ đang sẵn sàng (kiểm tra thật, không chỉ cờ nhớ)
    bool ensureMounted();              // chưa gắn thì thử gắn lại (cắm thẻ sau khi khởi động)
    void unmountIfLazy();              // bỏ gắn nếu CHÍNH SDManager đã gắn (không đụng thẻ do code khác gắn) để trả heap cho TLS
    void unmount();                    // bỏ gắn (ví dụ trước khi rút thẻ)

    fs::FS &fs();                      // đối tượng FS để truyền cho code khác (đã là SD)
    SemaphoreHandle_t mutex() { return mtx; }   // khóa dùng chung cho mọi truy cập SD từ nhiều task

    // Thông tin thẻ
    uint64_t totalBytes();
    uint64_t usedBytes();
    const char *typeName();            // "MMC" / "SDSC" / "SDHC" / "none"

    // Tiện ích (tự khóa mutex)
    bool exists(const char *path);
    bool mkdirs(const char *path);                                   // tạo cả thư mục cha
    bool readText(const char *path, String &out, size_t maxBytes = 8192);
    bool writeText(const char *path, const String &text);            // ghi qua file tạm rồi đổi tên (an toàn khi mất điện)
    bool remove(const char *path);

    String lastError() const { return lastErr; }

private:
    SDManager() = default;
    bool lock(uint32_t ms = 2000);
    void unlock();
    void registerUsers();

    SemaphoreHandle_t mtx = NULL;
    bool mounted = false;
    bool ownMount = false;             // true nếu thẻ do SDManager::begin() tự gắn
    String lastErr;
};