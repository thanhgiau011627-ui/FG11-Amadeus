#include "YouTubeEx.h"
#include "TaskConfig.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#if defined(PLATFORM_NATIVE)
YouTubeEx &YouTubeEx::getInstance() { static YouTubeEx i; return i; }
void YouTubeEx::bootCheck() {}
bool YouTubeEx::nextVideoId(char *, size_t) { return false; }
YouTubeEx::Exist YouTubeEx::checkExists(const char *) { return Exist::UNKNOWN; }
void YouTubeEx::markUsed(const char *) {}
void YouTubeEx::dropId(const char *) {}
int YouTubeEx::poolCount() { return 0; }
int YouTubeEx::usedCount() { return 0; }
int YouTubeEx::listGet(bool, char *out, size_t n) { if (out && n) out[0] = 0; return 0; }
int YouTubeEx::listSet(bool, const char *, int *inv) { if (inv) *inv = 0; return 0; }
bool YouTubeEx::autoOpen() { return false; }
void YouTubeEx::setAutoOpen(bool) {}
#else

#include "FgStorage.h"
#include "secrets.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <esp_system.h>

#ifndef YT_API_KEY
  #define YT_API_KEY ""
#endif
#ifndef YT_QUERY
  #ifdef TV_YT_QUERY
    #define YT_QUERY TV_YT_QUERY                              // tên cũ trong secrets.h
  #else
    #define YT_QUERY "c%E1%BA%A3i+l%C6%B0%C6%A1ng"            // "cải lương" đã mã hóa URL
  #endif
#endif
#ifndef YT_FALLBACK_IDS
  #define YT_FALLBACK_IDS "TPkV1_PpMlU,reNj7XMgLOU,0GOUzmIUjpM,cgjefcu4lAU,wIY4xSHhZmg,L8DG8WmEcaw,svXKi8WxAwY"
#endif
#define YT_NVS_NS        "ytpool"
#define YT_MIN_HEAP      60000          // khối heap liên tục tối thiểu để mở TLS (đang có phiên Gemini thì thường không đủ)
#define YT_RESP_MAX      4096           // bộ đệm phản hồi: 50 ID ~ 2 KB + header
#define YT_BOOT_TRIES    6
#define YT_BOOT_RETRY_MS 5000

