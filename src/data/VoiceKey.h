#pragma once
// ============================================================================
// VoiceKey - "key" dạng CHỮ để đánh thức Amadeus bằng giọng nói, lưu trong NVS (không tốn heap lúc nhàn rỗi).
//   UIManager đưa key này cho phiên Gemini nghe nền; nghe đúng key thì Gemini gọi tool open_screen(amadeus).
//   Sửa key: giữ card_box của Kurisu ở LabMembersScreen.
// Mặc định rỗng = tắt tính năng. Muốn có sẵn key: #define AMADEUS_VOICE_KEY_DEFAULT "el psy kongroo" trong secrets.h
// ============================================================================
#include "FgPlatform.h"
#include "FgStorage.h"
#include <string.h>
#include "secrets.h"

#define VOICE_KEY_MAX 40        // tối đa 40 ký tự (+1 NUL)

namespace VoiceKey {

inline char &cacheLoaded() { static char c = 0; return c; }
inline char *cache() { static char k[VOICE_KEY_MAX + 1] = {0}; return k; }

inline void load() {
    if (cacheLoaded()) return;
    cacheLoaded() = 1;
    char *k = cache();
    k[0] = 0;
    Storage p;
    if (p.begin("vkey", true)) {
        if (p.isKey("k")) {
            String s = p.getString("k", "");
            strlcpy(k, s.c_str(), VOICE_KEY_MAX + 1);
            p.end();
            return;
        }
        p.end();
    }
#ifdef AMADEUS_VOICE_KEY_DEFAULT
    strlcpy(k, AMADEUS_VOICE_KEY_DEFAULT, VOICE_KEY_MAX + 1);
#endif
}

inline bool has() { load(); return cache()[0] != 0; }

inline void get(char *out, size_t n) {
    load();
    if (out && n) strlcpy(out, cache(), n);
}

// Lưu key (cắt khoảng trắng hai đầu; rỗng = xóa key). true nếu ghi NVS thành công
inline bool set(const char *text) {
    char buf[VOICE_KEY_MAX + 1];
    strlcpy(buf, text ? text : "", sizeof(buf));
    size_t n = strlen(buf);
    while (n && (buf[n - 1] == ' ' || buf[n - 1] == '\t' || buf[n - 1] == '\n')) buf[--n] = 0;
    char *s = buf;
    while (*s == ' ' || *s == '\t') s++;
    Storage p;
    bool ok = p.begin("vkey", false);
    if (ok) {
        ok = (p.putString("k", s) > 0) || s[0] == 0;
        p.end();
    }
    if (ok) { cacheLoaded() = 1; strlcpy(cache(), s, VOICE_KEY_MAX + 1); }
    return ok;
}

}  // namespace VoiceKey