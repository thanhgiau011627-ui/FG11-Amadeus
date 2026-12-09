#pragma once
// ============================================================================
// SummonCards - trang "Cards" của màn Summon: danh sách thẻ đang sở hữu (2 thẻ lớn cạnh nhau mỗi màn, vuốt ngang / nút < > lật trang, chia mục theo độ hiếm),
// chạm thẻ (>= WIBU_MERGE_NEED bản) để ghép hết một lần, giữ thẻ để gửi Amadeus, hàng nút dưới: Back | MERGE | Swap(sắp có).
// Chỉ dựng HAI thẻ và tái sử dụng khi lật trang (LV_MEM chỉ 32 KB).
// Logic ghép/kho nằm ở WibuGachaEx; trang này chỉ gọi và báo kết quả cho màn chủ qua Host.
// ============================================================================
#include <lvgl.h>
#include "WibuGachaEx.h"

class SummonCards {
public:
    struct Host {
        void *ctx = nullptr;
        void (*onBack)(void *ctx) = nullptr;                          // nút Back
        void (*onAmadeus)(void *ctx, int idx) = nullptr;              // giữ thẻ -> gửi Amadeus xem xét
        void (*onMerged)(void *ctx, const WibuPull *results, int n) = nullptr; // đã ghép xong n lần (màn chủ đóng trang + chiếu hiệu ứng)
    };

    void open(lv_obj_t *parent, const Host &h);
    void close();                      // xóa trang (bất đồng bộ, an toàn khi gọi trong sự kiện của chính trang)
    void forget() { if (kick) { lv_timer_del(kick); kick = nullptr; } root = nullptr; card[0] = card[1] = nullptr; empty = nullptr; slot = nullptr; }   // parent đã bị xóa
    bool isOpen() const { return root != nullptr; }

private:
    Host host;
    lv_obj_t *root = nullptr, *card[2] = {nullptr, nullptr}, *empty = nullptr, *slot = nullptr, *slotLbl = nullptr;
    lv_obj_t *chip[WIBU_RARITY_COUNT] = {};
    lv_obj_t *chipLbl[WIBU_RARITY_COUNT] = {};
    int16_t  list[WIBU_LAW_COUNT];
    int      n = 0, cur = 0;
    int      dx = 0, dy = 0, startX = 0, startY = 0;
    bool     longFired = false, swiped = false, moved = false;
    lv_timer_t *kick = nullptr;        // dựng lại thẻ một lần sau khi mở (xem open())

    void refresh();
    void restoreCardPos();
    bool mergeable(int k);             // thẻ thứ k (0/1) của trang hiện tại ghép được?
    void turn(int dir);
    static void cardCb(lv_event_t *e);
    static void chipCb(lv_event_t *e);
    static void pageCb(lv_event_t *e);
    static void kickCb(lv_timer_t *t);
    static void backCb(lv_event_t *e);
};
