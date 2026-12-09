#include "LabMembersScreen.h"

#include <string.h>
#include <ctype.h>
#include "UIManager.h"
#include "VoiceKey.h"
#include "secrets.h"
#include "WibuGachaEx.h"
#include "YouTubeEx.h"
#include "FgStorage.h"
#include "data/SteinsGate/LabAvatars.h"   // avatar dọc của 8 thành viên (scripts/make_lab_avatars.py)

// Bố cục: ảnh đứng bên trái (LAB_AVATAR_W x LAB_AVATAR_H, cao bằng cụm họ tên + hồ sơ), khung họ tên/hồ sơ dời sang phải
static constexpr int LM_AV_X = 6, LM_AV_Y = 28;
static constexpr int LM_PANEL_X = LM_AV_X + LAB_AVATAR_W + 4;     // mép trái khung thông tin
static constexpr int LM_PANEL_W = 314 - LM_PANEL_X;               // bề rộng khung thông tin
static constexpr int LM_IN_W    = LM_PANEL_W - 18;                // bề rộng chữ bên trong (trừ padding + viền)

#if defined(LV_FONT_MONTSERRAT_16) && LV_FONT_MONTSERRAT_16
  #define LM_TITLE_FONT (&lv_font_montserrat_16)
#else
  #define LM_TITLE_FONT (LV_FONT_DEFAULT)
#endif

#if defined(LV_FONT_MONTSERRAT_12) && LV_FONT_MONTSERRAT_12
  #define LM_BODY_FONT (&lv_font_montserrat_12)
#else
  #define LM_BODY_FONT (LV_FONT_DEFAULT)
#endif

#if defined(LV_FONT_MONTSERRAT_10) && LV_FONT_MONTSERRAT_10
  #define LM_SM_FONT (&lv_font_montserrat_10)
#else
  #define LM_SM_FONT (LV_FONT_DEFAULT)
#endif

#ifndef AMADEUS_SECRET_PASSCODE
#define AMADEUS_SECRET_PASSCODE "1234"      // mã vào màn hình (nên định nghĩa trong secrets.h)
#endif

// Mã vào màn hình: mặc định AMADEUS_SECRET_PASSCODE; Kurisu (giữ avatar -> nhập mã hiện tại) đổi được, lưu NVS "gate"/"pc".
// Bỏ trống khi lưu = trở về mã mặc định trong secrets.h.
#define PASSCODE_MIN 4
#define PASSCODE_MAX 8
static void passGet(char *out, size_t n) {
    strlcpy(out, AMADEUS_SECRET_PASSCODE, n);
    Storage p;
    if (p.begin("gate", true)) {
        if (p.isKey("pc")) {
            String v = p.getString("pc", "");
            if (v.length() >= PASSCODE_MIN) strlcpy(out, v.c_str(), n);
        }
        p.end();
    }
}
// text rỗng = về mã mặc định; ngoài ra phải là 4..8 chữ số. false nếu sai dạng hoặc không ghi được NVS
static bool passSet(const char *text, bool *reset) {
    size_t n = text ? strlen(text) : 0;
    *reset = (n == 0);
    if (n && (n < PASSCODE_MIN || n > PASSCODE_MAX)) return false;
    for (size_t i = 0; i < n; i++) if (text[i] < '0' || text[i] > '9') return false;
    Storage p;
    if (!p.begin("gate", false)) return false;
    bool ok = true;
    if (n) ok = p.putString("pc", text) > 0;
    else p.remove("pc");
    p.end();
    return ok;
}

// Thành viên giữ "voice key" (Kurisu): mặc định tự nhận theo tên Kurisu/Makise trong dữ liệu; muốn cố định theo chỉ số mảng
// thì định nghĩa LM_KEY_MEMBER_INDEX (vd 3 hoặc 4) trước khi include file này.
#ifndef LM_KEY_MEMBER_INDEX
#define LM_KEY_MEMBER_INDEX (-1)
#endif
#define LM_KEY_GREEN 0x00E060

// ---- Trạng thái dùng chung (file-level, không cần sửa LabMembersScreen.h). Chỉ sống trong lúc màn hình tồn tại ----
static lv_obj_t *s_gate = nullptr;        // lớp phủ mật khẩu
static lv_obj_t *s_gateTa = nullptr;
static lv_obj_t *s_gateMsg = nullptr;
static uint32_t  s_openAt = 0;            // !=0: đúng mã, tới giờ này thì gỡ lớp phủ và mở chức năng (s_gateFor)
static uint32_t  s_backAt = 0;            // !=0: sai mã / hủy, tới giờ này thì chỉ gỡ lớp phủ
static int       s_gateFor = 0;           // chức năng đang chờ mật mã: 1 = Okabe (hệ số mood), 2 = sửa voice key (Kurisu)

static lv_obj_t *s_avatar = nullptr;      // avatar: chạm để dùng "sự kiện" riêng của thành viên (key / Okabe / Daru)
static int       s_memberId = 0;          // id thành viên đang hiện (LabMemberRecord::id)
static int       s_daruWant = -1;         // thẻ Daru muốn: chọn lại mỗi lần vào màn
static bool      s_isKey = false;         // thành viên đang hiển thị là thành viên giữ key
static lv_color_t s_accent;

static lv_obj_t *s_editor = nullptr;      // lớp phủ sửa key
static lv_obj_t *s_editTa = nullptr;
static lv_obj_t *s_editMsg = nullptr;
static uint32_t  s_closeAt = 0;           // !=0: tới giờ này thì đóng lớp phủ sửa key
static bool      s_editSaved = false;
static int       s_editKind = 0;          // lớp phủ sửa: 0 = voice key, 1 = mã vào màn hình, 2 = pool YouTube, 3 = used YouTube
static int       s_pendEdit = 0;          // !=0: tới s_pendAt thì mở lớp phủ sửa loại này (chờ hộp thoại cũ bị xóa, đỡ tốn bộ nhớ LVGL)
static uint32_t  s_pendAt = 0;
static bool      s_ytBack = false;        // đóng lớp phủ sửa danh sách xong thì mở lại hộp thoại Luka

// Viền avatar của thành viên key: xanh lá khi ĐÃ có key, ngược lại theo màu thành viên
static void lmKeyRefresh() {
    if (!s_avatar) return;
    bool has = s_isKey && VoiceKey::has();
    lv_obj_set_style_border_color(s_avatar, has ? lv_color_hex(LM_KEY_GREEN) : s_accent, 0);
}

