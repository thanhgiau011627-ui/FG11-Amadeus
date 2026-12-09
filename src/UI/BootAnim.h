// Tự sinh bởi scripts/make_boot_anim.py - đừng sửa tay.
#pragma once
#include <lvgl.h>

#if LV_COLOR_DEPTH != 16 || LV_COLOR_16_SWAP != 0
#error "BootAnim cần LV_COLOR_DEPTH 16, LV_COLOR_16_SWAP 0"
#endif

#define BOOT_ANIM_W 160
#define BOOT_ANIM_H 90
#define BOOT_ANIM_COUNT 30
#define BOOT_ANIM_PERIOD_MS 60

struct BootAnimFrame {
    const lv_img_dsc_t *img;   // nullptr = frame đen hoàn toàn
    int16_t x, y;              // vị trí trong vùng BOOT_ANIM_W x BOOT_ANIM_H
};

extern const BootAnimFrame boot_anim_frames[BOOT_ANIM_COUNT];
