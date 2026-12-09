#include "AmadeusScreen.h"
#include "AmadeusFrames.h"
#include "Persona.h"      // vai đang dùng -> avatar (AvatarSet)
#include "UIManager.h"
#include "AmadeusManager.h"
#include "AITools.h"     // AMADEUS_SCREEN_LIST
#include "secrets.h"     // AMADEUS_SYSTEM_PROMPT + thông số hồ sơ HUD
#include "esp_random.h"  // esp_random() cho sóng dao động
#include "MoodEvents.h"

LV_FONT_DECLARE(vietnamese_font);

#define AMADEUS_HUD_FONT (&lv_font_montserrat_10)
#define AMADEUS_HUD_OPA  LV_OPA_20
#define AMADEUS_HUD_CLO  0x101d3b

#ifndef AMADEUS_SYSTEM_PROMPT
#define AMADEUS_SYSTEM_PROMPT "Awaiting neural link..."
#endif

// Chỉ số (từ 1) trong AMADEUS_SCREEN_LIST -> loại màn hình. Danh sách nằm ở AITools.h.
static bool screenFromReq(int req, AppScreenType &out) {
    int idx = 0;
#define X(n, e) { if (req == idx + 1) { out = AppScreenType::e; return true; } idx++; }
    AMADEUS_SCREEN_LIST(X)
#undef X
    return false;
}

// ============================================================================
// GIAO DIỆN AMADEUS TERMINAL HUD
// Màn hình chỉ VẼ: dữ liệu lấy từ AmadeusManager (trạng thái, mức âm, biểu cảm, phụ đề, yêu cầu chuyển màn).
// Logic chữ (gõ phụ đề, terminal CONNECTING) nằm trong AmadeusText.h.
// ============================================================================

static bool s_angry = false;   // đang ở biểu cảm angry: avatar_box chạy terminal nhưng nhãn mood_lbl vẫn hiện [ANGRY]
static bool s_offOnExit = false;
static bool s_talkMode = false;   // mode nói (chọn thông số chớp/liếc)
static int  s_expr = 0;        // biểu cảm (AI_MOOD_*) đang hiện: nhãn + sự kiện MoodEvents

AmadeusScreen::AmadeusScreen() {
    AmadeusManager &mgr = AmadeusManager::getInstance();
    capType.reset(mgr.captionSeq());
    mgr.start();   // start() cũng xóa yêu cầu chuyển màn còn sót
}

AmadeusScreen::~AmadeusScreen() {
    AmadeusManager::getInstance().stop();
    if (s_offOnExit) { s_offOnExit = false; MoodEvents::fireAngryExit(); }   // ai quan tâm (vd SmartHomeEx) tự đăng ký
    MoodEvents::fireExit(s_expr);
    destroy();
}

void AmadeusScreen::destroy() {
    if (anim_timer) {
        lv_timer_del(anim_timer);
        anim_timer = nullptr;
    }
    avatar_box = nullptr;
    img = nullptr;
    img_base = img_eye = img_mouth = nullptr;
    cam_lbl = nullptr;
    mood_lbl = nullptr;
    connTerm.destroy();
    status_box = nullptr;
    status_lbl = nullptr;
    info_box = nullptr;
    info_lbl = nullptr;
    term_box = nullptr;
    caption_lbl = nullptr;
    voice_box = nullptr;
    wave_line = nullptr;
    wave_sub  = nullptr;
    BaseScreen::destroy();
}

// Terminal CONNECTING: chạy nguyên chuỗi JSON setup (cùng gói gửi cho Gemini). Chữ nguồn nằm trong mảng tĩnh
// (không cấp phát lúc đang bắt tay TLS để khỏi làm vỡ heap). Logic gõ ở ConnectTerminal, ở đây chỉ gán lên nhãn.
#define CONNECT_TEXT_MAX 1024   // gói setup đã bỏ PROMPT (jsonToTerminalText thay bằng [PROMPT]) còn khoảng 0,8 KB; dài hơn thì cắt phần cuối, chỉ ảnh hưởng hiển thị
static char     setupText[CONNECT_TEXT_MAX];
static uint32_t setupVer = 0;
static bool     setupFilled = false;

static void fillSetupText() {
    AmadeusManager &mgr = AmadeusManager::getInstance();
    uint32_t ver = mgr.setupVersion();
    if (setupFilled && ver == setupVer) return;     // cấu hình đổi (cfg ...) thì nạp lại
    String js = mgr.setupJson();
    if (js.length() == 0) snprintf(setupText, sizeof(setupText), "Awaiting neural link...");
    else jsonToTerminalText(js.c_str(), setupText, sizeof(setupText));   // mặc định bỏ giá trị "text" (prompt)
    setupVer = ver;
    setupFilled = true;
}

void AmadeusScreen::updateConnectTerminal(bool connecting) {
    if (!connTerm.built()) return;
    if (connecting) fillSetupText();
    connTerm.setSource(setupText);
    connTerm.setActive(connecting);
    connTerm.tick(millis());
}

// Cắt đầu chữ (theo từ) cho vừa KHUNG nhãn: dòng cuối luôn chạy hết dòng, không bị cụt giữa chừng như khi chỉ giới hạn theo số ký tự.
// `view` là "> " hoặc "> ..." + nội dung; đo bằng đúng hàm LVGL dùng để ngắt dòng của nhãn.
static void fitCaption(char *view, lv_coord_t w, lv_coord_t h) {
    const lv_font_t *font = &vietnamese_font;
    lv_point_t sz;
    lv_txt_get_size(&sz, view, font, 0, 0, w, LV_TEXT_FLAG_NONE);
    if (sz.y <= h) return;
    char *p = view + (strncmp(view, "> ...", 5) == 0 ? 5 : 2);   // sau tiền tố "> ..." hoặc "> "
    static const char head[] = "> ...";
    for (int it = 0; it < 96 && *p; it++) {
        // bỏ từng TỪ ở đầu (tới khoảng trắng kế tiếp) cho tới khi vừa: dòng cuối được lấp đầy tối đa
        while (*p && *p != ' ') p++;
        while (*p == ' ') p++;
        // ghép "> ..." + phần còn lại (dịch vào chỗ cũ để khỏi cấp phát)
        size_t n = strlen(p);
        char *dst = view + 5;
        memmove(dst, p, n + 1);
        memcpy(view, head, 5);
        p = dst;
        lv_txt_get_size(&sz, view, font, 0, 0, w, LV_TEXT_FLAG_NONE);
        if (sz.y <= h) return;
    }
}

// Phụ đề AI hiện ngay từng đoạn chữ server gửi, gõ từng ký tự
void AmadeusScreen::updateCaption(AmadeusManager &mgr) {
    char buf[CAPTION_SRC_MAX];
    uint32_t seq = 0;
    if (mgr.readCaption(buf, sizeof(buf), &seq)) capType.feed(buf, seq);
    static char view[CAPTION_SRC_MAX + 16];
    if (capType.tick(millis(), view, sizeof(view)) && caption_lbl) {
        fitCaption(view, lv_obj_get_width(caption_lbl), lv_obj_get_height(caption_lbl));
        lv_label_set_text(caption_lbl, view);
    }
}

