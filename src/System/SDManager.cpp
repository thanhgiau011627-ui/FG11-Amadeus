#include "SDManager.h"
#include <SD.h>
#include <SPI.h>
#include "AIConfig.h"
#include <esp_heap_caps.h>
#include <esp_rom_sys.h>

// Chẩn đoán: khi cấp phát heap THẤT BẠI trong lúc gắn thẻ, in kích thước và hàm yêu cầu để biết khối nào đòi quá lớn.
static volatile bool sdTrace = false;
static void sdAllocFailed(size_t size, uint32_t caps, const char *fn) {
    if (sdTrace) esp_rom_printf("[SDManager] cap phat that bai: %u B caps=0x%x fn=%s maxAlloc=%u\n", (unsigned)size, (unsigned)caps,
                                fn ? fn : "?", (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

SDManager &SDManager::getInstance() {
    static SDManager inst;
    return inst;
}

bool SDManager::lock(uint32_t ms) {
    if (!mtx) mtx = xSemaphoreCreateRecursiveMutex();
    return xSemaphoreTakeRecursive(mtx, pdMS_TO_TICKS(ms)) == pdTRUE;
}

void SDManager::unlock() {
    if (mtx) xSemaphoreGiveRecursive(mtx);
}

// Đăng ký FS + khóa với những module cần đọc/ghi thẻ
void SDManager::registerUsers() {
    AIConfig::get().setFileSystem(&SD);
    AIConfig::get().setFileLock(mtx);
}

bool SDManager::begin() {
    if (!lock()) { lastErr = "khong lay duoc khoa SD"; return false; }

    bool ok = false;
    uint32_t heapBefore = ESP.getFreeHeap(), maxBefore = ESP.getMaxAllocHeap();
    if (SD.cardType() != CARD_NONE) {
        ok = true;                                   // nơi khác đã gắn thẻ rồi: dùng luôn
    } else {
        static bool hookSet = false;
        if (!hookSet) { hookSet = true; heap_caps_register_failed_alloc_callback(sdAllocFailed); }
        sdTrace = true;
        SPI.begin(SD_PIN_SCK, SD_PIN_MISO, SD_PIN_MOSI, SD_PIN_CS);
        // max_files = 1 (mặc định 5): bớt các khe file mở cùng lúc; player chỉ mở một file mỗi lần
        ok = SD.begin(SD_PIN_CS, SPI, SD_FREQ_HZ, "/sd", 1);
        sdTrace = false;
        ownMount = ok;
        if (!ok) lastErr = "khong gan duoc the nho (kiem tra the/chan CS)";
    }
    mounted = ok;
    // Chẩn đoán: gắn thẻ tốn bao nhiêu heap (TLS của WebSocket cần khoảng 86 KB trống liền một khối)
    Serial.printf("[SDManager] heap truoc=%u (maxAlloc %u) -> sau=%u (maxAlloc %u), tieu ton=%d byte\n",
                  (unsigned)heapBefore, (unsigned)maxBefore, (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getMaxAllocHeap(), (int)(heapBefore - ESP.getFreeHeap()));
    if (ok) {
        lastErr = "";
        Serial.printf("[SDManager] Da gan the: %s, %llu MB (da dung %llu MB)\n", typeName(),
                      (unsigned long long)(SD.totalBytes() / (1024ULL * 1024ULL)),
                      (unsigned long long)(SD.usedBytes() / (1024ULL * 1024ULL)));
    } else {
        Serial.printf("[SDManager] LOI: %s\n", lastErr.c_str());
    }
    unlock();
    if (ok) registerUsers();
    return ok;
}

bool SDManager::isMounted() {
    if (!mounted) return false;
    if (!lock(200)) return mounted;                 // đang có task khác dùng thẻ: coi như vẫn gắn
    bool present = SD.cardType() != CARD_NONE;
    unlock();
    if (!present) mounted = false;
    return present;
}

bool SDManager::ensureMounted() {
    if (isMounted()) return true;
    return begin();
}

void SDManager::unmountIfLazy() {
    if (ownMount) unmount();
}

void SDManager::unmount() {
    if (!lock()) return;
    SD.end();
    if (ownMount) SPI.end();          // trả cả bus + bộ đệm DMA khi thẻ do mình gắn
    ownMount = false;
    mounted = false;
    unlock();
    Serial.println("[SDManager] Da bo gan the");
}

fs::FS &SDManager::fs() { return SD; }

uint64_t SDManager::totalBytes() {
    if (!lock()) return 0;
    uint64_t v = SD.totalBytes();
    unlock();
    return v;
}

uint64_t SDManager::usedBytes() {
    if (!lock()) return 0;
    uint64_t v = SD.usedBytes();
    unlock();
    return v;
}

const char *SDManager::typeName() {
    switch (SD.cardType()) {
        case CARD_MMC:  return "MMC";
        case CARD_SD:   return "SDSC";
        case CARD_SDHC: return "SDHC";
        default:        return "none";
    }
}

bool SDManager::exists(const char *path) {
    if (!ensureMounted() || !lock()) return false;
    bool v = SD.exists(path);
    unlock();
    return v;
}

bool SDManager::mkdirs(const char *path) {
    if (!ensureMounted() || !lock()) return false;
    String p = path;
    bool ok = true;
    int i = 1;
    while (ok && i <= (int)p.length()) {
        int next = p.indexOf('/', i);
        String part = next < 0 ? p : p.substring(0, next);
        if (part.length() && !SD.exists(part.c_str())) ok = SD.mkdir(part.c_str());
        if (next < 0) break;
        i = next + 1;
    }
    unlock();
    if (!ok) lastErr = String("khong tao duoc thu muc ") + path;
    return ok;
}

bool SDManager::readText(const char *path, String &out, size_t maxBytes) {
    out = "";
    if (!ensureMounted()) return false;
    if (!lock()) { lastErr = "khong lay duoc khoa SD"; return false; }
    File f = SD.open(path, "r");
    bool ok = false;
    if (!f || f.isDirectory()) {
        lastErr = String("khong mo duoc ") + path;
    } else if (f.size() > maxBytes) {
        lastErr = "file qua lon";
        f.close();
    } else {
        out.reserve(f.size() + 1);
        while (f.available()) out += (char)f.read();
        f.close();
        ok = true;
    }
    unlock();
    return ok;
}

bool SDManager::writeText(const char *path, const String &text) {
    if (!ensureMounted()) return false;
    if (!lock()) { lastErr = "khong lay duoc khoa SD"; return false; }
    String tmp = String(path) + ".tmp";
    bool ok = false;
    File f = SD.open(tmp.c_str(), "w");
    if (!f) {
        lastErr = "khong tao duoc file tam";
    } else {
        size_t w = f.print(text);
        f.close();
        if (w != text.length()) {
            lastErr = "ghi file loi (day the?)";
            SD.remove(tmp.c_str());
        } else {
            if (SD.exists(path)) SD.remove(path);
            ok = SD.rename(tmp.c_str(), path);
            if (!ok) lastErr = "khong doi ten file tam";
        }
    }
    unlock();
    return ok;
}

bool SDManager::remove(const char *path) {
    if (!ensureMounted() || !lock()) return false;
    bool ok = SD.remove(path);
    unlock();
    return ok;
}