// ---- Sửa key: chạm avatar của thành viên key để mở ----
static void editReadyCb(lv_event_t *e) {
    if (s_closeAt || !s_editTa) return;
    const char *txt = lv_textarea_get_text(s_editTa);
    bool ok = false;
    char msg[48];
    uint32_t col = LM_KEY_GREEN;
    if (s_editKind == 1) {                                      // mã vào màn hình
        bool reset = false;
        size_t n = txt ? strlen(txt) : 0;
        if (n && n < PASSCODE_MIN) {                            // ít hơn 4 số: ở lại cho nhập lại
            snprintf(msg, sizeof(msg), "NEED %d-%d DIGITS", PASSCODE_MIN, PASSCODE_MAX);
            lv_label_set_text(s_editMsg, msg);
            lv_obj_set_style_text_color(s_editMsg, lv_color_hex(0xFF6060), 0);
            return;
        }
        ok = passSet(txt, &reset);
        snprintf(msg, sizeof(msg), "%s", !ok ? "SAVE FAILED" : (reset ? "RESET TO DEFAULT" : "PASSCODE SAVED"));
    } else if (s_editKind >= 2) {                               // pool / used YouTube
        int invalid = 0;
        int n = YouTubeEx::getInstance().listSet(s_editKind == 3, txt, &invalid);
        ok = (n >= 0);
        if (!ok) snprintf(msg, sizeof(msg), "SAVE FAILED (store busy)");
        else if (invalid) snprintf(msg, sizeof(msg), "SAVED %d IDs, skipped %d invalid", n, invalid);
        else snprintf(msg, sizeof(msg), "SAVED %d IDs", n);
    } else {                                                    // voice key
        ok = VoiceKey::set(txt);
        snprintf(msg, sizeof(msg), "%s", !ok ? "SAVE FAILED" : (VoiceKey::has() ? "KEY SAVED" : "KEY CLEARED"));
    }
    if (!ok) col = 0xFF6060;
    lv_label_set_text(s_editMsg, msg);
    lv_obj_set_style_text_color(s_editMsg, lv_color_hex(col), 0);
    s_editSaved = ok;
    s_closeAt = lv_tick_get() + 800;
    if (!s_closeAt) s_closeAt = 1;
}

static void editCancelCb(lv_event_t *e) {
    if (s_closeAt) return;
    s_editSaved = false;
    s_closeAt = lv_tick_get();
    if (!s_closeAt) s_closeAt = 1;
}

// Ký tự cho phép trong ID YouTube: A-Z a-z 0-9 _ - (+ xuống dòng, dấu phẩy, khoảng trắng làm dấu ngăn)
static const char *const YT_ACCEPT = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-\n, ";

#ifdef PLATFORM_NATIVE
  #define LM_FREE_HEAP 0u
#else
  #define LM_FREE_HEAP ((unsigned)ESP.getFreeHeap())
#endif

static void buildEditor(lv_obj_t *parent, int kind) {
    s_closeAt = 0;
    s_editSaved = false;
    s_editKind = kind;
    bool list = (kind >= 2);
    s_editor = lv_obj_create(parent);
    lv_obj_remove_style_all(s_editor);
    lv_obj_set_size(s_editor, 320, 240);
    lv_obj_set_pos(s_editor, 0, 0);
    lv_obj_set_style_bg_opa(s_editor, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_editor, lv_color_hex(0x070B14), 0);
    lv_obj_clear_flag(s_editor, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *t = lv_label_create(s_editor);
    lv_obj_set_style_text_font(t, LM_SM_FONT, 0);
    lv_obj_set_style_text_color(t, lv_color_hex(0xFF9922), 0);
    lv_label_set_text(t, kind == 1 ? "// PASSCODE :: 4-8 digits (empty = default)" :
                         kind == 2 ? "// YOUTUBE POOL :: one video ID per line" :
                         kind == 3 ? "// YOUTUBE USED :: one video ID per line" :
                                     "// VOICE KEY :: say it to wake Amadeus");
    lv_obj_set_pos(t, 8, 6);

    s_editTa = lv_textarea_create(s_editor);
    if (list) {
        lv_obj_set_size(s_editTa, 304, 72);
        lv_obj_set_pos(s_editTa, 8, 20);
        lv_obj_set_style_text_font(s_editTa, LM_SM_FONT, 0);
        lv_textarea_set_accepted_chars(s_editTa, YT_ACCEPT);
        lv_textarea_set_max_length(s_editTa, YT_LIST_TEXT_MAX);
        lv_textarea_set_placeholder_text(s_editTa, "11-char IDs, e.g. dQw4w9WgXcQ");
        char *buf = (char *)malloc(YT_LIST_TEXT_MAX);            // tạm trên heap (không giữ 1,3 KB .bss, không đè stack UI); LVGL tự sao chép chữ
        if (buf) {
            YouTubeEx::getInstance().listGet(kind == 3, buf, YT_LIST_TEXT_MAX);
            lv_textarea_set_text(s_editTa, buf);
            free(buf);
        }
        lv_textarea_set_cursor_pos(s_editTa, 0);
    } else {
        lv_obj_set_size(s_editTa, 304, 34);
        lv_obj_set_pos(s_editTa, 8, 26);
        lv_textarea_set_one_line(s_editTa, true);
        if (kind == 1) {
            lv_textarea_set_accepted_chars(s_editTa, "0123456789");
            lv_textarea_set_max_length(s_editTa, PASSCODE_MAX);
            lv_textarea_set_placeholder_text(s_editTa, "new passcode");
            char cur[PASSCODE_MAX + 1];
            passGet(cur, sizeof(cur));
            lv_textarea_set_text(s_editTa, cur);
        } else {
            lv_textarea_set_max_length(s_editTa, VOICE_KEY_MAX);
            lv_textarea_set_placeholder_text(s_editTa, "key phrase (empty = off)");
            char cur[VOICE_KEY_MAX + 1];
            VoiceKey::get(cur, sizeof(cur));
            lv_textarea_set_text(s_editTa, cur);
        }
    }

    s_editMsg = lv_label_create(s_editor);
    lv_obj_set_style_text_font(s_editMsg, LM_SM_FONT, 0);
    lv_obj_set_style_text_color(s_editMsg, lv_color_hex(0x9BE7FF), 0);
    lv_label_set_text(s_editMsg, list ? "OK = save   |   X = cancel" : "Enter = save   |   X = cancel");
    lv_obj_set_pos(s_editMsg, 8, list ? 94 : 66);

    lv_obj_t *kb = lv_keyboard_create(s_editor);
    lv_obj_set_size(kb, 320, 132);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_mode(kb, kind == 1 ? LV_KEYBOARD_MODE_NUMBER : (list ? LV_KEYBOARD_MODE_TEXT_UPPER : LV_KEYBOARD_MODE_TEXT_LOWER));
    lv_keyboard_set_textarea(kb, s_editTa);
    lv_obj_add_event_cb(kb, editReadyCb, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(kb, editCancelCb, LV_EVENT_CANCEL, nullptr);
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    Serial.printf("[Lab] editor kind=%d: LV_MEM free=%u/%u biggest=%u frag=%u%% | heap free=%u\n", kind,
                  (unsigned)mon.free_size, (unsigned)mon.total_size, (unsigned)mon.free_biggest_size, (unsigned)mon.frag_pct,
                  LM_FREE_HEAP);
}

// ---- Hộp thoại nhỏ cho sự kiện của Okabe / Daru ----
LV_FONT_DECLARE(vietnamese_font);
static lv_obj_t *s_dlg = nullptr;
static lv_obj_t *s_dlgA = nullptr, *s_dlgB = nullptr, *s_dlgMsg = nullptr, *s_dlgTrade = nullptr;
static int s_cfgScale = 100, s_cfgCap = 100;

static lv_obj_t *dlgLabel(lv_obj_t *parent, int x, int y, int w, uint32_t col, const lv_font_t *f = nullptr) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_pos(l, x, y);
    if (w) lv_obj_set_width(l, w);
    lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
    lv_obj_set_style_text_font(l, f ? f : LM_BODY_FONT, 0);
    return l;
}

static lv_obj_t *dlgButton(lv_obj_t *parent, int x, int y, int w, const char *text, uint32_t col, bool enabled, lv_event_cb_t cb, int code) {
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, 30);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(b, 4, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(col), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(col), 0);
    lv_obj_set_style_bg_opa(b, enabled ? 50 : 10, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, LM_BODY_FONT, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(enabled ? 0xFFFFFF : 0x6B7280), 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    if (enabled) {
        lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)code);
    } else {
        lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
    }
    return b;
}