// AI yêu cầu chuyển màn: AmadeusManager quyết định THỜI ĐIỂM (chờ nói xong); ở đây chỉ thực hiện.
// Sau switchScreen() màn hình này đã bị xóa, KHÔNG được đụng vào `this` nữa.
bool AmadeusScreen::handleScreenSwitch(AmadeusManager &mgr) {
    int req = mgr.pollScreenSwitch();
    if (!req) return false;
    AppScreenType target;
    if (screenFromReq(req, target)) UIManager::getInstance().switchScreen(target);
    return true;
}

// Bật/tắt giao diện CONNECTING: ẩn ảnh + sóng + nhãn mood, avatar_box trong suốt, hiện terminal
void AmadeusScreen::bootView(bool on, lv_obj_t *box, lv_obj_t *img, lv_obj_t *voice, lv_obj_t *label, lv_obj_t *badge) {
    auto setHidden = [](lv_obj_t *o, bool h) {
        if (!o) return;
        if (h) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    };
    setHidden(img, on);
    setHidden(voice, on);
    setHidden(label, on);
    setHidden(badge, on && !s_angry);                      // angry: giữ nhãn mood hiện trên terminal
    if (badge && on && s_angry) lv_obj_move_foreground(badge);   // nằm trên lớp chữ terminal
    connTerm.setVisible(on);
    // Luôn trong suốt: nền COVER của avatar_box là lớp xám lộ qua ảnh base đã xóa nền
    if (box) lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
}

#if !defined(AMADEUS_PATCHED)
#error "AmadeusFrames chưa là bản nền + mảnh: chạy make_amadeus_frames.py rồi scripts/patchify_amadeus_frames.py"
#endif

// Ngưỡng mức tiếng AI (0..100, AICore::voiceLevel) để chọn độ mở miệng 1..3; dưới T1 là miệng khép. Ghi đè trong UserConfig.local.h.
#ifndef AMADEUS_MOUTH_T1
#define AMADEUS_MOUTH_T1 6
#endif
#ifndef AMADEUS_MOUTH_T2
#define AMADEUS_MOUTH_T2 22
#endif
#ifndef AMADEUS_MOUTH_T3
#define AMADEUS_MOUTH_T3 45
#endif
#ifndef AMADEUS_MOUTH_CLOSE_MS
#define AMADEUS_MOUTH_CLOSE_MS 70      // mở thì lên ngay, khép từng bậc, mỗi bậc giữ tối thiểu chừng này ms (đỡ giật)
#endif

#define AMADEUS_MOUTH_LEVELS 4        // mức tiếng 0..3 (0 = khép): kLook[].mouth chọn kiểu miệng cho từng mức theo mood


// Avatar đang hiển thị = avatar của vai hiện tại (Persona, lưu NVS). Đổi vai thì applyAvatar() đổi nền, vị trí mảnh mắt/miệng.
static uint8_t s_avId = 0;
static const AvatarSet &av() { return amadeus_avatars[s_avId < AMADEUS_AVATAR_COUNT ? s_avId : 0]; }

// ---------------------------------------------------------------------------------------------
// Kiểu hoạt hình của từng bộ khung (chỉnh bảng kStyle bên dưới khi thay ảnh):
//   ANIM_LOOP  : lặp lần lượt mọi khung, chu kỳ cố định (nghe 170 ms, nói 110 ms)  -> ảnh kiểu vòng sóng/thanh âm
//   ANIM_BLINK : khung 0 = MỞ MẮT, giữ 2,5-4,5 s. Chớp: đóng nhanh qua các khung 1..n-1 (mắt khép dần -> nhắm hẳn),
//                rồi mở chậm hơn qua khung 1 (hé mắt) về khung 0. Bộ 2 khung: 0 mở, 1 nhắm. Thỉnh thoảng chớp đôi.
//                Ví dụ bộ calm nghe 4 khung: 0 mở, 1 hé, 2 nhắm, 3 nhắm  => 0 -> 1 -> 2 -> 3 -> 1 -> 0
//   ANIM_SEQ   : khung 0 giữ 2,5-4,5 s (đứng yên), rồi PHÁT LIỀN các khung 1..n-1 theo đúng thứ tự (mỗi khung 90 ms), về khung 0.
//                Dùng cho clip lấy từ GIF: 0 = tư thế nghỉ, 1..n-1 = đoạn chuyển động (chớp mắt, hơi nghiêng đầu...).
//   ANIM_MOUTH : khung 0 = MIỆNG KHÉP, các khung còn lại = miệng mở các cỡ. Từ khép nhảy sang một cỡ mở ngẫu nhiên;
//                từ mở thì khép lại (70%) hoặc đổi sang cỡ mở khác (30%) -> nhép tự nhiên, không đều như máy.
// ---------------------------------------------------------------------------------------------
// Mỗi lần đổi khung phải đẩy ~54 KB qua SPI ra màn hình; đợt dòng điện này lọt vào mạch loa thành tiếng rè.
// Muốn bớt rè khi nói: tăng hai số dưới (khung đổi thưa hơn). Ghi đè trong include/UserConfig.local.h.
#if defined(__has_include)
#if __has_include("UserConfig.local.h")
#include "UserConfig.local.h"
#endif
#endif
#ifndef AMADEUS_MOUTH_MIN_MS
#define AMADEUS_MOUTH_MIN_MS 130
#endif
#ifndef AMADEUS_MOUTH_MAX_MS
#define AMADEUS_MOUTH_MAX_MS 220
#endif

enum AnimStyle : uint8_t { ANIM_LOOP = 0, ANIM_BLINK, ANIM_MOUTH, ANIM_SEQ, ANIM_MOODBLINK };

