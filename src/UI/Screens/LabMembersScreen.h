#ifndef LAB_MEMBERS_SCREEN_H
#define LAB_MEMBERS_SCREEN_H

#include "BaseScreen.h"
#include "LabMembers.h"

class LabMembersScreen : public BaseScreen {
public:
    bool showStatusBar() const override { return false; }
    explicit LabMembersScreen(size_t startIdx = 3);   // mặc định mở ở Mem 004 (Kurisu)
    ~LabMembersScreen() override;

    void build(lv_obj_t *parent = nullptr) override;
    void tick() override;
    void destroy() override;

    void showMember(size_t index);
    void focusFromContext(const char *text);

private:
    size_t current_idx = 3;

    lv_obj_t *avatar_img = nullptr;
    lv_obj_t *top_bar   = nullptr;
    lv_obj_t *top_lbl   = nullptr;
    lv_obj_t *idx_lbl   = nullptr;

    lv_obj_t *hdr_box   = nullptr;
    lv_obj_t *hdr_lbl   = nullptr;

    lv_obj_t *card_box  = nullptr;
    lv_obj_t *code_box  = nullptr;
    lv_obj_t *code_lbl  = nullptr;
    lv_obj_t *role_lbl  = nullptr;
    lv_obj_t *wl_lbl    = nullptr;
    lv_obj_t *quote_lbl = nullptr;

    lv_obj_t *prev_btn  = nullptr;
    lv_obj_t *next_btn  = nullptr;
    lv_obj_t *dots[fg11::LAB_MEMBER_COUNT] = {nullptr};

    void renderCurrent();

    static void prev_btn_cb(lv_event_t *e);
    static void next_btn_cb(lv_event_t *e);
    static void dot_btn_cb(lv_event_t *e);
};

#endif