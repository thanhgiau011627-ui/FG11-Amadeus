#ifndef HOME_SCREEN_H
#define HOME_SCREEN_H

#include "BaseScreen.h"

class HomeScreen : public BaseScreen {
public:
    HomeScreen();
    ~HomeScreen() override;

    bool showStatusBar() const override { return false; }
    uint8_t gestureMask() const override { return GM_NONE; }
    bool doubleTapClock() const override { return true; }

    void build(lv_obj_t *parent = nullptr) override;
    void tick() override;
    void destroy() override;

private:
    lv_obj_t *clock_lbl = nullptr;
    lv_obj_t *date_lbl  = nullptr;
    lv_obj_t *meta_lbl  = nullptr;

    int last_sec = -1;

    static void tile_click_cb(lv_event_t *e);
};

#endif