namespace {

// ---- Danh sách ID trong RAM (heap): mảng id[n][12], lưu NVS dạng "id,id,id" ----
struct Ids {
    char (*a)[YT_ID_LEN + 1] = nullptr;
    int n = 0, cap = 0;
    bool init(int c) { a = (char (*)[YT_ID_LEN + 1])calloc((size_t)c, YT_ID_LEN + 1); cap = c; n = 0; return a != nullptr; }
    ~Ids() { free(a); }
    bool has(const char *id) const { for (int i = 0; i < n; i++) if (memcmp(a[i], id, YT_ID_LEN) == 0) return true; return false; }
    bool push(const char *id) {
        if (n >= cap) return false;
        memcpy(a[n], id, YT_ID_LEN); a[n][YT_ID_LEN] = 0; n++;
        return true;
    }
    void popFront(char *out) {                                 // lấy ID đầu danh sách (cũ nhất)
        memcpy(out, a[0], YT_ID_LEN + 1);
        dropOldest(1);
    }
    void dropOldest(int k) {
        if (k <= 0) return;
        if (k >= n) { n = 0; return; }
        memmove(a[0], a[k], (size_t)(n - k) * (YT_ID_LEN + 1));
        n -= k;
    }
    void parse(const char *s) {
        n = 0;
        while (*s && n < cap) {
            const char *e = strchr(s, ',');
            size_t l = e ? (size_t)(e - s) : strlen(s);
            if (l == YT_ID_LEN) push(s);
            s += l + (e ? 1 : 0);
        }
    }
    size_t join(char *out, size_t outSize) const {
        size_t o = 0;
        out[0] = 0;
        for (int i = 0; i < n && o + YT_ID_LEN + 2 <= outSize; i++) {
            if (o) out[o++] = ',';
            memcpy(out + o, a[i], YT_ID_LEN); o += YT_ID_LEN;
            out[o] = 0;
        }
        return o;
    }
};

#define YT_LIST_BUF (YT_POOL_MAX * (YT_ID_LEN + 1) + 8)

bool loadList(const char *key, Ids &ids) {
    char *buf = (char *)malloc(YT_LIST_BUF);
    if (!buf) return false;
    buf[0] = 0;
    Storage p;
    if (p.begin(YT_NVS_NS, true)) { p.getString(key, buf, YT_LIST_BUF); p.end(); }
    ids.parse(buf);
    free(buf);
    return true;
}

bool saveLists(const Ids &pool, const Ids &used) {
    char *buf = (char *)malloc(YT_LIST_BUF);
    if (!buf) return false;
    Storage p;
    bool ok = p.begin(YT_NVS_NS, false);
    if (ok) {
        pool.join(buf, YT_LIST_BUF); p.putString("pool", buf);
        used.join(buf, YT_LIST_BUF); p.putString("used", buf);
        p.end();
    }
    free(buf);
    return ok;
}

bool validId(const char *s) {
    for (int i = 0; i < YT_ID_LEN; i++) {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-')) return false;
    }
    return true;
}

// Một request search (HTTP/1.0: không chunked). pageToken rỗng = trang 1. Điền ids (tối đa YT_PAGE_SIZE) và nextTok.
// TLS chỉ tồn tại trong hàm này (đóng ngay khi đọc xong). Trả false nếu lỗi mạng/HTTP.
bool fetchPage(const char *pageToken, Ids &out, char *nextTok, size_t nextSize) {
    nextTok[0] = 0;
    char *buf = (char *)malloc(YT_RESP_MAX);
    if (!buf) return false;
    size_t len = 0;
    {
        WiFiClientSecure c;
        c.setInsecure();                                       // chỉ đọc danh sách ID công khai; bỏ xác thực chứng chỉ cho nhẹ
        c.setTimeout(8);
        if (!c.connect("www.googleapis.com", 443)) { free(buf); return false; }
        char req[560];
        int n = snprintf(req, sizeof(req),
            "GET /youtube/v3/search?part=id&type=video&q=%s&maxResults=%d&regionCode=VN&videoEmbeddable=true&videoDuration=long"
            "&fields=nextPageToken,items(id/videoId)%s%s&key=%s HTTP/1.0\r\nHost: www.googleapis.com\r\nConnection: close\r\n\r\n",
            YT_QUERY, YT_PAGE_SIZE, pageToken[0] ? "&pageToken=" : "", pageToken, YT_API_KEY);
        if (n <= 0 || n >= (int)sizeof(req)) { c.stop(); free(buf); return false; }
        c.write((const uint8_t *)req, (size_t)n);
        uint32_t t0 = millis();
        while (millis() - t0 < 12000 && len + 1 < YT_RESP_MAX) {
            if (c.available()) { int r = c.read((uint8_t *)buf + len, YT_RESP_MAX - 1 - len); if (r > 0) len += (size_t)r; }
            else if (!c.connected()) break;
            else delay(10);
        }
        c.stop();                                              // trả heap TLS ngay
    }
    buf[len] = 0;
    bool ok = (strncmp(buf, "HTTP/1.", 7) == 0 && strstr(buf, " 200") != nullptr);
    if (ok) {
        const char *body = strstr(buf, "\r\n\r\n");
        body = body ? body + 4 : buf;
        const char *nt = strstr(body, "\"nextPageToken\"");
        if (nt) {
            nt += 15;
            while (*nt == ' ' || *nt == ':') nt++;
            if (*nt == '"') {
                nt++;
                size_t k = 0;
                while (nt[k] && nt[k] != '"' && k + 1 < nextSize) { nextTok[k] = nt[k]; k++; }
                nextTok[k] = 0;
            }
        }
        for (const char *p = body; (p = strstr(p, "\"videoId\"")) != nullptr && out.n < out.cap; ) {
            p += 9;
            while (*p == ' ' || *p == ':') p++;
            if (*p != '"') continue;
            p++;
            size_t k = 0;
            while (p[k] && p[k] != '"' && k < 16) k++;
            if (k == YT_ID_LEN && validId(p) && !out.has(p)) out.push(p);
        }
        ok = out.n > 0;
    }
    free(buf);
    return ok;
}

bool heapOkForTls() { return heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >= YT_MIN_HEAP; }

// DNS/SNTP: không dò DNS khi WiFi vừa nối (SNTP đang có truy vấn DNS chờ; hostByName trên task khác có thể assert) - cần có giờ.
bool netReady() { return WiFi.status() == WL_CONNECTED && time(nullptr) >= 1700000000; }

bool pickFallback(char *out, size_t outSize) {
    const char *list = YT_FALLBACK_IDS;
    int count = 0;
    for (const char *p = list; *p; ) {
        const char *e = strchr(p, ',');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (l == YT_ID_LEN) count++;
        p += l + (e ? 1 : 0);
    }
    if (count == 0 || outSize < YT_ID_LEN + 1) return false;
    int want = (int)(esp_random() % (uint32_t)count), i = 0;
    for (const char *p = list; *p; ) {
        const char *e = strchr(p, ',');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (l == YT_ID_LEN && i++ == want) { memcpy(out, p, l); out[l] = 0; return true; }
        p += l + (e ? 1 : 0);
    }
    return false;
}

} // namespace

