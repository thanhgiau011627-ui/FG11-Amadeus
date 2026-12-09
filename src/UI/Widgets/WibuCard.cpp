#include "WibuCard.h"
#include <stdio.h>
#include "data/SteinsGate/LabAvatars.h"

LV_FONT_DECLARE(vietnamese_font);

namespace WibuCard {

lv_obj_t *create(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_pos(c, x, y);
    lv_obj_set_size(c, w, h);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_PRESS_LOCK);
    return c;
}

static void styleBox(lv_obj_t *card, int rarity) {
    lv_obj_set_style_radius(card, WIBU_CARD_RADIUS, 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(wibuRarityMain(rarity)), 0);
    lv_obj_set_style_bg_opa(card, WIBU_CARD_BG_OPA, 0);
    lv_obj_set_style_border_width(card, WIBU_CARD_BORDER_W, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(wibuRarityMain(rarity)), 0);
    lv_obj_set_style_border_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_set_style_text_font(card, &vietnamese_font, 0);
    lv_obj_set_style_text_color(card, lv_color_white(), 0);
}

static lv_obj_t *mkLabel(lv_obj_t *parent, int x, int y, int w, uint32_t color) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_pos(l, x, y);
    if (w > 0) lv_obj_set_width(l, w);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static void badgeText(char *out, size_t n, int count, bool isNew) {
    if (isNew) snprintf(out, n, "NEW");
    else if (count > 0) snprintf(out, n, "x%d", count);
    else out[0] = '\0';
}

// Thẻ lớn (dạng đứng): avatar nhân vật theo độ hiếm (WIBU_RARITY_AVATAR_MEMBER_ID) lồng bên trái, cách viền 3 px
// (ảnh cắt đều hai đầu bằng offset, không đè lên viền thẻ); chữ bên phải: dòng đầu "R [id]" + huy hiệu, chủ đề chạy ngang, luật.
void fillBig(lv_obj_t *card, int idx, int count, bool isNew) {
    if (!card || idx < 0 || idx >= WIBU_LAW_COUNT) return;
    const WibuLaw &L = WIBU_LAWS[idx];
    lv_obj_clean(card);
    styleBox(card, L.rarity);
    const int w = lv_obj_get_width(card);
    const int h = lv_obj_get_height(card);
    const int PAD = 0;                       // cách mép thẻ

    static const uint8_t memberId[WIBU_RARITY_COUNT] = WIBU_RARITY_AVATAR_MEMBER_ID;
    unsigned ai = memberId[L.rarity] >= 1 ? (unsigned)memberId[L.rarity] - 1 : 0;
    if (ai < LAB_AVATAR_COUNT) {
        const int ih = h - 2 * (PAD + 1);                               // chiều cao khung ảnh (nhỏ hơn ảnh -> cắt hai đầu)
        lv_obj_t *img = lv_img_create(card);
        lv_img_set_src(img, LAB_AVATARS[ai]);
        lv_obj_set_pos(img, PAD, PAD);
        lv_obj_set_size(img, LAB_AVATAR_W, ih);
        lv_img_set_offset_y(img, ih < LAB_AVATAR_H ? -(LAB_AVATAR_H - ih) / 2 : 0);
        lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE);
    }
    const int tx = PAD + LAB_AVATAR_W + 6;                        // mép trái vùng chữ
    const int tw = w - tx - PAD - 2;

    char buf[40];
    snprintf(buf, sizeof(buf), "%s [%u]", wibuRarityName(L.rarity), (unsigned)L.id);
    lv_obj_t *hdr = mkLabel(card, tx, PAD, tw - 34, wibuRarityMain(L.rarity));
    lv_label_set_long_mode(hdr, LV_LABEL_LONG_DOT);
    lv_label_set_text(hdr, buf);

    char bd[12];
    badgeText(bd, sizeof(bd), count, isNew);
    if (bd[0]) {
        lv_obj_t *b = mkLabel(card, 0, 0, 0, wibuRarityCore(L.rarity));
        lv_label_set_text(b, bd);
        lv_obj_align(b, LV_ALIGN_TOP_RIGHT, -(PAD + 2), PAD);
    }

    lv_obj_t *topic = mkLabel(card, tx, PAD + 18, tw, wibuRarityCore(L.rarity));
    lv_label_set_long_mode(topic, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text_static(topic, L.topic);

    const int ry = PAD + 36;
    lv_obj_t *rule = mkLabel(card, tx, ry, tw, 0xFFFFFF);
    lv_obj_set_height(rule, ((h - ry - PAD) / 16) * 16);          // chỉ hiện số dòng nguyên; dài hơn thì cắt "..."
    lv_label_set_long_mode(rule, LV_LABEL_LONG_DOT);
    lv_label_set_text(rule, L.rule);                              // BẢN SAO: chế độ DOT ghi "..." vào chính chuỗi; chuỗi trong flash (static) gây LoadStoreError
    lv_obj_invalidate(card);
}

static lv_obj_t   *s_kCard = nullptr;
static lv_timer_t *s_kTimer = nullptr;
static int         s_kIdx = 0, s_kCount = 0;
static bool        s_kNew = false;

static void kickDeleted(lv_event_t *e) {
    if (lv_event_get_target(e) == s_kCard) {
        s_kCard = nullptr;
        if (s_kTimer) { lv_timer_del(s_kTimer); s_kTimer = nullptr; }
    }
}

static void kickCb(lv_timer_t *) {
    s_kTimer = nullptr;                     // timer tự xóa sau lần chạy (repeat_count = 1)
    if (s_kCard) {
        lv_obj_update_layout(s_kCard);
        fillBig(s_kCard, s_kIdx, s_kCount, s_kNew);
    }
}

void fillBigKick(lv_obj_t *card, int idx, int count, bool isNew) {
    fillBig(card, idx, count, isNew);
    if (!card) return;
    if (s_kTimer) { lv_timer_del(s_kTimer); s_kTimer = nullptr; }
    if (s_kCard != card) {
        s_kCard = card;
        lv_obj_add_event_cb(card, kickDeleted, LV_EVENT_DELETE, nullptr);
    }
    s_kIdx = idx; s_kCount = count; s_kNew = isNew;
    s_kTimer = lv_timer_create(kickCb, 60, nullptr);
    lv_timer_set_repeat_count(s_kTimer, 1);
}

void fillTile(lv_obj_t *card, int idx, int count, bool isNew) {
    if (!card || idx < 0 || idx >= WIBU_LAW_COUNT) return;
    const WibuLaw &L = WIBU_LAWS[idx];
    lv_obj_clean(card);
    styleBox(card, L.rarity);
    char buf[40], bd[12];
    badgeText(bd, sizeof(bd), count, isNew);
    snprintf(buf, sizeof(buf), "%s [%u]\n%s", wibuRarityName(L.rarity), (unsigned)L.id, bd);
    lv_obj_t *l = mkLabel(card, 0, 0, lv_obj_get_width(card) - 2, 0xFFFFFF);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, buf);
    lv_obj_align(l, LV_ALIGN_CENTER, 0, 0);
}

}  // namespace WibuCard
