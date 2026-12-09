#include "WifiManager.h"
#include "esp_wifi.h"
#include "YouTubeEx.h"
#include "TvCtrlerEx.h"
#include "FgStorage.h"
#include <secrets.h>

#define WIFI_CONNECT_TIMEOUT_MS 15000
#define WIFI_AUTO_RETRY_MS      30000
#define NVS_WIFI_NS             "wifi_list"

static char pendingPass[65] = {0};
static bool autoScanning = false;
static bool wifiEnabled = true;
static uint32_t nextAutoScanMs = 0;

// Lưu thêm hoặc cập nhật mật khẩu cho SSID trong NVS (không giới hạn cố định, chỉ phụ thuộc dung lượng NVS)
static void saveWifiToList(const char *ssid, const char *pass) {
    if (!ssid || !ssid[0]) return;
    const char *newPass = pass ? pass : "";

    Storage prefs;
    prefs.begin(NVS_WIFI_NS, false);
    int cnt = prefs.getInt("cnt", 0);
    if (cnt < 0) cnt = 0;

    char ks[12], kp[12];
    for (int i = 0; i < cnt; i++) {
        snprintf(ks, sizeof(ks), "s%d", i);
        if (prefs.getString(ks, "") == ssid) {
            snprintf(kp, sizeof(kp), "p%d", i);
            if (prefs.getString(kp, "") != newPass) {
                prefs.putString(kp, newPass);
                Serial.printf("[WifiManager] Cap nhat pass cho: %s\n", ssid);
            }
            prefs.end();
            return;
        }
    }

    snprintf(ks, sizeof(ks), "s%d", cnt);
    snprintf(kp, sizeof(kp), "p%d", cnt);
    prefs.putString(ks, ssid);
    prefs.putString(kp, newPass);
    prefs.putInt("cnt", cnt + 1);
    prefs.end();
    Serial.printf("[WifiManager] Da luu WiFi #%d vao NVS: %s\n", cnt + 1, ssid);
}

WifiManager &WifiManager::getInstance() {
    static WifiManager instance;
    return instance;
}

void WifiManager::init() {
    WiFi.mode(WIFI_STA);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);   // Tự quản lý chọn mạng mạnh nhất thay vì kẹt ở 1 mạng cũ

    // Quét bất đồng bộ ngay lúc boot (không chặn setup) để chọn mạng đã lưu mạnh nhất
    WiFi.scanDelete();
    int r = WiFi.scanNetworks(true, false);
    if (r != WIFI_SCAN_FAILED) {
        autoScanning = true;
        Serial.println("[Wi-Fi] Dang quet tim mang da luu manh nhat...");
    } else {
        nextAutoScanMs = millis() + 3000;
    }
}

// ============================================================================
// Quét thủ công cho màn hình Settings
// ============================================================================

bool WifiManager::startScan() {
    if (!wifiEnabled) return false;

    if (scanning || connState == WifiConnState::CONNECTING) return false;
    autoScanning = false;   // nhường quyền quét cho người dùng

    if (WiFi.status() != WL_CONNECTED) {
        WiFi.disconnect(false);
    }
    WiFi.scanDelete();
    int r = WiFi.scanNetworks(true, false);
    if (r == WIFI_SCAN_FAILED) {
        Serial.println("[WifiManager] WiFi.scanNetworks FAILED!");
        scanResult = WifiScanResult::FAILED;
        return false;
    }
    Serial.println("[WifiManager] Bat dau scan WiFi...");
    scanning = true;
    scanResult = WifiScanResult::NONE;
    return true;
}

void WifiManager::addNet(const char *ssid, int rssi, bool secure) {
    for (int i = 0; i < netCount; i++) {
        if (strcmp(nets[i].ssid, ssid) == 0) {
            if (rssi > nets[i].rssi) { nets[i].rssi = (int8_t)rssi; nets[i].secure = secure; }
            return;
        }
    }
    int pos;
    if (netCount < MAX_NETS) {
        pos = netCount++;
    } else {
        int weakest = 0;
        for (int i = 1; i < netCount; i++) if (nets[i].rssi < nets[weakest].rssi) weakest = i;
        if (rssi <= nets[weakest].rssi) return;
        pos = weakest;
    }
    strncpy(nets[pos].ssid, ssid, sizeof(nets[pos].ssid) - 1);
    nets[pos].ssid[sizeof(nets[pos].ssid) - 1] = 0;
    nets[pos].rssi = (int8_t)rssi;
    nets[pos].secure = secure;
}