static void closeDlg() {
    if (s_dlg) lv_obj_del_async(s_dlg);
    s_dlg = s_dlgA = s_dlgB = s_dlgMsg = s_dlgTrade = nullptr;
}

static lv_obj_t *openDlg(lv_obj_t *parent, const char *title, uint32_t col) {
    s_dlg = lv_obj_create(parent);
    lv_obj_remove_style_all(s_dlg);
    lv_obj_set_size(s_dlg, 320, 240);
    lv_obj_set_style_bg_opa(s_dlg, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_dlg, lv_color_hex(0x070B14), 0);
    lv_obj_clear_flag(s_dlg, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_dlg, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *t = dlgLabel(s_dlg, 8, 8, 304, col, LM_TITLE_FONT);
    lv_label_set_text(t, title);
    return s_dlg;
}

// Mayuri: chỉnh tokens THƯỞNG từ mood (hệ số %) và hạn mức mỗi ngày (chạm avatar)
static void cfgRefresh() {
    char b[24];
    snprintf(b, sizeof(b), "%d%%", s_cfgScale);
    if (s_dlgA) lv_label_set_text(s_dlgA, b);
    snprintf(b, sizeof(b), "%d", s_cfgCap);
    if (s_dlgB) lv_label_set_text(s_dlgB, b);
}

static void cfgCb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    if (!s_dlg) return;
    switch (code) {
        case 1: if (s_cfgScale > 0)    s_cfgScale -= 25; break;
        case 2: if (s_cfgScale < 300)  s_cfgScale += 25; break;
        case 3: if (s_cfgCap > 0)      s_cfgCap -= 25; break;
        case 4: if (s_cfgCap < 1000)   s_cfgCap += 25; break;
        case 5: WibuGachaEx::getInstance().setMoodConfig(s_cfgScale, s_cfgCap); closeDlg(); return;
        default: closeDlg(); return;
    }
    cfgRefresh();
}

static void openMayuriDlg(lv_obj_t *parent) {
    WibuGachaEx &g = WibuGachaEx::getInstance();
    s_cfgScale = g.moodScalePct();
    s_cfgCap = g.moodDailyCap();
    openDlg(parent, "MAYURI :: mood token rewards", 0xFF9ACD);
    lv_obj_t *l1 = dlgLabel(s_dlg, 10, 44, 0, 0xC8E6FF);
    lv_label_set_text(l1, "Reward scale");
    dlgButton(s_dlg, 130, 38, 40, "-", 0x00E5CC, true, cfgCb, 1);
    s_dlgA = dlgLabel(s_dlg, 178, 44, 60, 0xFFC21A);
    dlgButton(s_dlg, 250, 38, 40, "+", 0x00E5CC, true, cfgCb, 2);
    lv_obj_t *l2 = dlgLabel(s_dlg, 10, 90, 0, 0xC8E6FF);
    lv_label_set_text(l2, "Daily cap");
    dlgButton(s_dlg, 130, 84, 40, "-", 0x00E5CC, true, cfgCb, 3);
    s_dlgB = dlgLabel(s_dlg, 178, 90, 60, 0xFFC21A);
    dlgButton(s_dlg, 250, 84, 40, "+", 0x00E5CC, true, cfgCb, 4);
    lv_obj_t *info = dlgLabel(s_dlg, 10, 132, 300, 0x9CA3AF, LM_SM_FONT);
    lv_label_set_long_mode(info, LV_LABEL_LONG_WRAP);
    lv_label_set_text(info, "Scale multiplies tokens EARNED from Amadeus' moods (penalties unchanged). Cap = max earned per day.");
    dlgButton(s_dlg, 40, 190, 100, "Save", 0x00E060, true, cfgCb, 5);
    dlgButton(s_dlg, 180, 190, 100, "Cancel", 0x9CA3AF, true, cfgCb, 6);
    cfgRefresh();
}

// Okabe (giữ avatar, cần mật mã): xem và sửa các giá trị lưu NVS của gacha (tokens, quà ngày, thưởng mood hôm nay)
static int32_t s_nvsTok = 0;
static bool    s_nvsClrDay = false, s_nvsClrMood = false;
static WibuGachaEx::NvsView s_nvsV;

static void nvsRefresh() {
    char b[160];
    if (s_dlgA) { snprintf(b, sizeof(b), "%ld", (long)s_nvsTok); lv_label_set_text(s_dlgA, b); }
    if (s_dlgB) {
        char d[24], m[32];
        if (s_nvsClrDay) snprintf(d, sizeof(d), "CLEAR"); else snprintf(d, sizeof(d), "%lu", (unsigned long)s_nvsV.dayClaimed);
        if (s_nvsClrMood) snprintf(m, sizeof(m), "CLEAR"); else snprintf(m, sizeof(m), "+%ld", (long)s_nvsV.moodGain);
        snprintf(b, sizeof(b), "day claimed: %s (today %lu)\nmood today: %s / cap %ld, x%ld%%\ncards: %d kinds, %d total",
                 d, (unsigned long)s_nvsV.today, m, (long)s_nvsV.moodCap, (long)s_nvsV.moodScale, s_nvsV.kinds, s_nvsV.total);
        lv_label_set_text(s_dlgB, b);
    }
}

