#pragma once
// ============================================================================
// AmadeusMoods.h - danh sách biểu cảm của Amadeus (không phụ thuộc gì, include được ở mọi nơi).
//
// THÊM MỘT BIỂU CẢM: thêm 1 dòng X("tên model dùng", bộ ảnh avatar, "[NHÃN]", màu nhãn) vào CUỐI AMADEUS_MOOD_LIST
//   (vị trí = giá trị ai_mood; không chèn giữa vì các chỉ số AI_MOOD_* bên dưới và dữ liệu cũ dựa vào vị trí).
//   bộ ảnh avatar: 0 = calm, 1 = shy (hiện chỉ có 2 bộ ảnh). Biểu cảm mới chưa có ảnh riêng dùng lại bộ 0/1, chỉ khác nhãn + màu.
//   "angry" (AI_MOOD_ANGRY) không vẽ avatar: avatar_box chuyển sang giao diện terminal như CONNECTING.
// Hiệu ứng tokens theo mood (WibuGachaEx) dùng các chỉ số AI_MOOD_* dưới đây.
// ============================================================================
#define AMADEUS_MOOD_LIST(X) \
    X("calm",   0, "[CALM]",  0x00E5FF) \
    X("shy",    1, "[SHY]",   0xFF66AA) \
    X("angry",  0, "[AGRY]",  0xFF3333) \
    X("happy",  0, "[HAPPY]", 0xFFD84D) \
    X("sad",    0, "[SAD]",   0x6FA8FF) \
    X("sleepy", 0, "[ZZZ]",   0xB39DDB)

#define AI_MOOD_CALM   0
#define AI_MOOD_SHY    1
#define AI_MOOD_ANGRY  2   // không vẽ avatar: avatar_box hiện terminal như CONNECTING
#define AI_MOOD_HAPPY  3
#define AI_MOOD_SAD    4
#define AI_MOOD_SLEEPY 5

static inline int aiMoodCount() {
    int n = 0;
#define X(a, b, c, d) n++;
    AMADEUS_MOOD_LIST(X)
#undef X
    return n;
}
static inline int aiMoodArt(int m) {
    static const unsigned char t[] = {
#define X(a, art, c, d) art,
        AMADEUS_MOOD_LIST(X)
#undef X
    };
    return (m >= 0 && m < (int)sizeof(t)) ? t[m] : 0;
}
static inline const char *aiMoodTag(int m) {
    static const char *const t[] = {
#define X(a, b, tag, d) tag,
        AMADEUS_MOOD_LIST(X)
#undef X
    };
    return (m >= 0 && m < (int)(sizeof(t) / sizeof(t[0]))) ? t[m] : t[0];
}
static inline unsigned aiMoodColor(int m) {
    static const unsigned t[] = {
#define X(a, b, c, col) col,
        AMADEUS_MOOD_LIST(X)
#undef X
    };
    return (m >= 0 && m < (int)(sizeof(t) / sizeof(t[0]))) ? t[m] : t[0];
}
