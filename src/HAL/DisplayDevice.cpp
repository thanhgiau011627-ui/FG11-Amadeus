#include "DisplayDevice.h"
#include "GestureNav.h"
#include "MxPlayer.h"
#include <esp_timer.h>
#include <math.h>
#include "FgStorage.h"

// Định nghĩa chân SPI cho cảm ứng (tùy chỉnh theo phần cứng của cậu)
#define XPT2046_IRQ 36
#define XPT2046_MOSI 32
#define XPT2046_MISO 39
#define XPT2046_CLK 25
#define XPT2046_CS 33
#define TFT_BL 21
#if defined(__has_include)
#if __has_include("UserConfig.local.h")
#include "UserConfig.local.h"      // ghi đè riêng cho máy (TFT_BL_PWM_HZ, ...), git bỏ qua file này
#endif
#endif
#ifndef TFT_BL_PWM_HZ
#define TFT_BL_PWM_HZ 10000    // tần số PWM đèn nền. Đã thử: 1 kHz rè nhất; 5-25 kHz nghe như nhau -> giữ 5 kHz mặc định
#endif

// ---------------------------------------------------------------------------------------------
// Tự chỉnh độ sáng theo cảm biến ánh sáng LDR (GPIO34 = ADC1_CH6) chạy NGẦM bằng bộ định thời esp_timer (không phải ISR,
// callback chạy trong task esp_timer nên không đụng UI_Task). ESP32 không có ngắt "đổi xong" cho ADC oneshot, ADC liên tục
// thì chiếm I2S0 mà loa DAC đang dùng.
// Độ sáng thực = mức người dùng đặt (setBrightness) x hệ số theo ánh sáng môi trường (LDR_MIN_FACTOR .. 1).
// ---------------------------------------------------------------------------------------------
#define LDR_PIN          34
// Board của bạn: SÁNG -> raw gần 0 (phòng thường ~vài chục), TỐI -> raw tăng (che kín ~1500-1600).
// raw tỉ lệ với điện trở LDR nên log(raw) tuyến tính theo log(độ sáng): dùng THANG LOG cho cảm nhận đều.
#define LDR_DARK_IS_HIGH 1         // 1: tối thì raw cao (board của bạn); 0: tối thì raw thấp
#define LDR_RAW_DARK     1600      // raw khi tối hẳn   (dùng khi LDR_DARK_IS_HIGH = 1)
#define LDR_RAW_BRIGHT   2000      // raw khi rất sáng  (dùng khi LDR_DARK_IS_HIGH = 0)
#define LDR_MIN_FACTOR   0.25f     // trời tối: giảm còn 25% mức người dùng đặt
#define LDR_PERIOD_US    100000    // nhịp đọc ADC: 100 ms
#define LDR_ENABLE       1         // 0 = tắt hẳn việc đọc LDR (dùng để thử xem LDR có làm cảm ứng/vuốt khó hay không)
#define LDR_DEBUG        0         // 1 = in [LDR] raw=... mỗi 2 giây để hiệu chỉnh; chỉnh xong thì đặt 0

static volatile bool s_autoBright = true;

// ---- Lưu độ sáng / chế độ tự chỉnh vào NVS ----
// Ghi TRÌ HOÃN (DISP_SAVE_DELAY_MS sau lần đổi cuối) để kéo thanh trượt không ghi flash liên tục; ghi trong esp_timer task.
// Chỉ ghi khi giá trị khác cái đã lưu. Gọi setBrightness/setAutoBrightness với persist=false cho thay đổi tạm (vd hết giờ -> ANALOG).
#define DISP_NVS_NS          "display"
#define DISP_SAVE_DELAY_MS   1500
static esp_timer_handle_t s_saveTimer = NULL;
static volatile int s_pendBri  = -1;    // -1 = không có gì chờ ghi
static volatile int s_pendAuto = -1;

static void dispSaveCb(void *) {
    int b = s_pendBri, a = s_pendAuto;
    s_pendBri = -1; s_pendAuto = -1;
    Storage p;
    if (!p.begin(DISP_NVS_NS, false)) return;
    if (b >= 0 && p.getInt("bri", -1) != b) { p.putInt("bri", b); Serial.printf("[DisplayDevice] Lưu độ sáng %d%%\n", b); }
    if (a >= 0 && (int)p.getBool("auto", true) != a) p.putBool("auto", a != 0);
    p.end();
}

