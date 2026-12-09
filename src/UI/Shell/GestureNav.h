#ifndef GESTURE_NAV_H
#define GESTURE_NAV_H

#include "FgPlatform.h"

// Vuốt TOÀN CỤC bắt từ MÉP màn hình (320x240, xoay ngang) để không tranh với thanh trượt, danh sách, bàn phím ở giữa:
//   vuốt lên   từ mép dưới  -> về HOME
//   vuốt xuống từ mép trên  -> mở CONFIG
//   vuốt trái  từ mép phải  -> quay lại màn hình trước
//   chạm đúp   (bất kỳ đâu)  -> mặc định quay lại màn hình trước (goBack); từng màn hình tắt/đổi được, xem BaseScreen::doubleTapClock()/onDoubleTap()
// onRelease() được gọi trong callback cảm ứng; việc đổi màn hình làm ở UIManager::tick() (ngoài lv_timer_handler).
namespace GestureNav {

enum Dir { NONE = 0, UP = 1, DOWN = 2, LEFT = 3, DOUBLE = 4 };

// Chỉnh ở đây nếu vuốt khó trúng hoặc đụng nút
static const int SCREEN_W = 320, SCREEN_H = 240;
static const int EDGE_PX = 20;        // bề dày vùng mép bắt đầu vuốt
static const int MIN_SWIPE_PX = 60;   // quãng vuốt tối thiểu theo hướng chính
static const int MAX_OFF_AXIS_PX = 45; // lệch ngang/dọc tối đa so với hướng chính
static const int TAP_MAX_MOVE_PX = 16;     // một lần chạm "gõ" phải di chuyển không quá số px này
static const int DOUBLE_TAP_MS = 450;      // hai lần gõ cách nhau tối đa (tính từ lúc nhả tay lần trước)
static const int DOUBLE_TAP_DIST_PX = 40;  // hai lần gõ phải gần nhau trong khoảng này

inline volatile int &slot() { static volatile int p = NONE; return p; }

// true: tạm KHÔNG nhận cử chỉ chạm đúp (màn hình đang cần gõ nhanh liên tiếp, ví dụ mini game). Màn hình tự bật/tắt.
inline bool &noDouble() { static bool b = false; return b; }

inline void onRelease(int sx, int sy, int ex, int ey) {
    int dx = ex - sx, dy = ey - sy;
    int d = NONE;
    if (sy >= SCREEN_H - EDGE_PX && dy <= -MIN_SWIPE_PX && abs(dx) <= MAX_OFF_AXIS_PX) d = UP;
    else if (sy <= EDGE_PX && dy >= MIN_SWIPE_PX && abs(dx) <= MAX_OFF_AXIS_PX) d = DOWN;
    else if (sx >= SCREEN_W - EDGE_PX && dx <= -MIN_SWIPE_PX && abs(dy) <= MAX_OFF_AXIS_PX) d = LEFT;
    if (d == NONE && !noDouble() && abs(dx) <= TAP_MAX_MOVE_PX && abs(dy) <= TAP_MAX_MOVE_PX) {
        // Một lần gõ: xét có phải lần thứ hai của cú chạm đúp không
        static uint32_t lastMs = 0;
        static int lastX = 0, lastY = 0;
        static bool have = false;
        uint32_t now = millis();
        if (have && (uint32_t)(now - lastMs) <= (uint32_t)DOUBLE_TAP_MS &&
            abs(ex - lastX) <= DOUBLE_TAP_DIST_PX && abs(ey - lastY) <= DOUBLE_TAP_DIST_PX) {
            d = DOUBLE;
            have = false;                  // lần thứ ba không tính lại
        } else {
            have = true; lastMs = now; lastX = ex; lastY = ey;
        }
    }
    if (d != NONE) slot() = d;
}

// Lấy và xóa cử chỉ đang chờ (NONE nếu không có)
inline int take() {
    int d = slot();
    slot() = NONE;
    return d;
}

}  // namespace GestureNav

#endif