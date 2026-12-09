#include "SummonCards.h"
#include "WibuCard.h"
#include <stdio.h>
#include <stdlib.h>

LV_FONT_DECLARE(vietnamese_font);

// Hai thẻ cạnh nhau trên một màn (cùng kiểu thẻ lớn nhưng hẹp hơn): thẻ k hiển thị list[cur + k]
static constexpr int CARD_W = 152, CARD_GAP = 4, CARD_Y = 27, CARD_H = 166;   // mép trái/phải khớp hàng nút dưới (x 6..314), chừa 5 px phía trên hàng nút
static constexpr int CARD_X0 = (320 - 2 * CARD_W - CARD_GAP) / 2;
static constexpr int cardX(int k) { return CARD_X0 + k * (CARD_W + CARD_GAP); }
static constexpr int SWIPE_PX = 40;           // vuốt ngang tối thiểu để lật trang (đổi ngay khi ngón tay đi đủ xa, không chờ nhả)
static constexpr int ROW_Y = 198, ROW_H = 38;

static lv_obj_t *mkButton(lv_obj_t *parent, int x, int w, const char *text, uint32_t col, bool enabled) {
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, ROW_Y);
    lv_obj_set_size(b, w, ROW_H);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(b, 4, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(col), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(col), 0);
    lv_obj_set_style_bg_opa(b, enabled ? 40 : 10, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &vietnamese_font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(enabled ? 0xFFFFFF : 0x6B7280), 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    if (enabled) lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE); else lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
    return b;
}

void SummonCards::open(lv_obj_t *parent, const Host &h) {
    if (root || !parent) return;
    host = h;
    dx = dy = 0;
    longFired = false;

    root = lv_obj_create(parent);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, 320, 240);
    lv_obj_set_style_bg_color(root, lv_color_hex(0x05070D), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);      // chặn chạm xuống lớp dưới

    // Hàng chip độ hiếm (mục): chạm = nhảy tới thẻ đầu tiên của độ hiếm đó
    for (int r = 0; r < WIBU_RARITY_COUNT; r++) {
        lv_obj_t *c = lv_obj_create(root);
        lv_obj_remove_style_all(c);
        lv_obj_set_pos(c, 12 + r * 60, 3);
        lv_obj_set_size(c, 56, 21);
        lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(c, 4, 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(wibuRarityMain(r)), 0);
        lv_obj_add_event_cb(c, chipCb, LV_EVENT_CLICKED, this);
        lv_obj_t *l = lv_label_create(c);
        lv_obj_set_style_text_font(l, &vietnamese_font, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(wibuRarityMain(r)), 0);
        lv_obj_center(l);
        chip[r] = c;
        chipLbl[r] = l;
    }

    // Hàng nút dưới: Back | < | trạng thái ghép | > | Swap (sắp có)
    lv_obj_t *back = mkButton(root, 6, 60, "< Back", 0x00E5CC, true);
    lv_obj_add_event_cb(back, backCb, LV_EVENT_CLICKED, this);
    lv_obj_t *pb = mkButton(root, 70, 40, "<", 0x9CA3AF, true);
    lv_obj_set_user_data(pb, (void *)(intptr_t)-1);
    lv_obj_add_event_cb(pb, pageCb, LV_EVENT_CLICKED, this);
    slot = mkButton(root, 114, 92, "MERGE", 0xFFC21A, true);
    lv_obj_clear_flag(slot, LV_OBJ_FLAG_CLICKABLE);
    slotLbl = lv_obj_get_child(slot, 0);
    lv_obj_t *nb = mkButton(root, 210, 40, ">", 0x9CA3AF, true);
    lv_obj_set_user_data(nb, (void *)(intptr_t)1);
    lv_obj_add_event_cb(nb, pageCb, LV_EVENT_CLICKED, this);
    mkButton(root, 254, 60, "Swap", 0x6B7280, false);   // trao đổi thẻ: để sau

    empty = lv_label_create(root);
    lv_obj_set_style_text_font(empty, &vietnamese_font, 0);
    lv_obj_set_style_text_color(empty, lv_color_hex(0x9CA3AF), 0);
    lv_label_set_text(empty, "No cards yet.\nSummon some first!");
    lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(empty, LV_ALIGN_CENTER, 0, -6);
    lv_obj_add_flag(empty, LV_OBJ_FLAG_HIDDEN);

    cur = 0;
    refresh();
    // Lần đầu vào, thẻ có lúc chưa hiện ảnh + chữ cho tới khi chạm/lật (vẽ lại lần hai mới đủ): tính lại bố cục rồi dựng lại ngay,
    // và hẹn thêm một lần dựng lại sau ~60 ms phòng khi lần đầu vẫn thiếu.
    lv_obj_update_layout(root);
    refresh();
    kick = lv_timer_create(kickCb, 60, this);
    lv_timer_set_repeat_count(kick, 1);
}

