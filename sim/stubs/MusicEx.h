#pragma once
// Giả lập MusicEx: 16 dải phổ nhảy theo thời gian
#include <stdint.h>
#include "FgPlatform.h"
#define MUS_BANDS 16
class MusicEx {
public:
    static MusicEx &getInstance() { static MusicEx m; return m; }
    void levels(uint8_t out[MUS_BANDS]) {
        float t = millis() * 0.004f;
        for (int i = 0; i < MUS_BANDS; i++) {
            float v = 0.5f + 0.5f * sinf(t * (1.0f + i * 0.13f) + i);
            out[i] = (uint8_t)(v * v * 255.0f);
        }
    }
};