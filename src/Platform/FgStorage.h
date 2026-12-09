#pragma once
// ============================================================================
// FgStorage - lưu cặp khóa/giá trị bền vững (cấu hình, key, danh sách WiFi, thứ tự icon...).
// API giống hệt Preferences của Arduino (begin/end/get*/put*/remove/clear/isKey), nên code chỉ đổi tên kiểu:
//     Storage p;  if (p.begin("ns", false)) { p.putInt("k", 1); p.end(); }
//   ESP32 : Storage = Preferences (NVS), KHÔNG đổi hành vi, không tốn thêm gì.
//   PC    : lưu vào file văn bản (mặc định ./fg11_nvs.txt, đổi bằng biến môi trường FG11_NVS) - xem native/StorageNative.h
// Code chung không include <Preferences.h> trực tiếp, chỉ include "FgStorage.h".
// ============================================================================
#include "FgPlatform.h"

#if defined(PLATFORM_NATIVE)
  #include "native/StorageNative.h"
#else
  #include <Preferences.h>
  using Storage = Preferences;
#endif
