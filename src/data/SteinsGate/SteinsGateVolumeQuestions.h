#pragma once

#include <stdint.h>

namespace SteinsGateVolume {

    // 10 hàm toán học tương ứng 10 câu hỏi (f1..f10)
    enum class MathFormulaId : uint8_t {
        F1_EXP_SIN_PHASE  = 0,  // Câu 1: Pha mũ lượng tử
        F2_INTEGRAL_POLY  = 1,  // Câu 2: Tích phân đa thức
        F3_LOG_RESONANCE  = 2,  // Câu 3: Cộng hưởng Logarit
        F4_HYPERBOLIC     = 3,  // Câu 4: Siêu phẳng Hyperbolic
        F5_KERR_DERIV     = 4,  // Câu 5: Đạo hàm khe hở Kerr
        F6_TAYLOR_CHAOS   = 5,  // Câu 6: Chuỗi Taylor hỗn loạn
        F7_COSH_PHASE     = 6,  // Câu 7: Thế năng Cosh lượng tử
        F8_DAMPED_WAVE    = 7,  // Câu 8: Sóng lượng tử tắt dần
        F9_RATIONAL_FLUX  = 8,  // Câu 9: Thông lượng hữu tỷ phi tuyến
        F10_OMEGA_SYNTH   = 9,  // Câu 10: Tổng hợp Omega lượng tử
        COUNT             = 10
    };

    inline constexpr uint8_t QUESTION_COUNT = static_cast<uint8_t>(MathFormulaId::COUNT);

    constexpr const char* formulaName(MathFormulaId id) {
        switch (id) {
            case MathFormulaId::F1_EXP_SIN_PHASE: return "f1: Quantum Exp Phase";
            case MathFormulaId::F2_INTEGRAL_POLY: return "f2: Poly Integral";
            case MathFormulaId::F3_LOG_RESONANCE: return "f3: Log Resonance";
            case MathFormulaId::F4_HYPERBOLIC:    return "f4: Hyperbolic Plane";
            case MathFormulaId::F5_KERR_DERIV:    return "f5: Kerr Gap Deriv";
            case MathFormulaId::F6_TAYLOR_CHAOS:  return "f6: Taylor Chaos";
            case MathFormulaId::F7_COSH_PHASE:    return "f7: Cosh Potential";
            case MathFormulaId::F8_DAMPED_WAVE:   return "f8: Damped Q-Wave";
            case MathFormulaId::F9_RATIONAL_FLUX: return "f9: Nonlinear Flux";
            case MathFormulaId::F10_OMEGA_SYNTH:  return "f10: Omega Synth";
            default:                              return "f1: Quantum Exp Phase";
        }
    }

    struct VolumeOption {
        const char* text;     // Chuỗi đáp án
        float v0;             // Giá trị v0 (dùng khi trả lời sai)
        bool isCorrect;       // true = đúng, false = sai
    };

    struct VolumeQuestion {
        uint8_t id;                   // ID câu hỏi (1..10)
        const char* question;         // Nội dung câu hỏi
        VolumeOption options[4];      // 4 đáp án A, B, C, D
        MathFormulaId questionFormula;// Hàm f_k gắn với câu hỏi (dùng khi trả lời sai)
    };