static void dispScheduleSave() {
    if (!s_saveTimer) {
        esp_timer_create_args_t ta = {};
        ta.callback = dispSaveCb;
        ta.dispatch_method = ESP_TIMER_TASK;
        ta.name = "dispsave";
        if (esp_timer_create(&ta, &s_saveTimer) != ESP_OK) { s_saveTimer = NULL; return; }
    }
    esp_timer_stop(s_saveTimer);                                   // đặt lại bộ đếm mỗi lần đổi
    esp_timer_start_once(s_saveTimer, (uint64_t)DISP_SAVE_DELAY_MS * 1000ULL);
}
static esp_timer_handle_t s_ldrTimer = NULL;
static volatile bool s_touching = false;   // đang có ngón tay chạm: tạm không đọc ADC (tránh nhiễu lên chân cảm ứng GPIO36/39)
static float s_lightEma = -1.0f;   // 0 = tối, 1 = sáng (đã lọc); -1 = chưa có mẫu
static volatile float s_factor = 1.0f;
static int s_lastDuty = -1;

static void applyDuty() {
    int pct = DisplayDevice::getInstance().brightness();                 // mức người dùng đặt 10..100
    float eff = (float)pct * (s_autoBright ? s_factor : 1.0f);
    if (eff < 5.0f) eff = 5.0f;                                          // không tắt hẳn đèn nền
    int duty = 10 + (int)(eff * 245.0f / 100.0f + 0.5f);
    if (duty > 255) duty = 255;
    if (duty != s_lastDuty) {
        s_lastDuty = duty;
        ledcWrite(TFT_BL, duty);                                         // Arduino-ESP32 3.x: ghi theo chân
    }
}

static void ldrTimerCb(void *) {
    if (s_touching) return;                 // không đọc ADC lúc đang chạm/vuốt; lần sau thử lại
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) sum += analogRead(LDR_PIN);             // trung bình 8 mẫu cho đỡ nhiễu ADC
    float raw = (float)sum / 8.0f;
#if LDR_DARK_IS_HIGH
    float l = 1.0f - logf(1.0f + raw) / logf(1.0f + (float)LDR_RAW_DARK);   // thang log: 0 = tối, 1 = sáng
#else
    float l = logf(1.0f + raw) / logf(1.0f + (float)LDR_RAW_BRIGHT);
#endif
    if (l < 0.0f) l = 0.0f;
    if (l > 1.0f) l = 1.0f;
    bool first = (s_lightEma < 0.0f);
    s_lightEma = first ? l : (s_lightEma * 0.9f + l * 0.1f);             // lọc ~1 s

#if LDR_DEBUG
    static uint32_t dbg = 0;
    if ((uint32_t)(millis() - dbg) > 2000) {
        dbg = millis();
        Serial.printf("[LDR] raw=%d anh_sang=%d%% he_so=%d%% auto=%d\n", (int)raw, (int)(s_lightEma * 100.0f), (int)(s_factor * 100.0f), (int)s_autoBright);
    }
#endif
    if (!s_autoBright) return;

    float target = LDR_MIN_FACTOR + (1.0f - LDR_MIN_FACTOR) * sqrtf(s_lightEma);   // mắt cảm nhận theo log nên lấy căn
    float d = target - s_factor;
    if (first) s_factor = target;                                        // lần đầu: nhảy thẳng tới đích, khỏi ramp lúc khởi động
    else if (fabsf(d) < 0.02f) return;                                   // vùng chết: chống nhấp nháy
    else if (fabsf(d) <= 0.01f) s_factor = target;
    else s_factor = s_factor + (d > 0 ? 0.01f : -0.01f);                // đổi chậm ~1%/100 ms, tránh giật
    applyDuty();
}

// ---------------------------------------------------------------------------------------------
// Chạm: lướt qua một đối tượng có callback CLICKED thì KHÔNG được tính là bấm.
// LVGL 8 phát CLICKED khi nhả tay trên đúng đối tượng đã nhấn dù ngón tay đã kéo đi xa. Khi ngón tay di chuyển quá
// CLICK_SLOP_PX thì lúc NHẢ TAY hủy click (lv_indev_wait_release gọi đúng ở mẫu nhả: LVGL gửi PRESS_LOST, không phát CLICKED),
// trừ khi đối tượng đang nhấn cần kéo được (thanh trượt, cung, cuộn...) hoặc nằm trong vùng đang cuộn được.
// KHÔNG hủy giữa lúc đang kéo: làm vậy LVGL ngừng xử lý chạm và LV_EVENT_GESTURE (vuốt đổi màn ở HomeScreen) không bao giờ tới.
// ---------------------------------------------------------------------------------------------
#define CLICK_SLOP_PX 18          // 0 = tắt việc hủy click khi lướt (để thử xem có phải nguyên nhân vuốt khó không)

