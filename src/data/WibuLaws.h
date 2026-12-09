#pragma once
// ============================================================================
// WibuLaws - dữ liệu + CẤU HÌNH thẻ luật Wibu (cơ chế gacha nằm ở Apps/WibuGachaEx, giao diện ở SummonScreen/SummonCards).
//
// Dữ liệu thẻ: WibuLawsData.{h,cpp}, SINH từ assets/wibu_laws_v2.json bằng scripts/make_wibu_laws.py (nằm trong flash).
//   THÊM THẺ = thêm một chương vào JSON rồi chạy script (id = số chương, duy nhất). Không phải sửa file C++ nào khác.
//
// Mọi con số/màu bên dưới là #define có #ifndef: ghi đè trong secrets.h hoặc build_flags (-DWIBU_PULL_COST=100 ...).
// Mảng theo độ hiếm viết theo thứ tự {N, R, SR, SSR, UR}.
// ============================================================================
#include <stddef.h>
#include <stdint.h>
#include "WibuLawsData.h"

#define WIBU_RARITY_COUNT 5
#define WIBU_RARITY_UR    4

// ---- Kinh tế gacha ----
#ifndef WIBU_TOKENS_START
#define WIBU_TOKENS_START 20000      // số dư ban đầu
#endif
#ifndef WIBU_PULL_COST
#define WIBU_PULL_COST 200           // tokens mỗi lượt rút
#endif
#ifndef WIBU_MULTI_PULL
#define WIBU_MULTI_PULL 8            // số lượt của "rút nhiều" (nhấn giữ vòng triệu hồi)
#endif
#ifndef WIBU_DAILY_TOKENS
#define WIBU_DAILY_TOKENS 400        // quà ngày đầu tiên vào màn Summon (kèm 1 thẻ ngẫu nhiên), đặt lại lúc 0 giờ
#endif
#ifndef WIBU_AI_TOKENS_MAX
#define WIBU_AI_TOKENS_MAX 50     // tool give_tokens của Amadeus: tối đa mỗi lần tặng
#endif
// ---- Tokens theo mood của Amadeus (WibuGachaEx::registerHooks nghe MoodEvents) ----
#ifndef WIBU_MOOD_EXIT_ANGRY
#define WIBU_MOOD_EXIT_ANGRY  (-20)  // thoát màn Amadeus khi đang giận: bị trừ
#define WIBU_MOOD_EXIT_SAD    (-10)  // thoát màn khi Amadeus đang buồn: bị trừ
#define WIBU_MOOD_EXIT_HAPPY  (10)   // thoát màn khi Amadeus đang vui: được thưởng
#define WIBU_MOOD_MAKEUP      (20)   // giận -> hết giận (làm hòa)
#define WIBU_MOOD_CHEER       (20)   // buồn -> vui/ngại (dỗ được)
#define WIBU_MOOD_HAPPY_GAIN  (30)    // bắt đầu vui
#define WIBU_MOOD_DAILY_CAP   1000    // tổng tokens THƯỞNG từ mood tối đa mỗi ngày (phạt không bị giới hạn; tokens không xuống dưới 0)
#endif
// ---- Daru (LabMembers #003): đổi thẻ lấy thưởng. Phần thưởng theo độ hiếm N,R,SR,SSR,UR: 0 = chưa có, 1 = ảnh nền ahri_10 (tới khi đổi buổi) ----
#ifndef WIBU_DARU_REWARD
#define WIBU_DARU_REWARD {0, 0, 1, 0, 0}
#endif
#define WIBU_REWARD_NONE 0
#define WIBU_REWARD_WALLPAPER 1
// ---- Thẻ lớn: avatar thành viên LabMembers theo độ hiếm N,R,SR,SSR,UR = Mayuri(2), Luka(6), Faris(7), Moeka(5), Kurisu(4) (id thành viên) ----
#ifndef WIBU_RARITY_AVATAR_MEMBER_ID
#define WIBU_RARITY_AVATAR_MEMBER_ID {2, 6, 7, 5, 4}
#endif
#define WIBU_BIG_CARD_H 172     // thẻ lớn (dạng đứng, nhỏ gọn): cao 172, avatar lồng bên trong cách viền 3 px
#define WIBU_BIG_CARD_W 166     // bề rộng thẻ lớn (căn giữa màn 320)
#define WIBU_BIG_CARD_X ((320 - WIBU_BIG_CARD_W) / 2)
#ifndef WIBU_MERGE_NEED
#define WIBU_MERGE_NEED 3            // số thẻ GIỐNG NHAU để ghép lên 1 bậc
#endif
#ifndef WIBU_TZ_OFFSET_SEC
#define WIBU_TZ_OFFSET_SEC 25200     // múi giờ để tính "0 giờ" (UTC+7, cùng mặc định TimeManager::init)
#endif