static void nvsCb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    if (!s_dlg) return;
    switch (code) {
        case 1: s_nvsTok -= 1000; break;
        case 2: s_nvsTok -= 100;  break;
        case 3: s_nvsTok += 100;  break;
        case 4: s_nvsTok += 1000; break;
        case 5: s_nvsClrDay = !s_nvsClrDay; break;
        case 6: s_nvsClrMood = !s_nvsClrMood; break;
        case 7: WibuGachaEx::getInstance().nvsEdit(s_nvsTok, s_nvsClrDay, s_nvsClrMood); closeDlg(); return;
        default: closeDlg(); return;
    }
    if (s_nvsTok < 0) s_nvsTok = 0;
    if (s_nvsTok > 2000000000) s_nvsTok = 2000000000;
    nvsRefresh();
}

static void openNvsDlg(lv_obj_t *parent) {
    WibuGachaEx::getInstance().nvsView(&s_nvsV);
    s_nvsTok = s_nvsV.tok;
    s_nvsClrDay = s_nvsClrMood = false;
    openDlg(parent, "OKABE :: NVS (wibu)", 0xFF3B5C);
    lv_obj_t *l1 = dlgLabel(s_dlg, 10, 38, 0, 0xC8E6FF);
    lv_label_set_text(l1, "tokens");
    s_dlgA = dlgLabel(s_dlg, 80, 38, 200, 0xFFC21A);
    dlgButton(s_dlg, 10, 58, 68, "-1000", 0x00E5CC, true, nvsCb, 1);
    dlgButton(s_dlg, 84, 58, 68, "-100", 0x00E5CC, true, nvsCb, 2);
    dlgButton(s_dlg, 158, 58, 68, "+100", 0x00E5CC, true, nvsCb, 3);
    dlgButton(s_dlg, 232, 58, 68, "+1000", 0x00E5CC, true, nvsCb, 4);
    s_dlgB = dlgLabel(s_dlg, 10, 96, 300, 0x9CA3AF, LM_SM_FONT);
    lv_label_set_long_mode(s_dlgB, LV_LABEL_LONG_WRAP);
    dlgButton(s_dlg, 10, 146, 148, "Reset daily", 0xFFB000, true, nvsCb, 5);
    dlgButton(s_dlg, 162, 146, 148, "Reset mood", 0xFFB000, true, nvsCb, 6);
    dlgButton(s_dlg, 40, 190, 100, "Save", 0x00E060, true, nvsCb, 7);
    dlgButton(s_dlg, 180, 190, 100, "Cancel", 0x9CA3AF, true, nvsCb, 8);
    nvsRefresh();
}

// Daru: đổi thẻ law (thẻ Daru muốn đổi ngẫu nhiên mỗi lần vào màn) lấy thưởng theo độ hiếm
LV_IMG_DECLARE(ahri_10);

static void daruCb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    if (!s_dlg) return;
    if (code == 1) {                                                 // Trade
        WibuGachaEx &g = WibuGachaEx::getInstance();
        int r = g.daruTrade(s_daruWant);
        if (r == WIBU_REWARD_WALLPAPER) {
            UIManager::getInstance().setWallOverride(&ahri_10);      // mất khi đổi buổi (sáng <-> tối)
            lv_label_set_text(s_dlgMsg, "Deal! Wallpaper changed until sunrise/sunset.");
            lv_obj_set_style_text_color(s_dlgMsg, lv_color_hex(0x00E060), 0);
        } else {
            lv_label_set_text(s_dlgMsg, "Daru: you don't have that card.");
            lv_obj_set_style_text_color(s_dlgMsg, lv_color_hex(0xFF6060), 0);
        }
        if (s_dlgTrade) { lv_obj_clear_flag(s_dlgTrade, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_style_bg_opa(s_dlgTrade, 10, 0); }
    } else {
        closeDlg();
    }
}

static void openDaruDlg(lv_obj_t *parent) {
    WibuGachaEx &g = WibuGachaEx::getInstance();
    openDlg(parent, "DARU :: card trade", 0x4EA8DE);
    char b[64];
    if (s_daruWant < 0) {
        lv_obj_t *l = dlgLabel(s_dlg, 10, 50, 300, 0x9CA3AF);
        lv_label_set_text(l, "Daru: I'm not buying any card today.");
        dlgButton(s_dlg, 110, 190, 100, "Close", 0x9CA3AF, true, daruCb, 2);
        return;
    }
    const WibuLaw &L = WIBU_LAWS[s_daruWant];
    snprintf(b, sizeof(b), "I want: %s [%u]", wibuRarityName(L.rarity), (unsigned)L.id);
    lv_obj_t *l1 = dlgLabel(s_dlg, 10, 36, 300, wibuRarityMain(L.rarity));
    lv_label_set_text(l1, b);
    lv_obj_t *l2 = dlgLabel(s_dlg, 10, 58, 300, wibuRarityCore(L.rarity), &vietnamese_font);
    lv_label_set_long_mode(l2, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text_static(l2, L.topic);
    int have = g.count(s_daruWant);
    snprintf(b, sizeof(b), "You have: x%d", have);
    lv_obj_t *l3 = dlgLabel(s_dlg, 10, 90, 300, have ? 0xFFFFFF : 0xFF6060);
    lv_label_set_text(l3, b);
    lv_obj_t *l4 = dlgLabel(s_dlg, 10, 112, 300, 0xFFB000);
    lv_label_set_long_mode(l4, LV_LABEL_LONG_WRAP);
    lv_label_set_text(l4, "Reward: wallpaper ahri_10 (until sunrise/sunset)");
    s_dlgMsg = dlgLabel(s_dlg, 10, 152, 300, 0x9CA3AF, LM_SM_FONT);
    lv_label_set_text(s_dlgMsg, have ? "Trade 1 copy?" : "Summon it first!");
    s_dlgTrade = dlgButton(s_dlg, 40, 190, 100, "Trade", 0x00E060, have > 0, daruCb, 1);
    dlgButton(s_dlg, 180, 190, 100, "Close", 0x9CA3AF, true, daruCb, 2);
}

// Luka (id 6): kho video YouTube (pool = chưa phát, used = đã phát) + công tắc tự mở YouTube sau khi khởi động
static void ytRefresh() {
    if (!s_dlgA) return;
    YouTubeEx &y = YouTubeEx::getInstance();
    char b[48];
    snprintf(b, sizeof(b), "Pool: %d   Used: %d", y.poolCount(), y.usedCount());
    lv_label_set_text(s_dlgA, b);
}

static void ytCb(lv_event_t *e) {
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    if (!s_dlg) return;
    if (code == 3) {                                                  // công tắc
        YouTubeEx::getInstance().setAutoOpen(lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED));
        return;
    }
    if (code == 1 || code == 2) {                                     // sửa pool / used: xóa hộp thoại trước, mở lớp phủ ở tick kế (đỡ chồng bộ nhớ)
        s_pendEdit = code + 1;                                        // kind 2 = pool, 3 = used
        s_pendAt = lv_tick_get() + 60;
        if (!s_pendAt) s_pendAt = 1;
    }
    closeDlg();
}