void WifiManager::finishScan() {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;

    scanning = false;
    if (n < 0) {
        Serial.printf("[WifiManager] Scan loi code=%d\n", n);
        scanResult = WifiScanResult::FAILED;
        return;
    }

    netCount = 0;
    for (int i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        if (s.length() == 0) continue;
        addNet(s.c_str(), WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    }
    WiFi.scanDelete();

    for (int i = 0; i < netCount; i++) {
        for (int j = i + 1; j < netCount; j++) {
            if (nets[j].rssi > nets[i].rssi) { WifiNet t = nets[i]; nets[i] = nets[j]; nets[j] = t; }
        }
    }
    Serial.printf("[WifiManager] Scan xong: raw=%d -> giu=%d mang\n", n, netCount);
    scanResult = WifiScanResult::OK;
}

WifiScanResult WifiManager::consumeScanResult() {
    WifiScanResult r = scanResult;
    scanResult = WifiScanResult::NONE;
    return r;
}

// ============================================================================
// Tự khớp mạng mạnh nhất trong danh sách NVS + secrets.h
// ============================================================================

static void handleAutoScanResult(WifiManager &mgr, char *targetSsid, size_t targetSsidSz,
                                 WifiConnState &connState, uint32_t &connStart) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;

    autoScanning = false;
    if (n <= 0) {
        WiFi.scanDelete();
        nextAutoScanMs = millis() + WIFI_AUTO_RETRY_MS;
        return;
    }

    int bestRssi = -999;
    int bestNvsIdx = -1;
    bool bestFromSecrets = false;
    char bestSsid[33] = {0};

    // 1. Duyệt toàn bộ mạng đã lưu trong NVS
    Storage prefs;
    prefs.begin(NVS_WIFI_NS, true);
    int cnt = prefs.getInt("cnt", 0);
    #ifdef WIFI_SSID
    bool secretsOverridden = false;
    #endif

    char ks[12];
    for (int k = 0; k < cnt; k++) {
        snprintf(ks, sizeof(ks), "s%d", k);
        String saved = prefs.getString(ks, "");
        if (saved.length() == 0) continue;

        #ifdef WIFI_SSID
        if (saved == WIFI_SSID) secretsOverridden = true;
        #endif

        for (int i = 0; i < n; i++) {
            if (WiFi.SSID(i) == saved) {
                int rssi = WiFi.RSSI(i);
                if (rssi > bestRssi) {
                    bestRssi = rssi;
                    bestNvsIdx = k;
                    bestFromSecrets = false;
                    strlcpy(bestSsid, saved.c_str(), sizeof(bestSsid));
                }
            }
        }
    }

    // 2. Xét thêm mạng mặc định trong secrets.h (nếu chưa bị ghi đè trong NVS)
    #ifdef WIFI_SSID
    if (!secretsOverridden && strlen(WIFI_SSID) > 0) {
        for (int i = 0; i < n; i++) {
            if (WiFi.SSID(i) == WIFI_SSID) {
                int rssi = WiFi.RSSI(i);
                if (rssi > bestRssi) {
                    bestRssi = rssi;
                    bestFromSecrets = true;
                    strlcpy(bestSsid, WIFI_SSID, sizeof(bestSsid));
                }
            }
        }
    }
    #endif

    char bestPass[65] = {0};
    if (bestSsid[0]) {
        if (bestFromSecrets) {
            #ifdef WIFI_PASS
            strlcpy(bestPass, WIFI_PASS, sizeof(bestPass));
            #endif
        } else if (bestNvsIdx >= 0) {
            char kp[12];
            snprintf(kp, sizeof(kp), "p%d", bestNvsIdx);
            String p = prefs.getString(kp, "");
            strlcpy(bestPass, p.c_str(), sizeof(bestPass));
        }
    }
    prefs.end();
    WiFi.scanDelete();

    if (bestSsid[0]) {
        Serial.printf("[WifiManager] Chon mang manh nhat: %s (RSSI=%d)\n", bestSsid, bestRssi);
        strlcpy(targetSsid, bestSsid, targetSsidSz);
        strlcpy(pendingPass, bestPass, sizeof(pendingPass));
        WiFi.begin(bestSsid, bestPass[0] ? bestPass : nullptr);
        connState = WifiConnState::CONNECTING;
        connStart = millis();
    } else {
        Serial.println("[WifiManager] Khong thay mang quen nao gan day.");
        nextAutoScanMs = millis() + WIFI_AUTO_RETRY_MS;
    }
    (void)mgr;
}

// ============================================================================
// Kết nối
// ============================================================================

