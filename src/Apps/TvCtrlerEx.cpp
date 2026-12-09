#include "TvCtrlerEx.h"
#include "TaskConfig.h"
#include <string.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>

TvAction TvCtrlerEx::actionFromName(const char *name) {
#define X(n, e) if (name && strcmp(name, n) == 0) return TvAction::e;
    TV_ACTION_LIST(X)
#undef X
    return TvAction::NONE;
}

#if defined(PLATFORM_NATIVE)
// Mô phỏng PC: không có TV
TvCtrlerEx &TvCtrlerEx::getInstance() { static TvCtrlerEx i; return i; }
bool TvCtrlerEx::request(TvAction) { return false; }
void TvCtrlerEx::taskEntry(void *) {}
void TvCtrlerEx::run() {}
#else

#include "FgStorage.h"
#include "YouTubeEx.h"
#include "secrets.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiUdp.h>
#include <esp_system.h>

#ifndef TV_IP
  #define TV_IP  "192.168.1.10"
#endif
#ifndef TV_MAC
  #define TV_MAC "D4:AB:CD:EF:2C:F5"
#endif
#define TV_SSDP_MS        3000      // chờ phản hồi SSDP một lần dò
#define TV_HTTP_MS        4000      // chờ phản hồi HTTP
#define TV_WAKE_WAIT_MS   45000     // sau Wake-on-LAN chờ TV lên và nhận lệnh tối đa chừng này
#define TV_RETRY_GAP_MS   3000

