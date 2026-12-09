// Tự sinh bởi scripts/make_wibu_laws.py từ wibu_laws_v2.json - đừng sửa tay.
#pragma once
#include <stdint.h>

#define WIBU_LAW_COUNT   37
#define WIBU_PART_COUNT  5

struct WibuLaw {
    uint16_t    id;        // số chương, duy nhất: khóa lưu NVS và số hiện trên thẻ
    uint8_t     rarity;    // 0..4 = N, R, SR, SSR, UR
    uint8_t     part;      // chỉ số trong WIBU_PARTS
    const char *topic;
    const char *rule;
};

extern const char *const WIBU_TITLE;
extern const char *const WIBU_EDITOR;
extern const char *const WIBU_TARGET;
extern const char *const WIBU_PARTS[WIBU_PART_COUNT];
extern const WibuLaw WIBU_LAWS[WIBU_LAW_COUNT];
// Số thẻ mỗi độ hiếm: 7, 8, 9, 9, 4