static bool dragCapable(lv_obj_t *o) {
    for (; o; o = lv_obj_get_parent(o)) {
#if LV_USE_SLIDER
        if (lv_obj_check_type(o, &lv_slider_class)) return true;
#endif
#if LV_USE_ARC
        if (lv_obj_check_type(o, &lv_arc_class)) return true;
#endif
#if LV_USE_ROLLER
        if (lv_obj_check_type(o, &lv_roller_class)) return true;
#endif
#if LV_USE_TEXTAREA
        if (lv_obj_check_type(o, &lv_textarea_class)) return true;
#endif
        if (lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) &&
            (lv_obj_get_scroll_top(o) > 0 || lv_obj_get_scroll_bottom(o) > 0 ||
             lv_obj_get_scroll_left(o) > 0 || lv_obj_get_scroll_right(o) > 0)) return true;
    }
    return false;
}

// Cảm ứng đọc bằng bit-bang (XPT2046Soft.h) nên KHÔNG đụng bus SPI phần cứng: VSPI (SPI) dành cho thẻ SD, TFT_eSPI dùng HSPI.
DisplayDevice::DisplayDevice() : ts(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS, XPT2046_IRQ) {}

void DisplayDevice::disp_flush_cb(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
    if (MxPlayer::blocksFlush()) { lv_disp_flush_ready(disp); return; }   // đang phát video: MxPlayer vẽ thẳng lên TFT
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);
    
    // Lấy instance thông qua Singleton để gọi tft
    TFT_eSPI& tftRef = DisplayDevice::getInstance().getTFT();
    tftRef.startWrite();
    tftRef.setAddrWindow(area->x1, area->y1, w, h);
    tftRef.pushColors((uint16_t *)&color_p->full, w * h, true);
    tftRef.endWrite();
    lv_disp_flush_ready(disp);
}

void DisplayDevice::touch_read_cb(lv_indev_drv_t *indev_driver, lv_indev_data_t *data) {
    auto& tsRef = DisplayDevice::getInstance().ts;
    // Theo dõi một lần chạm để nhận cử chỉ vuốt từ mép (xem GestureNav.h)
    static bool down = false;
    static int sx = 0, sy = 0, lx = 0, ly = 0;
    static uint8_t miss = 0;
    static uint32_t lastTouchMs = 0;    // thời điểm mẫu CÓ chạm gần nhất (để nhận nhả tay theo THỜI GIAN, không phụ thuộc tốc độ đọc)
    static bool relHandled = true;      // đã xét hủy click cho lần nhả tay này (mỗi lần nhả chỉ gọi wait_release ĐÚNG MỘT lần)

    if (tsRef.touched()) {
        TS_Point p = tsRef.getPoint();
        int x = constrain(map(p.x, 200, 3700, 0, 320), 0, 320);
        int y = constrain(map(p.y, 300, 3800, 0, 240), 0, 240);
        data->state = LV_INDEV_STATE_PR; // Trạng thái đang chạm
        data->point.x = x;
        data->point.y = y;
        if (!down) { down = true; sx = x; sy = y; }
        lx = x; ly = y;
        miss = 0;
        lastTouchMs = millis();
        relHandled = false;
    } else {
        data->state = LV_INDEV_STATE_REL; // Trạng thái đã thả ra
#if CLICK_SLOP_PX > 0
        // Mẫu nhả ĐẦU TIÊN: nếu ngón tay đã lướt xa thì không cho LVGL phát CLICKED lên đối tượng đang nhấn
        if (down && !relHandled) {
            relHandled = true;
            if ((abs(lx - sx) >= CLICK_SLOP_PX || abs(ly - sy) >= CLICK_SLOP_PX) && !dragCapable(lv_indev_get_obj_act()))
                lv_indev_wait_release(lv_indev_get_act());
        }
#endif
        // Cảm ứng bit-bang thỉnh thoảng hụt 1 mẫu giữa lúc vuốt: chỉ coi là nhả tay sau 2 lần liên tiếp không chạm
        // Màn vẽ nặng (vd ANALOG) làm LVGL đọc cảm ứng thưa (50-100 ms/lần): chỉ đếm 2 mẫu hụt thì khoảng nghỉ giữa hai lần gõ
        // (chạm đúp) chỉ có 1 mẫu hụt => bị gộp thành một lần chạm. Nên coi là nhả tay nếu đã hụt >= 1 mẫu VÀ im quá 50 ms.
        if (down && (++miss >= 2 || (uint32_t)(millis() - lastTouchMs) >= 50)) {
            down = false;
            miss = 0;
            GestureNav::onRelease(sx, sy, lx, ly);
        }
    }
    s_touching = down;
}

