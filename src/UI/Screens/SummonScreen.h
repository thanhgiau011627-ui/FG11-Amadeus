#ifndef SUMMON_SCREEN_H
#define SUMMON_SCREEN_H

// Màn Summon = gacha thẻ luật Wibu. Toàn bộ luật chơi (tokens, tỉ lệ, kho, ghép, quà ngày) nằm ở Apps/WibuGachaEx,
// dữ liệu thẻ ở data/WibuLaws*; màn này chỉ lo giao diện + hiệu ứng (màu/cường độ theo độ hiếm: macro trong data/WibuLaws.h).
#include "BaseScreen.h"
#include "SummonCards.h"

class SummonScreen : public BaseScreen {
public:
    bool showStatusBar() const override { return false; }
    // Chạm đúp nhanh là cách rút x1 liên tiếp: không để GestureNav đổi thành goBack
    bool onDoubleTap() override { return true; }
    // Đang xem kết quả / trang Cards thì tắt vuốt toàn cục (vuốt mép sẽ lẫn với kéo thẻ)
    uint8_t gestureMask() const override { return (resRoot || cards.isOpen()) ? GM_NONE : GM_ALL; }

    SummonScreen();
    ~SummonScreen() override;

    // SteinsGateScreen gọi ngay trước khi chuyển sang SUMMON ở luồng khởi động: màn này chờ YouTube nạp kho ID rồi tự vào AMADEUS
    // (trừ khi người dùng đã chạm màn hình). Mở từ HOME (không gọi hàm này) thì không tự thoát.

    void build(lv_obj_t *parent = nullptr) override;
    void tick() override;
    void destroy() override;

private:
    static constexpr int RUNE_DOTS = 12;
    static constexpr int LIGHT_RAYS = 8;
    enum Source : uint8_t { SRC_PULL, SRC_DAILY, SRC_MERGE };

    // ---- hiệu ứng ma pháp ----
    lv_obj_t *ring_out = nullptr, *ring_mid = nullptr, *ring_in = nullptr;
    lv_obj_t *tri1_line = nullptr, *tri2_line = nullptr, *star_line = nullptr;
    lv_obj_t *pulse_ring = nullptr, *pulse_ring2 = nullptr, *flash_box = nullptr;
    lv_obj_t *dots[RUNE_DOTS] = {nullptr};
    lv_obj_t *rays[LIGHT_RAYS] = {nullptr};
    lv_point_t tri1_pts[4] = {}, tri2_pts[4] = {}, star_pts[6] = {};
    lv_point_t ray_pts[LIGHT_RAYS][2] = {};

    float    base_deg = 0.0f;
    uint32_t last_ms = 0, summon_ms = 0;
    bool     burst_fired = false;
    uint16_t fx_burst = 800;      // thông số hiệu ứng của lần triệu hồi hiện tại (theo độ hiếm)
    uint8_t  fx_flash = 25;
    bool     fx_shock2 = false;

    // ---- HUD ----
    lv_obj_t *tokLbl = nullptr, *hintLbl = nullptr, *rateLbl = nullptr;
    uint32_t hint_until = 0;
    lv_obj_t *cntLbl = nullptr;   // "[UR]: n" mỗi độ hiếm, dưới nhãn rate-up (góc phải trên): chạm để mở trang Cards
    SummonCards cards;

    // ---- kết quả ----
    WibuPull res[WIBU_MULTI_PULL];
    int      resN = 0;
    Source   src = SRC_PULL;
    int      fxRarity = 0;
    bool     pending = false;     // đang chạy hiệu ứng, chờ lộ thẻ
    lv_obj_t *resRoot = nullptr, *popup = nullptr;
    int      popupIdx = -1;
    lv_obj_t *tiles[WIBU_MULTI_PULL] = {nullptr};
    lv_obj_t *btn1 = nullptr, *btn8 = nullptr, *btnOk = nullptr;

    // ---- luồng khởi động / quà ngày ----
    bool     long_pressed = false;
    bool     dailyDone = false;
    uint32_t enter_ms = 0, dailyChk = 0;

    void startSummon(int rarity);                 // rarity < 0: hiệu ứng chờ (không có kết quả)
    void applyMagicColor(uint32_t mainCol, uint32_t coreCol);
    void doPull(int n);
    void beginReveal(Source s);
    void showResults();
    void closeResults();
    void openCards();
    void openAmadeusWith(int idx);
    void refreshHud();
    void refreshCounts();
    void setHint(const char *text, uint32_t color, uint32_t ms);
    void showDefaultHint();

    static void screen_click_cb(lv_event_t *e);
    static void counts_click_cb(lv_event_t *e);
    static void result_btn_cb(lv_event_t *e);
    static void tile_cb(lv_event_t *e);
    static void big_cb(lv_event_t *e);
    static void popup_cb(lv_event_t *e);
    static void host_back(void *ctx);
    static void host_amadeus(void *ctx, int idx);
    static void host_merged(void *ctx, const WibuPull *r, int n);
};

#endif
