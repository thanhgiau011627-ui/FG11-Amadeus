#pragma once
// ============================================================================
// RadarWidget - radar quét + mọi thứ sinh ra từ nó: vầng sáng quét, 2 vòng + trục chữ thập, mũi tên/chữ N,
// số hex (blip, không bấm được), đường nối chòm sao giữa các blip, tia sóng vũ trụ phóng ra mép màn hình.
// Gốc (tâm radar) = tâm của `anchor` + (dx,dy). Mọi phần tử nằm trong một hộp trong suốt phủ kín parent
// (đặt ở (0,0) của parent, nên tọa độ tia = tọa độ parent: dùng được trực tiếp cho RayGame).
// Radar tự theo dõi WiFi: đổi trạng thái/RSSI nhảy mạnh -> quay chậm + đổi hướng N; wifiLost() cho màn hình nháy nhãn.
//   build(...) -> dựng; tick(now, lowRate) -> mỗi vòng tick() (lowRate=true: vẽ thưa hơn, vd lúc đang phát nhạc)
//   destroy() -> màn hình bị hủy
// ============================================================================
#include <lvgl.h>
#include <stdint.h>
#include "UiWidget.h"

class RadarWidget : public UiWidget {
public:
    static constexpr int GLOW  = 12;   // số lát cắt vầng sáng
    static constexpr int BLIPS = 4;    // số khe số hex
    static constexpr int LINKS = 8;    // số đường nối
    static constexpr int RAYS  = 2;    // số tia tối đa cùng lúc

    // diameter: đường kính mặt radar (px)
    void build(lv_obj_t *parent, lv_obj_t *anchor, const lv_font_t *font,
               int dx = 0, int dy = 0, int diameter = 196);
    void destroy();                // = UiWidget::destroy() + quên con trỏ các phần tử
    void tick(uint32_t now, bool lowRate = false);

    // true (một lần) nếu vừa bấm mũi tên N -> màn hình nên goBack
    bool takeNorthHit() { bool r = northHit; northHit = false; return r; }

    bool wifiLost() const { return wifiInited && !wifiOk; }

private:
    void killRay(int i);
    struct Blip { lv_obj_t *lbl = nullptr; int cx = 0, cy = 0; uint32_t spawn = 0; bool active = false; };
    static void northClicked(lv_event_t *e);
    struct Link { lv_obj_t *line = nullptr; lv_point_t pts[2]; uint32_t fadeAt = 0; bool active = false; };
    struct Ray  {
        lv_obj_t *head = nullptr, *mid = nullptr, *tail = nullptr;
        float deg = 0, rStart = 0, rTip = 0;
        uint8_t mode = 0; int8_t dir = 1; bool active = false;
        lv_point_t t[4], m[4], h[3];
    };

    void updateNorth(bool slow);
    void spawnBlip(uint32_t now, bool slow);
    void stepRays(uint32_t dt);

    lv_obj_t *glow[GLOW];
    lv_obj_t *nArrow = nullptr, *nLbl = nullptr;
    lv_point_t nPts[3];
    lv_point_t axisH[2], axisV[2];
    Blip blips[BLIPS];
    Link links[LINKS];
    Ray  rays[RAYS];

    int R = 98;                           // bán kính mặt radar (gốc ox, oy do UiWidget giữ)
    float deg = 0, northDeg = 0, northTarget = 0;
    uint32_t lastMs = 0, nextBlipMs = 0, wifiChkMs = 0, slowUntil = 0;
    int lastRot = -1;
    bool wifiInited = false, wifiOk = false;
    int  rssi = 0;
    bool northHit = false;
};