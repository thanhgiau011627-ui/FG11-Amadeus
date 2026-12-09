#include "RadarWidget.h"
#include <math.h>
#include "FgPlatform.h"
#include <stdio.h>
#include <stdlib.h>
#include <WiFi.h>

#define RW_SPEED_NORMAL_HZ  0.2f     // tốc độ quét bình thường (Hz)
#define RW_SPEED_SLOW_HZ    0.1f     // tốc độ khi có biến động WiFi / mất WiFi (Hz)
#define RW_FAN_DEG          60.0f    // góc mở vầng sáng (độ)
#define RW_WIFI_DELTA_DBM   8        // dao động RSSI kích hoạt quay chậm
#define RW_SLOW_HOLD_MS     3000     // giữ tốc độ chậm (ms)
#define RW_FPS_MS           60       // chu kỳ vẽ (ms)
#define RW_FPS_LOW_MS       120      // chu kỳ vẽ khi lowRate (đang phát nhạc)
#define RW_BLIP_LIFE_MS     1000     // thời gian sống của số hex
#define RW_LINK_FADE_MS     200      // đường nối mờ dần sau khi blip tắt
#define RW_RAY_SPEED_PX     210.0f   // tốc độ tia (px/giây)
#define RW_NORTH_HIT_PX     8        // vùng bấm mũi tên N rộng thêm chừng này px mỗi phía
#define RW_RAY_CULL_R       205.0f   // đuôi tia vượt bán kính này thì thu hồi

static inline uint16_t normDeg(float d) {
    int v = (int)d % 360;
    if (v < 0) v += 360;
    return (uint16_t)v;
}

