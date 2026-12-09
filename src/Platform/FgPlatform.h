#pragma once
// ============================================================================
// FgPlatform.h - cổng vào DUY NHẤT thay cho <Arduino.h> trong code dùng chung (UI, logic, widget).
//   ESP32 (mặc định)      : chỉ include <Arduino.h>, hành vi y hệt trước đây.
//   PC / mô phỏng (native): -D PLATFORM_NATIVE -> native/PlatformNative.h cung cấp millis(), delay(), Serial, esp_random()...
// Quy tắc: file chung chỉ #include "FgPlatform.h"; không include <Arduino.h>, <WiFi.h>... trực tiếp (lưu cấu hình: dùng "FgStorage.h")
// (các thứ đó sẽ lần lượt được gói thành cổng riêng trong src/Platform/ ở các bước sau).
// ============================================================================
#if defined(PLATFORM_NATIVE)
  #include "native/PlatformNative.h"
#else
  #include <Arduino.h>
#endif