bool WifiManager::connect(const char *ssid, const char *pass) {
    if (!ssid || !ssid[0] || connState == WifiConnState::CONNECTING) return false;
    autoScanning = false;

    strncpy(targetSsid, ssid, sizeof(targetSsid) - 1);
    targetSsid[sizeof(targetSsid) - 1] = 0;

    if (pass && pass[0]) strlcpy(pendingPass, pass, sizeof(pendingPass));
    else pendingPass[0] = 0;

    Serial.printf("[WifiManager] Ket noi toi SSID: %s\n", targetSsid);

    WiFi.disconnect(false);
    WiFi.begin(targetSsid, pendingPass[0] ? pendingPass : nullptr);
    connState = WifiConnState::CONNECTING;
    connStart = millis();
    return true;
}

bool WifiManager::isConnected() const { return WiFi.status() == WL_CONNECTED; }
String WifiManager::getSsid() const { return WiFi.status() == WL_CONNECTED ? WiFi.SSID() : String(); }
int WifiManager::getRssi() const { return WiFi.status() == WL_CONNECTED ? (int)WiFi.RSSI() : 0; }

// ============================================================================
// Vòng cập nhật
// ============================================================================

void WifiManager::update() {
    if (!wifiEnabled) return;

    if (scanning) finishScan();
    else if (autoScanning) handleAutoScanResult(*this, targetSsid, sizeof(targetSsid), connState, connStart);

    if (connState == WifiConnState::CONNECTING) {
        wl_status_t st = WiFi.status();
        if (st == WL_CONNECTED) {
            connState = WifiConnState::CONNECTED;
            saveWifiToList(targetSsid, pendingPass);
            Serial.printf("[WifiManager] Da ket noi %s, IP=%s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
        } else if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL ||
                   (uint32_t)(millis() - connStart) > WIFI_CONNECT_TIMEOUT_MS) {
            connState = WifiConnState::FAILED;
            nextAutoScanMs = millis() + WIFI_AUTO_RETRY_MS;
            Serial.println("[WifiManager] Ket noi that bai");
        }
    } else if (!isConnected() && !scanning && !autoScanning &&
               (int32_t)(millis() - nextAutoScanMs) >= 0) {
        // Mất kết nối hoặc chưa tìm thấy mạng quen: thử quét lại mỗi 30 giây
        nextAutoScanMs = millis() + WIFI_AUTO_RETRY_MS;
        WiFi.scanDelete();
        if (WiFi.scanNetworks(true, false) != WIFI_SCAN_FAILED) {
            autoScanning = true;
        }
    }
    {   // Sau khi có WiFi lần đầu: kiểm tra kho videoId YouTube (pool rỗng mới nạp, ở task nền; pool còn ID thì không mở TLS)
        static bool feedKicked = false;
        if (!feedKicked && WiFi.status() == WL_CONNECTED) {
            feedKicked = true;
            YouTubeEx::getInstance().bootCheck();
        }
    }
    {   // Công tắc "tự mở YouTube" (LabMember Luka): 8 giây sau khi có WiFi lần đầu, gửi lệnh mở YouTube cho TV đúng một lần mỗi lần khởi động
        static uint32_t autoAt = 0;
        static bool autoDone = false;
        if (!autoDone && WiFi.status() == WL_CONNECTED && !YouTubeEx::getInstance().bootPending()) {   // chờ tác vụ nạp pool (TLS) xong, không chồng hai tác vụ 8 KB lên nhau
            if (autoAt == 0) { autoAt = millis() + 8000; if (autoAt == 0) autoAt = 1; }
            else if ((int32_t)(millis() - autoAt) >= 0) {
                autoDone = true;
                if (YouTubeEx::getInstance().autoOpen()) {
                    bool ok = TvCtrlerEx::getInstance().request(TvAction::OPEN_YOUTUBE);
                    Serial.printf("[Wifi] Tu mo YouTube sau 8s: %s\n", ok ? "da gui lenh" : "TV dang ban / chua san sang");
                }
            }
        }
    }
    #if SERN_FIREWALL_BYPASS
    {   // Chỉ làm một lần: nếu đang dùng 11n thì ép về 11b/g rồi nối lại WiFi
        static bool protoDone = false;
        if (!protoDone && WiFi.status() == WL_CONNECTED) {
            protoDone = true;
            uint8_t cur = 0;
            esp_wifi_get_protocol(WIFI_IF_STA, &cur);
            if (cur & WIFI_PROTOCOL_11N) {
                esp_err_t e = esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G);
                Serial.printf("[Wifi] Ép WiFi 11b/g (trước=0x%02X): %s, nối lại WiFi...\n", cur, esp_err_to_name(e));
                if (e == ESP_OK) WiFi.reconnect();
            } else {
                Serial.printf("[Wifi] WiFi đã không dùng 11n (protocol=0x%02X)\n", cur);
            }
        }
    }
    #endif
}

