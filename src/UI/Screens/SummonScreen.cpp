#include "SummonScreen.h"
#include "UIManager.h"
#include "AmadeusManager.h"
#include "WibuGachaEx.h"
#include "WibuCard.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

LV_FONT_DECLARE(vietnamese_font);

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static constexpr int SC_X = 160;
static constexpr int SC_Y = 120;
static constexpr uint32_t DRAW_MS  = 1100;            // thời gian vẽ vòng tròn 0->360 độ
static constexpr int RING_HIT_R = 108;                // bán kính vòng ngoài: chạm trong vòng = x1, giữ = x8
static constexpr uint32_t UI_DIM = 0x9CA3AF;
static constexpr int RES_ROW_Y = 198, RES_ROW_H = 38;


SummonScreen::SummonScreen() {}
SummonScreen::~SummonScreen() { destroy(); }

void SummonScreen::destroy() {
    cntLbl = nullptr;
    cards.forget();
    resRoot = popup = nullptr;
    btn1 = btn8 = btnOk = nullptr;
    for (int i = 0; i < WIBU_MULTI_PULL; i++) tiles[i] = nullptr;
    tokLbl = hintLbl = rateLbl = nullptr;
    ring_out = ring_mid = ring_in = nullptr;
    tri1_line = tri2_line = star_line = nullptr;
    pulse_ring = pulse_ring2 = flash_box = nullptr;
    for (int i = 0; i < RUNE_DOTS; i++) dots[i] = nullptr;
    for (int i = 0; i < LIGHT_RAYS; i++) rays[i] = nullptr;
    BaseScreen::destroy();
}

static lv_obj_t *makeMagicArc(lv_obj_t *parent, int size, int width, uint16_t rot) {
    lv_obj_t *a = lv_arc_create(parent);
    lv_obj_set_size(a, size, size);
    lv_obj_center(a);
    lv_obj_set_style_pad_all(a, 0, 0);
    lv_obj_set_style_bg_opa(a, LV_OPA_TRANSP, 0);
    lv_arc_set_bg_angles(a, 0, 360);
    lv_arc_set_angles(a, 0, 0);
    lv_arc_set_rotation(a, rot);
    lv_obj_remove_style(a, nullptr, LV_PART_KNOB);
    lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(a, width, LV_PART_INDICATOR);
    lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE);
    return a;
}

// ============================================================================ sự kiện chạm
static bool pointInRing(lv_indev_t *in) {
    if (!in) return false;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    int dx = p.x - SC_X, dy = p.y - SC_Y;
    return dx * dx + dy * dy <= RING_HIT_R * RING_HIT_R;
}

void SummonScreen::screen_click_cb(lv_event_t *e) {
    SummonScreen *s = static_cast<SummonScreen *>(lv_event_get_user_data(e));
    if (!s || s->resRoot || s->cards.isOpen()) return;       // lớp phủ tự xử lý chạm
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_LONG_PRESSED) {
        s->long_pressed = true;                              // LVGL vẫn gửi CLICKED khi nhả: bỏ qua lần đó
        if (!s->pending && pointInRing(lv_indev_get_act())) s->doPull(WIBU_MULTI_PULL);
    } else if (code == LV_EVENT_CLICKED) {
        if (s->long_pressed) { s->long_pressed = false; return; }
        if (s->pending) {                                    // chạm khi đang chạy hiệu ứng: lộ thẻ ngay
            s->summon_ms = millis() - DRAW_MS - s->fx_burst;
            s->showResults();
            return;
        }
        if (pointInRing(lv_indev_get_act())) s->doPull(1);
    }
}

void SummonScreen::counts_click_cb(lv_event_t *e) {
    SummonScreen *s = static_cast<SummonScreen *>(lv_event_get_user_data(e));
    if (s && !s->pending && !s->resRoot && !s->cards.isOpen()) s->openCards();
}

