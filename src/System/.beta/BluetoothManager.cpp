#include "BluetoothManager.h"

#if BT_SUPPORT
#include <NimBLEDevice.h>
#endif

BluetoothManager &BluetoothManager::getInstance() {
    static BluetoothManager inst;
    return inst;
}

#if BT_SUPPORT

static void btScanEnded(NimBLEScanResults results) {
    BluetoothManager::getInstance().onScanDone((int)results.getCount());
}

void BluetoothManager::onScanDone(int count) {
    found = count;
    scanning = false;
    Serial.printf("[BT] quet xong: %d thiet bi\n", count);
}

bool BluetoothManager::setEnabled(bool on) {
    if (on == enabled) return enabled;
    if (on) {
        Serial.printf("[BT] bat, heap truoc=%u\n", (unsigned)ESP.getFreeHeap());
        NimBLEDevice::init("Amadeus");
        enabled = true;
        found = 0;
        Serial.printf("[BT] da bat, heap sau=%u\n", (unsigned)ESP.getFreeHeap());
        startScan();
    } else {
        NimBLEScan *sc = NimBLEDevice::getScan();
        if (sc && sc->isScanning()) sc->stop();
        NimBLEDevice::deinit(true);       // true: giải phóng toàn bộ bộ nhớ của stack
        enabled = false;
        scanning = false;
        found = 0;
        Serial.printf("[BT] da tat, heap=%u\n", (unsigned)ESP.getFreeHeap());
    }
    return enabled;
}

bool BluetoothManager::startScan(uint32_t seconds) {
    if (!enabled || scanning) return false;
    NimBLEScan *sc = NimBLEDevice::getScan();
    sc->setActiveScan(false);             // quét thụ động: nhẹ hơn
    sc->setInterval(100);
    sc->setWindow(99);
    scanning = sc->start(seconds, btScanEnded, false);   // không chặn; kết quả qua callback
    return scanning;
}

#else   // BT_SUPPORT == 0: khung rỗng, không kéo thư viện vào firmware

void BluetoothManager::onScanDone(int) {}
bool BluetoothManager::setEnabled(bool) { return false; }
bool BluetoothManager::startScan(uint32_t) { return false; }

#endif

String BluetoothManager::statusText() const {
    if (!supported()) return "Not built in (BT_SUPPORT=0)";
    if (!enabled) return "Off";
    if (scanning) return "On - scanning...";
    char b[32];
    snprintf(b, sizeof(b), "On - %d device(s)", (int)found);
    return String(b);
}