bool WifiManager::isSaved(const char *ssid) {
    if (!ssid || !ssid[0]) return false;
    Storage prefs;
    prefs.begin(NVS_WIFI_NS, true);
    int cnt = prefs.getInt("cnt", 0);
    bool found = false;
    char ks[12];
    for (int i = 0; i < cnt; i++) {
        snprintf(ks, sizeof(ks), "s%d", i);
        if (prefs.getString(ks, "") == ssid) {
            found = true;
            break;
        }
    }
    prefs.end();
    return found;
}

bool WifiManager::forget(const char *ssid) {
    if (!ssid || !ssid[0]) return false;

    Storage prefs;
    prefs.begin(NVS_WIFI_NS, false);
    int cnt = prefs.getInt("cnt", 0);
    bool removed = false;

    char ks[12], kp[12];
    for (int i = 0; i < cnt; i++) {
        snprintf(ks, sizeof(ks), "s%d", i);
        if (prefs.getString(ks, "") == ssid) {
            int last = cnt - 1;
            if (i < last) {
                // Đưa phần tử cuối lên thế chỗ i rồi xóa phần tử cuối
                char kLastS[12], kLastP[12];
                snprintf(kLastS, sizeof(kLastS), "s%d", last);
                snprintf(kLastP, sizeof(kLastP), "p%d", last);
                snprintf(kp, sizeof(kp), "p%d", i);
                prefs.putString(ks, prefs.getString(kLastS, ""));
                prefs.putString(kp, prefs.getString(kLastP, ""));
            }
            snprintf(ks, sizeof(ks), "s%d", last);
            snprintf(kp, sizeof(kp), "p%d", last);
            prefs.remove(ks);
            prefs.remove(kp);
            prefs.putInt("cnt", last);
            removed = true;
            Serial.printf("[WifiManager] Da quen WiFi: %s\n", ssid);
            break;
        }
    }
    prefs.end();

    // Nếu đang kết nối đúng mạng vừa quên thì ngắt luôn (hoãn auto-scan 30s)
    if (removed && isConnected() && WiFi.SSID() == ssid) {
        WiFi.disconnect(false);
        nextAutoScanMs = millis() + WIFI_AUTO_RETRY_MS;
    }
    return removed;
}

void WifiManager::forgetAll() {
    Storage prefs;
    prefs.begin(NVS_WIFI_NS, false);
    prefs.clear();
    prefs.end();
    WiFi.disconnect(false);
    nextAutoScanMs = millis() + WIFI_AUTO_RETRY_MS;
    Serial.println("[WifiManager] Da xoa toan bo WiFi da luu trong NVS.");
}

bool WifiManager::connectSaved(const char *ssid) {
    if (!ssid || !ssid[0]) return false;
    Storage prefs;
    prefs.begin(NVS_WIFI_NS, true);
    int cnt = prefs.getInt("cnt", 0);
    char ks[12], kp[12];
    String foundPass;
    bool ok = false;
    for (int i = 0; i < cnt; i++) {
        snprintf(ks, sizeof(ks), "s%d", i);
        if (prefs.getString(ks, "") == ssid) {
            snprintf(kp, sizeof(kp), "p%d", i);
            foundPass = prefs.getString(kp, "");
            ok = true;
            break;
        }
    }
    prefs.end();
    if (!ok) return false;
    return connect(ssid, foundPass.c_str());
}

String WifiManager::getSavedPass(const char *ssid) {
    if (!ssid || !ssid[0]) return "";
    Storage prefs;
    prefs.begin(NVS_WIFI_NS, true);
    int cnt = prefs.getInt("cnt", 0);
    char ks[12], kp[12];
    String pass = "";
    for (int i = 0; i < cnt; i++) {
        snprintf(ks, sizeof(ks), "s%d", i);
        if (prefs.getString(ks, "") == ssid) {
            snprintf(kp, sizeof(kp), "p%d", i);
            pass = prefs.getString(kp, "");
            break;
        }
    }
    prefs.end();
    return pass;
}

bool WifiManager::isEnabled() const { return wifiEnabled; }

void WifiManager::setEnabled(bool en) {
    if (wifiEnabled == en) return;
    wifiEnabled = en;
    if (!en) {
        scanning = false;
        autoScanning = false;
        scanResult = WifiScanResult::NONE;
        if (connState == WifiConnState::CONNECTING) connState = WifiConnState::FAILED;
        WiFi.scanDelete();
        WiFi.disconnect(false);
        WiFi.mode(WIFI_OFF);
        Serial.println("[WifiManager] WiFi -> OFF");
    } else {
        WiFi.mode(WIFI_STA);
        WiFi.persistent(false);
        WiFi.setAutoReconnect(false);
        nextAutoScanMs = 0;   // tự quét tìm mạng quen ngay
        Serial.println("[WifiManager] WiFi -> ON");
    }
}