//   ANIM_MOODBLINK : chớp mắt THEO MOOD và THEO MODE (nghe/nói), dùng biểu cảm thật s_expr. Một lần chớp = nghỉ -> nửa khép (midEye) -> nhắm -> midEye
//                -> nghỉ. Giữa hai lần chớp thỉnh thoảng liếc sang tư thế mở khác (gazePct). Bảng kLook: mỗi mood một dòng (chớp + tư thế mắt + kiểu miệng); mode nói chớp
//                dồn hơn (restTalkPct % khoảng nghỉ) và liếc nhiều hơn.
struct MoodLook {
    // --- chớp mắt / liếc (khác nhau theo mood và theo mode nghe/nói)
    uint16_t restMin, restMax;   // ms giữ tư thế nghỉ giữa hai lần chớp (cả mắt thường lẫn mắt thay thế)
    uint16_t closeMs;            // giữ tư thế nửa khép (midEye)
    uint16_t holdMs;             // giữ tư thế nhắm
    uint16_t openMs;             // giữ midEye khi mở lại
    uint8_t  doublePct;          // % chớp đôi
    uint8_t  gazeListen;         // % liếc mắt giữa hai lần chớp khi NGHE (chỉ khi đang ở mắt thường, không phải mắt thay thế)
    uint8_t  gazeTalk;           // % liếc mắt khi NÓI
    uint8_t  restTalkPct;        // khoảng nghỉ khi nói = restMin/Max * % này / 100
    uint16_t gazeMin, gazeMax;   // ms giữ mỗi tư thế liếc
    uint8_t  gazeChain;          // % sau một tư thế liếc lại liếc tiếp sang tư thế khác (đảo qua-lại) thay vì về nghỉ; tối đa 4 lần liên tiếp
    // --- tư thế mắt (AmadeusEye): dãy liền nhau [first, first+count)
    uint8_t  restFirst, restCount;   // mắt thường (nghỉ)
    bool     cycle;                  // true: ĐỔI MÀU (chọn khung khác trong dãy) sau mỗi lần chớp
    uint8_t  altFirst, altCount;     // mắt thay thế (to / hé), giữ lâu như mắt thường; altCount = 0: không có
    uint8_t  altPct;                 // % sau mỗi lần chớp chuyển sang mắt thay thế (không thì về mắt thường)
    bool     altCycle;               // đổi khung trong dãy thay thế sau mỗi lần chớp
    uint8_t  gaze[3];                // các tư thế liếc/đảo mắt (chọn ngẫu nhiên, không lặp liền nhau)
    uint8_t  midEye;                 // nửa khép khi chớp
    // --- miệng: mức tiếng 0..3 -> kiểu miệng (AmadeusMouth). Chỉ Happy dùng miệng cười (SMILE*, SMIRK); mức 0 của Happy xem mouthOf()
    uint8_t  mouth[AMADEUS_MOUTH_LEVELS];
};
#define LOOK_NO_ALT 0, 0, 0, false
//                       nghỉ min max  khép giữ  mở  đôi nghe nói nói%  liếc min max chuỗi
static const MoodLook kLook[] = {
    // Calm: mắt tím/xanh ngọc nhìn thẳng; thỉnh thoảng mở TO, giữ lâu như mắt thường; chớp qua mở hé
    /* 0 calm   */ { 2500, 4500,   55,  80,  70,  12,   0,   0,  80,   450, 1100,  0,
                     AMADEUS_EYE_CALM_OPEN, 1, false,   AMADEUS_EYE_CALM_WIDE, 1, 35, false,
                     { AMADEUS_EYE_CALM_OPEN, AMADEUS_EYE_CALM_OPEN, AMADEUS_EYE_CALM_OPEN }, AMADEUS_EYE_CALM_HALF,
                     { AMADEUS_MOUTH_CLOSED, AMADEUS_MOUTH_SMALL,   AMADEUS_MOUTH_MED,     AMADEUS_MOUTH_BIG } },
    // Shy: đảo mắt qua-lại liên tục (3 kiểu liếc nối nhau), chớp nhanh và hay chớp đôi
    /* 1 shy    */ { 1300, 2800,   40,  60,  45,  35,  45,  60,  70,   350,  900,  0,
                     AMADEUS_EYE_SHY_REST, 1, false,    LOOK_NO_ALT,
                     { AMADEUS_EYE_SHY_GAZE_A, AMADEUS_EYE_SHY_GAZE_B, AMADEUS_EYE_SHY_GAZE_C }, AMADEUS_EYE_CALM_HALF,
                     { AMADEUS_MOUTH_CLOSED, AMADEUS_MOUTH_O,       AMADEUS_MOUTH_SMALL,   AMADEUS_MOUTH_MED } },
    // Angry: không vẽ avatar, giữ dòng cho đủ bảng
    /* 2 angry  */ { 5000, 8000,   50,  70,  60,   0,   0,   0, 100,   450, 1100,  0,
                     AMADEUS_EYE_CALM_OPEN, 1, false,   LOOK_NO_ALT,
                     { AMADEUS_EYE_CALM_OPEN, AMADEUS_EYE_CALM_OPEN, AMADEUS_EYE_CALM_OPEN }, AMADEUS_EYE_CALM_HALF,
                     { AMADEUS_MOUTH_CLOSED, AMADEUS_MOUTH_SMALL,   AMADEUS_MOUTH_MED,     AMADEUS_MOUTH_BIG } },
    // Happy: zodiac mắt thường (đổi màu mỗi lần chớp) đảo qua-lại; thỉnh thoảng giữ mắt TO (cũng đổi màu mỗi lần chớp)
    /* 3 happy  */ { 2200, 3800,   45,  70,  55,  18,  35,  55,  85,   300,  750,  0,
                     AMADEUS_EYE_Z_FIRST, AMADEUS_EYE_Z_COUNT, true,   AMADEUS_EYE_L_FIRST, AMADEUS_EYE_L_COUNT, 45, true,
                     { AMADEUS_EYE_Z_GAZE_A, AMADEUS_EYE_Z_GAZE_B, AMADEUS_EYE_Z_GAZE_A }, AMADEUS_EYE_CLOSED,
                     { AMADEUS_MOUTH_SMIRK,  AMADEUS_MOUTH_SMILE_S, AMADEUS_MOUTH_SMILE,   AMADEUS_MOUTH_BIG } },
    // Sad: mắt thường (chung bộ zodiac với Happy, đổi màu mỗi lần chớp) xen mắt hé (hồng/xanh) giữ lâu; chớp chậm
    /* 4 sad    */ { 3800, 6500,   95, 240, 130,   0,   0,   0, 100,   450, 1100,  0,
                     AMADEUS_EYE_Z_FIRST, AMADEUS_EYE_Z_COUNT, true,   AMADEUS_EYE_Z_HALF_A, 2, 40, true,
                     { AMADEUS_EYE_Z_HALF_A, AMADEUS_EYE_Z_HALF_B, AMADEUS_EYE_Z_HALF_A }, AMADEUS_EYE_Z_HALF_B,
                     { AMADEUS_MOUTH_CLOSED, AMADEUS_MOUTH_O,       AMADEUS_MOUTH_SMALL,   AMADEUS_MOUTH_ROUND_M } },
    // Sleepy: luân phiên các kiểu mở hé, nhắm rất lâu
    /* 5 sleepy */ { 1100, 2400,  130, 480, 210,   0,  40,  30, 100,   450, 1100,  0,
                     AMADEUS_EYE_CALM_HALF, 1, false,   LOOK_NO_ALT,
                     { AMADEUS_EYE_CALM_LOW, AMADEUS_EYE_Z_HALF_B, AMADEUS_EYE_CALM_LOW }, AMADEUS_EYE_CALM_LOW,
                     { AMADEUS_MOUTH_CLOSED, AMADEUS_MOUTH_O,       AMADEUS_MOUTH_SMALL,   AMADEUS_MOUTH_ROUND_M } },
};
static const MoodLook &lookOf(int expr) {
    int n = (int)(sizeof(kLook) / sizeof(kLook[0]));
    return kLook[(expr >= 0 && expr < n) ? expr : 0];
}
static uint8_t s_evtReq = 0;      // yêu cầu từ bên ngoài: 1 = nháy một mắt, 2 = ngạc nhiên + miệng o
static uint8_t s_evt = 0;         // sự kiện đang chạy (0 = không)
static uint32_t s_toolSeen = 0;   // AmadeusManager::toolDoneSeq() đã xử lý: đổi giá trị = AI vừa gọi xong tool -> nháy một mắt
static uint8_t s_zIdx = 0;        // màu hiện tại trong dãy mắt thường (mood cycle)
static uint8_t s_aIdx = 0;        // khung hiện tại trong dãy mắt thay thế
static bool    s_alt = false;     // đang ở mắt thay thế (to / hé)
static int  s_bStep = 0;          // 0 = đang ở tư thế nghỉ, 1 = nửa khép, 2 = nhắm, 3 = lim dim
static bool s_bGaze = false;      // đang liếc sang tư thế mở khác
static uint8_t s_bChain = 0;      // số lần còn được liếc nối tiếp
static uint8_t s_bLast = 0;       // tư thế liếc vừa rồi (không lặp liền nhau)
static bool s_bDouble = false;    // lần quay về nghỉ kế tiếp chỉ chờ ngắn rồi chớp lại
static void blinkReset() { s_bStep = 0; s_bGaze = false; s_bChain = 0; s_alt = false; s_bDouble = false; }
static uint8_t poseOf(uint8_t first, uint8_t count, uint8_t idx) { return (uint8_t)(first + (count ? idx % count : 0)); }
static uint8_t restEyeOf(const MoodLook &b) {
    return (s_alt && b.altCount) ? poseOf(b.altFirst, b.altCount, s_aIdx) : poseOf(b.restFirst, b.restCount, s_zIdx);
}
static void advanceIdx(uint8_t &idx, uint8_t count) { if (count > 1) idx = (uint8_t)((idx + 1 + esp_random() % (count - 1)) % count); }   // luôn khác khung cũ
static const lv_img_dsc_t *eyeOf(uint8_t eye) { return av().eyes[eye < AMADEUS_EYE_COUNT ? eye : 0]; }
// Miệng theo mức tiếng. Happy: mức 0 (khép) = cười mỉm; riêng lúc đang đảo mắt zodiac dùng miệng khép của bộ đảo mắt. Mood khác không dùng miệng cười.
static const lv_img_dsc_t *mouthOf(uint8_t level) {
    uint8_t m = lookOf(s_expr).mouth[level < AMADEUS_MOUTH_LEVELS ? level : 0];
    if (s_expr == AI_MOOD_HAPPY && level == 0) m = s_bGaze ? AMADEUS_MOUTH_ZDART : AMADEUS_MOUTH_SMIRK;
    return av().mouths[m < AMADEUS_MOUTH_COUNT ? m : 0];
}