void SummonCards::kickCb(lv_timer_t *t) {
    SummonCards *s = static_cast<SummonCards *>(t->user_data);
    if (!s) return;
    s->kick = nullptr;                      // timer tự xóa sau lần chạy (repeat_count = 1)
    if (s->root) { lv_obj_update_layout(s->root); s->refresh(); }
}

void SummonCards::close() {
    if (!root) return;
    lv_obj_del_async(root);
    forget();
}

bool SummonCards::mergeable(int k) {
    return cur + k < n && WibuGachaEx::getInstance().canMerge(list[cur + k]);
}

void SummonCards::restoreCardPos() {
    for (int k = 0; k < 2; k++) if (card[k]) lv_obj_set_pos(card[k], cardX(k), CARD_Y);
}

void SummonCards::refresh() {
    WibuGachaEx &g = WibuGachaEx::getInstance();
    n = g.listOwned(list, WIBU_LAW_COUNT);
    if (cur > n - 1) cur = n - 1;
    if (cur < 0) cur = 0;
    int curRarity = n ? WIBU_LAWS[list[cur]].rarity : -1;

    for (int r = 0; r < WIBU_RARITY_COUNT; r++) {
        int own = 0;
        for (int k = 0; k < n; k++) if (WIBU_LAWS[list[k]].rarity == r) own++;
        char b[24];
        snprintf(b, sizeof(b), "%s %d", wibuRarityName(r), own);
        lv_label_set_text(chipLbl[r], b);
        lv_obj_center(chipLbl[r]);
        lv_obj_set_style_bg_color(chip[r], lv_color_hex(wibuRarityMain(r)), 0);
        lv_obj_set_style_bg_opa(chip[r], r == curRarity ? 90 : 0, 0);
        lv_obj_set_style_opa(chip[r], own ? LV_OPA_COVER : LV_OPA_40, 0);
    }

    lv_obj_add_flag(empty, LV_OBJ_FLAG_HIDDEN);
    if (n == 0) lv_obj_clear_flag(empty, LV_OBJ_FLAG_HIDDEN);
    for (int k = 0; k < 2; k++) {
        if (cur + k >= n) {                                         // không còn thẻ cho ô này: ẩn (không xóa, vì có thể đang trong sự kiện của chính thẻ)
            if (card[k]) lv_obj_add_flag(card[k], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        if (!card[k]) {
            card[k] = WibuCard::create(root, cardX(k), CARD_Y, CARD_W, CARD_H);
            lv_obj_add_event_cb(card[k], cardCb, LV_EVENT_ALL, this);
        }
        lv_obj_clear_flag(card[k], LV_OBJ_FLAG_HIDDEN);
        WibuCard::fillBig(card[k], list[cur + k], g.count(list[cur + k]), false);
    }
    restoreCardPos();

    bool can = mergeable(0) || mergeable(1);
    lv_obj_set_style_bg_opa(slot, can ? 90 : 10, 0);
    lv_obj_set_style_border_opa(slot, can ? LV_OPA_COVER : LV_OPA_40, 0);
    char sb[40];
    if (can) snprintf(sb, sizeof(sb), "Tap: MERGE");
    else     snprintf(sb, sizeof(sb), "%d-%d / %d", n ? cur + 1 : 0, cur + 2 > n ? n : cur + 2, n);
    lv_label_set_text(slotLbl, sb);
    lv_obj_center(slotLbl);
}

// Lật trang: tiến/lùi 2 thẻ (đúng 1 trang), trang cuối có thể chỉ còn 1 thẻ
void SummonCards::turn(int dir) {
    int nc = cur + dir * 2;
    if (nc < 0) nc = 0;
    if (nc > n - 1) nc = (n - 1) & ~1;                              // trang cuối bắt đầu ở chỉ số chẵn
    if (nc < 0) nc = 0;
    if (nc == cur) return;
    cur = nc;
    refresh();
}

// Vuốt ngang: lật trang NGAY khi ngón tay đi đủ SWIPE_PX (không phụ thuộc toạ độ lúc nhả, vì một số driver cảm ứng trả toạ độ
// lạ khi nhả tay). Chạm một thẻ có >= WIBU_MERGE_NEED bản: ghép hết một lần; giữ thẻ: gửi Amadeus đánh giá.
void SummonCards::cardCb(lv_event_t *e) {
    SummonCards *s = static_cast<SummonCards *>(lv_event_get_user_data(e));
    if (!s || !s->root) return;
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *t = lv_event_get_target(e);
    int k = (t == s->card[1]) ? 1 : 0;

    if (code == LV_EVENT_PRESSED) {
        lv_indev_t *in = lv_indev_get_act();
        lv_point_t p = {0, 0};
        if (in) lv_indev_get_point(in, &p);
        s->startX = p.x; s->startY = p.y;
        s->dx = s->dy = 0;
        s->longFired = false;
        s->swiped = false;
        s->moved = false;
    } else if (code == LV_EVENT_PRESSING) {
        lv_indev_t *in = lv_indev_get_act();
        if (!in || s->longFired || s->swiped) return;
        lv_point_t p;
        lv_indev_get_point(in, &p);
        s->dx = p.x - s->startX;
        s->dy = p.y - s->startY;
        if (abs(s->dx) >= 12 || abs(s->dy) >= 12) s->moved = true;
        if (abs(s->dx) > abs(s->dy) && abs(s->dx) > 6) {
            if (abs(s->dx) >= SWIPE_PX) {
                s->swiped = true;
                s->turn(s->dx < 0 ? 1 : -1);
                s->restoreCardPos();
            } else if (s->card[k]) {
                lv_obj_set_pos(s->card[k], cardX(k) + s->dx / 2, CARD_Y);   // thẻ đi theo ngón tay
            }
        }
    } else if (code == LV_EVENT_LONG_PRESSED) {
        // Giữ thẻ: gửi cho Amadeus đánh giá
        if (!s->swiped && abs(s->dx) < 12 && abs(s->dy) < 12 && s->cur + k < s->n) {
            s->longFired = true;
            s->restoreCardPos();
            if (s->host.onAmadeus) s->host.onAmadeus(s->host.ctx, s->list[s->cur + k]);   // màn có thể bị xóa: không đụng `s` sau đây
        }
    } else if (code == LV_EVENT_CLICKED) {
        // Chạm thẻ (không vuốt, không giữ): ghép MỘT LẦN HẾT các bản của thẻ này (mỗi WIBU_MERGE_NEED bản -> 1 thẻ độ hiếm cao hơn)
        if (!s->swiped && !s->moved && !s->longFired && s->mergeable(k)) {
            WibuPull out[WIBU_MULTI_PULL];
            int m = WibuGachaEx::getInstance().mergeAll(s->list[s->cur + k], out, WIBU_MULTI_PULL);
            if (m > 0 && s->host.onMerged) s->host.onMerged(s->host.ctx, out, m);          // màn chủ đóng trang + chiếu kết quả
        }
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        s->dx = s->dy = 0;
        s->restoreCardPos();               // longFired / swiped / moved giữ nguyên tới PRESSED kế (CLICKED đến sau RELEASED)
    }
}

void SummonCards::pageCb(lv_event_t *e) {
    SummonCards *s = static_cast<SummonCards *>(lv_event_get_user_data(e));
    if (!s || !s->root || s->n == 0) return;
    s->turn((int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e)));
}

void SummonCards::chipCb(lv_event_t *e) {
    SummonCards *s = static_cast<SummonCards *>(lv_event_get_user_data(e));
    if (!s || !s->root) return;
    lv_obj_t *t = lv_event_get_target(e);
    for (int r = 0; r < WIBU_RARITY_COUNT; r++) {
        if (s->chip[r] != t) continue;
        for (int k = 0; k < s->n; k++)
            if (WIBU_LAWS[s->list[k]].rarity == r) { s->cur = k; s->refresh(); break; }
        break;
    }
}

void SummonCards::backCb(lv_event_t *e) {
    SummonCards *s = static_cast<SummonCards *>(lv_event_get_user_data(e));
    if (s && s->host.onBack) s->host.onBack(s->host.ctx);
}
