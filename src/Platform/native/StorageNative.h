#pragma once
// Storage cho bản mô phỏng PC: cùng API với Preferences. Cài đặt ở sim/StorageNative.cpp.
// Dữ liệu giữ trong bộ nhớ, ghi ra file khi end() (nếu có thay đổi và không phải readOnly).
#include <stdint.h>
#include <stddef.h>
#include <string>
#include "PlatformNative.h"   // String = std::string

class Storage {
public:
    bool begin(const char *ns, bool readOnly = false);
    void end();
    bool clear();                          // xóa hết khóa của namespace hiện tại
    bool remove(const char *key);
    bool isKey(const char *key);

    size_t  putInt(const char *key, int32_t v);
    int32_t getInt(const char *key, int32_t def = 0);
    size_t   putUInt(const char *key, uint32_t v);
    uint32_t getUInt(const char *key, uint32_t def = 0);
    size_t   putUShort(const char *key, uint16_t v);
    uint16_t getUShort(const char *key, uint16_t def = 0);
    size_t putBool(const char *key, bool v);
    bool   getBool(const char *key, bool def = false);

    size_t putString(const char *key, const char *v);
    size_t putString(const char *key, const String &v) { return putString(key, v.c_str()); }
    String getString(const char *key, const String &def = String());

    size_t putBytes(const char *key, const void *data, size_t len);
    size_t getBytes(const char *key, void *out, size_t maxLen);

private:
    std::string ns;
    bool open = false, ro = true, dirty = false;
};