// ---------------------------------------------------------------------------------------------
YouTubeEx &YouTubeEx::getInstance() {
    static YouTubeEx inst;
    return inst;
}

bool YouTubeEx::lock(uint32_t waitMs) {
    uint32_t t0 = millis();
    for (;;) {
        bool got = false;
        {
            static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
            portENTER_CRITICAL(&mux);
            if (!busy) { busy = true; got = true; }
            portEXIT_CRITICAL(&mux);
        }
        if (got) return true;
        if (millis() - t0 >= waitMs) return false;
        delay(100);
    }
}

int YouTubeEx::poolCount() {
    Ids pool;
    if (!pool.init(YT_POOL_MAX)) return 0;
    loadList("pool", pool);
    return pool.n;
}

int YouTubeEx::usedCount() {
    Ids used;
    if (!used.init(YT_USED_MAX + YT_POOL_MAX)) return 0;
    loadList("used", used);
    return used.n;
}

// ---- Xem/sửa kho bằng tay ----
int YouTubeEx::listGet(bool used, char *out, size_t outSize) {
    if (!out || outSize == 0) return 0;
    out[0] = 0;
    Ids ids;
    if (!ids.init(YT_USED_MAX + YT_POOL_MAX)) return 0;
    loadList(used ? "used" : "pool", ids);
    size_t o = 0;
    for (int i = 0; i < ids.n && o + YT_ID_LEN + 2 <= outSize; i++) {
        if (i) out[o++] = '\n';
        memcpy(out + o, ids.a[i], YT_ID_LEN); o += YT_ID_LEN;
        out[o] = 0;
    }
    return ids.n;
}

int YouTubeEx::listSet(bool used, const char *text, int *invalid) {
    if (invalid) *invalid = 0;
    if (!text) text = "";
    Ids ids;
    if (!ids.init(used ? YT_USED_MAX : YT_POOL_MAX)) return -1;
    int bad = 0;
    for (const char *p = text; *p; ) {
        while (*p == '\n' || *p == '\r' || *p == ',' || *p == ';' || *p == ' ' || *p == '\t') p++;
        const char *q = p;
        while (*q && *q != '\n' && *q != '\r' && *q != ',' && *q != ';' && *q != ' ' && *q != '\t') q++;
        size_t l = (size_t)(q - p);
        if (l) {
            if (l == YT_ID_LEN && validId(p)) { if (!ids.has(p) && !ids.push(p) && ids.n >= ids.cap) bad++; }
            else bad++;
        }
        p = q;
    }
    if (invalid) *invalid = bad;
    if (!lock(5000)) return -1;
    bool ok = false;
    Ids other;
    if (other.init(YT_USED_MAX + YT_POOL_MAX)) {
        loadList(used ? "pool" : "used", other);
        ok = used ? saveLists(other, ids) : saveLists(ids, other);
    }
    unlock();
    return ok ? ids.n : -1;
}

