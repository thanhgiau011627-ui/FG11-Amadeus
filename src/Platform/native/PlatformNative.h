#pragma once
// Phần "Arduino tối thiểu" cho bản mô phỏng trên PC. Cài đặt nằm ở sim/PlatformNative.cpp.
// Header này cũng được lvgl (C) include qua LV_TICK_CUSTOM_INCLUDE nên phần C++ phải bọc __cplusplus.
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif
uint32_t millis(void);
uint32_t micros(void);
void     delay(uint32_t ms);
uint32_t esp_random(void);      // số ngẫu nhiên 32 bit (tên giống ESP-IDF để code chung dùng nguyên)
#ifdef __cplusplus
}
#endif

#ifndef PROGMEM
  #define PROGMEM
#endif

#ifdef __cplusplus
#include <stdarg.h>
#include <string>
#include <algorithm>

using String = std::string;   // Arduino String -> std::string (đủ cho c_str(), length(), ==, +)

#ifndef constrain
  #define constrain(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#endif

// Serial giả: in ra stdout
struct SerialStub {
    void begin(unsigned long) {}
    void flush() { fflush(stdout); }
    size_t print(const char *s)   { return (size_t)printf("%s", s); }
    size_t println(const char *s) { return (size_t)printf("%s\n", s); }
    size_t println()              { putchar('\n'); return 1; }
    size_t print(int v)           { return (size_t)printf("%d", v); }
    size_t println(int v)         { return (size_t)printf("%d\n", v); }
    int printf(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
        va_list ap; va_start(ap, fmt); int n = vprintf(fmt, ap); va_end(ap); return n;
    }
};
extern SerialStub Serial;
#include "FreeRtosShim.h"   // FreeRTOS + esp_timer giả bằng std::thread
#endif
