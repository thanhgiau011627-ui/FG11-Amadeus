#ifndef SMART_HOME_SCREEN_H
#define SMART_HOME_SCREEN_H

#include "BaseScreen.h"

class SmartHomeScreen : public BaseScreen {
public:
    bool showStatusBar() const override { return false; }
    SmartHomeScreen();
    ~SmartHomeScreen() override;

    void build(lv_obj_t *parent = nullptr) override;
    void tick() override;
    void destroy() override;

private:
    lv_obj_t *conn_lbl     = nullptr;
    lv_obj_t *relay_btn[4] = {nullptr};
    lv_obj_t *relay_st[4]  = {nullptr};
    lv_obj_t *fx_btn       = nullptr;
    lv_obj_t *fx_lbl       = nullptr;

    uint8_t relayState[4] = {0, 0, 0, 0};
    uint8_t fxState       = 0;
    bool    stateDirty    = false;
    int8_t  lastConnUi    = -1;
    uint32_t lastTryMs    = 0;

    void refreshUi();
    void sendCmd(const char *cmd);

    static void back_cb(lv_event_t *e);
    static void relay_cb(lv_event_t *e);
    static void cmd_cb(lv_event_t *e);
};

#endif