// ---- Tỉ lệ (điểm cơ bản, 10000 = 100%), tổng phải bằng 10000. UR 1.5% ----
#ifndef WIBU_RATE_BP
#define WIBU_RATE_BP { 6050, 2400, 1000, 400, 150 }
#endif
#ifndef WIBU_UR_RATEUP_BP
#define WIBU_UR_RATEUP_BP 6000       // 60% của các lượt ra UR rơi vào thẻ UR rate-up của ngày (= 1.2% tổng)
#endif
// Số bản trong kho rút mỗi thẻ: UR 2^0, SSR 2^1, SR 2^2, R 2^3, N 2^4. Rút ra UR thì làm đầy lại mọi kho.
#ifndef WIBU_POOL_COPIES
#define WIBU_POOL_COPIES(r) (1u << (WIBU_RARITY_UR - (r)))
#endif

// ---- Giao diện thẻ ----
#ifndef WIBU_RARITY_NAMES
#define WIBU_RARITY_NAMES { "N", "R", "SR", "SSR", "UR" }
#endif
// Màu chính theo độ hiếm: xanh lá, xanh dương, hồng, vàng, đỏ
#ifndef WIBU_RARITY_MAIN
#define WIBU_RARITY_MAIN { 0x2ECC71, 0x3B82F6, 0xFF4FA0, 0xFFC21A, 0xFF1E1E }
#endif
#ifndef WIBU_RARITY_CORE
#define WIBU_RARITY_CORE { 0xC6F6D5, 0xBFDBFE, 0xFFD1E6, 0xFFF0A8, 0xFFB3A6 }
#endif
#ifndef WIBU_CARD_BG_OPA
#define WIBU_CARD_BG_OPA 127          // độ đục nền thẻ (0..255)
#endif
#ifndef WIBU_CARD_BORDER_W
#define WIBU_CARD_BORDER_W 1
#endif
#ifndef WIBU_CARD_RADIUS
#define WIBU_CARD_RADIUS 2
#endif

// ---- Hiệu ứng triệu hồi theo độ hiếm (theo thẻ cao nhất trong lượt rút; cũng dùng khi ghép thẻ) ----
#ifndef WIBU_FX_BURST_MS
#define WIBU_FX_BURST_MS { 800, 900, 1000, 1250, 1700 }     // thời gian sóng ánh sáng lan tỏa
#endif
#ifndef WIBU_FX_FLASH_PEAK
#define WIBU_FX_FLASH_PEAK { 25, 32, 42, 58, 85 }            // độ đục tối đa lớp lóe (màu phép, không phải trắng)
#endif
#ifndef WIBU_FX_RAY_WIDTH
#define WIBU_FX_RAY_WIDTH { 2, 2, 2, 3, 4 }
#endif
#ifndef WIBU_FX_SHOCK2_MIN_RARITY
#define WIBU_FX_SHOCK2_MIN_RARITY 4  // từ độ hiếm này trở lên có thêm sóng xung kích thứ hai
#endif

// ---- Câu gửi Gemini khi nhấn giữ một thẻ: mẫu có các trường {rarity} {id} {part} {topic} {rule} {title} {editor} ----
#ifndef WIBU_LAW_PROMPT
#define WIBU_LAW_PROMPT \
    "Người dùng muốn nghe đánh giá về thẻ luật Wibu độ hiếm {rarity} (số {id}, {part}). " \
    "Chủ đề: {topic} Luật: {rule} " \
    "Hãy đọc luật này đúng giọng Amadeus, nhận xét ngắn 1-2 câu rồi hỏi người dùng nghĩ gì."
#endif

// ---- Truy cập ----
int         wibuLawIndexById(uint16_t id);          // -1 nếu không có
int         wibuRarityCardCount(int rarity);        // số thẻ của một độ hiếm
const char *wibuRarityName(int rarity);
uint32_t    wibuRarityMain(int rarity);
uint32_t    wibuRarityCore(int rarity);
uint16_t    wibuFxBurstMs(int rarity);
uint8_t     wibuFxFlashPeak(int rarity);
uint8_t     wibuFxRayWidth(int rarity);
// Thay các {trường} trong mẫu; trả độ dài (cắt vừa buffer, không vỡ UTF-8, luôn kết thúc bằng '\0')
size_t      wibuLawExpand(const char *tpl, int idx, char *out, size_t outSize);
size_t      wibuLawPrompt(int idx, char *out, size_t outSize);
// "Phần V: Đỉnh cao..." -> "Phần V"
size_t      wibuPartShort(int part, char *out, size_t outSize);