    // inline constexpr (C++17): chỉ tồn tại 1 bản duy nhất trong Flash dù #include ở nhiều .cpp
    inline constexpr VolumeQuestion QUESTIONS[QUESTION_COUNT] = {
        {
            1,
            "Which Divergence number appears on Okabe's first D-Mail?",
            {
                {"A. 0.571024%", -20.0f, false},
                {"B. 1.048596%",  45.0f, true},
                {"C. 1.130205%",  10.0f, false},
                {"D. 0.000000%", -55.0f, false}
            },
            MathFormulaId::F1_EXP_SIN_PHASE
        },
        {
            2,
            "In Steins;Gate 0, which Divergence marks Amadeus?",
            {
                {"A. 1.048596%",   5.0f, false},
                {"B. 0.337187%", -35.0f, false},
                {"C. 1.130205%",  50.0f, true},
                {"D. 2.615074%", -45.0f, false}
            },
            MathFormulaId::F2_INTEGRAL_POLY
        },
        {
            3,
            "Who is Lab Mem 004 and the prototype of AI Amadeus?",
            {
                {"A. Shiina Mayuri",  -15.0f, false},
                {"B. Kiryu Moeka",    -40.0f, false},
                {"C. Makise Kurisu",   55.0f, true},
                {"D. Amane Suzuha",     5.0f, false}
            },
            MathFormulaId::F3_LOG_RESONANCE
        },
        {
            4,
            "Which device combines a microwave and phone for D-Mail?",
            {
                {"A. Divergence Meter",             -25.0f, false},
                {"B. Time Leap Machine",             10.0f, false},
                {"C. IBN 5100",                     -15.0f, false},
                {"D. PhoneWave (name to change)",    45.0f, true}
            },
            MathFormulaId::F4_HYPERBOLIC
        },
        {
            5,
            "How does the Time Leap Machine transmit memory data?",
            {
                {"A. Ultra-low frequency radio",     -15.0f, false},
                {"B. X-rays via SERN Kerr blackhole", 50.0f, true},
                {"C. SERN satellite optical fiber",  -30.0f, false},
                {"D. Onboard SD memory card",        -65.0f, false}
            },
            MathFormulaId::F5_KERR_DERIV
        },
        {
            6,
            "Which vintage computer decrypts SERN's database?",
            {
                {"A. IBM System/360", -20.0f, false},
                {"B. IBN 5100",        55.0f, true},
                {"C. Altair 8800",    -35.0f, false},
                {"D. Sharp X68000",   -15.0f, false}
            },
            MathFormulaId::F6_TAYLOR_CHAOS
        },
        {
            7,
            "What happens to Mayuri's pocket watch when fate nears?",
            {
                {"A. Triggers Time Leap Machine",    -25.0f, false},
                {"B. Unlocks SERN server room",      -45.0f, false},
                {"C. Stops at the fateful moment",    45.0f, true},
                {"D. Measures Amadeus EM signal",    -15.0f, false}
            },
            MathFormulaId::F7_COSH_PHASE
        },
        {
            8,
            "What alias does Okabe use against the Organization?",
            {
                {"A. John Titor",    -15.0f, false},
                {"B. Hououin Kyouma", 60.0f, true},
                {"C. Leskinen",      -75.0f, false},
                {"D. Super Hacka",    10.0f, false}
            },
            MathFormulaId::F8_DAMPED_WAVE
        },
        {
            9,
            "Who claims to be from 2036 on the @channel board?",
            {
                {"A. Hashida Itaru",  -20.0f, false},
                {"B. Amane Suzuha",    50.0f, true},
                {"C. Faris NyanNyan", -30.0f, false},
                {"D. Urushibara Luka",-25.0f, false}
            },
            MathFormulaId::F9_RATIONAL_FLUX
        },
        {
            10,
            "What is Hououin Kyouma's signature catchphrase?",
            {
                {"A. Tuturu~!",          -10.0f, false},
                {"B. El Psy Kongroo.",    60.0f, true},
                {"C. Deceive the world.", 15.0f, false},
                {"D. Chaos Gate opened!",-35.0f, false}
            },
            MathFormulaId::F10_OMEGA_SYNTH
        }
    };

    struct AnswerEvalResult {
        bool valid;
        bool isCorrect;
        float v0;
        MathFormulaId questionFormula;
    };

    inline AnswerEvalResult evaluateAnswer(uint8_t questionIndex, uint8_t optionIndex) {
        if (questionIndex >= QUESTION_COUNT || optionIndex >= 4) {
            return {false, false, 0.0f, MathFormulaId::F1_EXP_SIN_PHASE};
        }

        const VolumeQuestion& q = QUESTIONS[questionIndex];
        const VolumeOption& opt = q.options[optionIndex];
        return {true, opt.isCorrect, opt.v0, q.questionFormula};
    }

} // namespace SteinsGateVolume