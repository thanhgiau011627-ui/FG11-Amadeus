#pragma once
// ============================================================================
// WibuGachaEx - cơ chế gacha thẻ luật Wibu (không có giao diện; SummonScreen/SummonCards chỉ gọi hàm ở đây).
//
//  * Tokens: bắt đầu WIBU_TOKENS_START, mỗi lượt rút -WIBU_PULL_COST, lưu NVS. addTokens() cho tool của Amadeus sau này.
//  * Tỉ lệ độ hiếm WIBU_RATE_BP (UR 1.5%). UR: WIBU_UR_RATEUP_BP (80%) rơi vào thẻ UR "rate-up" của ngày (đổi theo ngày),
//    phần còn lại chia cho các UR khác.
//  * Kho rút (pool): mỗi thẻ có WIBU_POOL_COPIES(độ hiếm) bản (UR 1, SSR 2, SR 4, R 8, N 16). Rút thẻ nào trừ một bản của thẻ đó;
//    kho độ hiếm nào cạn thì làm đầy lại riêng độ hiếm đó; rút ra UR thì làm đầy lại MỌI kho.
//  * Kho thẻ sở hữu: số lượng theo ID thẻ (lưu NVS theo ID nên thêm/bớt thẻ trong JSON không làm lệch dữ liệu).
//  * Ghép: WIBU_MERGE_NEED thẻ giống nhau -> 1 thẻ ngẫu nhiên độ hiếm cao hơn 1 bậc (UR không ghép được).
//  * Quà ngày: lần đầu mỗi ngày (0 giờ theo WIBU_TZ_OFFSET_SEC) vào màn Summon: +WIBU_DAILY_TOKENS và 1 thẻ ngẫu nhiên
//    theo tỉ lệ. (Đổi thẻ để sau.)
// Chỉ gọi từ UI_Task (không khóa).
// ============================================================================
#include <stdint.h>
#include <atomic>
#include "data/WibuLaws.h"

struct WibuPull {
    int16_t idx;       // chỉ số trong WIBU_LAWS
    uint8_t rarity;
    bool    isNew;     // lần đầu sở hữu thẻ này
};

class WibuGachaEx {
public:
    static WibuGachaEx &getInstance();

    // ---- Tokens ----
    int32_t tokens();
    void    addTokens(int32_t delta);        // delta âm = trừ; không xuống dưới 0
    bool    canPull(int n);
    // An toàn từ task khác (vd AI_WS_Task của Amadeus): chỉ cộng vào hàng đợi, UI_Task áp dụng + lưu NVS ở lần gọi kế tiếp.
    static void postTokens(int32_t delta);
    static bool hasPendingTokens();

    // ---- Rút ----
    // Rút n lượt, trừ n*WIBU_PULL_COST. Trả n (đã ghi vào out[0..n-1]) hoặc 0 nếu không đủ tokens / n không hợp lệ.
    int     pull(int n, WibuPull *out);

    // ---- Quà ngày ----
    bool    dailyReady();                    // có giờ hợp lệ và hôm nay chưa nhận
    bool    claimDaily(WibuPull *card, int32_t *tokensGiven);

    // ---- Mood của Amadeus ----
    static void registerHooks();              // gọi 1 lần ở setup(): nghe MoodEvents (thoát màn / đổi mood) để thưởng/phạt tokens
    static int  moodExitDelta(int mood);      // tokens thay đổi khi thoát màn lúc đang ở mood này (chỉ số AI_MOOD_*)
    static int  moodChangeDelta(int from, int to);
    void        applyMood(int delta);         // delta > 0 bị giới hạn WIBU_MOOD_DAILY_CAP/ngày (cần giờ hợp lệ); delta < 0 trừ thẳng

    // ---- Cấu hình thưởng mood (Okabe chỉnh ở LabMembers; lưu NVS) ----
    int      moodScalePct();                  // % nhân vào tokens THƯỞNG từ mood (0..300), mặc định 100
    int      moodDailyCap();                  // trần tokens thưởng từ mood mỗi ngày, mặc định WIBU_MOOD_DAILY_CAP
    void     setMoodConfig(int scalePct, int dailyCap);

    // ---- Okabe: xem / sửa các giá trị lưu NVS (namespace "wibu") ----
    struct NvsView { int32_t tok; uint32_t dayClaimed, today, moodDay; int32_t moodGain, moodScale, moodCap; int kinds, total; };
    void     nvsView(NvsView *v);
    void     nvsEdit(int32_t newTokens, bool clearDaily, bool clearMoodToday);   // newTokens < 0 = giữ nguyên

    // ---- Daru: đổi thẻ ----
    int      pickDaruWant();                  // thẻ Daru muốn (ngẫu nhiên trong các độ hiếm có thưởng); -1 nếu không có
    int      daruRewardFor(int idx);          // WIBU_REWARD_* của thẻ này
    int      daruTrade(int idx);              // đổi 1 bản: trả WIBU_REWARD_*; WIBU_REWARD_NONE nếu không có thẻ / không có thưởng (không trừ thẻ)

    // ---- Rate-up ----
    int     rateUpIdx();                     // chỉ số thẻ UR rate-up hôm nay, -1 nếu chưa có thẻ UR nào
    uint32_t today();                        // số ngày cục bộ (0 = chưa có giờ hợp lệ)

    // ---- Kho thẻ ----
    uint16_t count(int idx);
    int      rarityTotal(int rarity);         // tổng số bản đang có của mọi thẻ thuộc độ hiếm này
    int      ownedKinds();                   // số loại thẻ đang sở hữu
    // Điền out[] bằng chỉ số thẻ đang sở hữu, sắp theo độ hiếm tăng dần rồi theo thứ tự bảng; trả số thẻ (<= max)
    int      listOwned(int16_t *out, int max);

    // ---- Ghép ----
    bool    canMerge(int idx);
    bool    merge(int idx, WibuPull *out);
    int     mergeAll(int idx, WibuPull *out, int maxOut);   // ghép liên tiếp tới khi hết (< WIBU_MERGE_NEED bản) hoặc đủ maxOut lần; trả số lần ghép

    // Chỉ để kiểm thử: xóa kho + tokens về mặc định (cũng xóa NVS)
    void    resetAll();

private:
    WibuGachaEx() {}
    void load();
    void save();
    void refillRarity(int r);
    void refillAll();
    int  pickRarity();
    int  pickCard(int rarity, bool usePool);
    int  drawOne();                          // chọn theo tỉ lệ + kho, ghi kho thẻ, đã xử lý reset kho
    void addCard(int idx, WibuPull *out);

    void drainPending();
    static std::atomic<int32_t> pendingTok;
    bool     loaded = false;
    int32_t  tok = 0;
    uint32_t dayClaimed = 0;
    int32_t  moodScale = 100;
    int32_t  moodCap = WIBU_MOOD_DAILY_CAP;
    uint32_t moodDay = 0;
    int32_t  moodGain = 0;
    uint16_t cnt[WIBU_LAW_COUNT] = {};
    uint8_t  pool[WIBU_LAW_COUNT] = {};
};
