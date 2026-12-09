#ifndef STEINS_GATE_SCREEN_H
#define STEINS_GATE_SCREEN_H

#include "BaseScreen.h"
#include <lvgl.h>

class SteinsGateScreen : public BaseScreen {
private:
    lv_obj_t   *content_box = nullptr;
    lv_obj_t   *index_lbl   = nullptr;
    lv_obj_t   *div_lbl     = nullptr;
    lv_obj_t   *title_lbl   = nullptr;
    lv_obj_t   *desc_lbl    = nullptr;

    lv_obj_t   *prev_btn    = nullptr;
    lv_obj_t   *next_btn    = nullptr;
    lv_obj_t   *sos_btn     = nullptr;

    lv_timer_t *auto_timer  = nullptr;

    void updateUI();
    void stopAutoTimer();

    static void prev_btn_cb(lv_event_t *e);
    static void next_btn_cb(lv_event_t *e);
    static void sos_btn_cb(lv_event_t *e);
    static void auto_timer_cb(lv_timer_t *t);

public:
    SteinsGateScreen();
    ~SteinsGateScreen();
    
    uint8_t gestureMask() const override { return GM_NONE; }

    void build(lv_obj_t *parent) override;
    void destroy() override;
    void tick() override;
};

#endif