void SummonScreen::host_back(void *ctx) {
    SummonScreen *s = static_cast<SummonScreen *>(ctx);
    if (s) s->cards.close();
}
void SummonScreen::host_amadeus(void *ctx, int idx) {
    SummonScreen *s = static_cast<SummonScreen *>(ctx);
    if (s) s->openAmadeusWith(idx);
}
void SummonScreen::host_merged(void *ctx, const WibuPull *r, int n) {
    SummonScreen *s = static_cast<SummonScreen *>(ctx);
    if (!s || !r || n <= 0) return;
    s->cards.close();
    if (n > WIBU_MULTI_PULL) n = WIBU_MULTI_PULL;
    for (int i = 0; i < n; i++) s->res[i] = r[i];
    s->resN = n;
    s->beginReveal(SRC_MERGE);       // ghép ra thẻ độ hiếm cao: cùng hiệu ứng ánh sáng như rút (UR đỏ rực)
}

void SummonScreen::openCards() {
    SummonCards::Host h;
    h.ctx = this;
    h.onBack = host_back;
    h.onAmadeus = host_amadeus;
    h.onMerged = host_merged;
    cards.open(screen_obj, h);
}

// Giữ thẻ: gửi nội dung thẻ cho Amadeus (AmadeusManager gửi khi phiên Gemini sẵn sàng) rồi sang màn AMADEUS
void SummonScreen::openAmadeusWith(int idx) {
    if (idx >= 0 && idx < WIBU_LAW_COUNT) {
        char *buf = (char *)malloc(900);
        if (buf) {
            wibuLawPrompt(idx, buf, 900);
            AmadeusManager::getInstance().queueIntro(buf);    // tự sao chép
            free(buf);
        }
    }
    UIManager::getInstance().switchScreen(AppScreenType::AMADEUS);   // màn này bị xóa: KHÔNG đụng vào `this` sau đây
}

