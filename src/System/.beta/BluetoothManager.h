#ifndef BLUETOOTH_MANAGER_H
#define BLUETOOTH_MANAGER_H

#include <Arduino.h>

// Bluetooth (chỉ BLE, qua NimBLE-Arduino 1.4.x). MẶC ĐỊNH TẮT KHI BUILD (BT_SUPPORT 0): giao diện vẫn có nhưng công tắc bị khóa.
// Để bật: thêm vào platformio.ini
//     build_flags = -DBT_SUPPORT=1
//     lib_deps    = h2zero/NimBLE-Arduino@^1.4.2
// CẢNH BÁO TÀI NGUYÊN: NimBLE tốn khoảng 25-40 KB heap + thêm flash khi đang bật, và dùng chung anten với WiFi
// (WebSocket Gemini có thể chậm/rớt). Với heap hiện tại, hãy TẮT Bluetooth trước khi vào màn hình Amadeus/AI chat.
#ifndef BT_SUPPORT
#define BT_SUPPORT 0
#endif

class BluetoothManager {
public:
    static BluetoothManager &getInstance();

    bool supported() const { return BT_SUPPORT != 0; }
    bool isEnabled() const { return enabled; }
    bool setEnabled(bool on);          // bật/tắt (tắt thì gọi deinit để trả bộ nhớ); trả về trạng thái sau khi đổi
    bool startScan(uint32_t seconds = 5);
    int deviceCount() const { return found; }
    bool isScanning() const { return scanning; }
    String statusText() const;         // chữ ngắn để hiện trên giao diện

    // Nội bộ: callback khi quét xong
    void onScanDone(int count);

private:
    BluetoothManager() = default;
    bool enabled = false;
    volatile bool scanning = false;
    volatile int found = 0;
};

#endif