namespace {

bool parseMac(const char *s, uint8_t mac[6]) {
    unsigned v[6];
    if (sscanf(s, "%x:%x:%x:%x:%x:%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6 &&
        sscanf(s, "%x-%x-%x-%x-%x-%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
    for (int i = 0; i < 6; i++) mac[i] = (uint8_t)v[i];
    return true;
}

void sendWol(const uint8_t mac[6]) {
    uint8_t pkt[102];
    memset(pkt, 0xFF, 6);
    for (int i = 0; i < 16; i++) memcpy(pkt + 6 + i * 6, mac, 6);
    IPAddress ip = WiFi.localIP(), mask = WiFi.subnetMask();
    IPAddress directed((uint32_t)ip | ~(uint32_t)mask);
    WiFiUDP udp;
    if (!udp.begin(49500)) return;
    for (int i = 0; i < 3; i++) {
        udp.beginPacket(IPAddress(255, 255, 255, 255), 9); udp.write(pkt, sizeof(pkt)); udp.endPacket();
        udp.beginPacket(directed, 9);                      udp.write(pkt, sizeof(pkt)); udp.endPacket();
        delay(80);
    }
    udp.stop();
}

// Lấy giá trị header "Name:" (không phân biệt hoa thường) trong khối chữ; true nếu có
bool headerValue(const char *txt, const char *name, char *out, size_t outSize) {
    size_t nl = strlen(name);
    const char *p = txt;
    while (*p) {
        if (strncasecmp(p, name, nl) == 0 && p[nl] == ':') {
            p += nl + 1;
            while (*p == ' ') p++;
            size_t n = 0;
            while (*p && *p != '\r' && *p != '\n' && n + 1 < outSize) out[n++] = *p++;
            out[n] = 0;
            return n > 0;
        }
        while (*p && *p != '\n') p++;
        if (*p) p++;
    }
    return false;
}

// "http://192.168.1.10:56790/dd.xml" -> ip, port, path
bool parseUrl(const char *url, IPAddress &ip, uint16_t &port, char *path, size_t pathSize) {
    if (strncmp(url, "http://", 7) != 0) return false;
    const char *h = url + 7;
    const char *slash = strchr(h, '/');
    size_t hl = slash ? (size_t)(slash - h) : strlen(h);
    char host[40];
    if (hl == 0 || hl >= sizeof(host)) return false;
    memcpy(host, h, hl); host[hl] = 0;
    char *colon = strchr(host, ':');
    port = 80;
    if (colon) { port = (uint16_t)atoi(colon + 1); *colon = 0; }
    if (!ip.fromString(host)) return false;
    strlcpy(path, slash ? slash : "/", pathSize);
    return true;
}

// Một yêu cầu HTTP/1.1 (Connection: close). Trả mã trạng thái (0 = lỗi mạng). hdrs (nếu có) nhận khối header phản hồi.
int httpRequest(const IPAddress &ip, uint16_t port, const char *method, const char *path, const char *body,
                char *hdrs, size_t hdrsSize) {
    WiFiClient c;
    if (!c.connect(ip, port, 2500)) return 0;
    char req[320];
    int bl = body ? (int)strlen(body) : 0;
    int n = snprintf(req, sizeof(req),
        "%s %s HTTP/1.1\r\nHost: %s:%u\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s",
        method, path, ip.toString().c_str(), (unsigned)port, bl, body ? body : "");
    if (n <= 0 || n >= (int)sizeof(req)) { c.stop(); return 0; }
    c.write((const uint8_t *)req, (size_t)n);

    if (hdrs && hdrsSize) hdrs[0] = 0;
    size_t hl = 0;
    int tail = 0;
    uint32_t t0 = millis();
    while (millis() - t0 < TV_HTTP_MS) {
        if (!c.available()) { if (!c.connected()) break; delay(3); continue; }
        int ch = c.read();
        if (ch < 0) continue;
        if (hdrs && hl + 1 < hdrsSize) { hdrs[hl++] = (char)ch; hdrs[hl] = 0; }
        tail = (tail << 8) | (ch & 0xFF);
        if (tail == 0x0D0A0D0A) break;                      // hết header
    }
    c.stop();
    if (!hdrs || strncmp(hdrs, "HTTP/", 5) != 0) return 0;
    const char *sp = strchr(hdrs, ' ');
    return sp ? atoi(sp + 1) : 0;
}

struct Dial {
    IPAddress ip;                 // IP TV
    uint16_t  port = 0;           // cổng Application-URL (đổi mỗi lần TV khởi động)
    char      base[48] = "";      // đường dẫn gốc, vd "/apps/"
};

// SSDP: tìm thiết bị DIAL đúng là TV của mình (khớp MAC trong header WAKEUP, hoặc đúng IP đã lưu). Trả LOCATION.
bool ssdpFindTv(const IPAddress &savedIp, const uint8_t mac[6], IPAddress &tvIp, char *location, size_t locSize) {
    WiFiUDP udp;
    if (!udp.begin(49400 + (esp_random() & 0xFF))) return false;
    static const char MSEARCH[] =
        "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n"
        "ST: urn:dial-multiscreen-org:service:dial:1\r\n\r\n";
    for (int i = 0; i < 2; i++) {
        udp.beginPacket(IPAddress(239, 255, 255, 250), 1900);
        udp.write((const uint8_t *)MSEARCH, sizeof(MSEARCH) - 1);
        udp.endPacket();
        if ((uint32_t)savedIp) {                              // gửi thẳng tới IP đã lưu (nhiều router chặn multicast)
            udp.beginPacket(savedIp, 1900);
            udp.write((const uint8_t *)MSEARCH, sizeof(MSEARCH) - 1);
            udp.endPacket();
        }
        delay(50);
    }
    uint32_t t0 = millis();
    while (millis() - t0 < TV_SSDP_MS) {
        int n = udp.parsePacket();
        if (n <= 0) { delay(10); continue; }
        char b[512];
        int r = udp.read((uint8_t *)b, sizeof(b) - 1);
        if (r <= 0) continue;
        b[r] = 0;
        if (!strcasestr(b, "dial-multiscreen")) continue;
        IPAddress from = udp.remoteIP();
        bool match = ((uint32_t)savedIp && from == savedIp);
        char wk[64];
        if (headerValue(b, "WAKEUP", wk, sizeof(wk))) {
            const char *m = strcasestr(wk, "MAC=");
            uint8_t rm[6];
            if (m && parseMac(m + 4, rm) && memcmp(rm, mac, 6) == 0) match = true;
        }
        if (match && headerValue(b, "LOCATION", location, locSize)) { tvIp = from; udp.stop(); return true; }
    }
    udp.stop();
    return false;
}

// Từ LOCATION lấy Application-URL
bool dialResolve(const IPAddress &tvIp, const char *location, Dial &d) {
    IPAddress lip; uint16_t lport; char lpath[64];
    if (!parseUrl(location, lip, lport, lpath, sizeof(lpath))) return false;
    char hdrs[512];
    int st = httpRequest(tvIp, lport, "GET", lpath, nullptr, hdrs, sizeof(hdrs));
    if (st != 200) return false;
    char au[96];
    if (!headerValue(hdrs, "Application-URL", au, sizeof(au))) return false;
    IPAddress aip; uint16_t aport;
    if (!parseUrl(au, aip, aport, d.base, sizeof(d.base))) return false;
    d.ip = tvIp;
    d.port = aport;
    size_t bl = strlen(d.base);
    if (bl == 0 || d.base[bl - 1] != '/') { if (bl + 2 < sizeof(d.base)) { d.base[bl] = '/'; d.base[bl + 1] = 0; } }
    return true;
}

} // namespace

// ---------------------------------------------------------------------------------------------
TvCtrlerEx &TvCtrlerEx::getInstance() {
    static TvCtrlerEx inst;
    return inst;
}

bool TvCtrlerEx::request(TvAction a) {
    if (a == TvAction::NONE || running) return false;
    if (WiFi.status() != WL_CONNECTED) return false;
    action = a;
    running = true;
    res = Result::RUNNING;
    if (xTaskCreatePinnedToCore(taskEntry, "TvCtrl", TASK_TVCTRL_STACK, this, TASK_TVCTRL_PRIO, NULL, TASK_TVCTRL_CORE) != pdPASS) {
        running = false;
        res = Result::FAILED;
        return false;
    }
    return true;
}

void TvCtrlerEx::taskEntry(void *arg) {
    TvCtrlerEx *t = (TvCtrlerEx *)arg;
    t->run();
    if (t->res == Result::RUNNING) t->res = Result::FAILED;   // run() chỉ đặt OK khi thành công
    t->running = false;
    vTaskDelete(NULL);
}

void TvCtrlerEx::run() {
    char ipStr[20] = TV_IP, macStr[24] = TV_MAC;
    {
        Storage p;
        if (p.begin("tv", true)) {
            p.getString("ip", ipStr, sizeof(ipStr));
            p.getString("mac", macStr, sizeof(macStr));
            p.end();
        }
    }
    IPAddress saved;
    if (!saved.fromString(ipStr)) saved = IPAddress(0, 0, 0, 0);
    uint8_t mac[6];
    const bool haveMac = parseMac(macStr, mac);
    if (!haveMac) memset(mac, 0, 6);

    // OPEN_YOUTUBE: ID lấy từ kho YouTubeEx NGAY KHI TV đã sẵn sàng (xem attempt()), giữ nguyên qua các lần thử chờ TV bật.
    // ID chỉ sang "used" khi TV nhận lệnh; ID không còn tồn tại (oEmbed 404) bị xóa khỏi pool rồi lấy ID khác.
    char ytId[YT_ID_LEN + 1] = "";
    bool ytChecked = false;

    // Gửi một lần dò + (nếu cần) mở/đóng app. Trả true khi TV nhận lệnh.
    auto attempt = [&]() -> bool {
        IPAddress tvIp;
        char loc[96];
        if (!ssdpFindTv(saved, mac, tvIp, loc, sizeof(loc))) return false;
        if (!(tvIp == saved)) {                               // IP đổi (DHCP): lưu lại
            saved = tvIp;
            Storage w;
            if (w.begin("tv", false)) { w.putString("ip", tvIp.toString().c_str()); w.end(); }
        }
        if (action == TvAction::POWER_ON) return true;        // TV đã trả lời SSDP = đang chạy

        Dial d;
        if (!dialResolve(tvIp, loc, d)) return false;
        char path[72];
        if (action == TvAction::OPEN_YOUTUBE) {
            snprintf(path, sizeof(path), "%sYouTube", d.base);
            YouTubeEx &yt = YouTubeEx::getInstance();
            for (int tries = 0; tries < 4; tries++) {
                if (!ytId[0]) {
                    ytChecked = false;
                    if (!yt.nextVideoId(ytId, sizeof(ytId))) ytId[0] = 0;
                }
                if (!ytId[0]) break;                                                            // không có ID nào: mở trang chủ
                if (!ytChecked) {
                    ytChecked = true;
                    if (yt.checkExists(ytId) == YouTubeEx::Exist::NO) {                         // video đã bị xóa: bỏ khỏi pool, thử ID khác
                        Serial.printf("[TV] ID %s khong ton tai, bo\n", ytId);
                        yt.dropId(ytId);
                        ytId[0] = 0;
                        continue;
                    }
                }
                char body[24];
                snprintf(body, sizeof(body), "v=%s", ytId);
                int st = httpRequest(d.ip, d.port, "POST", path, body, nullptr, 0);             // v=<id>: phát luôn video này
                if (st == 200 || st == 201) { yt.markUsed(ytId); return true; }                // TV nhận lệnh: chuyển sang used
                break;                                                                          // TV từ chối tham số: mở trang chủ (ID chưa dùng)
            }
            int st = httpRequest(d.ip, d.port, "POST", path, "", nullptr, 0);
            return st == 200 || st == 201;
        }
        // CLOSE_YOUTUBE
        snprintf(path, sizeof(path), "%sYouTube/run", d.base);
        int st = httpRequest(d.ip, d.port, "DELETE", path, nullptr, nullptr, 0);
        return st == 200 || st == 201 || st == 404;           // 404: app không chạy = coi như đã đóng
    };

    if (attempt()) { res = Result::OK; return; }
    if (action == TvAction::CLOSE_YOUTUBE || !haveMac) { Serial.println("[TV] khong gui duoc lenh"); return; }

    // TV tắt/đang khởi động: đánh thức rồi thử lại tới khi nhận lệnh
    sendWol(mac);
    uint32_t t0 = millis();
    uint32_t lastWol = t0;
    while (millis() - t0 < TV_WAKE_WAIT_MS) {
        delay(TV_RETRY_GAP_MS);
        if (attempt()) { res = Result::OK; return; }
        if (millis() - lastWol > 12000) { lastWol = millis(); sendWol(mac); }
    }
    Serial.println("[TV] khong bat duoc TV");
}

#endif // PLATFORM_NATIVE
