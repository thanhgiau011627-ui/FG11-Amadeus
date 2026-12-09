#pragma once

#include "FgPlatform.h"
#include <lvgl.h>
#include "BaseScreen.h"   // SI_* (các mục của thanh)

// Thanh trạng thái dùng chung cho mọi màn hình. Vẽ trên lv_layer_top() nên không bị xóa khi đổi màn hình.
// Không nhận chạm (chạm xuyên xuống màn hình bên dưới), phần bên trái để trống cho nút "<" của từng màn.
// Vuốt xuống từ thanh này = mở CONFIG (xử lý trong GestureNav, vùng mép trên).
class StatusBar {
public:
    static StatusBar &get();
    void begin();                    // gọi 1 lần sau lv_init() và khi đã đăng ký màn hình (UIManager::begin)
    void tick() {}                   // giữ lại cho tương thích: không cần gọi nữa (thanh tự cập nhật bằng lv_timer)
    void setVisible(bool v);         // ẩn ở BootScreen
    void setItems(uint8_t items);    // chọn mục hiện (SI_*), UIManager gọi theo BaseScreen::statusBarItems()

    static const int HEIGHT = 18;    // chừa chỗ này ở đầu mỗi màn hình nếu không muốn bị đè

private:
    StatusBar() = default;
    static void timerCb(lv_timer_t *t);
    void refresh();                  // chạy trong lv_timer_handler (cùng ngữ cảnh LVGL)
    void applyVisibility();          // ẩn/hiện từng mục theo items + có pin hay không
    lv_obj_t *bar = nullptr;
    lv_obj_t *timeLbl = nullptr;
    lv_obj_t *wifiLbl = nullptr;      // cụm 4 vạch sóng WiFi
    lv_obj_t *sdLbl = nullptr;        // hình thẻ SD
    lv_obj_t *aiDot = nullptr;
    lv_obj_t *heapLbl = nullptr;      // "free/maxAlloc" tính bằng KB, cạnh đồng hồ (mục SI_HEAP)
    lv_obj_t *batLbl = nullptr;       // khung pin (vẽ bằng hình, không dùng font biểu tượng)
    lv_obj_t *batFill = nullptr;
    lv_obj_t *wifiBars[4] = {nullptr, nullptr, nullptr, nullptr};
    uint8_t items = SI_DEFAULT;      // mục màn hình hiện tại yêu cầu
    uint8_t appliedVis = 0xFF;       // mục đang thật sự hiện (0xFF: chưa áp dụng)
    int lastBatPct = -1;             // phần trăm pin đọc lần gần nhất (<0: không có)
    int8_t lastBatIcon = -2;
    int8_t shown = -1;               // đang hiện hay ẩn (-1: chưa biết) để không gọi LVGL thừa
    uint32_t lastMs = 0;
    char lastTime[8] = {0};
    int8_t lastWifi = -2;
    int8_t lastSd = -2;
    int8_t lastAi = -2;
    uint32_t lastHeapKey = 0xFFFFFFFF;   // (free KB, maxAlloc KB, cảnh báo) lần vẽ trước: chỉ vẽ lại khi đổi
    char heapTxt[20] = "";               // bộ đệm TĨNH cho nhãn heap (lv_label_set_text_static: không cấp phát heap mỗi lần đổi)
};

// Nguồn dữ liệu pin: trả về 0..100, hoặc số âm nếu không có/chưa biết (khi đó biểu tượng pin tự ẩn).
// Mặc định (weak) trả -1. Muốn có pin thì định nghĩa hàm này ở chỗ khác trong project (không cần sửa StatusBar), ví dụ:
//   int statusBarBatteryPercent() { return map(analogReadMilliVolts(34) * 2, 3300, 4200, 0, 100); }
int statusBarBatteryPercent();