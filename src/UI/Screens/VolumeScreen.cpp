#include "VolumeScreen.h"
#include "UIManager.h"
#include "SteinsGateVolumeMath.h"
#include "AudioDevice.h"
#include <cstdio>

#if defined(LV_FONT_MONTSERRAT_10) && LV_FONT_MONTSERRAT_10
  #define VOL_FONT (&lv_font_montserrat_10)
#else
  #define VOL_FONT (LV_FONT_DEFAULT)
#endif

static lv_style_t stVBtn, stVBtnDis, stVBtnOk, stVBox;
static bool stVReady = false;

static void initVolumeStyles() {
    if (stVReady) return;
    stVReady = true;

    lv_style_init(&stVBtn);
    lv_style_set_bg_color(&stVBtn, lv_color_hex(0x0B101D));
    lv_style_set_border_color(&stVBtn, lv_color_hex(0x00CCAA));
    lv_style_set_border_width(&stVBtn, 1);
    lv_style_set_radius(&stVBtn, 4);
    lv_style_set_pad_hor(&stVBtn, 5);
    lv_style_set_pad_ver(&stVBtn, 3);

    lv_style_init(&stVBtnDis);
    lv_style_set_bg_color(&stVBtnDis, lv_color_hex(0x0A0D14));
    lv_style_set_border_color(&stVBtnDis, lv_color_hex(0x2A3646));
    lv_style_set_border_width(&stVBtnDis, 1);
    lv_style_set_radius(&stVBtnDis, 4);
    lv_style_set_pad_hor(&stVBtnDis, 5);
    lv_style_set_pad_ver(&stVBtnDis, 3);

    lv_style_init(&stVBtnOk);
    lv_style_set_bg_color(&stVBtnOk, lv_color_hex(0x005544));
    lv_style_set_border_color(&stVBtnOk, lv_color_hex(0x00FF88));
    lv_style_set_border_width(&stVBtnOk, 1);
    lv_style_set_radius(&stVBtnOk, 4);

    lv_style_init(&stVBox);
    lv_style_set_bg_color(&stVBox, lv_color_hex(0x060912));
    lv_style_set_border_color(&stVBox, lv_color_hex(0xFF8C1A));
    lv_style_set_border_width(&stVBox, 1);
    lv_style_set_radius(&stVBox, 4);
}

namespace {

float integrateFormula01(SteinsGateVolume::MathFormulaId formula, float v0) {
    constexpr int N = 20;
    constexpr float h = 1.0f / N;

    float sum = SteinsGateVolume::evalFormulaById(formula, v0, 0.0f)
              + SteinsGateVolume::evalFormulaById(formula, v0, 1.0f);

    for (int i = 1; i < N; ++i) {
        float s = i * h;
        float w = (i % 2 == 1) ? 4.0f : 2.0f;
        sum += w * SteinsGateVolume::evalFormulaById(formula, v0, s);
    }
    return sum * (h / 3.0f);
}

void applyDropdownFont(lv_obj_t *dd) {
    if (!dd) return;
    lv_obj_set_style_text_font(dd, VOL_FONT, 0);
    if (lv_obj_t *list = lv_dropdown_get_list(dd)) {
        lv_obj_set_style_text_font(list, VOL_FONT, 0);
    }
}

} // namespace

VolumeScreen::VolumeScreen() {}

VolumeScreen::~VolumeScreen() {
    destroy();
}

void VolumeScreen::clearBody() {
    formula_dd = nullptr;
    v0_slider  = nullptr;
    v0_val_lbl = nullptr;
    if (body_cont) {
        lv_obj_clean(body_cont);
    }
}

void VolumeScreen::destroy() {
    formula_dd = nullptr;
    v0_slider  = nullptr;
    v0_val_lbl = nullptr;
    body_cont  = nullptr;
    header_lbl = nullptr;
    back_btn   = nullptr;
    BaseScreen::destroy();
}

