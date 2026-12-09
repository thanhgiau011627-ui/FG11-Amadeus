#ifndef VOLUME_SCREEN_H
#define VOLUME_SCREEN_H

#include "BaseScreen.h"
#include "SteinsGateVolumeQuestions.h"

class VolumeScreen : public BaseScreen {
private:
    enum class Step : uint8_t {
        PICK_QUESTION = 0,
        ANSWER_OPTIONS,
        CORRECT_CONFIG,
        SHOW_RESULT
    };

    lv_obj_t *back_btn       = nullptr;
    lv_obj_t *header_lbl     = nullptr;
    lv_obj_t *body_cont      = nullptr;

    // Widget tạm ở nhánh Đúng (reset mỗi khi clearBody)
    lv_obj_t *formula_dd     = nullptr;
    lv_obj_t *v0_slider      = nullptr;
    lv_obj_t *v0_val_lbl     = nullptr;

    Step      currentStep    = Step::PICK_QUESTION;
    uint8_t   currentQIdx    = 0;
    bool      usedQ[10]      = {false};
    uint8_t   usedCount      = 0;

    // Trạng thái tích phân Vn cho nhánh Sai & kết quả V
    uint8_t   wrongCount     = 0;
    float     accumVn        = 0.0f;
    uint8_t   currentV       = 0;
    bool      lastWasCorrect = false;
    SteinsGateVolume::MathFormulaId lastFormula = SteinsGateVolume::MathFormulaId::F1_EXP_SIN_PHASE;

    void clearBody();
    void updateCorrectPreview();
    void renderCurrentStep();
    void renderQuestionList();
    void renderOptions();
    void renderCorrectConfig();
    void renderResult();

    static void back_btn_cb(lv_event_t *e);
    static void question_btn_cb(lv_event_t *e);
    static void option_btn_cb(lv_event_t *e);
    static void dropdown_event_cb(lv_event_t *e);
    static void slider_changed_cb(lv_event_t *e);
    static void calc_correct_cb(lv_event_t *e);
    static void agree_btn_cb(lv_event_t *e);
    static void other_q_btn_cb(lv_event_t *e);

public:
    VolumeScreen();
    ~VolumeScreen();

    bool showStatusBar() const override { return SI_NONE; }

    void build(lv_obj_t *parent) override;
    void destroy() override;
    void tick() override;
};

#endif