#pragma once
#include "FgPlatform.h"
#include "BaseScreen.h"
#include "AIConfigEditor.h"

class ConfigScreen : public BaseScreen {
public:
    ConfigScreen();
    ~ConfigScreen() override;

    bool showStatusBar() const override { return false; }

    void build(lv_obj_t *parent = nullptr) override;
    void tick() override;
    void destroy() override;

private:
    bool need_scan = true;
    bool was_connecting = false;
    uint32_t last_status_ms = 0;
    uint32_t clr_arm_ms = 0;
    int sel_idx = -1;

    // Giao diện trang WiFi
    lv_obj_t *back_btn   = nullptr;
    lv_obj_t *scan_btn   = nullptr;
    lv_obj_t *scan_lbl   = nullptr;
    lv_obj_t *status_lbl = nullptr;
    lv_obj_t *list       = nullptr;
    lv_obj_t *slider_bl  = nullptr;
    lv_obj_t *clr_btn    = nullptr;
    lv_obj_t *clr_lbl    = nullptr;
    lv_obj_t *wifi_btn = nullptr;
    lv_obj_t *wifi_lbl = nullptr;

    // Bảng mật khẩu / quên WiFi
    lv_obj_t *pw_panel = nullptr;
    lv_obj_t *pw_ta    = nullptr;
    lv_obj_t *kb       = nullptr;

    // Giao diện trang AI
    enum Page { PAGE_WIFI, PAGE_AI };
    Page page = PAGE_WIFI;
    int ai_tab = 0;
    AIConfigEditor ai;
    lv_obj_t *mode_btn  = nullptr;
    lv_obj_t *mode_lbl  = nullptr;
    lv_obj_t *title_lbl = nullptr;
    lv_obj_t *bl_lbl    = nullptr;
    lv_obj_t *ai_page   = nullptr;
    lv_obj_t *ai_rows   = nullptr;
    lv_obj_t *ai_tab_btn[2] = {nullptr, nullptr};
    lv_obj_t *ai_status = nullptr;
    lv_obj_t *ai_val[AIConfigEditor::FIELD_COUNT] = {nullptr};
    bool ai_cell[AIConfigEditor::FIELD_COUNT] = {false};

    lv_obj_t *ed_panel = nullptr;
    lv_obj_t *ed_ta    = nullptr;
    lv_obj_t *ed_kb    = nullptr;
    int ed_field       = -1;
    int pending_edit   = -1;
    int pending_delay  = 0;

    void showPage(Page p);
    void buildAiPage();
    void buildAiRows();
    void switchAiTab(int t);
    void destroyAiPage();
    void refreshAiRows();
    void setAiStatus(const char *txt, uint32_t color);
    void setAiError(const char *prefix, const String &err);
    void openEditor(int field);
    void closeEditor(bool rebuild = true);
    void requestEditor(int field);
    void createAiRows();
    void commitEditor();
    void aiAction(int id);

    static void mode_btn_cb(lv_event_t *e);
    static void ai_tab_cb(lv_event_t *e);
    static void ai_row_cb(lv_event_t *e);
    static void ai_btn_cb(lv_event_t *e);
    static void ed_kb_cb(lv_event_t *e);
    static void ed_ok_cb(lv_event_t *e);
    static void ed_cancel_cb(lv_event_t *e);
    static void inv_btn_cb(lv_event_t *e);

    void fillList(const char *message);
    void openPasswordPanel(int idx);
    void closePasswordPanel();
    void doConnectFromPanel();
    void doForgetFromPanel();
    void setStatus(const char *txt, uint32_t color);
    void refreshStatus();
    void refreshWifiToggle();

    static void back_btn_cb(lv_event_t *e);
    static void scan_btn_cb(lv_event_t *e);
    static void item_cb(lv_event_t *e);
    static void slider_cb(lv_event_t *e);
    static void clr_btn_cb(lv_event_t *e);
    static void kb_cb(lv_event_t *e);
    static void connect_btn_cb(lv_event_t *e);
    static void forget_btn_cb(lv_event_t *e);
    static void cancel_btn_cb(lv_event_t *e);
    static void eye_btn_cb(lv_event_t *e);
    static void wifi_btn_cb(lv_event_t *e);
};