void VolumeScreen::updateCorrectPreview() {
    if (!formula_dd || !v0_slider || !v0_val_lbl) return;

    uint16_t sel = lv_dropdown_get_selected(formula_dd);
    if (sel >= static_cast<uint16_t>(SteinsGateVolume::MathFormulaId::COUNT)) sel = 0;

    auto formula = static_cast<SteinsGateVolume::MathFormulaId>(sel);
    int32_t v0Int = lv_slider_get_value(v0_slider);
    float raw = SteinsGateVolume::evalFormulaById(formula, static_cast<float>(v0Int), 0.0f);
    uint8_t previewV = SteinsGateVolume::normalizeToVolume(raw);

    char buf[40];
    snprintf(buf, sizeof(buf), "v0: %ld\nV : %u%%", (long)v0Int, (unsigned)previewV);
    lv_label_set_text(v0_val_lbl, buf);
}

void VolumeScreen::back_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    VolumeScreen *s = static_cast<VolumeScreen *>(lv_event_get_user_data(e));
    if (!s) return;

    if (s->currentStep == Step::ANSWER_OPTIONS) {
        s->currentStep = Step::PICK_QUESTION;
        s->renderCurrentStep();
        return;
    }
    UIManager::getInstance().goBack();
}

void VolumeScreen::question_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    VolumeScreen *s = static_cast<VolumeScreen *>(lv_event_get_user_data(e));
    if (!s) return;

    lv_obj_t *btn = lv_event_get_target(e);
    uint8_t qIdx = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    if (qIdx >= 10 || s->usedQ[qIdx]) return;

    s->currentQIdx = qIdx;
    s->currentStep = Step::ANSWER_OPTIONS;
    s->renderCurrentStep();
}

void VolumeScreen::option_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    VolumeScreen *s = static_cast<VolumeScreen *>(lv_event_get_user_data(e));
    if (!s) return;

    lv_obj_t *btn = lv_event_get_target(e);
    uint8_t optIdx = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));

    SteinsGateVolume::AnswerEvalResult res =
        SteinsGateVolume::evaluateAnswer(s->currentQIdx, optIdx);
    if (!res.valid) return;

    if (!s->usedQ[s->currentQIdx]) {
        s->usedQ[s->currentQIdx] = true;
        s->usedCount++;
    }

    s->lastWasCorrect = res.isCorrect;

    if (res.isCorrect) {
        s->currentStep = Step::CORRECT_CONFIG;
        s->renderCurrentStep();
    } else {
        s->lastFormula = res.questionFormula;
        s->wrongCount++;

        if (s->wrongCount == 1) {
            s->accumVn = SteinsGateVolume::evalFormulaById(res.questionFormula, res.v0, 1.0f);
        } else {
            s->accumVn += integrateFormula01(res.questionFormula, res.v0);
        }

        s->currentV = SteinsGateVolume::normalizeToVolume(s->accumVn);
        s->currentStep = Step::SHOW_RESULT;
        s->renderCurrentStep();
    }
}

void VolumeScreen::dropdown_event_cb(lv_event_t *e) {
    VolumeScreen *s = static_cast<VolumeScreen *>(lv_event_get_user_data(e));
    if (!s) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY) {
        applyDropdownFont(s->formula_dd);
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        s->updateCorrectPreview();
    }
}

void VolumeScreen::slider_changed_cb(lv_event_t *e) {
    VolumeScreen *s = static_cast<VolumeScreen *>(lv_event_get_user_data(e));
    if (!s) return;
    static uint32_t lastPreviewMs = 0;
    uint32_t now = millis();
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED && (now - lastPreviewMs < 50)) return;
    lastPreviewMs = now;
    s->updateCorrectPreview();
}

void VolumeScreen::calc_correct_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    VolumeScreen *s = static_cast<VolumeScreen *>(lv_event_get_user_data(e));
    if (!s || !s->formula_dd || !s->v0_slider) return;

    uint16_t sel = lv_dropdown_get_selected(s->formula_dd);
    if (sel >= static_cast<uint16_t>(SteinsGateVolume::MathFormulaId::COUNT)) sel = 0;

    s->lastFormula = static_cast<SteinsGateVolume::MathFormulaId>(sel);
    float v0 = static_cast<float>(lv_slider_get_value(s->v0_slider));

    float raw = SteinsGateVolume::evalFormulaById(s->lastFormula, v0, 0.0f);
    s->currentV = SteinsGateVolume::normalizeToVolume(raw);
    s->currentStep = Step::SHOW_RESULT;
    s->renderCurrentStep();
}