// ============================================================================ dựng giao diện
void SummonScreen::build(lv_obj_t *parent) {
    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(screen_obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(screen_obj, screen_click_cb, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(screen_obj, screen_click_cb, LV_EVENT_LONG_PRESSED, this);
    long_pressed = false;
    dailyDone = false;
    pending = false;
    resN = 0;
    enter_ms = millis();
    dailyChk = enter_ms;

    ring_out = makeMagicArc(screen_obj, 216, 2, 270);
    ring_mid = makeMagicArc(screen_obj, 174, 2, 90);
    ring_in  = makeMagicArc(screen_obj, 110, 2, 270);

    for (int i = 0; i < LIGHT_RAYS; i++) {
        rays[i] = lv_line_create(screen_obj);
        lv_obj_set_style_line_width(rays[i], 2, 0);
        lv_obj_set_style_line_opa(rays[i], LV_OPA_TRANSP, 0);
        lv_obj_clear_flag(rays[i], LV_OBJ_FLAG_CLICKABLE);
    }
    tri1_line = lv_line_create(screen_obj);
    lv_obj_set_style_line_width(tri1_line, 2, 0);
    lv_obj_clear_flag(tri1_line, LV_OBJ_FLAG_CLICKABLE);
    tri2_line = lv_line_create(screen_obj);
    lv_obj_set_style_line_width(tri2_line, 2, 0);
    lv_obj_clear_flag(tri2_line, LV_OBJ_FLAG_CLICKABLE);
    star_line = lv_line_create(screen_obj);
    lv_obj_set_style_line_width(star_line, 2, 0);
    lv_obj_set_style_line_rounded(star_line, true, 0);
    lv_obj_clear_flag(star_line, LV_OBJ_FLAG_CLICKABLE);

    for (int i = 0; i < RUNE_DOTS; i++) {
        dots[i] = lv_obj_create(screen_obj);
        lv_obj_remove_style_all(dots[i]);
        lv_obj_set_size(dots[i], 6, 6);
        lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
        lv_obj_clear_flag(dots[i], LV_OBJ_FLAG_CLICKABLE);
    }

    for (int k = 0; k < 2; k++) {
        lv_obj_t *p = lv_obj_create(screen_obj);
        lv_obj_remove_style_all(p);
        lv_obj_set_size(p, 20, 20);
        lv_obj_center(p);
        lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(p, 3, 0);
        lv_obj_set_style_border_opa(p, LV_OPA_TRANSP, 0);
        lv_obj_clear_flag(p, LV_OBJ_FLAG_CLICKABLE);
        if (k == 0) pulse_ring = p; else pulse_ring2 = p;
    }

    flash_box = lv_obj_create(screen_obj);
    lv_obj_remove_style_all(flash_box);
    lv_obj_set_size(flash_box, 320, 240);
    lv_obj_set_style_bg_opa(flash_box, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(flash_box, LV_OBJ_FLAG_CLICKABLE);

    // HUD: tokens (trái trên), thẻ UR rate-up (phải trên), gợi ý thao tác
    tokLbl = lv_label_create(screen_obj);
    lv_obj_set_style_text_font(tokLbl, &vietnamese_font, 0);
    lv_obj_set_style_text_color(tokLbl, lv_color_hex(0xFFC21A), 0);
    lv_obj_set_pos(tokLbl, 6, 3);
    hintLbl = lv_label_create(screen_obj);
    lv_obj_set_style_text_font(hintLbl, &vietnamese_font, 0);
    lv_obj_set_pos(hintLbl, 6, 22);
    rateLbl = lv_label_create(screen_obj);
    lv_obj_set_style_text_font(rateLbl, &vietnamese_font, 0);
    lv_obj_set_style_text_color(rateLbl, lv_color_hex(wibuRarityMain(WIBU_RARITY_UR)), 0);
    showDefaultHint();
    refreshHud();

    // Số lượng thẻ theo độ hiếm (dưới nhãn rate-up); chạm vào để mở trang Cards
    cntLbl = lv_label_create(screen_obj);
    lv_obj_set_style_text_font(cntLbl, &vietnamese_font, 0);
    lv_label_set_recolor(cntLbl, true);
    lv_obj_set_style_text_align(cntLbl, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_width(cntLbl, 64);
    lv_obj_add_flag(cntLbl, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(cntLbl, 8);
    lv_obj_add_event_cb(cntLbl, counts_click_cb, LV_EVENT_CLICKED, this);
    refreshCounts();

    base_deg = 0.0f;
    last_ms = millis();
    startSummon(-1);
}

// ============================================================================ HUD
void SummonScreen::refreshHud() {
    WibuGachaEx &g = WibuGachaEx::getInstance();
    char b[32];
    if (tokLbl) {
        snprintf(b, sizeof(b), "Tokens: %ld", (long)g.tokens());
        lv_label_set_text(tokLbl, b);
    }
    if (rateLbl) {
        int up = g.rateUpIdx();
        if (up >= 0) {
            snprintf(b, sizeof(b), "UP: UR[%u]", (unsigned)WIBU_LAWS[up].id);
            lv_label_set_text(rateLbl, b);
            lv_obj_align(rateLbl, LV_ALIGN_TOP_RIGHT, -6, 3);
        } else {
            lv_label_set_text(rateLbl, "");
        }
    }
}

void SummonScreen::showDefaultHint() {
    hint_until = 0;
    if (!hintLbl) return;
    lv_obj_set_style_text_color(hintLbl, lv_color_hex(UI_DIM), 0);
    lv_label_set_text(hintLbl, ">[x1]>>[x8]");
}

void SummonScreen::setHint(const char *text, uint32_t color, uint32_t ms) {
    if (!hintLbl) return;
    lv_obj_set_style_text_color(hintLbl, lv_color_hex(color), 0);
    lv_label_set_text(hintLbl, text);
    hint_until = millis() + ms;
    if (hint_until == 0) hint_until = 1;
}

// "[UR]: 3" mỗi dòng, tô màu theo độ hiếm (recolor "#RRGGBB chữ#"), độ hiếm cao ở trên; số = tổng số bản đang có
void SummonScreen::refreshCounts() {
    if (!cntLbl) return;
    WibuGachaEx &g = WibuGachaEx::getInstance();
    char b[WIBU_RARITY_COUNT * 40];
    size_t o = 0;
    b[0] = 0;
    for (int r = WIBU_RARITY_COUNT - 1; r >= 0 && o < sizeof(b); r--)
        o += (size_t)snprintf(b + o, sizeof(b) - o, "%s#%06X [%s]: %d#", r == WIBU_RARITY_COUNT - 1 ? "" : "\n",
                              (unsigned)wibuRarityMain(r), wibuRarityName(r), g.rarityTotal(r));
    lv_label_set_text(cntLbl, b);
    lv_obj_align(cntLbl, LV_ALIGN_TOP_RIGHT, -6, 21);
}

// ============================================================================ rút / hiện kết quả
void SummonScreen::doPull(int n) {
    if (pending || resRoot) return;
    WibuGachaEx &g = WibuGachaEx::getInstance();
    int got = g.pull(n, res);
    if (got == 0) {
        char b[40];
        snprintf(b, sizeof(b), "Not enough tokens (%d)", n * WIBU_PULL_COST);
        setHint(b, 0xFF5555, 1800);
        return;
    }
    resN = got;
    beginReveal(SRC_PULL);
}

void SummonScreen::beginReveal(Source s) {
    src = s;
    int best = 0;
    for (int i = 0; i < resN; i++) if (res[i].rarity > best) best = res[i].rarity;
    fxRarity = best;
    pending = true;
    refreshHud();
    refreshCounts();
    startSummon(best);              // hiệu ứng theo độ hiếm cao nhất; lộ thẻ khi hết pha bùng sáng (hoặc khi chạm)
}

static lv_obj_t *resButton(lv_obj_t *parent, int x, int w, const char *text, uint32_t col, bool enabled, lv_event_cb_t cb, void *ud) {
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, RES_ROW_Y);
    lv_obj_set_size(b, w, RES_ROW_H);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(b, 4, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(col), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(col), 0);
    lv_obj_set_style_bg_opa(b, enabled ? 50 : 10, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &vietnamese_font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(enabled ? 0xFFFFFF : 0x6B7280), 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    if (enabled) {
        lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    } else {
        lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
    }
    return b;
}

void SummonScreen::showResults() {
    pending = false;
    if (resRoot || resN <= 0) return;
    WibuGachaEx &g = WibuGachaEx::getInstance();

    resRoot = lv_obj_create(screen_obj);
    lv_obj_remove_style_all(resRoot);
    lv_obj_set_size(resRoot, 320, 240);
    lv_obj_set_style_bg_color(resRoot, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(resRoot, 170, 0);
    lv_obj_clear_flag(resRoot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(resRoot, LV_OBJ_FLAG_CLICKABLE);       // chặn chạm xuống vòng triệu hồi

    char b[64];
    if (src == SRC_DAILY)      snprintf(b, sizeof(b), "DAILY +%d", WIBU_DAILY_TOKENS);
    else if (src == SRC_MERGE) snprintf(b, sizeof(b), "MERGED");
    else                       snprintf(b, sizeof(b), "SUMMON x%d", resN);
    lv_obj_t *title = lv_label_create(resRoot);
    lv_obj_set_style_text_font(title, &vietnamese_font, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(wibuRarityMain(fxRarity)), 0);
    lv_label_set_text(title, b);
    lv_obj_set_width(title, 150);                           // giữa hai nhãn HUD (tokens trái, rate-up phải) để không che tokens
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 3);
    if (tokLbl) lv_obj_move_foreground(tokLbl);             // tokens luôn rõ phía trên lớp tối
    if (rateLbl) lv_obj_move_foreground(rateLbl);

    if (resN == 1) {
        lv_obj_t *c = WibuCard::create(resRoot, WIBU_BIG_CARD_X, 22, WIBU_BIG_CARD_W, WIBU_BIG_CARD_H);
        WibuCard::fillBigKick(c, res[0].idx, g.count(res[0].idx), res[0].isNew);
        lv_obj_add_event_cb(c, big_cb, LV_EVENT_LONG_PRESSED, this);
    } else {
        for (int i = 0; i < resN && i < WIBU_MULTI_PULL; i++) {
            lv_obj_t *t = WibuCard::create(resRoot, 10 + (i % 4) * 76, 30 + (i / 4) * 58, 72, 54);
            WibuCard::fillTile(t, res[i].idx, g.count(res[i].idx), res[i].isNew);
            lv_obj_add_event_cb(t, tile_cb, LV_EVENT_CLICKED, this);
            lv_obj_add_event_cb(t, tile_cb, LV_EVENT_LONG_PRESSED, this);
            tiles[i] = t;
        }
        lv_obj_t *h = lv_label_create(resRoot);
        lv_obj_set_style_text_font(h, &vietnamese_font, 0);
        lv_obj_set_style_text_color(h, lv_color_hex(UI_DIM), 0);
        lv_obj_set_width(h, 300);
        lv_label_set_text(h, "tap: enlarge | hold: ask Amadeus");
        lv_obj_set_pos(h, 10, 152);
    }

    char b1[24], b8[24];
    snprintf(b1, sizeof(b1), "x1  %d", WIBU_PULL_COST);
    snprintf(b8, sizeof(b8), "x%d  %d", WIBU_MULTI_PULL, WIBU_MULTI_PULL * WIBU_PULL_COST);
    btn1  = resButton(resRoot, 10, 92, b1, 0xFFC21A, g.canPull(1), result_btn_cb, this);
    btn8  = resButton(resRoot, 114, 92, b8, 0xFFC21A, g.canPull(WIBU_MULTI_PULL), result_btn_cb, this);
    btnOk = resButton(resRoot, 218, 92, "OK", 0x00E5CC, true, result_btn_cb, this);
}

void SummonScreen::closeResults() {
    if (resRoot) lv_obj_del_async(resRoot);
    resRoot = popup = nullptr;
    btn1 = btn8 = btnOk = nullptr;
    for (int i = 0; i < WIBU_MULTI_PULL; i++) tiles[i] = nullptr;
}

void SummonScreen::result_btn_cb(lv_event_t *e) {
    SummonScreen *s = static_cast<SummonScreen *>(lv_event_get_user_data(e));
    if (!s || !s->resRoot) return;
    lv_obj_t *t = lv_event_get_target(e);
    int n = (t == s->btn1) ? 1 : (t == s->btn8) ? WIBU_MULTI_PULL : 0;
    bool reopenCards = (t == s->btnOk) && s->src == SRC_MERGE;   // ghép xong bấm OK: quay lại trang Cards
    s->closeResults();
    if (n) s->doPull(n);
    else if (reopenCards) s->openCards();
}

// Ô nhỏ (x8): chạm = xem thẻ lớn, giữ = Amadeus đánh giá
void SummonScreen::tile_cb(lv_event_t *e) {
    SummonScreen *s = static_cast<SummonScreen *>(lv_event_get_user_data(e));
    if (!s || !s->resRoot || s->popup) return;
    lv_obj_t *t = lv_event_get_target(e);
    for (int i = 0; i < s->resN && i < WIBU_MULTI_PULL; i++) {
        if (s->tiles[i] != t) continue;
        if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) { s->openAmadeusWith(s->res[i].idx); return; }
        lv_obj_t *c = WibuCard::create(s->resRoot, WIBU_BIG_CARD_X, 22, WIBU_BIG_CARD_W, WIBU_BIG_CARD_H);
        WibuCard::fillBigKick(c, s->res[i].idx, WibuGachaEx::getInstance().count(s->res[i].idx), s->res[i].isNew);
        lv_obj_set_style_bg_color(c, lv_color_hex(0x05070D), LV_PART_MAIN);   // nền đặc nhẹ để đọc rõ trên các ô
        lv_obj_add_event_cb(c, popup_cb, LV_EVENT_CLICKED, s);
        lv_obj_add_event_cb(c, popup_cb, LV_EVENT_LONG_PRESSED, s);
        s->popup = c;
        s->popupIdx = s->res[i].idx;
        return;
    }
}

void SummonScreen::popup_cb(lv_event_t *e) {
    SummonScreen *s = static_cast<SummonScreen *>(lv_event_get_user_data(e));
    if (!s || !s->popup) return;
    if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) { s->openAmadeusWith(s->popupIdx); return; }
    lv_obj_del_async(s->popup);
    s->popup = nullptr;
}

// Thẻ lớn (x1): giữ = Amadeus đánh giá
void SummonScreen::big_cb(lv_event_t *e) {
    SummonScreen *s = static_cast<SummonScreen *>(lv_event_get_user_data(e));
    if (s && s->resN > 0) s->openAmadeusWith(s->res[0].idx);
}

// ============================================================================ hiệu ứng ma pháp
void SummonScreen::applyMagicColor(uint32_t mainCol, uint32_t coreCol) {
    lv_color_t mc = lv_color_hex(mainCol);
    lv_color_t cc = lv_color_hex(coreCol);
    if (ring_out)   lv_obj_set_style_arc_color(ring_out, mc, LV_PART_INDICATOR);
    if (ring_mid)   lv_obj_set_style_arc_color(ring_mid, cc, LV_PART_INDICATOR);
    if (ring_in)    lv_obj_set_style_arc_color(ring_in,  mc, LV_PART_INDICATOR);
    if (tri1_line)  lv_obj_set_style_line_color(tri1_line, mc, 0);
    if (tri2_line)  lv_obj_set_style_line_color(tri2_line, mc, 0);
    if (star_line)  lv_obj_set_style_line_color(star_line, cc, 0);
    if (pulse_ring) lv_obj_set_style_border_color(pulse_ring, cc, 0);
    if (pulse_ring2) lv_obj_set_style_border_color(pulse_ring2, mc, 0);
    if (flash_box)  lv_obj_set_style_bg_color(flash_box, mc, 0);   // lóe bằng màu chính, không phủ trắng
    for (int i = 0; i < RUNE_DOTS; i++) if (dots[i]) lv_obj_set_style_bg_color(dots[i], (i % 2) ? mc : cc, 0);
    for (int i = 0; i < LIGHT_RAYS; i++) if (rays[i]) lv_obj_set_style_line_color(rays[i], cc, 0);
}

// rarity < 0: hiệu ứng chờ (màu SR, cường độ N)
void SummonScreen::startSummon(int rarity) {
    int colR = rarity < 0 ? 2 : rarity;
    int fxR  = rarity < 0 ? 0 : rarity;
    applyMagicColor(wibuRarityMain(colR), wibuRarityCore(colR));
    fx_burst  = wibuFxBurstMs(fxR);
    fx_flash  = wibuFxFlashPeak(fxR);
    fx_shock2 = fxR >= WIBU_FX_SHOCK2_MIN_RARITY;
    for (int i = 0; i < LIGHT_RAYS; i++)
        if (rays[i]) lv_obj_set_style_line_width(rays[i], wibuFxRayWidth(fxR), 0);

    summon_ms = millis();
    burst_fired = false;
    if (ring_out) lv_arc_set_angles(ring_out, 0, 0);
    if (ring_mid) lv_arc_set_angles(ring_mid, 0, 0);
    if (ring_in)  lv_arc_set_angles(ring_in,  0, 0);
    // Xóa lớp lóe/sóng/tia đang mờ dở để không kẹt độ đục (lỗi "trắng màn" cũ)
    if (flash_box)   lv_obj_set_style_bg_opa(flash_box, LV_OPA_TRANSP, 0);
    if (pulse_ring)  lv_obj_set_style_border_opa(pulse_ring, LV_OPA_TRANSP, 0);
    if (pulse_ring2) lv_obj_set_style_border_opa(pulse_ring2, LV_OPA_TRANSP, 0);
    for (int i = 0; i < LIGHT_RAYS; i++) if (rays[i]) lv_obj_set_style_line_opa(rays[i], LV_OPA_TRANSP, 0);
}

void SummonScreen::tick() {
    if (!screen_obj) return;
    uint32_t now = millis();

    if (cards.isOpen()) return;                       // trang Cards phủ kín: không cần vẽ hiệu ứng

    if (hint_until && (int32_t)(now - hint_until) >= 0) showDefaultHint();
    if (WibuGachaEx::hasPendingTokens()) refreshHud();   // Amadeus vừa tặng tokens

    // Quà ngày: lần đầu mỗi ngày (kiểm tra mỗi 1.5 s đến khi có giờ hợp lệ)
    if (!dailyDone && !pending && !resRoot && now - dailyChk >= 1500) {
        dailyChk = now;
        WibuGachaEx &g = WibuGachaEx::getInstance();
        if (g.today() != 0) {
            dailyDone = true;
            int32_t given = 0;
            if (g.claimDaily(&res[0], &given)) { resN = 1; beginReveal(SRC_DAILY); }
        }
    }

    uint32_t age = now - summon_ms;
    if (pending && age >= DRAW_MS + fx_burst) showResults();

    if (now - last_ms < 40) return;   // ~25 FPS
    uint32_t dt = now - last_ms;
    last_ms = now;

    float speedDeg = (age < DRAW_MS) ? 140.0f : ((age < DRAW_MS + fx_burst) ? 100.0f : 32.0f);
    base_deg = fmodf(base_deg + speedDeg * (dt * 0.001f), 360.0f);

    uint16_t arcEnd = (age >= DRAW_MS) ? 360 : (uint16_t)((age * 360) / DRAW_MS);
    if (ring_out) lv_arc_set_angles(ring_out, 0, arcEnd);
    if (ring_mid) lv_arc_set_angles(ring_mid, 0, arcEnd);
    if (ring_in)  lv_arc_set_angles(ring_in,  0, arcEnd);

    lv_opa_t geoOpa = (age >= DRAW_MS) ? LV_OPA_COVER : (lv_opa_t)((age * 255) / DRAW_MS);
    if (tri1_line) lv_obj_set_style_line_opa(tri1_line, geoOpa, 0);
    if (tri2_line) lv_obj_set_style_line_opa(tri2_line, geoOpa, 0);
    if (star_line) lv_obj_set_style_line_opa(star_line, geoOpa, 0);

    for (int i = 0; i < 3; i++) {
        float a1 = (base_deg + i * 120.0f) * (float)M_PI / 180.0f;
        float a2 = (base_deg + 60.0f + i * 120.0f) * (float)M_PI / 180.0f;
        tri1_pts[i] = {(lv_coord_t)(SC_X + 86.0f * sinf(a1)), (lv_coord_t)(SC_Y - 86.0f * cosf(a1))};
        tri2_pts[i] = {(lv_coord_t)(SC_X + 86.0f * sinf(a2)), (lv_coord_t)(SC_Y - 86.0f * cosf(a2))};
    }
    tri1_pts[3] = tri1_pts[0];
    tri2_pts[3] = tri2_pts[0];
    if (tri1_line) lv_line_set_points(tri1_line, tri1_pts, 4);
    if (tri2_line) lv_line_set_points(tri2_line, tri2_pts, 4);

    float starDeg = -base_deg * 1.5f;
    for (int i = 0; i < 5; i++) {
        float a = (starDeg + i * 144.0f) * (float)M_PI / 180.0f;
        star_pts[i] = {(lv_coord_t)(SC_X + 54.0f * sinf(a)), (lv_coord_t)(SC_Y - 54.0f * cosf(a))};
    }
    star_pts[5] = star_pts[0];
    if (star_line) lv_line_set_points(star_line, star_pts, 6);

    for (int i = 0; i < RUNE_DOTS; i++) {
        if (!dots[i]) continue;
        float a = (base_deg * 0.6f + i * 30.0f) * (float)M_PI / 180.0f;
        lv_obj_set_pos(dots[i], (lv_coord_t)(SC_X + 96.0f * sinf(a) - 3), (lv_coord_t)(SC_Y - 96.0f * cosf(a) - 3));
        uint8_t pulse = (uint8_t)(120 + 135 * (0.5f + 0.5f * sinf(now * 0.008f + i * 0.7f)));
        lv_obj_set_style_bg_opa(dots[i], (lv_opa_t)((pulse * geoOpa) / 255), 0);
    }

    if (age >= DRAW_MS && age < DRAW_MS + fx_burst) {
        float t = (float)(age - DRAW_MS) / (float)fx_burst;
        int pSize = 24 + (int)(212.0f * t);
        if (pulse_ring) {
            lv_obj_set_size(pulse_ring, pSize, pSize);
            lv_obj_center(pulse_ring);
            lv_obj_set_style_border_opa(pulse_ring, (lv_opa_t)((1.0f - t) * 240.0f), 0);
        }
        if (fx_shock2 && pulse_ring2 && t > 0.3f) {          // sóng xung kích thứ hai cho độ hiếm cao (UR)
            float t2 = (t - 0.3f) / 0.7f;
            int s2 = 24 + (int)(212.0f * t2);
            lv_obj_set_size(pulse_ring2, s2, s2);
            lv_obj_center(pulse_ring2);
            lv_obj_set_style_border_opa(pulse_ring2, (lv_opa_t)((1.0f - t2) * 240.0f), 0);
        }
        if (flash_box) {
            lv_opa_t fOpa = (t < 0.25f) ? (lv_opa_t)(t * 4.0f * fx_flash)
                                        : (lv_opa_t)((1.0f - (t - 0.25f) / 0.75f) * fx_flash);
            lv_obj_set_style_bg_opa(flash_box, fOpa, 0);
        }
        float r0 = 26.0f + 90.0f * t;
        float r1 = r0 + 55.0f;
        lv_opa_t rOpa = (lv_opa_t)((1.0f - t) * 230.0f);
        for (int i = 0; i < LIGHT_RAYS; i++) {
            if (!rays[i]) continue;
            float a = (base_deg + i * 45.0f) * (float)M_PI / 180.0f;
            ray_pts[i][0] = {(lv_coord_t)(SC_X + r0 * sinf(a)), (lv_coord_t)(SC_Y - r0 * cosf(a))};
            ray_pts[i][1] = {(lv_coord_t)(SC_X + r1 * sinf(a)), (lv_coord_t)(SC_Y - r1 * cosf(a))};
            lv_line_set_points(rays[i], ray_pts[i], 2);
            lv_obj_set_style_line_opa(rays[i], rOpa, 0);
        }
    } else if (!burst_fired && age >= DRAW_MS + fx_burst) {
        burst_fired = true;
        if (pulse_ring)  lv_obj_set_style_border_opa(pulse_ring, LV_OPA_TRANSP, 0);
        if (pulse_ring2) lv_obj_set_style_border_opa(pulse_ring2, LV_OPA_TRANSP, 0);
        if (flash_box)   lv_obj_set_style_bg_opa(flash_box, LV_OPA_TRANSP, 0);
        for (int i = 0; i < LIGHT_RAYS; i++) if (rays[i]) lv_obj_set_style_line_opa(rays[i], LV_OPA_TRANSP, 0);
    }
}
