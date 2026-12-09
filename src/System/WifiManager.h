#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include "FgPlatform.h"
#include <WiFi.h>

// Xử lý WiFi (quét mạng, kết nối, theo dõi trạng thái), KHÔNG chứa giao diện.
// Màn hình chỉ gọi update() đều đặn (ví dụ trong tick()), rồi đọc kết quả / trạng thái.
// Mọi lệnh gọi phải từ MỘT task (luồng UI), manager không có khóa riêng.

struct WifiNet {
    char ssid[33];
    int8_t rssi;
    bool secure;        // true = cần mật khẩu
};

enum class WifiScanResult : uint8_t { NONE, OK, FAILED };            // kết quả lần quét vừa xong (đọc một lần)
enum class WifiConnState : uint8_t { IDLE, CONNECTING, CONNECTED, FAILED };

class WifiManager {
public:
    static WifiManager &getInstance();

    static const int MAX_NETS = 8;           // giữ ít mạng mạnh nhất để tiết kiệm bộ nhớ

    void init();                              // gọi một lần lúc khởi động để kết nối WiFi ban đầu (không quét)

    // Cần gọi đều đặn (vài chục ms một lần): theo dõi quét và kết nối.
    void update();

    // ---- Quét ----
    bool startScan();                        // không chặn; false nếu đang quét/đang kết nối hoặc không bắt đầu được
    bool isScanning() const { return scanning; }
    WifiScanResult consumeScanResult();      // trả kết quả lần quét vừa xong, một lần duy nhất
    int getNetCount() const { return netCount; }
    const WifiNet &getNet(int i) const { return nets[i]; }

    // ---- Kết nối ----
    // pass có thể rỗng hoặc nullptr (mạng mở). Không chặn: theo dõi bằng getConnState().
    bool connect(const char *ssid, const char *pass);
    WifiConnState getConnState() const { return connState; }
    const char *getTargetSsid() const { return targetSsid; }

    // ---- Thông tin hiện tại ----
    bool isConnected() const;
    String getSsid() const;                  // tên mạng đang kết nối ("" nếu chưa)
    int getRssi() const;

    bool forget(const char *ssid);   // Quên 1 mạng cụ thể
    void forgetAll();                // Xóa sạch toàn bộ WiFi đã lưu trong NVS
    bool isSaved(const char *ssid);  // Kiểm tra xem SSID này có trong NVS chưa (để UI hiện nút Quên)
    bool connectSaved(const char *ssid);
    String getSavedPass(const char *ssid);

    void setEnabled(bool en);
    bool isEnabled() const;

private:
    WifiManager() = default;

    WifiNet nets[MAX_NETS] = {};
    int netCount = 0;

    bool scanning = false;
    WifiScanResult scanResult = WifiScanResult::NONE;

    WifiConnState connState = WifiConnState::IDLE;
    uint32_t connStart = 0;
    char targetSsid[33] = {0};

    void addNet(const char *ssid, int rssi, bool secure);
    void finishScan();
};

#endif