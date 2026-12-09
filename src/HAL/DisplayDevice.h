#pragma once

#include "FgPlatform.h"
#include <TFT_eSPI.h>
#include "XPT2046Soft.h"   // cảm ứng bit-bang, không dùng SPI phần cứng
#include <lvgl.h>

class DisplayDevice {
private:
    TFT_eSPI tft;
    XPT2046Soft ts;

    // Buffer và các đối tượng cấu hình LVGL
    lv_disp_draw_buf_t draw_buf;
    lv_color_t *buf;
    
    DisplayDevice(); // Singleton Constructor

    // Các hàm callback tĩnh để LVGL gọi xuống phần cứng
    static void disp_flush_cb(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p);
    static void touch_read_cb(lv_indev_drv_t *indev_driver, lv_indev_data_t *data);

    bool isInverted = false;
    int brightnessPct = 50;

public:
    static DisplayDevice& getInstance() {
        static DisplayDevice instance;
        return instance;
    }

    void init();
    int  brightness() const { return brightnessPct; }
    void setBrightness(int percent, bool persist = true);
    void setAutoBrightness(bool on, bool persist = true);
    bool autoBrightness() const;
    void setInverted(bool inv);
    bool inverted() const { return isInverted; }
    void invertDisplay();
    TFT_eSPI& getTFT() { return tft; }
};