//                               nghe          nói
static const AnimStyle kStyle[][2] = {
    /* 0 calm */ { ANIM_MOODBLINK, ANIM_MOODBLINK },  // cả nghe lẫn nói: chớp theo mood + mode (kLook)
    /* 1 shy  */ { ANIM_MOODBLINK, ANIM_MOODBLINK },
    // thêm biểu cảm mới: thêm một dòng theo thứ tự AMADEUS_MOOD_*
};

static AnimStyle styleOf(int mood, bool talk) {
    if (mood < 0 || mood >= AMADEUS_MOOD_COUNT) mood = 0;   // cùng quy tắc với frameOf(): biểu cảm chưa có bộ ảnh dùng bộ 0
    int n = (int)(sizeof(kStyle) / sizeof(kStyle[0]));
    if (mood < 0 || mood >= n) return ANIM_MOODBLINK;
    return kStyle[mood][talk ? 1 : 0];
}

static bool s_reopen = false;                    // BLINK: đang mở mắt lại (đi qua khung 1 về khung 0)

// Khung kế tiếp
static uint8_t nextFrame(AnimStyle st, uint8_t idx, uint8_t count) {
    if (count <= 1) return 0;
    if (st == ANIM_BLINK) {
        if (count == 2) return (uint8_t)(1 - idx);
        if (idx == 0) { s_reopen = false; return 1; }          // bắt đầu nhắm
        if (s_reopen) { s_reopen = false; return 0; }          // hé -> mở hẳn
        if (idx == count - 1) { s_reopen = true; return 1; }   // nhắm hẳn -> mở lại qua khung hé
        return (uint8_t)(idx + 1);                             // đang khép dần
    }
    if (st == ANIM_MOODBLINK) {
        const MoodLook &b = lookOf(s_expr);
        if (s_bGaze) {                                                          // đang liếc: liếc tiếp (đảo qua-lại) hoặc về nghỉ
            if (s_bChain && (int)(esp_random() % 100) < b.gazeChain) {
                s_bChain--;
                uint8_t g = b.gaze[esp_random() % 3];
                for (int i = 0; i < 6 && g == s_bLast; i++) g = b.gaze[esp_random() % 3];
                s_bLast = g;
                return g;
            }
            s_bGaze = false; s_bChain = 0;
            return restEyeOf(b);
        }
        switch (s_bStep) {
        case 0: {
            uint8_t gp = s_talkMode ? b.gazeTalk : b.gazeListen;
            if (!s_alt && gp && (int)(esp_random() % 100) < gp) {             // liếc sang một tư thế mở khác thay cho lần chớp này
                s_bGaze = true;
                s_bChain = 4;
                uint8_t g = b.gaze[esp_random() % 3];                           // mỗi nhịp đảo MỘT lần, kiểu khác lần trước
                for (int i = 0; i < 6 && g == s_bLast; i++) g = b.gaze[esp_random() % 3];
                s_bLast = g;
                return g;
            }
            s_bStep = 1; return b.midEye;
        }
        case 1: s_bStep = 2; return AMADEUS_EYE_CLOSED;
        case 2: s_bStep = 3; return b.midEye;
        default:
            s_bStep = 0;
            s_bDouble = ((int)(esp_random() % 100) < b.doublePct);
            if (b.cycle) advanceIdx(s_zIdx, b.restCount);                       // chớp xong: mắt thường đổi màu
            s_alt = (b.altCount && (int)(esp_random() % 100) < b.altPct);        // và chọn lại mắt thường / mắt thay thế (to, hé)
            if (s_alt && b.altCycle) advanceIdx(s_aIdx, b.altCount);
            return restEyeOf(b);
        }
    }
    if (st == ANIM_MOUTH) {
        if (count == 2) return (uint8_t)(1 - idx);
        if (idx == 0 || esp_random() % 10 < 3) {               // khép -> mở một cỡ ngẫu nhiên (1..n-1); mở -> đôi khi đổi cỡ
            uint8_t r = (uint8_t)(1 + esp_random() % (count - 1));
            if (r == idx) r = (uint8_t)(1 + (r % (count - 1)));
            return r;
        }
        return 0;                                              // mở -> khép
    }
    return (uint8_t)((idx + 1) % count);
}

// Thời gian (ms) khung `idx` (vừa hiển thị) được giữ trước khi sang khung kế
static uint32_t holdMs(AnimStyle st, uint8_t idx, uint8_t count, bool talk) {
    switch (st) {
    case ANIM_BLINK:
        if (idx == 0) {
            if (esp_random() % 6 == 0) return 180;             // chớp đôi (khoảng 1/6 lần): mở ngắn rồi nhắm tiếp
            return 2500 + (esp_random() % 2000);               // mở mắt 2,5 - 4,5 s
        }
        if (count == 2) return 140;                            // nhắm 140 ms
        if (s_reopen) return 90;                               // đang hé khi mở lại
        return idx == count - 1 ? 80 : 55;                     // khép nhanh 55 ms/khung, nhắm hẳn 80 ms
    case ANIM_MOODBLINK: {
        const MoodLook &b = lookOf(s_expr);
        if (s_bGaze) return b.gazeMin + (esp_random() % (b.gazeMax - b.gazeMin + 1));   // giữ mỗi tư thế liếc
        switch (s_bStep) {
        case 1: return b.closeMs;
        case 2: return b.holdMs;
        case 3: return b.openMs;
        default:
            if (s_bDouble) { s_bDouble = false; return 110; }             // chớp đôi: chờ ngắn rồi chớp lại
            uint32_t lo = b.restMin, hi = b.restMax;
            if (talk) { lo = lo * b.restTalkPct / 100; hi = hi * b.restTalkPct / 100; }
            return lo + (esp_random() % (hi - lo + 1));
        }
    }
    case ANIM_SEQ:
        if (idx == 0) return 2500 + (esp_random() % 2000);     // đứng yên ở tư thế nghỉ
        return 90;                                             // phát liền đoạn clip
    case ANIM_MOUTH:
        return AMADEUS_MOUTH_MIN_MS + (esp_random() % (AMADEUS_MOUTH_MAX_MS - AMADEUS_MOUTH_MIN_MS + 1));   // mặc định 130 - 220 ms
    default:
        return talk ? 110 : 170;
    }
}

