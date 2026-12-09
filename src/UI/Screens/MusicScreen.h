#pragma once
// MusicScreen: trình phát nhạc. Tự quét .mp3/.wav trong "/" và "/music" (thêm 1 cấp thư mục con) trên thẻ SD,
// chọn bài bằng cuộn danh sách, nút Prev / Play-Pause / Next / chế độ lặp, thanh tiến độ,
// visualizer 16 dải phổ thật. CHỈ giao diện: quét SD/danh sách/lặp/next-prev/tiến độ nằm trong MusicEx.
// Rời màn hình thì nhạc dừng (MusicEx::release giải phóng heap cho AI).

#include "FgPlatform.h"
#include "BaseScreen.h"
#include "MusicEx.h"

// ---- TÙY BIẾN RIÊNG CỦA MÀN HÌNH NÀY ----
#define MUS_AUTOPLAY         0       // 1: vào màn hình là phát bài đầu

class MusicScreen : public BaseScreen {
public:
    MusicScreen();
    ~MusicScreen() override;

    void build(lv_obj_t *parent = nullptr) override;
    void tick() override {}
    void destroy() override;

private:
    // widget
    lv_obj_t *back_btn = nullptr;
    lv_obj_t *count_lbl = nullptr;
    lv_obj_t *bars[MUS_BANDS] = {nullptr};
    lv_obj_t *name_lbl = nullptr;
    lv_obj_t *progress = nullptr;
    lv_obj_t *state_lbl = nullptr;
    lv_obj_t *roller = nullptr;
    lv_obj_t *play_lbl = nullptr;
    lv_obj_t *mode_lbl = nullptr;
    lv_timer_t *timer = nullptr;
    uint8_t tickN = 0;

    void refreshInfo();
    void onTimer();

    static void back_cb(lv_event_t *e);
    static void play_cb(lv_event_t *e);
    static void prev_cb(lv_event_t *e);
    static void next_cb(lv_event_t *e);
    static void mode_cb(lv_event_t *e);
    static void roller_cb(lv_event_t *e);
    static void timer_cb(lv_timer_t *t);
};