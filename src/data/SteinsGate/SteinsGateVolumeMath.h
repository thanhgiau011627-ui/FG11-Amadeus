#pragma once

#include <math.h>
#include <algorithm>
#include "SteinsGateVolumeQuestions.h"

namespace SteinsGateVolume {

    // Hàm chuẩn hóa F(V) đưa giá trị thực về khoảng âm lượng [0..100]
    inline uint8_t normalizeToVolume(float rawV) {
        if (!isfinite(rawV)) return 50;
        int v = static_cast<int>(roundf(rawV));
        if (v < 0) v = 0;       // chỉ phòng sai số dấu phẩy động ở biên 0 / 100
        if (v > 100) v = 100;
        return static_cast<uint8_t>(v);
    }

    inline float evalFormulaById(MathFormulaId formula, float v0, float s) {
        constexpr float PI_F = 3.14159265f;
        float u = fabsf(v0) * 0.01f;
        if (u > 1.0f) u = 1.0f;

        switch (formula) {
            case MathFormulaId::F1_EXP_SIN_PHASE: {
                float base = 100.0f * (expf(2.2f * u) - 1.0f) / (expf(2.2f) - 1.0f);
                return base * expf(-0.45f * s) + 32.0f * sinf(0.5f * PI_F * s);
            }
            case MathFormulaId::F2_INTEGRAL_POLY: {
                float base = 100.0f * u * u;
                return base * (1.0f - 0.25f * s) + (35.0f * s * s) - (10.0f * s * s * s);
            }
            case MathFormulaId::F3_LOG_RESONANCE: {
                float base = 100.0f * logf(1.0f + 19.0f * u) / logf(20.0f);
                return base * fabsf(cosf(0.5f * PI_F * s)) + 22.0f * logf(1.0f + 4.0f * s);
            }
            case MathFormulaId::F4_HYPERBOLIC: {
                float base = 100.0f * tanhf(2.5f * u) / tanhf(2.5f);
                return base * (1.0f - 0.36f * s) + 36.0f * (1.0f - expf(-2.0f * s));
            }
            case MathFormulaId::F5_KERR_DERIV: {
                float base = 100.0f * u + 10.0f * sinf(2.0f * PI_F * u);
                return base * (1.0f - 0.4f * s) + 30.0f * s * expf(-s) + 10.0f * s;
            }
            case MathFormulaId::F6_TAYLOR_CHAOS: {
                float base = 100.0f * (0.25f * u + 0.75f * u * u * u);
                float s2 = s * s;
                return base * (1.0f - 0.5f * s2 + (s2 * s2) / 24.0f) + 45.0f * s2 * (1.0f - 0.3f * s);
            }
            case MathFormulaId::F7_COSH_PHASE: {
                float base = 100.0f * (coshf(2.5f * u) - 1.0f) / (coshf(2.5f) - 1.0f);
                return base * (1.0f - 0.35f * s) + 35.0f * s * fabsf(cosf(v0 / 60.0f));
            }
            case MathFormulaId::F8_DAMPED_WAVE: {
                float base = 100.0f * (1.0f - expf(-3.0f * u)) / (1.0f - expf(-3.0f));
                return base * expf(-0.5f * s) * (0.5f + 0.5f * cosf(2.0f * PI_F * s)) + 36.0f * (1.0f - expf(-(s * s)));
            }
            case MathFormulaId::F9_RATIONAL_FLUX: {
                float base = 100.0f * (2.5f * u) / (1.0f + 1.5f * u);
                float denom = 1.0f + 0.01f * fabsf(v0);
                return base * (1.0f - 0.35f * s) + (34.0f * s) / denom;
            }
            case MathFormulaId::F10_OMEGA_SYNTH: {
                float sh = sinf(0.5f * PI_F * u);
                float base = 100.0f * sh * sh;
                float sp = sinf(PI_F * s);
                return base * (1.0f - 0.3f * sinhf(s)) + 28.0f * s + 20.0f * sp * sp;
            }
            default:
                return 100.0f * u;
        }
    }

} // namespace SteinsGateVolume