void RadarWidget::build(lv_obj_t *parent, lv_obj_t *anchor, const lv_font_t *font,
                        int dx, int dy, int diameter) {
    R = diameter / 2;
    if (!attach(parent, anchor, dx, dy)) return;

    // 1. Tia sóng vũ trụ (dưới cùng)
    for (int i = 0; i < RAYS; i++) {
        Ray &r = rays[i];
        r.tail = lv_line_create(box);
        lv_obj_set_style_line_width(r.tail, 1, 0);
        lv_obj_set_style_line_opa(r.tail, LV_OPA_20, 0);
        r.mid = lv_line_create(box);
        lv_obj_set_style_line_width(r.mid, 1, 0);
        lv_obj_set_style_line_opa(r.mid, LV_OPA_50, 0);
        r.head = lv_line_create(box);
        lv_obj_set_style_line_width(r.head, 1, 0);
        lv_obj_set_style_line_opa(r.head, LV_OPA_COVER, 0);
        lv_obj_set_style_line_rounded(r.head, true, 0);
        lv_obj_t *o[3] = {r.tail, r.mid, r.head};
        for (int k = 0; k < 3; k++) {
            lv_obj_add_flag(o[k], LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(o[k], LV_OBJ_FLAG_CLICKABLE);
        }
        r.active = false;
    }

    // 2. Vầng sáng quét: 12 lát cắt nối tiếp (lớp cuối ~1° sáng rực làm tia quét chuẩn)
    static const uint8_t GLOW_PCT[GLOW + 1] = { 0, 10, 20, 30, 40, 50, 60, 70, 78, 86, 93, 98, 100 };
    static const lv_opa_t GLOW_OPA[GLOW] = { 12, 16, 22, 28, 36, 44, 54, 64, 76, 88, 100, 235 };
    static const uint32_t GLOW_COL[GLOW] = {
        0x005522, 0x00662A, 0x007733, 0x00883C, 0x009944, 0x00AA4E,
        0x00BB58, 0x00CC66, 0x11DD77, 0x22EE88, 0x44FF99, 0x22FF2E
    };
    uint16_t prevA1 = 0;
    for (int i = 0; i < GLOW; i++) {
        uint16_t a0 = prevA1;
        uint16_t a1 = (i == GLOW - 1) ? (uint16_t)RW_FAN_DEG
                                      : (uint16_t)roundf((RW_FAN_DEG * GLOW_PCT[i + 1]) / 100.0f);
        if (a1 <= a0) a1 = a0 + 1;
        prevA1 = a1;

        lv_obj_t *a = lv_arc_create(box);
        glow[i] = a;
        lv_obj_set_size(a, 2 * R, 2 * R);
        lv_obj_set_pos(a, ox - R, oy - R);
        lv_obj_set_style_pad_all(a, 0, 0);
        lv_obj_set_style_bg_opa(a, LV_OPA_TRANSP, 0);
        lv_arc_set_bg_angles(a, 0, 360);
        lv_arc_set_angles(a, a0, a1);
        lv_arc_set_rotation(a, 210);
        lv_obj_remove_style(a, nullptr, LV_PART_KNOB);
        lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_arc_width(a, 90, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(a, lv_color_hex(GLOW_COL[i]), LV_PART_INDICATOR);
        lv_obj_set_style_arc_opa(a, GLOW_OPA[i], LV_PART_INDICATOR);
        lv_obj_set_style_arc_rounded(a, false, LV_PART_INDICATOR);
        lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE);
    }

    // 3. Hai vòng đồng tâm + trục chữ thập
    struct { int d; uint32_t col; } rings[2] = { {128, 0x1E5540}, {64, 0x184232} };
    for (int i = 0; i < 2; i++) {
        lv_obj_t *rg = lv_obj_create(box);
        lv_obj_remove_style_all(rg);
        lv_obj_set_size(rg, rings[i].d, rings[i].d);
        lv_obj_set_pos(rg, ox - rings[i].d / 2, oy - rings[i].d / 2);
        lv_obj_set_style_radius(rg, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_color(rg, lv_color_hex(rings[i].col), 0);
        lv_obj_set_style_border_width(rg, 1, 0);
        lv_obj_clear_flag(rg, LV_OBJ_FLAG_CLICKABLE);
    }
    axisH[0] = {(lv_coord_t)(ox - R), (lv_coord_t)oy};  axisH[1] = {(lv_coord_t)(ox + R), (lv_coord_t)oy};
    axisV[0] = {(lv_coord_t)ox, (lv_coord_t)(oy - R)};  axisV[1] = {(lv_coord_t)ox, (lv_coord_t)(oy + R)};
    lv_point_t *ax[2] = {axisH, axisV};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *l = lv_line_create(box);
        lv_line_set_points(l, ax[i], 2);
        lv_obj_set_style_line_color(l, lv_color_hex(0x184434), 0);
        lv_obj_set_style_line_width(l, 1, 0);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    }

    // 4. Mũi tên '^' ngoài vòng giữa (r=67..74) + chữ 'N' bên trong (r=54)
    nArrow = lv_line_create(box);
    lv_obj_set_style_line_color(nArrow, lv_color_hex(0x44FF99), 0);
    lv_obj_set_style_line_width(nArrow, 2, 0);
    lv_obj_set_style_line_rounded(nArrow, true, 0);
    lv_obj_add_flag(nArrow, LV_OBJ_FLAG_CLICKABLE);               // bấm mũi tên N -> takeNorthHit()
    lv_obj_set_ext_click_area(nArrow, RW_NORTH_HIT_PX);
    lv_obj_add_event_cb(nArrow, northClicked, LV_EVENT_CLICKED, this);

    nLbl = lv_label_create(box);
    lv_obj_set_style_text_font(nLbl, font, 0);
    lv_obj_set_style_text_color(nLbl, lv_color_hex(0x44FF99), 0);
    lv_label_set_text(nLbl, "N");
    lv_obj_clear_flag(nLbl, LV_OBJ_FLAG_CLICKABLE);

    northDeg = northTarget = 0.0f;
    updateNorth(false);

    // 5. Đường nối chòm sao
    for (int i = 0; i < LINKS; i++) {
        links[i].line = lv_line_create(box);
        lv_obj_set_style_line_width(links[i].line, 1, 0);
        lv_obj_set_style_line_opa(links[i].line, LV_OPA_COVER, 0);
        lv_obj_add_flag(links[i].line, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(links[i].line, LV_OBJ_FLAG_CLICKABLE);
        links[i].active = false;
    }

    // 6. Khe số hex 00-FF (trên cùng)
    for (int i = 0; i < BLIPS; i++) {
        blips[i].lbl = lv_label_create(box);
        lv_obj_set_style_text_font(blips[i].lbl, font, 0);
        lv_obj_set_style_text_color(blips[i].lbl, lv_color_hex(0x88FFBB), 0);
        lv_label_set_text(blips[i].lbl, "00");
        lv_obj_add_flag(blips[i].lbl, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(blips[i].lbl, LV_OBJ_FLAG_CLICKABLE);
        blips[i].active = false;
    }

    uint32_t now = millis();
    deg = 0.0f;
    lastMs = now;
    nextBlipMs = now + 350;
    wifiChkMs = 0;
    slowUntil = 0;
    wifiInited = false;
    northHit = false;
    lastRot = -1;
}

// Bấm mũi tên N: chỉ đặt cờ, màn hình tự goBack trong tick() (không xóa màn hình ngay trong callback)
void RadarWidget::northClicked(lv_event_t *e) {
    RadarWidget *w = (RadarWidget *)lv_event_get_user_data(e);
    if (w && lv_event_get_code(e) == LV_EVENT_CLICKED) w->northHit = true;
}

void RadarWidget::destroy() {
    UiWidget::destroy(); nArrow = nullptr; nLbl = nullptr;
    for (int i = 0; i < GLOW; i++) glow[i] = nullptr;
    for (int i = 0; i < BLIPS; i++) { blips[i].lbl = nullptr; blips[i].active = false; }
    for (int i = 0; i < LINKS; i++) { links[i].line = nullptr; links[i].active = false; }
    for (int i = 0; i < RAYS; i++) { rays[i].head = rays[i].mid = rays[i].tail = nullptr; rays[i].active = false; }
}

void RadarWidget::killRay(int i) {
    if (i < 0 || i >= RAYS || !rays[i].head) return;
    rays[i].active = false;
    lv_obj_add_flag(rays[i].head, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(rays[i].mid,  LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(rays[i].tail, LV_OBJ_FLAG_HIDDEN);
}

void RadarWidget::updateNorth(bool slow) {
    float diff = northTarget - northDeg;           // xoay mượt về hướng đích theo đường ngắn nhất
    while (diff >  180.0f) diff -= 360.0f;
    while (diff < -180.0f) diff += 360.0f;
    if (fabsf(diff) < 1.5f) northDeg = northTarget;
    else                    northDeg = fmodf(northDeg + diff * 0.25f + 360.0f, 360.0f);

    uint32_t col = slow ? 0xFFB000 : 0x44FF99;
    float rad = northDeg * (float)M_PI / 180.0f;
    if (nArrow) {
        float radL = (northDeg - 6.0f) * (float)M_PI / 180.0f;
        float radR = (northDeg + 6.0f) * (float)M_PI / 180.0f;
        nPts[0] = {(lv_coord_t)(ox + 67 * sinf(radL)), (lv_coord_t)(oy - 67 * cosf(radL))};
        nPts[1] = {(lv_coord_t)(ox + 74 * sinf(rad)),  (lv_coord_t)(oy - 74 * cosf(rad))};
        nPts[2] = {(lv_coord_t)(ox + 67 * sinf(radR)), (lv_coord_t)(oy - 67 * cosf(radR))};
        lv_line_set_points(nArrow, nPts, 3);
        lv_obj_set_style_line_color(nArrow, lv_color_hex(col), 0);
    }
    if (nLbl) {
        lv_obj_set_pos(nLbl, (lv_coord_t)(ox + 54 * sinf(rad) - 4), (lv_coord_t)(oy - 54 * cosf(rad) - 6));
        lv_obj_set_style_text_color(nLbl, lv_color_hex(col), 0);
    }
}

void RadarWidget::spawnBlip(uint32_t now, bool slow) {
    for (int i = 0; i < BLIPS; i++) {
        if (blips[i].active || !blips[i].lbl) continue;
        float bDeg = deg - 0.5f;
        float bRad = bDeg * (float)M_PI / 180.0f;
        int   r    = 24 + (int)(esp_random() % 62);
        lv_coord_t cx = (lv_coord_t)(ox + r * sinf(bRad));
        lv_coord_t cy = (lv_coord_t)(oy - r * cosf(bRad));

        char hb[4];
        snprintf(hb, sizeof(hb), "%02X", (unsigned)(esp_random() & 0xFF));
        lv_label_set_text(blips[i].lbl, hb);
        lv_obj_set_pos(blips[i].lbl, cx - 7, cy - 6);
        lv_obj_set_style_text_color(blips[i].lbl, lv_color_hex(slow ? 0xFFB000 : 0x88FFBB), 0);
        lv_obj_set_style_text_opa(blips[i].lbl, LV_OPA_COVER, 0);
        lv_obj_clear_flag(blips[i].lbl, LV_OBJ_FLAG_HIDDEN);
        blips[i].cx = cx; blips[i].cy = cy; blips[i].spawn = now; blips[i].active = true;

        // Phóng một tia từ blip
        for (int m = 0; m < RAYS; m++) {
            Ray &ry = rays[m];
            if (ry.active || !ry.head) continue;
            ry.deg    = bDeg;
            ry.rStart = (float)r;
            ry.rTip   = (float)r + 6.0f;
            ry.active = true;
            ry.mode   = (uint8_t)(esp_random() % 4);
            ry.dir    = (esp_random() & 1) ? 1 : -1;
            lv_color_t rc = slow ? lv_color_hex(0xFFB000) : lv_color_hex(0x66FFCC);
            lv_obj_set_style_line_color(ry.head, lv_color_hex(0xCCFFFF), 0);
            lv_obj_set_style_line_color(ry.mid,  rc, 0);
            lv_obj_set_style_line_color(ry.tail, rc, 0);
            lv_obj_clear_flag(ry.head, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(ry.mid,  LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(ry.tail, LV_OBJ_FLAG_HIDDEN);
            break;
        }

        // Nối với các blip đang sống
        for (int j = 0; j < BLIPS; j++) {
            if (j == i || !blips[j].active) continue;
            for (int k = 0; k < LINKS; k++) {
                if (links[k].active || !links[k].line) continue;
                links[k].pts[0] = {cx, cy};
                links[k].pts[1] = {(lv_coord_t)blips[j].cx, (lv_coord_t)blips[j].cy};
                lv_line_set_points(links[k].line, links[k].pts, 2);
                lv_obj_set_style_line_color(links[k].line, lv_color_hsv_to_rgb(esp_random() % 360, 100, 100), 0);
                lv_obj_set_style_line_opa(links[k].line, LV_OPA_COVER, 0);
                lv_obj_clear_flag(links[k].line, LV_OBJ_FLAG_HIDDEN);
                links[k].fadeAt = now + RW_BLIP_LIFE_MS;
                links[k].active = true;
                break;
            }
        }
        break;
    }
}

// Điểm trên tia theo quỹ đạo: 0 Sin / 1 Hyperbol / 2 Sóng mở rộng / 3 Parabol
static lv_point_t rayPt(int ox, int oy, float rVal, float r0, float ux, float uy, float px, float py,
                        uint8_t mode, int8_t dir) {
    float d = rVal - r0, perp;
    switch (mode) {
        case 0:  perp = sinf(d * 0.34f) * 7.0f * dir; break;
        case 1:  perp = tanhf(d * 0.045f) * 18.0f * dir; break;
        case 2:  perp = sinf(d * 0.28f) * (2.5f + d * 0.08f) * dir; break;
        default: perp = (d * d) * 0.0018f * dir; break;
    }
    return { (lv_coord_t)(ox + rVal * ux + perp * px), (lv_coord_t)(oy + rVal * uy + perp * py) };
}

void RadarWidget::stepRays(uint32_t dt) {
    for (int m = 0; m < RAYS; m++) {
        Ray &r = rays[m];
        if (!r.active) continue;
        r.rTip += RW_RAY_SPEED_PX * (dt * 0.001f);

        float r3 = r.rTip;
        float r2 = (r3 - 14.0f > r.rStart) ? (r3 - 14.0f) : r.rStart;
        float r1 = (r3 - 34.0f > r.rStart) ? (r3 - 34.0f) : r.rStart;
        float r0 = (r3 - 62.0f > r.rStart) ? (r3 - 62.0f) : r.rStart;
        if (r0 > RW_RAY_CULL_R) { killRay(m); continue; }

        float rad = r.deg * (float)M_PI / 180.0f;
        float ux = sinf(rad), uy = -cosf(rad), px = cosf(rad), py = sinf(rad);
        float rs = r.rStart;
        for (int k = 0; k < 4; k++) r.t[k] = rayPt(ox, oy, r0 + (r1 - r0) * (k / 3.0f), rs, ux, uy, px, py, r.mode, r.dir);
        r.m[0] = r.t[3];
        for (int k = 1; k < 4; k++) r.m[k] = rayPt(ox, oy, r1 + (r2 - r1) * (k / 3.0f), rs, ux, uy, px, py, r.mode, r.dir);
        r.h[0] = r.m[3];
        r.h[1] = rayPt(ox, oy, (r2 + r3) * 0.5f, rs, ux, uy, px, py, r.mode, r.dir);
        r.h[2] = rayPt(ox, oy, r3, rs, ux, uy, px, py, r.mode, r.dir);
        lv_line_set_points(r.tail, r.t, 4);
        lv_line_set_points(r.mid,  r.m, 4);
        lv_line_set_points(r.head, r.h, 3);
    }
}

void RadarWidget::tick(uint32_t now, bool lowRate) {
    if (!built()) return;

    // Theo dõi WiFi mỗi 400 ms
    if (now - wifiChkMs >= 400) {
        wifiChkMs = now;
        bool ok = (WiFi.status() == WL_CONNECTED);
        int rs = ok ? (int)WiFi.RSSI() : -127;
        if (!wifiInited) {
            wifiInited = true;
        } else if (ok != wifiOk || (ok && abs(rs - rssi) >= RW_WIFI_DELTA_DBM)) {
            slowUntil = now + RW_SLOW_HOLD_MS;
            northTarget = (float)(esp_random() % 360);
        }
        wifiOk = ok;
        rssi = rs;
    }

    if (now - lastMs < (uint32_t)(lowRate ? RW_FPS_LOW_MS : RW_FPS_MS)) return;
    uint32_t dt = now - lastMs;
    lastMs = now;

    bool slow = !wifiOk || ((int32_t)(slowUntil - now) > 0);
    deg = fmodf(deg + (slow ? RW_SPEED_SLOW_HZ : RW_SPEED_NORMAL_HZ) * 360.0f * (dt * 0.001f), 360.0f);

    int rot = normDeg(270.0f + deg - RW_FAN_DEG);
    if (lastRot < 0 || abs(rot - lastRot) >= (lowRate ? 2 : 1)) {
        lastRot = rot;
        for (int i = 0; i < GLOW; i++) if (glow[i]) lv_arc_set_rotation(glow[i], (uint16_t)rot);
    }
    updateNorth(slow);

    if ((int32_t)(now - nextBlipMs) >= 0) {
        nextBlipMs = now + (slow ? 210 : 420) + (esp_random() % 250);
        spawnBlip(now, slow);
    }

    for (int i = 0; i < BLIPS; i++) {                      // blip mờ dần rồi tắt
        if (!blips[i].active || !blips[i].lbl) continue;
        uint32_t age = now - blips[i].spawn;
        if (age >= RW_BLIP_LIFE_MS) {
            blips[i].active = false;
            lv_obj_add_flag(blips[i].lbl, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_set_style_text_opa(blips[i].lbl, (lv_opa_t)(255 - (age * 255) / RW_BLIP_LIFE_MS), 0);
        }
    }

    for (int k = 0; k < LINKS; k++) {                      // đường nối mờ dần sau khi blip tắt
        if (!links[k].active || !links[k].line) continue;
        if ((int32_t)(now - links[k].fadeAt) < 0) continue;
        uint32_t fadeAge = now - links[k].fadeAt;
        if (fadeAge >= RW_LINK_FADE_MS) {
            links[k].active = false;
            lv_obj_add_flag(links[k].line, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_set_style_line_opa(links[k].line, (lv_opa_t)(200 - (fadeAge * 200) / RW_LINK_FADE_MS), 0);
        }
    }

    stepRays(dt);
}