void DisplayDevice::init() {
    Serial.println("[DisplayDevice] Initializing TFT and Touch screen...");

    tft.init();
    tft.setRotation(1);
    setInverted(true);      // CYD cần đảo màu
    
    // Cảm ứng bit-bang: không gọi SPI.begin() ở đây (SPI là của thẻ SD, xem SDManager)
    ts.begin();
    ts.setRotation(1);

    lv_init();

    // Cấp phát bộ nhớ buffer cho LVGL (320 * 10 pixel)
    buf = (lv_color_t *)malloc(320 * 10 * sizeof(lv_color_t));
    lv_disp_draw_buf_init(&draw_buf, buf, NULL, 320 * 10);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = 320;
    disp_drv.ver_res = 240;
    disp_drv.flush_cb = disp_flush_cb;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = touch_read_cb;
    lv_indev_drv_register(&indev_drv);

    ledcAttach(TFT_BL, TFT_BL_PWM_HZ, 8); // GPIO 21 -> PWM 8-bit (0-255)
    // Đặt độ sáng (Giá trị từ 0 đến 255)
    // 255 = Sáng tối đa | 100 = Sáng vừa (tiết kiệm pin) | 20 = Tối mờ | 0 = Tắt hẳn đèn nền
    {   // Độ sáng + tự chỉnh đã lưu (NVS); chưa có thì dùng mặc định
        Storage p;
        if (p.begin(DISP_NVS_NS, true)) {
            brightnessPct = constrain(p.getInt("bri", brightnessPct), 10, 100);
            s_autoBright = p.getBool("auto", s_autoBright);
            p.end();
        }
    }
    setBrightness(brightnessPct, false);

    // Cảm biến ánh sáng LDR: đọc ngầm bằng esp_timer, tự điều chỉnh độ sáng
#if LDR_ENABLE
    pinMode(LDR_PIN, INPUT);
    analogSetPinAttenuation(LDR_PIN, ADC_11db);
    (void)analogRead(LDR_PIN);              // khởi tạo chân ADC ngay trên task này, trước khi timer (task khác) đọc
    esp_timer_create_args_t ta = {};
    ta.callback = ldrTimerCb;
    ta.dispatch_method = ESP_TIMER_TASK;
    ta.name = "ldr";
    ta.skip_unhandled_events = true;
    if (esp_timer_create(&ta, &s_ldrTimer) == ESP_OK) esp_timer_start_periodic(s_ldrTimer, LDR_PERIOD_US);
    else Serial.println("[DisplayDevice] Không tạo được timer LDR (độ sáng giữ nguyên)");
#endif

    Serial.println("[DisplayDevice] Graphics pipeline online.");
}

// ---- Độ sáng / đảo màu (dùng cho ConfigScreen) ----
void DisplayDevice::setBrightness(int percent, bool persist) {
    brightnessPct = constrain(percent, 10, 100);          // mức tối đa người dùng đặt; hệ số LDR nhân thêm ở applyDuty()
    applyDuty();
    if (persist) { s_pendBri = brightnessPct; dispScheduleSave(); }
}

void DisplayDevice::setAutoBrightness(bool on, bool persist) {
    s_autoBright = on;
    applyDuty();
    if (persist) { s_pendAuto = on ? 1 : 0; dispScheduleSave(); }
}

bool DisplayDevice::autoBrightness() const {
    return s_autoBright;
}

void DisplayDevice::setInverted(bool inv) {
    isInverted = inv;
    tft.invertDisplay(isInverted);
}

void DisplayDevice::invertDisplay() {
    setInverted(!isInverted);
}