void AmadeusScreen::playWink()     { s_evtReq = 1; }
void AmadeusScreen::playSurprise() { s_evtReq = 2; }

// Nháy một mắt (xong câu đùa) hoặc ngạc nhiên kèm miệng o: giữ rồi anim_timer_cb trả về tư thế nghỉ
void AmadeusScreen::startEvent(uint8_t kind) {
    s_evt = kind;
    blinkReset();
    if (kind == 1) {
        frame_idx = (esp_random() & 1) ? AMADEUS_EYE_SHY_WINK_L : AMADEUS_EYE_SHY_WINK_R;
    } else {
        frame_idx = AMADEUS_EYE_SHY_SURPRISE;
        if (img_mouth) lv_img_set_src(img_mouth, av().mouths[AMADEUS_MOUTH_O]);
    }
    lv_img_set_src(img_eye, eyeOf(frame_idx));
    if (anim_timer) { lv_timer_set_period(anim_timer, kind == 1 ? 750 : 1100); lv_timer_reset(anim_timer); }
}

void AmadeusScreen::setMode(Mode m) {
    mode = m;
    s_reopen = false;
    if (s_evt == 2 && img_mouth) lv_img_set_src(img_mouth, mouthOf(mouth_lvl));   // dừng sự kiện đang chạy (đổi mode)
    s_evt = 0;
    blinkReset();
    bool talk = (m == MODE_TALK);
    s_talkMode = talk;
    frame_idx = restEyeOf(lookOf(s_expr));                 // chung cho cả hai mode: mood quyết định tư thế nghỉ
    if (img_eye) lv_img_set_src(img_eye, eyeOf(frame_idx));
    if (anim_timer) {
        lv_timer_set_period(anim_timer, holdMs(ANIM_MOODBLINK, frame_idx, AMADEUS_EYE_COUNT, talk));
        lv_timer_reset(anim_timer);
    }
}

void AmadeusScreen::anim_timer_cb(lv_timer_t *t) {
    AmadeusScreen *s = static_cast<AmadeusScreen *>(t->user_data);
    if (!s || !s->img_eye) return;
    bool talk = (s->mode == MODE_TALK);
    s_talkMode = talk;
    if (s_evt) {                                          // hết nháy mắt / ngạc nhiên: về tư thế nghỉ
        if (s_evt == 2 && s->img_mouth) lv_img_set_src(s->img_mouth, mouthOf(s->mouth_lvl));
        s_evt = 0;
        blinkReset();
        s->frame_idx = restEyeOf(lookOf(s_expr));
        lv_img_set_src(s->img_eye, eyeOf(s->frame_idx));
        lv_timer_set_period(t, holdMs(ANIM_MOODBLINK, s->frame_idx, AMADEUS_EYE_COUNT, talk));
        return;
    }
    s->frame_idx = nextFrame(ANIM_MOODBLINK, s->frame_idx, AMADEUS_EYE_COUNT);
    lv_img_set_src(s->img_eye, eyeOf(s->frame_idx));
    if (s_expr == AI_MOOD_HAPPY && s->mouth_lvl == 0 && s->img_mouth)      // Happy: miệng khép đổi theo (mỉm <-> miệng của bộ đảo mắt)
        lv_img_set_src(s->img_mouth, mouthOf(0));
    lv_timer_set_period(t, holdMs(ANIM_MOODBLINK, s->frame_idx, AMADEUS_EYE_COUNT, talk));
}

void AmadeusScreen::gesture_cb(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    AmadeusScreen *s = static_cast<AmadeusScreen *>(lv_event_get_user_data(e));
    if (!s) return;

    if (code == LV_EVENT_CLICKED && target == s->avatar_box) {
        AmadeusManager::getInstance().toggleMuted();
    } else if (code == LV_EVENT_LONG_PRESSED && target == s->info_box) {
        UIManager::getInstance().switchScreen(AppScreenType::LAB_MEMBERS);
    }
}

void AmadeusScreen::updateMoodBadge() {
    if (!mood_lbl) return;
    if (s_angry) {
        lv_label_set_text(mood_lbl, "[AGRY]");
        lv_obj_set_style_text_color(mood_lbl, lv_color_hex(0xFF3333), 0);
    } else {
        lv_label_set_text(mood_lbl, aiMoodTag(s_expr));                       // nhãn + màu lấy từ AmadeusMoods.h
        lv_obj_set_style_text_color(mood_lbl, lv_color_hex(aiMoodColor(s_expr)), 0);
    }
}