bool YouTubeEx::autoOpen() {
    Storage p;
    bool on = false;
    if (p.begin(YT_NVS_NS, true)) { on = p.getBool("auto", false); p.end(); }
    return on;
}

void YouTubeEx::setAutoOpen(bool on) {
    Storage p;
    if (p.begin(YT_NVS_NS, false)) { p.putBool("auto", on); p.end(); }
}

// Bước 2: một request (trang 1), lọc trùng so với used + pool, nạp ID mới vào pool; pool < 10 thì xin trang 2. Đang giữ khóa.
bool YouTubeEx::refill() {
    if (YT_API_KEY[0] == 0 || !netReady() || !heapOkForTls()) return false;

    Ids pool, used;
    if (!pool.init(YT_POOL_MAX) || !used.init(YT_USED_MAX + YT_POOL_MAX)) return false;
    loadList("pool", pool);
    loadList("used", used);

    char tok[48] = "", next[48];
    for (int page = 0; page < 2; page++) {
        Ids got;
        if (!got.init(YT_PAGE_SIZE)) break;
        bool ok = fetchPage(tok, got, next, sizeof(next));      // TLS mở và đóng bên trong
        if (!ok) break;
        for (int i = 0; i < got.n && pool.n < pool.cap; i++)
            if (!used.has(got.a[i]) && !pool.has(got.a[i])) pool.push(got.a[i]);
        if (pool.n >= YT_POOL_REFILL_MIN || !next[0]) break;    // đủ ID mới hoặc hết trang
        strlcpy(tok, next, sizeof(tok));
    }
    if (pool.n == 0) return false;
    return saveLists(pool, used);
}

bool YouTubeEx::nextVideoId(char *out, size_t outSize) {
    if (!out || outSize < YT_ID_LEN + 1) return false;
    out[0] = 0;
    if (lock(20000)) {
        Ids pool;
        if (pool.init(YT_POOL_MAX)) {
            loadList("pool", pool);
            if (pool.n == 0 && refill()) loadList("pool", pool);     // pool rỗng: mở TLS một lần để nạp
            if (pool.n > 0) memcpy(out, pool.a[0], YT_ID_LEN + 1);    // chỉ xem, chưa lấy ra khỏi pool
        }
        unlock();
        if (out[0]) return true;
    }
    return pickFallback(out, outSize);                             // không nạp được: dùng danh sách dự phòng (không ghi kho)
}

// Chuyển id từ pool sang used (chỉ khi id đang nằm trong pool: ID dự phòng không vào kho)
void YouTubeEx::markUsed(const char *id) {
    if (!id || strlen(id) != YT_ID_LEN || !lock(20000)) return;
    Ids pool, used;
    if (pool.init(YT_POOL_MAX) && used.init(YT_USED_MAX + YT_POOL_MAX)) {
        loadList("pool", pool);
        loadList("used", used);
        bool inPool = false;
        for (int i = 0; i < pool.n; i++) {
            if (memcmp(pool.a[i], id, YT_ID_LEN) != 0) continue;
            memmove(pool.a[i], pool.a[i + 1], (size_t)(pool.n - i - 1) * (YT_ID_LEN + 1));
            pool.n--;
            inPool = true;
            break;
        }
        if (inPool) {
            if (!used.has(id)) used.push(id);                      // used luôn có chỗ: cap = USED_MAX + POOL_MAX
            if (used.n > YT_USED_MAX) used.dropOldest(used.n - YT_USED_MAX);
            saveLists(pool, used);
        }
    }
    unlock();
}

// Xóa id khỏi pool (video không còn tồn tại): không vào used
void YouTubeEx::dropId(const char *id) {
    if (!id || strlen(id) != YT_ID_LEN || !lock(20000)) return;
    Ids pool, used;
    if (pool.init(YT_POOL_MAX) && used.init(YT_USED_MAX + YT_POOL_MAX)) {
        loadList("pool", pool);
        for (int i = 0; i < pool.n; i++) {
            if (memcmp(pool.a[i], id, YT_ID_LEN) != 0) continue;
            memmove(pool.a[i], pool.a[i + 1], (size_t)(pool.n - i - 1) * (YT_ID_LEN + 1));
            pool.n--;
            loadList("used", used);
            saveLists(pool, used);
            break;
        }
    }
    unlock();
}

