// Cài đặt các hàm "Arduino" cho bản mô phỏng PC (xem src/Platform/native/PlatformNative.h)
#include "FgPlatform.h"
#include <chrono>
#include <random>
#include <thread>

SerialStub Serial;

static const auto s_t0 = std::chrono::steady_clock::now();

extern "C" uint32_t millis(void) {
    return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - s_t0).count();
}
extern "C" uint32_t micros(void) {
    return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - s_t0).count();
}
extern "C" void delay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
extern "C" uint32_t esp_random(void) {
    static std::mt19937 rng{std::random_device{}()};
    return rng();
}