void VolumeScreen::agree_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    VolumeScreen *s = static_cast<VolumeScreen *>(lv_event_get_user_data(e));
    if (!s) return;

    AudioDevice::getInstance().setVolume(s->currentV);
    UIManager::getInstance().goBack();
}

void VolumeScreen::other_q_btn_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    VolumeScreen *s = static_cast<VolumeScreen *>(lv_event_get_user_data(e));
    if (!s || s->usedCount >= 10) return;

    s->currentStep = Step::PICK_QUESTION;
    s->renderCurrentStep();
}

void VolumeScreen::renderCurrentStep() {
    clearBody();
    switch (currentStep) {
        case Step::PICK_QUESTION:  renderQuestionList();  break;
        case Step::ANSWER_OPTIONS: renderOptions();       break;
        case Step::CORRECT_CONFIG: renderCorrectConfig(); break;
        case Step::SHOW_RESULT:    renderResult();        break;
    }
}

// Lưới 2x5 (10 câu hỏi vừa khít 1 màn hình, KHÔNG cần cuộn!)
void VolumeScreen::renderQuestionList() {
    if (header_lbl) lv_label_set_text(header_lbl, "// SELECT QUESTION");

    for (uint8_t i = 0; i < 10; ++i) {
        uint8_t col = i % 2;
        uint8_t row = i / 2;
        lv_obj_t *btn = lv_btn_create(body_cont);
        lv_obj_set_pos(btn, col ? 158 : 0, row * 41);
        lv_obj_set_size(btn, 152, 39);
        lv_obj_add_style(btn, usedQ[i] ? &stVBtnDis : &stVBtn, 0);
        lv_obj_set_user_data(btn, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
        lv_obj_add_event_cb(btn, question_btn_cb, LV_EVENT_CLICKED, this);
        if (usedQ[i]) lv_obj_add_state(btn, LV_STATE_DISABLED);

        lv_obj_t *lbl = lv_label_create(btn);
        lv_obj_set_width(lbl, 140);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl, VOL_FONT, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(usedQ[i] ? 0x556677 : 0x55FFDD), 0);

        char buf[96];
        snprintf(buf, sizeof(buf), "%sQ%u: %s",
                 usedQ[i] ? "[x] " : "",
                 SteinsGateVolume::QUESTIONS[i].id,
                 SteinsGateVolume::QUESTIONS[i].question);
        lv_label_set_text(lbl, buf);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);
    }
}

