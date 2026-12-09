#pragma once
// Giả lập WiFi cho bản mô phỏng: phím W (trong sim/main_native.cpp) bật/tắt s_simWifiOk.
#include <stdint.h>
enum wl_status_t { WL_IDLE_STATUS = 0, WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
extern bool g_simWifiOk;
struct WiFiStub {
    wl_status_t status() const { return g_simWifiOk ? WL_CONNECTED : WL_DISCONNECTED; }
    int RSSI() const { return -55; }
};
extern WiFiStub WiFi;