// oEmbed: 200 = còn, 404 = không tồn tại. Chỉ đọc dòng trạng thái rồi đóng ngay (TLS ngắn). 401 (chủ video tắt nhúng/riêng tư) và
// mọi lỗi khác = UNKNOWN để vẫn thử gửi cho TV (không xóa nhầm ID dự phòng không nhúng được).
YouTubeEx::Exist YouTubeEx::checkExists(const char *id) {
    if (!id || strlen(id) != YT_ID_LEN || !validId(id) || !netReady() || !heapOkForTls()) return Exist::UNKNOWN;
    char line[48];
    size_t len = 0;
    {
        WiFiClientSecure c;
        c.setInsecure();
        c.setTimeout(6);
        if (!c.connect("www.youtube.com", 443)) return Exist::UNKNOWN;
        char req[200];
        int n = snprintf(req, sizeof(req),
            "GET /oembed?url=https%%3A%%2F%%2Fwww.youtube.com%%2Fwatch%%3Fv%%3D%s&format=json HTTP/1.0\r\nHost: www.youtube.com\r\nConnection: close\r\n\r\n", id);
        if (n <= 0 || n >= (int)sizeof(req)) { c.stop(); return Exist::UNKNOWN; }
        c.write((const uint8_t *)req, (size_t)n);
        uint32_t t0 = millis();
        while (millis() - t0 < 6000 && len < sizeof(line) - 1) {
            if (c.available()) { int r = c.read((uint8_t *)line + len, sizeof(line) - 1 - len); if (r > 0) len += (size_t)r; if (len >= 12) break; }
            else if (!c.connected()) break;
            else delay(10);
        }
        c.stop();
    }
    line[len] = 0;
    if (strncmp(line, "HTTP/1.", 7) != 0 || len < 12) return Exist::UNKNOWN;
    int code = atoi(line + 9);
    if (code == 200) return Exist::YES;
    if (code == 404) return Exist::NO;
    return Exist::UNKNOWN;
}

// ---- Kiểm tra kho lúc khởi động ----
void YouTubeEx::bootTask(void *arg) {
    YouTubeEx *y = (YouTubeEx *)arg;
    // Chờ WiFi ổn định >= 8 s và có giờ (SNTP), tối đa 20 s, để tránh assert DNS/SNTP.
    uint32_t t0 = millis();
    for (;;) {
        uint32_t up = millis() - t0;
        if (up > 60000) { y->bs = BootState::FAILED; vTaskDelete(NULL); return; }
        if (WiFi.status() == WL_CONNECTED && up >= 8000 && (time(nullptr) >= 1700000000 || up >= 20000)) break;
        delay(500);
    }
    y->bs = BootState::RUNNING;
    bool done = false;
    for (int i = 0; i < YT_BOOT_TRIES && !done; i++) {
        if (y->poolCount() > 0) { done = true; break; }            // pool còn ID: không mở TLS
        if (y->lock(0)) {
            done = y->refill();
            y->unlock();
            if (done) break;
        }
        delay(YT_BOOT_RETRY_MS);
    }
    y->bs = done ? BootState::DONE : BootState::FAILED;
    vTaskDelete(NULL);
}

void YouTubeEx::bootCheck() {
    if (YT_API_KEY[0] == 0 || poolCount() > 0) { bs = BootState::SKIPPED; return; }   // pool còn ID: không cần WiFi/TLS, không tạo task
    bs = BootState::WAITING;
    if (xTaskCreatePinnedToCore(bootTask, "YtBoot", TASK_YTBOOT_STACK, this, TASK_YTBOOT_PRIO, NULL, TASK_YTBOOT_CORE) != pdPASS)
        bs = BootState::FAILED;
}

#endif // PLATFORM_NATIVE