static void openYtDlg(lv_obj_t *parent) {
    openDlg(parent, "LUKA :: YouTube kho", 0xFF9ACD);
    s_dlgA = dlgLabel(s_dlg, 10, 36, 300, 0xFFC21A);
    ytRefresh();
    lv_obj_t *l = dlgLabel(s_dlg, 10, 66, 220, 0xC8E6FF);
    lv_label_set_text(l, "Auto-open YouTube");
    lv_obj_t *sw = lv_switch_create(s_dlg);
    lv_obj_set_size(sw, 46, 24);
    lv_obj_set_pos(sw, 262, 62);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x00E060), LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (YouTubeEx::getInstance().autoOpen()) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, ytCb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)3);
    lv_obj_t *info = dlgLabel(s_dlg, 10, 94, 300, 0x9CA3AF, LM_SM_FONT);
    lv_label_set_long_mode(info, LV_LABEL_LONG_WRAP);
    lv_label_set_text(info, "ON: once per boot, 8 s after WiFi connects, send the TV an open-YouTube command with the next video ID from Pool.");
    dlgButton(s_dlg, 10, 146, 148, "Edit Pool", 0x00E5CC, true, ytCb, 1);
    dlgButton(s_dlg, 162, 146, 148, "Edit Used", 0x00E5CC, true, ytCb, 2);
    dlgButton(s_dlg, 110, 190, 100, "Close", 0x9CA3AF, true, ytCb, 4);
}

static void buildGate(lv_obj_t *parent);

// Avatar: chạm = sự kiện riêng; giữ = sự kiện phụ. Kurisu (voice key: chạm, đổi mật mã: giữ) và Okabe (NVS, giữ) phải nhập mật mã trước.
static void avatarCb(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_CLICKED && code != LV_EVENT_LONG_PRESSED) return;
    if (s_gate || s_editor || s_dlg || s_pendEdit || !s_avatar) return;   // đang có lớp phủ khác
    lv_obj_t *parent = lv_obj_get_parent(s_avatar);
    if (code == LV_EVENT_LONG_PRESSED) {
        if (s_memberId == 1) { s_gateFor = 1; buildGate(parent); }     // 001 Okabe (giữ): mật mã -> xem/sửa NVS
        else if (s_isKey)    { s_gateFor = 3; buildGate(parent); }     // 004 Kurisu (giữ): mật mã hiện tại -> đổi mật mã
        return;
    }
    if (s_isKey)               { s_gateFor = 2; buildGate(parent); }   // thành viên key: mật mã -> sửa voice key
    else if (s_memberId == 2)  openMayuriDlg(parent);                  // 002 Mayuri: tokens thưởng từ mood + hạn mức ngày
    else if (s_memberId == 3)  openDaruDlg(parent);                    // 003 Daru: đổi thẻ law lấy thưởng
    else if (s_memberId == 6)  openYtDlg(parent);                      // 006 Luka: kho YouTube (pool / used) + tự mở sau khởi động
}

static void gateCancelCb(lv_event_t *e) {
    if (s_openAt || s_backAt || !s_gate) return;
    s_backAt = lv_tick_get();
    if (!s_backAt) s_backAt = 1;
}

static void gateReadyCb(lv_event_t *e) {
    if (s_openAt || s_backAt || !s_gateTa) return;
    const char *txt = lv_textarea_get_text(s_gateTa);
    char pc[PASSCODE_MAX + 1];
    passGet(pc, sizeof(pc));
    if (txt && strcmp(txt, pc) == 0) {
        lv_label_set_text(s_gateMsg, QUANTUM_ENCRYPTION_SALT);
        lv_obj_set_style_text_color(s_gateMsg, lv_color_hex(0x7CFFB0), 0);
        s_openAt = lv_tick_get() + 1100;
        if (!s_openAt) s_openAt = 1;
    } else {
        lv_label_set_text(s_gateMsg, "ACCESS DENIED");
        lv_obj_set_style_text_color(s_gateMsg, lv_color_hex(0xFF6060), 0);
        s_backAt = lv_tick_get() + 800;
        if (!s_backAt) s_backAt = 1;
    }
}