void AmadeusScreen::build(lv_obj_t *parent) {
    s_expr = 0;
    s_talkMode = false;
    s_evt = 0; s_evtReq = 0;
    s_toolSeen = AmadeusManager::getInstance().toolDoneSeq();   // tool đã chạy trước khi mở màn không tính
    blinkReset();
    s_angry = false;                // biến tĩnh của lần vào trước: xóa NGAY, trước khi updateMoodBadge()/bootView() bên dưới đọc nó
    s_offOnExit = false;
    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // ------------------------------------------------------------------------
    // 1. GÓC TRÊN TRÁI: Khung Avatar
    // ------------------------------------------------------------------------
    avatar_box = lv_obj_create(screen_obj);
    lv_obj_set_pos(avatar_box, 4, 2);
    lv_obj_set_size(avatar_box, 166, 166);
    lv_obj_set_style_border_color(avatar_box, lv_color_hex(0xFF8C1A), 0);
    lv_obj_set_style_border_width(avatar_box, 1, 0);
    lv_obj_set_style_radius(avatar_box, 4, 0);
    lv_obj_set_style_pad_all(avatar_box, 0, 0);
    lv_obj_clear_flag(avatar_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(avatar_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(avatar_box, gesture_cb, LV_EVENT_CLICKED, this);

    cam_lbl = lv_label_create(avatar_box);
    lv_obj_set_style_text_font(cam_lbl, AMADEUS_HUD_FONT, 0);
    lv_obj_set_style_text_color(cam_lbl, lv_color_hex(0xFF9922), 0);
    lv_label_set_text(cam_lbl, "CAM_04");
    lv_obj_align(cam_lbl, LV_ALIGN_TOP_LEFT, 4, 2);

    // Nhãn [CALM]/[SHY] ...
    mood_lbl = lv_label_create(avatar_box);
    lv_obj_set_style_text_font(mood_lbl, AMADEUS_HUD_FONT, 0);
    lv_obj_set_style_pad_hor(mood_lbl, 3, 0);
    lv_obj_align(mood_lbl, LV_ALIGN_TOP_RIGHT, -3, 2);
    updateMoodBadge();

    // Avatar = 3 lớp xếp chồng trong một khối: nền tĩnh, mảnh mắt (hoạt hình theo kStyle), mảnh miệng (theo mức tiếng AI).
    // Mỗi lần đổi khung chỉ vẽ lại vùng mảnh nhỏ (vài KB) chứ không đẩy cả 54 KB ra SPI.
    img = lv_obj_create(avatar_box);
    lv_obj_remove_style_all(img);
    lv_obj_set_size(img, AMADEUS_FRAME_W, AMADEUS_FRAME_H);
    lv_obj_align(img, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    img_base = lv_img_create(img);
    s_avId = Persona::avatar();
    lv_img_set_src(img_base, av().base);
    lv_obj_set_pos(img_base, 0, 0);
    img_eye = lv_img_create(img);
    lv_img_set_src(img_eye, eyeOf(0));
    lv_obj_set_pos(img_eye, av().eyeX, av().eyeY);
    img_mouth = lv_img_create(img);
    lv_img_set_src(img_mouth, mouthOf(0));
    lv_obj_set_pos(img_mouth, av().mouthX, av().mouthY);
    mouth_lvl = 0;
    mouth_ms = millis();
    lv_obj_clear_flag(img_base, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(img_eye, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(img_mouth, LV_OBJ_FLAG_CLICKABLE);

    // 2 sóng dao động nằm ở cạnh dưới chính giữa đè lên ảnh
    voice_box = lv_obj_create(avatar_box);
    lv_obj_remove_style_all(voice_box);
    lv_obj_set_size(voice_box, 140, 22);
    lv_obj_align(voice_box, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_clear_flag(voice_box, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    wave_sub = lv_line_create(voice_box);
    lv_obj_set_style_line_color(wave_sub, lv_color_hex(0x00CC99), 0);
    lv_obj_set_style_line_width(wave_sub, 1, 0);
    lv_obj_set_style_line_opa(wave_sub, LV_OPA_50, 0);
    lv_obj_clear_flag(wave_sub, LV_OBJ_FLAG_CLICKABLE);

    wave_line = lv_line_create(voice_box);
    lv_obj_set_style_line_color(wave_line, lv_color_hex(0x00CC99), 0);
    lv_obj_set_style_line_width(wave_line, 2, 0);
    lv_obj_set_style_line_rounded(wave_line, true, 0);
    lv_obj_clear_flag(wave_line, LV_OBJ_FLAG_CLICKABLE);

    for (int i = 0; i < WAVE_PTS; i++) {
        lv_coord_t x = (lv_coord_t)((i * 138) / (WAVE_PTS - 1));
        wave_pts[i] = {x, 11};
        sub_pts[i]  = {x, 11};
    }
    lv_line_set_points(wave_sub, sub_pts, WAVE_PTS);
    lv_line_set_points(wave_line, wave_pts, WAVE_PTS);

    // Base giờ KHÔNG trong suốt: đưa nhãn CAM / mood lên trên ảnh (tạo trước nên đang nằm dưới)
    lv_obj_move_foreground(cam_lbl);
    lv_obj_move_foreground(mood_lbl);

    // Terminal CONNECTING: phủ kín avatar_box (đè ảnh, sóng, nhãn mood), chỉ hiện khi đang kết nối
    TerminalCfg tc;
    tc.x = 0; tc.y = 0; tc.w = 164; tc.h = 164;
    tc.font      = AMADEUS_HUD_FONT;
    tc.color     = 0x00E5CC;
    tc.pad       = 4;
    tc.lineSpace = 1;
    tc.bgColor   = AMADEUS_HUD_CLO;
    tc.bgOpa     = AMADEUS_HUD_OPA;
    tc.longMode  = LV_LABEL_LONG_WRAP;
    connTerm.build(avatar_box, tc);
    bootView(true, avatar_box, img, voice_box, cam_lbl, mood_lbl);

    // ------------------------------------------------------------------------
    // 2. GÓC TRÊN PHẢI: Khung Profile Info
    // ------------------------------------------------------------------------
    info_box = lv_obj_create(screen_obj);
    lv_obj_set_pos(info_box, 174, 2);
    lv_obj_set_size(info_box, 142, 141);
    lv_obj_set_style_bg_color(info_box, lv_color_hex(AMADEUS_HUD_CLO), 0);
    lv_obj_set_style_bg_opa(info_box, AMADEUS_HUD_OPA, 0);
    lv_obj_set_style_border_color(info_box, lv_color_hex(0xFF8C1A), 0);
    lv_obj_set_style_border_width(info_box, 1, 0);
    lv_obj_set_style_radius(info_box, 4, 0);
    lv_obj_set_style_pad_hor(info_box, 4, 0);
    lv_obj_set_style_pad_ver(info_box, 4, 0);
    lv_obj_clear_flag(info_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(info_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(info_box, gesture_cb, LV_EVENT_LONG_PRESSED, this);

    lv_obj_t *info_hdr = lv_label_create(info_box);
    lv_obj_set_style_text_font(info_hdr, AMADEUS_HUD_FONT, 0);
    lv_obj_set_style_text_color(info_hdr, lv_color_hex(0xFF9922), 0);
    lv_label_set_text_fmt(info_hdr, "// %s", AMADEUS_SYSTEM_VERSION);
    lv_obj_set_width(info_hdr, 128);
    lv_label_set_long_mode(info_hdr, LV_LABEL_LONG_DOT);
    lv_obj_align(info_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    lv_obj_t *sep = lv_obj_create(info_box);
    lv_obj_set_size(sep, 128, 1);
    lv_obj_set_style_bg_color(sep, lv_color_hex(0x663A0A), 0);
    lv_obj_set_style_border_width(sep, 0, 0);
    lv_obj_align(sep, LV_ALIGN_TOP_LEFT, 0, 13);

    info_lbl = lv_label_create(info_box);
    lv_obj_set_style_text_font(info_lbl, AMADEUS_HUD_FONT, 0);
    lv_obj_set_style_text_color(info_lbl, lv_color_hex(0x9BE7FF), 0);
    lv_obj_set_style_text_line_space(info_lbl, 2, 0);
    lv_obj_set_width(info_lbl, 128);
    lv_label_set_long_mode(info_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_align(info_lbl, LV_ALIGN_TOP_LEFT, 0, 17);

    char infoBuf[320];
    snprintf(infoBuf, sizeof(infoBuf),
        "SUB:%s\n"
        "ID :%s\n"
        "MOD:%s\n"
        "EXP:%s\n"
        "VOX:%s\n"
        "SYNC:%.2f%% OVRD:%s",
        AMADEUS_SUBJECT_NAME,
        AMADEUS_SUBJECT_ID,
        AMADEUS_CORE_MODE,
        AMADEUS_EXPRESSION_SET,
        AMADEUS_VOICE_SYNTH_TAG,
        (double)(AMADEUS_MEMORY_SYNC_RATE * 100.0f),
        AMADEUS_TSUNDERE_OVERRIDE ? "ON" : "OFF");
    lv_label_set_text(info_lbl, infoBuf);

    // ------------------------------------------------------------------------
    // 3. DƯỚI PROFILE: status_box (ngang đáy avatar_box)
    // ------------------------------------------------------------------------
    status_box = lv_obj_create(screen_obj);
    lv_obj_set_pos(status_box, 174, 145);
    lv_obj_set_size(status_box, 142, 23);
    lv_obj_set_style_bg_color(status_box, lv_color_hex(AMADEUS_HUD_CLO), 0);
    lv_obj_set_style_bg_opa(status_box, AMADEUS_HUD_OPA, 0);
    lv_obj_set_style_border_color(status_box, lv_color_hex(0x8888AA), 0);
    lv_obj_set_style_border_width(status_box, 1, 0);
    lv_obj_set_style_radius(status_box, 3, 0);
    lv_obj_set_style_pad_all(status_box, 0, 0);
    lv_obj_clear_flag(status_box, LV_OBJ_FLAG_SCROLLABLE);

    status_lbl = lv_label_create(status_box);
    lv_obj_set_style_text_font(status_lbl, AMADEUS_HUD_FONT, 0);
    lv_label_set_text(status_lbl, "> CONNECTING...");
    lv_obj_set_style_text_color(status_lbl, lv_color_hex(0x8888AA), 0);
    lv_obj_align(status_lbl, LV_ALIGN_CENTER, 0, 0);

    // ------------------------------------------------------------------------
    // 4. PHÍA DƯỚI: Terminal sát đáy màn hình 240
    // ------------------------------------------------------------------------
    term_box = lv_obj_create(screen_obj);
    lv_obj_set_pos(term_box, 4, 171);
    lv_obj_set_size(term_box, 312, 67);
    lv_obj_set_style_bg_color(term_box, lv_color_hex(AMADEUS_HUD_CLO), 0);
    lv_obj_set_style_bg_opa(term_box, AMADEUS_HUD_OPA, 0);
    lv_obj_set_style_border_color(term_box, lv_color_hex(0x00E5CC), 0);
    lv_obj_set_style_border_width(term_box, 1, 0);
    lv_obj_set_style_radius(term_box, 4, 0);
    lv_obj_set_style_pad_hor(term_box, 6, 0);
    lv_obj_set_style_pad_ver(term_box, 2, 0);
    lv_obj_clear_flag(term_box, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *term_hdr = lv_label_create(term_box);
    lv_obj_set_style_text_font(term_hdr, AMADEUS_HUD_FONT, 0);
    lv_obj_set_style_text_color(term_hdr, lv_color_hex(0xFF9922), 0);
    lv_label_set_text(term_hdr, "root@amadeus:~$ live_term");
    lv_obj_align(term_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    caption_lbl = lv_label_create(term_box);
    lv_obj_set_width(caption_lbl, 298);
    lv_obj_set_height(caption_lbl, 48);   // 3 dòng tiếng Việt font 12 px (16 px/dòng)
    lv_label_set_long_mode(caption_lbl, LV_LABEL_LONG_WRAP);   // xuống dòng theo chiều rộng; fitCaption() đã cắt chữ vừa 3 dòng nên không cần DOT (CLIP của LVGL KHÔNG xuống dòng)
    lv_obj_set_style_text_align(caption_lbl, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_color(caption_lbl, lv_color_hex(0x55FFDD), 0);
    lv_obj_set_style_text_line_space(caption_lbl, 0, 0);
    lv_obj_set_style_text_font(caption_lbl, &vietnamese_font, 0);
    lv_label_set_text(caption_lbl, "> Awaiting neural link...");
    lv_obj_align(caption_lbl, LV_ALIGN_TOP_LEFT, 0, 11);

    last_bar_ms = 0;
    last_bar_col = 0;
    wave_phase = 0;
    mode = MODE_LISTEN;
    frame_idx = 0;
    shown_state = -1;
    anim_timer = lv_timer_create(anim_timer_cb, 170, this);
    lv_timer_set_period(anim_timer, holdMs(ANIM_MOODBLINK, 0, AMADEUS_EYE_COUNT, false));
}

void AmadeusScreen::applyStatus(int state) {
    const char *txt = "";
    uint32_t col = 0x00FFCC;
    uint32_t frameCol = 0xFF8C1A;
    lv_opa_t opa = LV_OPA_COVER;

    switch ((AmadeusState)state) {
        case AmadeusState::CONNECTING: txt = "> CONNECTING..."; col = 0x8888AA; frameCol = 0x555577; opa = LV_OPA_60; break;
        case AmadeusState::LISTEN:     txt = "> LISTENING";     col = 0x00FFCC; frameCol = 0x00CCAA; break;
        case AmadeusState::USER:       txt = "> HEARING YOU";   col = 0x00FFFF; frameCol = 0x00FFFF; break;
        case AmadeusState::THINK:      txt = "> THINKING...";   col = 0xFFB000; frameCol = 0xFF8C1A; break;
        case AmadeusState::TALK:       txt = "> SPEAKING";      col = 0xFF3377; frameCol = 0xFF3377; break;
        case AmadeusState::MUTED:      txt = "> MIC MUTED";     col = 0x8888AA; frameCol = 0x444455; opa = LV_OPA_40; break;
        case AmadeusState::NOMIC:      txt = "> NO MIC SIG";    col = 0xFF4444; frameCol = 0xFF3333; opa = LV_OPA_50; break;
    }
    if (status_lbl) {
        lv_label_set_text(status_lbl, txt);
        lv_obj_set_style_text_color(status_lbl, lv_color_hex(col), 0);
    }
    if (status_box) lv_obj_set_style_border_color(status_box, lv_color_hex(col), 0);
    if (avatar_box) lv_obj_set_style_border_color(avatar_box, lv_color_hex(frameCol), 0);
    // Làm mờ (MUTED/NOMIC): chỉ mờ ảnh nền và ẩn hai lớp mảnh, vì mờ từng lớp chồng nhau sẽ lộ ảnh nền xuyên qua mảnh
    if (img_base) lv_obj_set_style_img_opa(img_base, opa, 0);
    bool dim = opa < LV_OPA_COVER;
    if (img_eye)   { if (dim) lv_obj_add_flag(img_eye, LV_OBJ_FLAG_HIDDEN);   else lv_obj_clear_flag(img_eye, LV_OBJ_FLAG_HIDDEN); }
    if (img_mouth) { if (dim) lv_obj_add_flag(img_mouth, LV_OBJ_FLAG_HIDDEN); else lv_obj_clear_flag(img_mouth, LV_OBJ_FLAG_HIDDEN); }
}

// Miệng theo mức tiếng AI: mở ngay khi tiếng to lên, khép từng bậc khi nhỏ đi (nhép khớp tiếng thay vì ngẫu nhiên)
void AmadeusScreen::updateMouth(int state) {
    if (!img_mouth || s_evt == 2) return;                 // đang ngạc nhiên: giữ miệng o
    uint8_t want = 0;
    if ((AmadeusState)state == AmadeusState::TALK) {
        uint8_t v = AmadeusManager::getInstance().voiceLevel();
        want = v < AMADEUS_MOUTH_T1 ? 0 : v < AMADEUS_MOUTH_T2 ? 1 : v < AMADEUS_MOUTH_T3 ? 2 : 3;
        if (want > AMADEUS_MOUTH_LEVELS - 1) want = AMADEUS_MOUTH_LEVELS - 1;
    }
    uint32_t now = millis();
    uint8_t cur = mouth_lvl;
    if (want > cur) { cur = want; mouth_ms = now; }                                  // mở ngay
    else if (want < cur && now - mouth_ms >= AMADEUS_MOUTH_CLOSE_MS) { cur--; mouth_ms = now; }   // khép dần
    if (cur != mouth_lvl) {
        mouth_lvl = cur;
        lv_img_set_src(img_mouth, mouthOf(mouth_lvl));
    }
}

void AmadeusScreen::updateOscilloscope(int state) {
    if (!wave_line || !wave_sub) return;
    uint32_t now = millis();
    if (now - last_bar_ms < 40) return;   // ~25 FPS xoẹt nhanh sắc nét
    last_bar_ms = now;

    uint8_t lvl = 0;
    uint32_t col = 0x334455;
    AmadeusState st = (AmadeusState)state;

    if (st == AmadeusState::TALK) {
        lvl = AmadeusManager::getInstance().voiceLevel();
        col = 0xFF3377;   // Hồng đỏ Kurisu nói
    } else if (st == AmadeusState::USER || st == AmadeusState::LISTEN) {
        lvl = AmadeusManager::getInstance().micLevel();
        col = (st == AmadeusState::USER) ? 0x00FFFF : 0x00CC99;
    } else if (st == AmadeusState::THINK) {
        lvl = 18;
        col = 0xFFB000;   // Vàng cam đang suy nghĩ
    }

    if (col != last_bar_col) {
        last_bar_col = col;
        lv_obj_set_style_line_color(wave_line, lv_color_hex(col), 0);
        lv_obj_set_style_line_color(wave_sub,  lv_color_hex(col), 0);
    }

    // Lưu khung trước ra wave_sub để tạo vệt dư ảnh tia sóng
    for (int i = 0; i < WAVE_PTS; i++) {
        sub_pts[i].y = wave_pts[i].y;
    }

    // Đường bao hai đầu gọn về giữa (tâm y = 11, biên độ tối đa +-10 px)
    static const uint8_t env[WAVE_PTS] = {
        0, 18, 36, 54, 70, 84, 94, 100, 100, 96, 92, 100,
        100, 92, 96, 100, 100, 94, 84, 70, 54, 36, 18, 0
    };

    wave_phase++;
    if (lvl <= 2) {
        // Im lặng: đường thẳng có rung nhẹ 1px ở giữa cho có cảm giác sống
        for (int i = 0; i < WAVE_PTS; i++) {
            int hum = (st == AmadeusState::LISTEN && (i == (wave_phase % (WAVE_PTS - 2)) + 1)) ? -1 : 0;
            wave_pts[i].y = (lv_coord_t)(11 + hum);
        }
    } else {
        int maxAmp = 2 + (lvl * 8) / 100;   // 2..10 px
        for (int i = 1; i < WAVE_PTS - 1; i++) {
            // Đảo chiều lên/xuống gắt + nhiễu ngẫu nhiên tạo nét "xoẹt xoẹt"
            int dir = (((i + wave_phase) & 1) ? 1 : -1);
            int rnd = 35 + (int)(esp_random() % 66);   // 35%..100%
            int dy  = (dir * maxAmp * env[i] * rnd) / 10000;
            // Thêm gai nhiễu đột ngột thỉnh thoảng cho giống dao động ký điện tử
            if ((esp_random() % 9) == 0 && lvl > 25) {
                dy = (dy >= 0 ? 1 : -1) * ((maxAmp * env[i]) / 100);
            }
            int y = 11 + dy;
            if (y < 1)  y = 1;
            if (y > 21) y = 21;
            wave_pts[i].y = (lv_coord_t)y;
        }
        wave_pts[0].y = 11;
        wave_pts[WAVE_PTS - 1].y = 11;
    }

    lv_line_set_points(wave_sub,  sub_pts,  WAVE_PTS);
    lv_line_set_points(wave_line, wave_pts, WAVE_PTS);
}

void AmadeusScreen::tick() {
    if (screen_obj == nullptr) return;

    AmadeusManager &mgr = AmadeusManager::getInstance();
    AmadeusState s = mgr.getState();

    if (handleScreenSwitch(mgr)) return;

    Mode want = (s == AmadeusState::TALK) ? MODE_TALK : MODE_LISTEN;
    if (want != mode) setMode(want);
    uint32_t toolSeq = mgr.toolDoneSeq();                 // AI vừa gọi xong tool (trừ set_expression): nháy một mắt ngẫu nhiên
    if (toolSeq != s_toolSeen) { s_toolSeen = toolSeq; if (!s_evtReq) s_evtReq = 1; }
    if (s_evtReq && img_eye && !s_angry) startEvent(s_evtReq);
    s_evtReq = 0;

    int expr = mgr.expression();
    bool angry = (expr == AI_MOOD_ANGRY);                 // giận: không vẽ avatar, avatar_box chạy terminal như CONNECTING
    bool angryChanged = (angry != s_angry);
    s_offOnExit = angry; 
    if (angryChanged) { s_angry = angry; updateMoodBadge(); }
    if (expr != s_expr) {                                 // mood đổi: phát sự kiện (WibuGachaEx thưởng/phạt tokens...)
        int from = s_expr;
        s_expr = expr;
        blinkReset();                                     // chớp + mắt + miệng theo mood mới (kLook)
        if (img_mouth) lv_img_set_src(img_mouth, mouthOf(mouth_lvl));
        if (img_eye) {
            frame_idx = restEyeOf(lookOf(expr));
            lv_img_set_src(img_eye, eyeOf(frame_idx));
            if (anim_timer) { lv_timer_set_period(anim_timer, holdMs(ANIM_MOODBLINK, frame_idx, AMADEUS_EYE_COUNT, mode == MODE_TALK)); lv_timer_reset(anim_timer); }
        }
        updateMoodBadge();
        if (expr == AI_MOOD_SHY && from != AI_MOOD_SHY && img_eye && !s_angry) startEvent(2);   // vừa chuyển sang Shy: ngạc nhiên đúng một lần
        MoodEvents::fireChange(from, expr);
    }
    if (s_avId != Persona::avatar() && img_base) {        // đổi vai ("kết nối với X"): đổi nền + vị trí mảnh theo avatar mới
        s_avId = Persona::avatar();
        lv_img_set_src(img_base, av().base);
        if (img_eye)   { lv_obj_set_pos(img_eye, av().eyeX, av().eyeY);       lv_img_set_src(img_eye, eyeOf(frame_idx)); }
        if (img_mouth) { lv_obj_set_pos(img_mouth, av().mouthX, av().mouthY); lv_img_set_src(img_mouth, mouthOf(mouth_lvl)); }
    }
    int8_t wantMood = (int8_t)aiMoodArt(expr);            // bộ khung ảnh theo AmadeusMoods.h (hiện có calm/shy); angry/mood mới dùng lại bộ có sẵn
    if (wantMood != mood) {
        mood = wantMood;
        if (img_base)  lv_img_set_src(img_base, av().base);
        if (img_eye)   lv_img_set_src(img_eye, eyeOf(frame_idx));
        if (img_mouth) lv_img_set_src(img_mouth, mouthOf(mouth_lvl));
    }

    if ((int8_t)s != shown_state) {
        shown_state = (int8_t)s;
        applyStatus((int)s);
    }

    // CONNECTING hoặc angry: terminal thay frame + sóng; hết thì trả lại
    bool conn = (s == AmadeusState::CONNECTING) || angry;
    if (connTerm.built() && (conn != bootShown || angryChanged)) {
        bootShown = conn;
        bootView(conn, avatar_box, img, voice_box, cam_lbl, mood_lbl);
    }
    updateConnectTerminal(conn);
    if (!conn) updateOscilloscope((int)s);
    updateMouth((int)s);

    updateCaption(mgr);   // phụ đề AI gõ trực tiếp
}