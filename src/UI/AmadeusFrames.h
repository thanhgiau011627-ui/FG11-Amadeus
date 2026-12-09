// Tự sinh bởi scripts/build_amadeus_from_sheets.py (--dim 0.5 --iris-dim 0.5) - đừng sửa tay.
#ifndef AMADEUS_FRAMES_H
#define AMADEUS_FRAMES_H

#include <lvgl.h>

#define AMADEUS_PATCHED 1          // nền + mảnh: AmadeusScreen xếp 3 lớp (nền, mắt, miệng)
#define AMADEUS_FRAME_W 164
#define AMADEUS_FRAME_H 164
#define AMADEUS_MOOD_COUNT 1       // số bộ nền theo mood (mọi biểu cảm dùng chung nền, khác nhau ở mắt/miệng: kLook trong AmadeusScreen.cpp)
#define AMADEUS_MOUTH_W 31
#define AMADEUS_MOUTH_H 24
#define AMADEUS_FRAMES_SWAPPED 0   // 1 nếu LV_COLOR_16_SWAP 1

#if LV_COLOR_DEPTH != 16
#error "AmadeusFrames: frame là RGB565, cần LV_COLOR_DEPTH 16 trong lv_conf.h"
#endif
#if LV_COLOR_16_SWAP != AMADEUS_FRAMES_SWAPPED
#error "AmadeusFrames: lệch LV_COLOR_16_SWAP. Chạy lại build_amadeus_from_sheets.py (đổi AMADEUS_FRAMES_SWAPPED)"
#endif

// Tư thế mắt (chỉ số vào AvatarSet::eyes[]; mọi avatar dùng CHUNG bảng vai này, mỗi avatar tự gán mảnh ảnh cho từng vai)
enum AmadeusEye : uint8_t {
    AMADEUS_EYE_CLOSED,          // nhắm (dùng chung mọi mood)
    AMADEUS_EYE_CALM_OPEN,       // Calm: mở nhìn thẳng
    AMADEUS_EYE_CALM_WIDE,       // Calm: mở to
    AMADEUS_EYE_CALM_HALF,       // Calm: mở hé
    AMADEUS_EYE_CALM_LOW,        // Calm: mở hé thấp (gần nhắm)
    AMADEUS_EYE_SHY_REST,        // Shy: mở bình thường
    AMADEUS_EYE_SHY_GAZE_A,      // Shy: liếc sang một bên
    AMADEUS_EYE_SHY_GAZE_B,      // Shy: liếc lên
    AMADEUS_EYE_SHY_GAZE_C,      // Shy: liếc, mí hạ
    AMADEUS_EYE_SHY_WINK_L,      // nháy mắt trái (xong câu đùa)
    AMADEUS_EYE_SHY_WINK_R,      // nháy mắt phải
    AMADEUS_EYE_SHY_SURPRISE,    // ngạc nhiên, mở tròn (đi kèm miệng o)
    AMADEUS_EYE_Z_AMBER_BLUE,    // zodiac hổ phách/xanh dương
    AMADEUS_EYE_Z_RED_MINT,      // zodiac đỏ/bạc hà
    AMADEUS_EYE_Z_GREEN_PURPLE,  // zodiac lục/tím
    AMADEUS_EYE_Z_TEAL_ORANGE,   // zodiac ngọc/cam
    AMADEUS_EYE_Z_PINK_BLUE,     // zodiac hồng/xanh dương (chòm sao)
    AMADEUS_EYE_Z_YELLOW_PURPLE, // zodiac vàng/tím (chòm sao)
    AMADEUS_EYE_Z_TEAL_RED,      // zodiac ngọc/đỏ (chòm sao)
    AMADEUS_EYE_Z_PURPLE_GREEN,  // zodiac tím/lục (chòm sao)
    AMADEUS_EYE_Z_PURPLE_YELLOW, // zodiac tím/vàng
    AMADEUS_EYE_Z_GREEN_BLUE,    // zodiac lục/xanh dương
    AMADEUS_EYE_Z_PINK_ORANGE,   // zodiac hồng/cam
    AMADEUS_EYE_Z_GAZE_A,        // zodiac đảo mắt (ngọc/cam)
    AMADEUS_EYE_Z_GAZE_B,        // zodiac đảo mắt (tím/lục)
    AMADEUS_EYE_Z_HALF_A,        // zodiac mở hé (hồng/xanh)
    AMADEUS_EYE_Z_HALF_B,        // zodiac mở hé thấp (hồng/xanh)
    AMADEUS_EYE_L_AMBER_BLUE,    // zodiac mắt to hổ phách/xanh dương
    AMADEUS_EYE_L_RED_MINT,      // zodiac mắt to đỏ/bạc hà
    AMADEUS_EYE_L_GREEN_PURPLE,  // zodiac mắt to lục/tím
    AMADEUS_EYE_L_TEAL_PURPLE,   // zodiac mắt to ngọc/tím
    AMADEUS_EYE_COUNT
};
#define AMADEUS_EYE_Z_FIRST AMADEUS_EYE_Z_AMBER_BLUE     // các vai zodiac mở mắt liền nhau (xoay khung mỗi lần chớp)
#define AMADEUS_EYE_Z_COUNT 11

#define AMADEUS_EYE_L_FIRST AMADEUS_EYE_L_AMBER_BLUE     // các vai mắt TO liền nhau
#define AMADEUS_EYE_L_COUNT 4

// Kiểu miệng (chỉ số vào AvatarSet::mouths[])
enum AmadeusMouth : uint8_t {
    AMADEUS_MOUTH_CLOSED,   // khép
    AMADEUS_MOUTH_O,        // chữ o nhỏ
    AMADEUS_MOUTH_SMALL,    // hé mỏng
    AMADEUS_MOUTH_SMILE_S,  // hé, hơi cười
    AMADEUS_MOUTH_SMILE,    // cười rộng
    AMADEUS_MOUTH_MED,      // mở vừa
    AMADEUS_MOUTH_ROUND_M,  // mở vừa, tròn
    AMADEUS_MOUTH_BIG,      // mở to
    AMADEUS_MOUTH_SMIRK,    // cười mỉm khép (Happy lúc nghe)
    AMADEUS_MOUTH_ZDART,    // miệng khép riêng của bộ zodiac đảo mắt
    AMADEUS_MOUTH_COUNT
};

// Nhân vật (avatar). Thứ tự = chỉ số lưu NVS; thêm avatar: bảng AVATARS trong script + enum này
enum AmadeusAvatarId : uint8_t { AMADEUS_AVATAR_KURISU, AMADEUS_AVATAR_FRIEREN, AMADEUS_AVATAR_COUNT };

// Một bộ avatar: nền + bảng mắt/miệng + vị trí mảnh trên khung 164x164
struct AvatarSet {
    const char *name;
    const lv_img_dsc_t *base;
    const lv_img_dsc_t *const *eyes;      // [AMADEUS_EYE_COUNT]
    const lv_img_dsc_t *const *mouths;    // [AMADEUS_MOUTH_COUNT]
    int16_t eyeX, eyeY, mouthX, mouthY;
};
extern const AvatarSet amadeus_avatars[AMADEUS_AVATAR_COUNT];

#endif