// Ổ khóa vẽ bằng đối tượng (font Montserrat không có biểu tượng khóa)
static void drawLock(lv_obj_t *parent, lv_coord_t cx, lv_coord_t y) {
    lv_obj_t *sh = lv_obj_create(parent);                     // vòng quai khóa
    lv_obj_remove_style_all(sh);
    lv_obj_set_size(sh, 24, 30);
    lv_obj_set_pos(sh, cx - 12, y);
    lv_obj_set_style_border_width(sh, 4, 0);
    lv_obj_set_style_border_color(sh, lv_color_white(), 0);
    lv_obj_set_style_radius(sh, 12, 0);
    lv_obj_clear_flag(sh, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *bd = lv_obj_create(parent);                     // thân khóa
    lv_obj_remove_style_all(bd);
    lv_obj_set_size(bd, 38, 26);
    lv_obj_set_pos(bd, cx - 19, y + 20);
    lv_obj_set_style_bg_opa(bd, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bd, lv_color_white(), 0);
    lv_obj_set_style_radius(bd, 4, 0);
    lv_obj_clear_flag(bd, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *kh = lv_obj_create(bd);                         // lỗ khóa
    lv_obj_remove_style_all(kh);
    lv_obj_set_size(kh, 6, 10);
    lv_obj_align(kh, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_opa(kh, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(kh, lv_color_hex(0x0A2A8A), 0);
    lv_obj_set_style_radius(kh, 3, 0);
}

static void buildGate(lv_obj_t *parent) {
    s_openAt = s_backAt = 0;
    s_gate = lv_obj_create(parent);
    lv_obj_remove_style_all(s_gate);
    lv_obj_set_size(s_gate, 320, 240);
    lv_obj_set_pos(s_gate, 0, 0);
    lv_obj_set_style_bg_opa(s_gate, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_gate, lv_color_hex(0x0A2A8A), 0);   // nền xanh dương
    lv_obj_clear_flag(s_gate, LV_OBJ_FLAG_SCROLLABLE);

    drawLock(s_gate, 160, 8);

    s_gateTa = lv_textarea_create(s_gate);
    lv_obj_set_size(s_gateTa, 150, 34);
    lv_obj_set_pos(s_gateTa, 85, 60);
    lv_textarea_set_one_line(s_gateTa, true);
    lv_textarea_set_password_mode(s_gateTa, true);
    lv_textarea_set_accepted_chars(s_gateTa, "0123456789");
    lv_textarea_set_max_length(s_gateTa, 8);
    lv_textarea_set_placeholder_text(s_gateTa, "PASSCODE");
    lv_obj_set_style_text_align(s_gateTa, LV_TEXT_ALIGN_CENTER, 0);

    s_gateMsg = lv_label_create(s_gate);
    lv_obj_set_width(s_gateMsg, 300);
    lv_obj_set_pos(s_gateMsg, 10, 100);
    lv_obj_set_style_text_align(s_gateMsg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(s_gateMsg, lv_color_hex(0xBBD0FF), 0);
    lv_label_set_text(s_gateMsg, "ENTER PASSCODE");

    lv_obj_t *kb = lv_keyboard_create(s_gate);
    lv_obj_set_size(kb, 320, 118);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_NUMBER);
    lv_keyboard_set_textarea(kb, s_gateTa);
    lv_obj_add_event_cb(kb, gateReadyCb, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(kb, gateCancelCb, LV_EVENT_CANCEL, nullptr);

    lv_obj_t *x = lv_obj_create(s_gate);                       // nút X: thoát không cần nhập mã
    lv_obj_remove_style_all(x);
    lv_obj_set_size(x, 36, 36);
    lv_obj_set_pos(x, 320 - 36 - 4, 4);
    lv_obj_clear_flag(x, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(x, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(x, gateCancelCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *xl = lv_label_create(x);
    lv_obj_set_style_text_font(xl, LM_TITLE_FONT, 0);
    lv_obj_set_style_text_color(xl, lv_color_hex(0xBBD0FF), 0);
    lv_label_set_text(xl, "X");
    lv_obj_center(xl);
}


LabMembersScreen::LabMembersScreen(size_t startIdx) {
    current_idx = (startIdx < fg11::LabMembers::count()) ? startIdx : 0;
}

LabMembersScreen::~LabMembersScreen() {
    destroy();
}

void LabMembersScreen::destroy() {
    s_gate = s_gateTa = s_gateMsg = nullptr;
    s_editor = s_editTa = s_editMsg = nullptr;
    s_dlg = s_dlgA = s_dlgB = s_dlgMsg = s_dlgTrade = nullptr;
    s_avatar = nullptr;
    s_memberId = 0;
    s_isKey = false;
    s_openAt = s_backAt = s_closeAt = 0;
    s_gateFor = 0;
    s_pendEdit = 0; s_pendAt = 0; s_ytBack = false; s_editKind = 0;
    top_bar = top_lbl = idx_lbl = nullptr;
    hdr_box = hdr_lbl = nullptr;
    card_box = code_box = code_lbl = role_lbl = wl_lbl = quote_lbl = nullptr;
    prev_btn = next_btn = nullptr;
    avatar_img = nullptr;
    for (size_t i = 0; i < fg11::LAB_MEMBER_COUNT; i++) dots[i] = nullptr;
    BaseScreen::destroy();
}

void LabMembersScreen::prev_btn_cb(lv_event_t *e) {
    LabMembersScreen *s = static_cast<LabMembersScreen *>(lv_event_get_user_data(e));
    if (s && lv_event_get_code(e) == LV_EVENT_CLICKED) {
        s->showMember(fg11::LabMembers::prevIndex(s->current_idx));
    }
}

void LabMembersScreen::next_btn_cb(lv_event_t *e) {
    LabMembersScreen *s = static_cast<LabMembersScreen *>(lv_event_get_user_data(e));
    if (s && lv_event_get_code(e) == LV_EVENT_CLICKED) {
        s->showMember(fg11::LabMembers::nextIndex(s->current_idx));
    }
}

void LabMembersScreen::dot_btn_cb(lv_event_t *e) {
    LabMembersScreen *s = static_cast<LabMembersScreen *>(lv_event_get_user_data(e));
    if (!s || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    size_t idx = (size_t)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    s->showMember(idx);
}

void LabMembersScreen::build(lv_obj_t *parent) {
    // Không set bg_color cho screen_obj để UIManager tự áp theme/hình nền theo giờ
    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // ------------------------------------------------------------------------
    // 1. THANH TIÊU ĐỀ TRÊN CÙNG (y=4..26)
    // ------------------------------------------------------------------------
    top_bar = lv_obj_create(screen_obj);
    lv_obj_remove_style_all(top_bar);
    lv_obj_set_pos(top_bar, 6, 4);
    lv_obj_set_size(top_bar, 308, 22);
    lv_obj_clear_flag(top_bar, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    top_lbl = lv_label_create(top_bar);
    lv_obj_set_style_text_font(top_lbl, LM_SM_FONT, 0);
    lv_obj_set_style_text_color(top_lbl, lv_color_hex(0xFF9922), 0);
    lv_label_set_text(top_lbl, "// FG_LAB_#11 :: MEMBER_DB");
    lv_obj_align(top_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    idx_lbl = lv_label_create(top_bar);
    lv_obj_set_style_text_font(idx_lbl, LM_SM_FONT, 0);
    lv_obj_set_style_text_color(idx_lbl, lv_color_hex(0x9BE7FF), 0);
    lv_obj_align(idx_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    // Avatar đứng bên trái (cao bằng cụm họ tên + hồ sơ: y=28..202), viền theo màu thành viên (renderCurrent)
    avatar_img = lv_img_create(screen_obj);
    lv_obj_set_pos(avatar_img, LM_AV_X, LM_AV_Y);
    lv_obj_set_size(avatar_img, LAB_AVATAR_W, LAB_AVATAR_H);
    lv_obj_set_style_border_width(avatar_img, 1, 0);
    lv_obj_set_style_radius(avatar_img, 3, 0);
    lv_obj_add_flag(avatar_img, LV_OBJ_FLAG_CLICKABLE);       // chạm = sự kiện riêng của thành viên (avatarCb)
    lv_obj_add_event_cb(avatar_img, avatarCb, LV_EVENT_ALL, nullptr);
    s_avatar = avatar_img;
    s_daruWant = WibuGachaEx::getInstance().pickDaruWant();   // Daru muốn thẻ khác mỗi lần vào màn

    // ------------------------------------------------------------------------
    // 2. THANH HỌ TÊN + SỐ HIỆU (y=28..56)
    // ------------------------------------------------------------------------
    hdr_box = lv_obj_create(screen_obj);
    lv_obj_set_pos(hdr_box, LM_PANEL_X, 28);
    lv_obj_set_size(hdr_box, LM_PANEL_W, 28);
    lv_obj_set_style_bg_color(hdr_box, lv_color_hex(0x070B13), 0);
    lv_obj_set_style_bg_opa(hdr_box, LV_OPA_70, 0);
    lv_obj_set_style_border_width(hdr_box, 1, 0);
    lv_obj_set_style_radius(hdr_box, 4, 0);
    lv_obj_set_style_pad_hor(hdr_box, 8, 0);
    lv_obj_clear_flag(hdr_box, LV_OBJ_FLAG_SCROLLABLE);

    hdr_lbl = lv_label_create(hdr_box);
    lv_obj_set_style_text_font(hdr_lbl, LM_TITLE_FONT, 0);
    lv_obj_set_width(hdr_lbl, LM_IN_W);
    lv_obj_set_height(hdr_lbl, lv_font_get_line_height(LM_TITLE_FONT));   // chiều cao cố định = 1 dòng; dài hơn thì chạy chữ
    lv_label_set_long_mode(hdr_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_align(hdr_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    // ------------------------------------------------------------------------
    // 3. THẺ HỒ SƠ CHÍNH (y=60..202)
    // ------------------------------------------------------------------------
    card_box = lv_obj_create(screen_obj);
    lv_obj_set_pos(card_box, LM_PANEL_X, 60);
    lv_obj_set_size(card_box, LM_PANEL_W, 142);
    lv_obj_set_style_bg_color(card_box, lv_color_hex(0x060912), 0);
    lv_obj_set_style_bg_opa(card_box, LV_OPA_60, 0);
    lv_obj_set_style_border_width(card_box, 1, 0);
    lv_obj_set_style_radius(card_box, 5, 0);
    lv_obj_set_style_pad_all(card_box, 8, 0);
    lv_obj_clear_flag(card_box, LV_OBJ_FLAG_SCROLLABLE);


    // Huy hiệu Codename
    code_box = lv_obj_create(card_box);
    lv_obj_set_pos(code_box, 0, 0);
    lv_obj_set_size(code_box, LM_IN_W, 22);
    lv_obj_set_style_bg_opa(code_box, LV_OPA_40, 0);
    lv_obj_set_style_border_width(code_box, 1, 0);
    lv_obj_set_style_radius(code_box, 3, 0);
    lv_obj_set_style_pad_hor(code_box, 6, 0);
    lv_obj_clear_flag(code_box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    code_lbl = lv_label_create(code_box);
    lv_obj_set_style_text_font(code_lbl, LM_BODY_FONT, 0);
    lv_obj_set_width(code_lbl, LM_IN_W - 14);
    lv_obj_set_height(code_lbl, lv_font_get_line_height(LM_BODY_FONT));
    lv_label_set_long_mode(code_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_align(code_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    // Vai trò (Role)
    role_lbl = lv_label_create(card_box);
    lv_obj_set_style_text_font(role_lbl, LM_BODY_FONT, 0);
    lv_obj_set_style_text_color(role_lbl, lv_color_hex(0xC8E6FF), 0);
    lv_obj_set_width(role_lbl, LM_IN_W);
    lv_obj_set_height(role_lbl, lv_font_get_line_height(LM_BODY_FONT));
    lv_label_set_long_mode(role_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_pos(role_lbl, 0, 28);

    // Dòng Worldline / Divergence note
    wl_lbl = lv_label_create(card_box);
    lv_obj_set_style_text_font(wl_lbl, LM_SM_FONT, 0);
    lv_obj_set_style_text_color(wl_lbl, lv_color_hex(0xFFB000), 0);
    lv_obj_set_width(wl_lbl, LM_IN_W);
    lv_obj_set_height(wl_lbl, lv_font_get_line_height(LM_SM_FONT));
    lv_label_set_long_mode(wl_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_pos(wl_lbl, 0, 48);

    // Đường kẻ phân cách
    lv_obj_t *sep = lv_obj_create(card_box);
    lv_obj_set_size(sep, LM_IN_W, 1);
    lv_obj_set_pos(sep, 0, 66);
    lv_obj_set_style_bg_color(sep, lv_color_hex(0x334455), 0);
    lv_obj_set_style_border_width(sep, 0, 0);
    lv_obj_clear_flag(sep, LV_OBJ_FLAG_CLICKABLE);

    // Câu thoại đặc trưng (Iconic Line)
    quote_lbl = lv_label_create(card_box);
    lv_obj_set_style_text_font(quote_lbl, LM_BODY_FONT, 0);
    lv_obj_set_style_text_color(quote_lbl, lv_color_hex(0x55FFDD), 0);
    lv_obj_set_style_text_line_space(quote_lbl, 3, 0);
    lv_obj_set_width(quote_lbl, LM_IN_W);
    lv_obj_set_height(quote_lbl, 52);
    lv_label_set_long_mode(quote_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(quote_lbl, 0, 74);


    // ------------------------------------------------------------------------
    // 4. THANH ĐIỀU HƯỚNG ĐÁY: < PREV | 8 CHẤM CHỌN NHANH | NEXT > (y=207..235)
    // ------------------------------------------------------------------------
    prev_btn = lv_btn_create(screen_obj);
    lv_obj_set_pos(prev_btn, 6, 207);
    lv_obj_set_size(prev_btn, 68, 28);
    lv_obj_set_style_bg_color(prev_btn, lv_color_hex(0x0B101D), 0);
    lv_obj_set_style_border_color(prev_btn, lv_color_hex(0x00CCAA), 0);
    lv_obj_set_style_border_width(prev_btn, 1, 0);
    lv_obj_set_style_radius(prev_btn, 4, 0);
    lv_obj_add_event_cb(prev_btn, prev_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *pl = lv_label_create(prev_btn);
    lv_obj_set_style_text_font(pl, LM_SM_FONT, 0);
    lv_label_set_text(pl, "< PREV");
    lv_obj_center(pl);

    next_btn = lv_btn_create(screen_obj);
    lv_obj_set_pos(next_btn, 246, 207);
    lv_obj_set_size(next_btn, 68, 28);
    lv_obj_set_style_bg_color(next_btn, lv_color_hex(0x0B101D), 0);
    lv_obj_set_style_border_color(next_btn, lv_color_hex(0x00CCAA), 0);
    lv_obj_set_style_border_width(next_btn, 1, 0);
    lv_obj_set_style_radius(next_btn, 4, 0);
    lv_obj_add_event_cb(next_btn, next_btn_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *nl = lv_label_create(next_btn);
    lv_obj_set_style_text_font(nl, LM_SM_FONT, 0);
    lv_label_set_text(nl, "NEXT >");
    lv_obj_center(nl);

    // 8 chấm chỉ số ở giữa (x = 86 .. 234, mỗi chấm bấm trực tiếp được)
    for (size_t i = 0; i < fg11::LAB_MEMBER_COUNT; i++) {
        dots[i] = lv_obj_create(screen_obj);
        lv_obj_remove_style_all(dots[i]);
        lv_obj_set_size(dots[i], 12, 12);
        lv_obj_set_pos(dots[i], (lv_coord_t)(86 + i * 19), 215);
        lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
        lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_add_flag(dots[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(dots[i], (void *)(intptr_t)i);
        lv_obj_add_event_cb(dots[i], dot_btn_cb, LV_EVENT_CLICKED, this);
    }

    renderCurrent();             // vào màn hình không cần mật mã; chỉ chạm avatar Okabe / Kurisu mới hỏi (avatarCb)
}

void LabMembersScreen::renderCurrent() {
    if (!screen_obj) return;
    fg11::LabMemberRecord rec;
    if (!fg11::LabMembers::getRecord(current_idx, rec)) return;

    lv_color_t acc = lv_color_hex(rec.accentHex);

    if (idx_lbl) lv_label_set_text_fmt(idx_lbl, "[ %u / %u ]",
                                       (unsigned)(current_idx + 1),
                                       (unsigned)fg11::LabMembers::count());

    if (avatar_img) {
        unsigned ai = rec.id >= 1 ? (unsigned)rec.id - 1 : 0;            // avatar i = thành viên id i+1
        if (ai < LAB_AVATAR_COUNT) lv_img_set_src(avatar_img, LAB_AVATARS[ai]);
        lv_obj_set_style_border_color(avatar_img, acc, 0);
        s_memberId = rec.id;
    }
    if (hdr_box) lv_obj_set_style_border_color(hdr_box, acc, 0);
    if (card_box) lv_obj_set_style_border_color(card_box, acc, 0);
    if (hdr_lbl) {
        char hbuf[64];
        fg11::LabMembers::formatHeaderLine(rec, hbuf, sizeof(hbuf));
        lv_label_set_text(hdr_lbl, hbuf);
        lv_obj_set_style_text_color(hdr_lbl, acc, 0);
    }

    s_accent = acc;
    {   // thành viên giữ voice key
        char hb[64];
        fg11::LabMembers::formatHeaderLine(rec, hb, sizeof(hb));
        bool key = false;
        if (LM_KEY_MEMBER_INDEX >= 0) key = (current_idx == (size_t)LM_KEY_MEMBER_INDEX);
        else {
            auto has = [](const char *h, const char *n) {
                if (!h) return false;
                size_t nl = strlen(n);
                for (; *h; h++) { size_t i = 0; while (i < nl && h[i] && tolower((unsigned char)h[i]) == tolower((unsigned char)n[i])) i++; if (i == nl) return true; }
                return false;
            };
            key = has(hb, "kurisu") || has(rec.codename, "kurisu") || has(hb, "makise");
        }
        s_isKey = key;
    }
    lmKeyRefresh();
    if (code_box) {
        lv_obj_set_style_bg_color(code_box, acc, 0);
        lv_obj_set_style_border_color(code_box, acc, 0);
    }
    if (code_lbl) {
        char cbuf[48];
        snprintf(cbuf, sizeof(cbuf), "CODENAME: %s", rec.codename ? rec.codename : "");
        lv_label_set_text(code_lbl, cbuf);
        lv_obj_set_style_text_color(code_lbl, lv_color_hex(0xFFFFFF), 0);
    }
    if (role_lbl) {
        char rbuf[64];
        snprintf(rbuf, sizeof(rbuf), "ROLE: %s", rec.roleTitle ? rec.roleTitle : "");
        lv_label_set_text(role_lbl, rbuf);
    }
    if (wl_lbl) {
        char wbuf[72];
        fg11::LabMembers::formatWorldlineTag(rec, wbuf, sizeof(wbuf));
        lv_label_set_text(wl_lbl, wbuf);
    }
    if (quote_lbl) {
        char qbuf[128];
        snprintf(qbuf, sizeof(qbuf), "\"%s\"", rec.iconicLine ? rec.iconicLine : "");
        lv_label_set_text(quote_lbl, qbuf);
    }

    for (size_t i = 0; i < fg11::LAB_MEMBER_COUNT; i++) {
        if (!dots[i]) continue;
        bool active = (i == current_idx);
        lv_obj_set_style_bg_color(dots[i], active ? acc : lv_color_hex(0x2A3548), 0);
        lv_obj_set_size(dots[i], active ? 14 : 10, active ? 14 : 10);
        lv_obj_set_pos(dots[i], (lv_coord_t)(86 + i * 19 - (active ? 1 : 0)), active ? 214 : 216);
    }
}

void LabMembersScreen::showMember(size_t index) {
    if (index >= fg11::LabMembers::count()) return;
    current_idx = index;
    renderCurrent();
}

void LabMembersScreen::focusFromContext(const char *text) {
    showMember(fg11::LabMembers::resolveFocusMember(text));
}

void LabMembersScreen::tick() {
    uint32_t now = lv_tick_get();

    // Lớp phủ mật mã: đúng -> gỡ lớp phủ rồi mở chức năng đã chọn; sai / bấm X -> chỉ gỡ lớp phủ (xóa ở đây, không trong callback bàn phím)
    if (s_openAt && (int32_t)(now - s_openAt) >= 0) {
        s_openAt = 0;
        if (s_gate) { lv_obj_del(s_gate); s_gate = s_gateTa = s_gateMsg = nullptr; }
        int what = s_gateFor;
        s_gateFor = 0;
        if (screen_obj && !s_editor && !s_dlg) {
            if (what == 2)      buildEditor(screen_obj, 0);
            else if (what == 3) buildEditor(screen_obj, 1);
            else if (what == 1) openNvsDlg(screen_obj);
        }
        return;
    }
    if (s_backAt && (int32_t)(now - s_backAt) >= 0) {
        s_backAt = 0;
        s_gateFor = 0;
        if (s_gate) { lv_obj_del(s_gate); s_gate = s_gateTa = s_gateMsg = nullptr; }
        return;
    }

    // Lớp phủ sửa key: lưu/hủy xong thì đóng (xóa ngoài callback của bàn phím)
    if (s_closeAt && (int32_t)(now - s_closeAt) >= 0) {
        s_closeAt = 0;
        if (s_editor) { lv_obj_del(s_editor); s_editor = s_editTa = s_editMsg = nullptr; }
        lmKeyRefresh();                                       // có key -> viền card_box xanh
        if (s_ytBack) { s_ytBack = false; if (screen_obj && !s_dlg) openYtDlg(screen_obj); }   // sửa danh sách xong: quay lại hộp thoại Luka (số liệu mới)
    }
    if (s_pendEdit && (int32_t)(now - s_pendAt) >= 0 && !s_dlg && !s_editor) {   // Luka: Edit Pool / Edit Used (sau khi hộp thoại đã bị xóa)
        int k = s_pendEdit;
        s_pendEdit = 0; s_pendAt = 0;
        s_ytBack = true;
        if (screen_obj) buildEditor(screen_obj, k);
    }
}