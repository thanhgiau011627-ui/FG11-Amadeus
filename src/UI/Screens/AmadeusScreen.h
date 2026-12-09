#ifndef AMADEUS_SCREEN_H
#define AMADEUS_SCREEN_H

#include "BaseScreen.h"
#include "AmadeusText.h"
#include "TerminalWidget.h"

class AmadeusManager;

// Màn hình Amadeus Live: giao diện HUD Anime / Steins;Gate Terminal.
// Toàn bộ xử lý WS/mic/nói chen nằm trong AmadeusAI/AmadeusManager; màn hình chỉ start()/stop() và đọc trạng thái.
class AmadeusScreen : public BaseScreen {
public:
    AmadeusScreen();
    ~AmadeusScreen() override;

    bool showStatusBar() const override { return 0; }
    bool doubleTapClock() const override { return true; }

    void build(lv_obj_t *parent = nullptr) override;
    void tick() override;
    void destroy() override;

    // Biểu cảm tức thời (gọi từ chỗ khác, vd. khi AI vừa nói đùa xong); xử lý ở lần tick kế tiếp, màn hình khác thì bỏ qua
    static void playWink();       // nháy một mắt (~0,75 s)
    static void playSurprise();   // ngạc nhiên: mắt mở tròn + miệng o (~1,1 s)

private:
    enum Mode { MODE_LISTEN, MODE_TALK };
    static constexpr int WAVE_PTS = 24;

    lv_obj_t *avatar_box = nullptr;
    lv_obj_t *img        = nullptr;   // khối chứa 3 lớp avatar
    lv_obj_t *img_base   = nullptr;   // nền tĩnh
    lv_obj_t *img_eye    = nullptr;   // mảnh mắt (hoạt hình)
    lv_obj_t *img_mouth  = nullptr;   // mảnh miệng (theo mức tiếng)
    lv_obj_t *cam_lbl    = nullptr;
    lv_obj_t *mood_lbl   = nullptr;
    lv_obj_t *status_box = nullptr;
    lv_obj_t *status_lbl = nullptr;
    lv_obj_t *info_box   = nullptr;
    lv_obj_t *info_lbl   = nullptr;
    lv_obj_t *term_box   = nullptr;
    lv_obj_t *caption_lbl = nullptr;
    lv_obj_t *voice_box = nullptr;
    lv_obj_t *wave_line = nullptr;
    lv_obj_t *wave_sub  = nullptr;
    lv_timer_t *anim_timer = nullptr;
    lv_point_t wave_pts[WAVE_PTS] = {};
    lv_point_t sub_pts[WAVE_PTS]  = {};
    

    Mode mode = MODE_LISTEN;
    uint8_t frame_idx = 0;
    uint8_t mouth_lvl = 0;      // độ mở miệng hiện tại 0..AMADEUS_MOUTH_LEVELS-1
    uint32_t mouth_ms = 0;      // lúc đổi mức miệng gần nhất
    int8_t shown_state = -1;
    int8_t mood = 0;            // bộ khung đang dùng (AMADEUS_MOOD_*)
    uint32_t   last_bar_ms  = 0;
    uint32_t   last_bar_col = 0;
    uint8_t    wave_phase   = 0;
    bool     bootShown    = true;

    TerminalWidget    connTerm;   // terminal chạy dòng lệnh khi CONNECTING (widget dùng chung với HOME)
    CaptionTypewriter capType;    // phụ đề AI gõ từng chữ

    void updateConnectTerminal(bool connecting);
    void updateCaption(AmadeusManager &mgr);
    bool handleScreenSwitch(AmadeusManager &mgr);   // true nếu đã yêu cầu chuyển màn (không đụng `this` nữa)
    void setMode(Mode m);
    void startEvent(uint8_t kind);
    void applyStatus(int state);
    void updateMoodBadge();
    void updateMouth(int state);
    void updateOscilloscope(int state);
    void bootView(bool on, lv_obj_t *box, lv_obj_t *img, lv_obj_t *voice, lv_obj_t *label, lv_obj_t *badge);

    static void anim_timer_cb(lv_timer_t *t);
    static void gesture_cb(lv_event_t *e);
};

#endif