// Câu hỏi + 4 đáp án vừa khít 1 màn hình, không cuộn
void VolumeScreen::renderOptions() {
    const SteinsGateVolume::VolumeQuestion &q = SteinsGateVolume::QUESTIONS[currentQIdx];

    if (header_lbl) {
        char hbuf[28];
        snprintf(hbuf, sizeof(hbuf), "// QUESTION %u / 10", q.id);
        lv_label_set_text(header_lbl, hbuf);
    }

    lv_obj_t *qbox = lv_obj_create(body_cont);
    lv_obj_set_pos(qbox, 0, 0);
    lv_obj_set_size(qbox, 310, 42);
    lv_obj_add_style(qbox, &stVBox, 0);
    lv_obj_set_style_pad_all(qbox, 4, 0);
    lv_obj_clear_flag(qbox, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *q_lbl = lv_label_create(qbox);
    lv_obj_set_width(q_lbl, 300);
    lv_label_set_long_mode(q_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(q_lbl, VOL_FONT, 0);
    lv_obj_set_style_text_color(q_lbl, lv_color_hex(0xFFCC66), 0);
    lv_obj_set_style_text_align(q_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(q_lbl, q.question);
    lv_obj_center(q_lbl);

    for (uint8_t i = 0; i < 4; ++i) {
        lv_obj_t *btn = lv_btn_create(body_cont);
        lv_obj_set_pos(btn, 0, 46 + i * 31);
        lv_obj_set_size(btn, 310, 27);
        lv_obj_add_style(btn, &stVBtn, 0);
        lv_obj_set_user_data(btn, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
        lv_obj_add_event_cb(btn, option_btn_cb, LV_EVENT_CLICKED, this);

        lv_obj_t *lbl = lv_label_create(btn);
        lv_obj_set_width(lbl, 296);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lbl, VOL_FONT, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0x9BE7FF), 0);
        lv_label_set_text(lbl, q.options[i].text);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);
    }
}

void VolumeScreen::renderCorrectConfig() {
    if (header_lbl) lv_label_set_text(header_lbl, "// CORRECT: PICK f(v0, 0)");

    formula_dd = lv_dropdown_create(body_cont);
    lv_obj_set_pos(formula_dd, 4, 8);
    lv_obj_set_size(formula_dd, 302, 32);

    char opts[360] = {0};
    size_t pos = 0;
    for (uint8_t i = 0; i < 10; ++i) {
        const char *fn = SteinsGateVolume::formulaName(static_cast<SteinsGateVolume::MathFormulaId>(i));
        int n = snprintf(opts + pos, sizeof(opts) - pos, "%s%s", fn, (i < 9) ? "\n" : "");
        if (n > 0) pos += static_cast<size_t>(n);
        if (pos >= sizeof(opts)) break;
    }
    lv_dropdown_set_options(formula_dd, opts);
    applyDropdownFont(formula_dd);
    lv_obj_add_event_cb(formula_dd, dropdown_event_cb, LV_EVENT_ALL, this);

    v0_slider = lv_slider_create(body_cont);
    lv_obj_set_pos(v0_slider, 8, 66);
    lv_obj_set_size(v0_slider, 200, 10);
    lv_slider_set_range(v0_slider, 0, 100);
    lv_slider_set_value(v0_slider, 50, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(v0_slider, lv_color_hex(0x161D2E), LV_PART_MAIN);
    lv_obj_set_style_bg_color(v0_slider, lv_color_hex(0xFF8C1A), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(v0_slider, lv_color_hex(0x55FFDD), LV_PART_KNOB);
    lv_obj_add_event_cb(v0_slider, slider_changed_cb, LV_EVENT_VALUE_CHANGED, this);

    v0_val_lbl = lv_label_create(body_cont);
    lv_obj_set_pos(v0_val_lbl, 218, 56);
    lv_obj_set_size(v0_val_lbl, 88, 30);
    lv_obj_set_style_text_font(v0_val_lbl, VOL_FONT, 0);
    lv_obj_set_style_text_color(v0_val_lbl, lv_color_hex(0xFFAA00), 0);
    lv_obj_set_style_text_align(v0_val_lbl, LV_TEXT_ALIGN_RIGHT, 0);

    lv_obj_t *calc_btn = lv_btn_create(body_cont);
    lv_obj_set_pos(calc_btn, 90, 114);
    lv_obj_set_size(calc_btn, 130, 32);
    lv_obj_add_style(calc_btn, &stVBtnOk, 0);
    lv_obj_add_event_cb(calc_btn, calc_correct_cb, LV_EVENT_CLICKED, this);

    lv_obj_t *cl = lv_label_create(calc_btn);
    lv_obj_set_style_text_font(cl, VOL_FONT, 0);
    lv_label_set_text(cl, "CALCULATE");
    lv_obj_center(cl);

    updateCorrectPreview();
}

void VolumeScreen::renderResult() {
    if (header_lbl) lv_label_set_text(header_lbl, "// VOLUME RESULT");

    lv_obj_t *rbox = lv_obj_create(body_cont);
    lv_obj_set_pos(rbox, 4, 6);
    lv_obj_set_size(rbox, 302, 88);
    lv_obj_add_style(rbox, &stVBox, 0);
    lv_obj_set_style_border_color(rbox, lv_color_hex(lastWasCorrect ? 0x00FF88 : 0xFF3366), 0);
    lv_obj_clear_flag(rbox, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *status_lbl = lv_label_create(rbox);
    lv_obj_set_pos(status_lbl, 6, 8);
    lv_obj_set_width(status_lbl, 286);
    lv_label_set_long_mode(status_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(status_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(status_lbl, VOL_FONT, 0);
    lv_obj_set_style_text_color(status_lbl, lv_color_hex(lastWasCorrect ? 0x00FF88 : 0xFF5577), 0);

    char sbuf[112];
    if (lastWasCorrect) {
        snprintf(sbuf, sizeof(sbuf), "CORRECT! (%s)", SteinsGateVolume::formulaName(lastFormula));
    } else if (wrongCount == 1) {
        snprintf(sbuf, sizeof(sbuf), "WRONG! f(v0,1)=%.2f\n(%s)",
                 (double)accumVn, SteinsGateVolume::formulaName(lastFormula));
    } else {
        snprintf(sbuf, sizeof(sbuf), "WRONG x%u! Vn=%.2f\n(%s)",
                 wrongCount, (double)accumVn, SteinsGateVolume::formulaName(lastFormula));
    }
    lv_label_set_text(status_lbl, sbuf);

    lv_obj_t *v_lbl = lv_label_create(rbox);
    lv_obj_set_style_text_color(v_lbl, lv_color_hex(0xFFAA00), 0);
    lv_obj_set_style_text_font(v_lbl, LV_FONT_DEFAULT, 0);
    char vbuf[24];
    snprintf(vbuf, sizeof(vbuf), "V = %u%%", (unsigned)currentV);
    lv_label_set_text(v_lbl, vbuf);
    lv_obj_align(v_lbl, LV_ALIGN_BOTTOM_MID, 0, -8);

    bool canRetry = (usedCount < 10);
    lv_obj_t *ok_btn = lv_btn_create(body_cont);
    lv_obj_set_pos(ok_btn, canRetry ? 24 : 94, 112);
    lv_obj_set_size(ok_btn, 122, 34);
    lv_obj_add_style(ok_btn, &stVBtnOk, 0);
    lv_obj_add_event_cb(ok_btn, agree_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *ol = lv_label_create(ok_btn);
    lv_obj_set_style_text_font(ol, VOL_FONT, 0);
    lv_label_set_text(ol, "ACCEPT");
    lv_obj_center(ol);

    if (canRetry) {
        lv_obj_t *retry_btn = lv_btn_create(body_cont);
        lv_obj_set_pos(retry_btn, 164, 112);
        lv_obj_set_size(retry_btn, 122, 34);
        lv_obj_add_style(retry_btn, &stVBtn, 0);
        lv_obj_add_event_cb(retry_btn, other_q_btn_cb, LV_EVENT_CLICKED, this);
        lv_obj_t *rl = lv_label_create(retry_btn);
        lv_obj_set_style_text_font(rl, VOL_FONT, 0);
        lv_label_set_text(rl, "OTHER Q");
        lv_obj_center(rl);
    }
}

void VolumeScreen::build(lv_obj_t *parent) {
    initVolumeStyles();

    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // Thanh tiêu đề trên cùng (y=2..30)
    back_btn = lv_btn_create(screen_obj);
    lv_obj_set_pos(back_btn, 5, 2);
    lv_obj_set_size(back_btn, 36, 24);
    lv_obj_add_style(back_btn, &stVBtn, 0);
    lv_obj_add_event_cb(back_btn, back_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *bl = lv_label_create(back_btn);
    lv_label_set_text(bl, "<");
    lv_obj_center(bl);

    header_lbl = lv_label_create(screen_obj);
    lv_obj_set_style_text_font(header_lbl, VOL_FONT, 0);
    lv_obj_set_style_text_color(header_lbl, lv_color_hex(0xFF9922), 0);
    lv_label_set_text(header_lbl, "// VOLUME");
    lv_obj_set_pos(header_lbl, 48, 8);

    // Vùng nội dung cố định (310x168 tại y=30..198) -> chừa trống gọn đáy dưới!
    body_cont = lv_obj_create(screen_obj);
    lv_obj_remove_style_all(body_cont);
    lv_obj_set_pos(body_cont, 5, 30);
    lv_obj_set_size(body_cont, 310, 206);
    lv_obj_clear_flag(body_cont, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    currentStep = Step::PICK_QUESTION;
    renderCurrentStep();
}

void VolumeScreen::tick() {
    if (!screen_obj) return;
}