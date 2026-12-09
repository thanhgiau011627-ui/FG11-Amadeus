#include "AIChatScreen.h"
#include "AIChatManager.h"
#include "UIManager.h"
#include "TaskManager.h"
#include "AICore.h"

LV_FONT_DECLARE(vietnamese_font);

#if defined(LV_FONT_MONTSERRAT_10) && LV_FONT_MONTSERRAT_10
  #define CHAT_HUD_FONT (&lv_font_montserrat_10)
#else
  #define CHAT_HUD_FONT (LV_FONT_DEFAULT)
#endif

static bool s_recUiActive = false;
static lv_obj_t *s_connBadge = nullptr;
static int8_t s_lastConnState = -1;
static bool s_micLong = false;     // giữ nút MIC đã kích hoạt: bỏ qua CLICKED đi kèm lúc nhả tay
static bool s_goAmadeus = false;   // yêu cầu chuyển sang màn Amadeus; thực hiện trong tick() (không xóa màn trong callback sự kiện)

// Giới hạn bộ đệm chat_textarea (~650 byte cuối, an toàn UTF-8) để pool LVGL không bao giờ bị đầy
static void appendChatLog(lv_obj_t *ta, const char *txt) {
    if (!ta || !txt || !*txt) return;
    const char *cur = lv_textarea_get_text(ta);
    size_t curLen = cur ? strlen(cur) : 0;
    size_t addLen = strlen(txt);
    const size_t MAX_CHAT_CHARS = 650;

    if (curLen + addLen > MAX_CHAT_CHARS) {
        size_t keep = (addLen < MAX_CHAT_CHARS) ? (MAX_CHAT_CHARS - addLen) : 0;
        String tail;
        if (keep > 0 && curLen > keep) {
            const char *p = cur + (curLen - keep);
            const char *nl = strchr(p, '\n');
            if (nl && nl[1]) {
                p = nl + 1;
            } else {
                while ((*p & 0xC0) == 0x80) p++;
            }
            tail = p;
        }
        tail += txt;
        lv_textarea_set_text(ta, tail.c_str());
    } else {
        lv_textarea_add_text(ta, txt);
    }
    lv_textarea_set_cursor_pos(ta, LV_TEXTAREA_CURSOR_LAST);
}

static void setKeyboardOpen(AIChatScreen *screen, lv_obj_t *chat_container, lv_obj_t *chat_ta,
                            lv_obj_t *input_ta, lv_obj_t *kb, bool open) {
    if (!screen || !kb || !chat_container || !chat_ta || !input_ta) return;
    if (open) {
        lv_keyboard_set_textarea(kb, input_ta);
        lv_obj_clear_flag(kb, LV_OBJ_FLAG_HIDDEN);
        // Vùng khả dụng dưới StatusBar là 222px; kb ở đáy chiếm 118px -> khung chat còn 100px ở trên
        lv_obj_set_size(chat_container, 312, 100);
        lv_obj_align(chat_container, LV_ALIGN_TOP_MID, 0, 2);
        lv_obj_set_size(chat_ta, 300, 38);
    } else {
        lv_keyboard_set_textarea(kb, nullptr);
        lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_state(input_ta, LV_STATE_FOCUSED);
        lv_obj_set_size(chat_container, 312, 216);
        lv_obj_align(chat_container, LV_ALIGN_TOP_MID, 0, 2);
        lv_obj_set_size(chat_ta, 300, 154);
    }
    lv_textarea_set_cursor_pos(chat_ta, LV_TEXTAREA_CURSOR_LAST);
}

AIChatScreen::AIChatScreen() {
    screen_obj = nullptr;
    chat_container = nullptr;
    chat_textarea = nullptr;
    input_textarea = nullptr;
    mic_btn = nullptr;
    mic_lbl = nullptr;
    kb = nullptr;
    s_recUiActive = false;
    s_connBadge = nullptr;
    s_lastConnState = -1;
    s_micLong = false;
    s_goAmadeus = false;

    AICore::getInstance().beginAudioStreamSession();
}

AIChatScreen::~AIChatScreen() {
    s_connBadge = nullptr;
    AICore::getInstance().closeSession();
    AIChatManager::getInstance().clearHistory();
    destroy();
}

void AIChatScreen::input_ta_event_cb(lv_event_t *e) {
    AIChatScreen *screen = static_cast<AIChatScreen *>(lv_event_get_user_data(e));
    lv_event_code_t code = lv_event_get_code(e);
    if (!screen || !screen->kb) return;

    // FOCUSED chỉ phát khi ô nhập NHẬN focus. Giờ không còn DEFOCUSED để trả focus, nên sau khi đóng bàn phím ô nhập vẫn là ô đang
    // focus: chạm lại không phát FOCUSED nữa. Vì vậy mở bàn phím cả khi CLICKED (chạm vào ô) lúc bàn phím đang ẩn.
    if (code == LV_EVENT_FOCUSED || (code == LV_EVENT_CLICKED && lv_obj_has_flag(screen->kb, LV_OBJ_FLAG_HIDDEN))) {
        setKeyboardOpen(screen, screen->chat_container, screen->chat_textarea,
                        screen->input_textarea, screen->kb, true);
    }
    // KHÔNG đóng bàn phím khi mất focus: chạm SEND/MIC làm ô nhập mất focus NGAY LÚC NHẤN, bố cục co giãn dưới ngón tay
    // (hàng nút nhảy xuống đáy) nên lúc nhả tay nút đã chạy mất => không có CLICKED. Bàn phím đóng khi: bấm OK/hủy trên bàn phím,
    // gửi xong, hoặc chạm vào khung hội thoại (xem build()).
}

void AIChatScreen::kb_event_cb(lv_event_t *e) {
    AIChatScreen *screen = static_cast<AIChatScreen *>(lv_event_get_user_data(e));
    lv_event_code_t code = lv_event_get_code(e);
    if (!screen) return;

    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        setKeyboardOpen(screen, screen->chat_container, screen->chat_textarea,
                        screen->input_textarea, screen->kb, false);
    }
}

void AIChatScreen::send_btn_event_cb(lv_event_t *e) {
    AIChatScreen *screen = static_cast<AIChatScreen *>(lv_event_get_user_data(e));
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_CLICKED && screen) {
        const char *user_prompt = lv_textarea_get_text(screen->input_textarea);
        if (!user_prompt || strlen(user_prompt) == 0) return;

        if (!AICore::getInstance().isConnected()) {
            appendChatLog(screen->chat_textarea, "\n[SYS] Chưa kết nối Gemini Live!\n");
            return;
        }

        String sentText(user_prompt);
        String block = "\nUser: " + sentText + "\nAmadeus: ...\n";
        appendChatLog(screen->chat_textarea, block.c_str());

        AICore::getInstance().sendTextMessage(sentText);
        lv_textarea_set_text(screen->input_textarea, "");

        setKeyboardOpen(screen, screen->chat_container, screen->chat_textarea,
                        screen->input_textarea, screen->kb, false);
    }
}

static void resetMicUi(lv_obj_t *mic_lbl, lv_obj_t *mic_btn) {
    if (mic_lbl) lv_label_set_text(mic_lbl, "MIC");
    if (mic_btn) {
        lv_obj_set_style_bg_color(mic_btn, lv_color_hex(0x0B101D), 0);
        lv_obj_set_style_border_color(mic_btn, lv_color_hex(0xFF3366), 0);
    }
    s_recUiActive = false;
}

void AIChatScreen::mic_btn_event_cb(lv_event_t *e) {
    AIChatScreen *screen = static_cast<AIChatScreen *>(lv_event_get_user_data(e));
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_LONG_PRESSED) {   // giữ nút MIC: sang màn Amadeus
        s_micLong = true;
        s_goAmadeus = true;
        return;
    }
    if (code == LV_EVENT_CLICKED && screen) {
        if (s_micLong) { s_micLong = false; return; }   // nhả tay sau khi giữ: không tính là bấm
        if (AIChatManager::getInstance().getState() == CHAT_LISTENING) {
            AIChatManager::getInstance().stopAndSend();
            resetMicUi(screen->mic_lbl, screen->mic_btn);
            return;
        }

        if (!AICore::getInstance().isConnected()) {
            appendChatLog(screen->chat_textarea, "\n[SYS] Chưa kết nối Gemini Live!\n");
            return;
        }

        AIChatManager::getInstance().startListening();
        if (AIChatManager::getInstance().getState() == CHAT_LISTENING) {
            lv_label_set_text(screen->mic_lbl, "REC");
            lv_obj_set_style_bg_color(screen->mic_btn, lv_color_hex(0xFF0055), 0);
            lv_obj_set_style_border_color(screen->mic_btn, lv_color_hex(0xFFFFFF), 0);
            appendChatLog(screen->chat_textarea, "\n[SYS] Đang thu âm...\n");
            s_recUiActive = true;
        }
    }
}

void AIChatScreen::build(lv_obj_t *parent) {
    // Không set bg_color cho screen_obj để UIManager tự áp nền theo giờ
    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // Khung Terminal vừa khít vùng 320x222 dưới StatusBar (312x216 tại y=2)
    chat_container = lv_obj_create(screen_obj);
    lv_obj_set_size(chat_container, 312, 216);
    lv_obj_align(chat_container, LV_ALIGN_TOP_MID, 0, 2);
    lv_obj_set_style_bg_color(chat_container, lv_color_hex(0x060912), 0);
    lv_obj_set_style_bg_opa(chat_container, LV_OPA_20, 0);
    lv_obj_set_style_border_color(chat_container, lv_color_hex(0xFF8C1A), 0);
    lv_obj_set_style_border_width(chat_container, 1, 0);
    lv_obj_set_style_radius(chat_container, 4, 0);
    lv_obj_set_style_pad_all(chat_container, 5, 0);
    lv_obj_clear_flag(chat_container, LV_OBJ_FLAG_SCROLLABLE);

    // Thanh tiêu đề trên cùng
    lv_obj_t *title = lv_label_create(chat_container);
    lv_obj_set_style_text_font(title, CHAT_HUD_FONT, 0);
    lv_label_set_text(title, "// AMADEUS_TERM");
    lv_obj_set_style_text_color(title, lv_color_hex(0xFF9922), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 0, 0);

    s_connBadge = lv_label_create(chat_container);
    lv_obj_set_style_text_font(s_connBadge, CHAT_HUD_FONT, 0);
    lv_label_set_text(s_connBadge, "[CONNECTING]");
    lv_obj_set_style_text_color(s_connBadge, lv_color_hex(0x8888AA), 0);
    lv_obj_align(s_connBadge, LV_ALIGN_TOP_RIGHT, 0, 0);

    // Ô hiển thị hội thoại (tắt CLICK_FOCUSABLE để chạm cuộn không cướp focus bàn phím)
    chat_textarea = lv_textarea_create(chat_container);
    lv_obj_set_size(chat_textarea, 300, 154);
    lv_obj_align(chat_textarea, LV_ALIGN_TOP_MID, 0, 15);
    lv_textarea_set_text(chat_textarea, "> System ready. Waiting WS...\n");
    lv_obj_set_style_bg_color(chat_textarea, lv_color_hex(0x04070E), 0);
    lv_obj_set_style_bg_opa(chat_textarea, LV_OPA_40, 0);
    lv_obj_set_style_border_color(chat_textarea, lv_color_hex(0x164455), 0);
    lv_obj_set_style_border_width(chat_textarea, 1, 0);
    lv_obj_set_style_text_color(chat_textarea, lv_color_hex(0x55FFDD), 0);
    lv_obj_set_style_text_font(chat_textarea, &vietnamese_font, 0);
    lv_obj_set_style_pad_all(chat_textarea, 4, 0);
    lv_obj_clear_flag(chat_textarea, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_add_event_cb(chat_textarea, [](lv_event_t *e) {   // chạm khung hội thoại = đóng bàn phím
        AIChatScreen *sc = static_cast<AIChatScreen *>(lv_event_get_user_data(e));
        if (sc && sc->kb && !lv_obj_has_flag(sc->kb, LV_OBJ_FLAG_HIDDEN))
            setKeyboardOpen(sc, sc->chat_container, sc->chat_textarea, sc->input_textarea, sc->kb, false);
    }, LV_EVENT_CLICKED, this);

    // Hàng nhập lệnh + nút MIC + SEND (neo đáy chat_container)
    input_textarea = lv_textarea_create(chat_container);
    lv_obj_set_size(input_textarea, 188, 20);
    lv_obj_align(input_textarea, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_textarea_set_one_line(input_textarea, true);
    lv_textarea_set_placeholder_text(input_textarea, "Type...");
    lv_obj_set_style_bg_color(input_textarea, lv_color_hex(0x0B101D), 0);
    lv_obj_set_style_border_color(input_textarea, lv_color_hex(0x00CCAA), 0);
    lv_obj_set_style_border_width(input_textarea, 1, 0);
    lv_obj_set_style_text_color(input_textarea, lv_color_hex(0x55FFDD), 0);
    lv_obj_add_event_cb(input_textarea, input_ta_event_cb, LV_EVENT_ALL, this);

    mic_btn = lv_btn_create(chat_container);
    lv_obj_set_size(mic_btn, 50, 30);
    lv_obj_align(mic_btn, LV_ALIGN_BOTTOM_LEFT, 193, 0);
    lv_obj_add_event_cb(mic_btn, mic_btn_event_cb, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(mic_btn, mic_btn_event_cb, LV_EVENT_LONG_PRESSED, this);
    lv_obj_set_style_bg_color(mic_btn, lv_color_hex(0x0B101D), 0);
    lv_obj_set_style_border_color(mic_btn, lv_color_hex(0xFF3366), 0);
    lv_obj_set_style_border_width(mic_btn, 1, 0);

    mic_lbl = lv_label_create(mic_btn);
    lv_obj_set_style_text_font(mic_lbl, CHAT_HUD_FONT, 0);
    lv_label_set_text(mic_lbl, "MIC");
    lv_obj_center(mic_lbl);

    lv_obj_t *send_btn = lv_btn_create(chat_container);
    lv_obj_set_size(send_btn, 52, 30);
    lv_obj_align(send_btn, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    lv_obj_add_event_cb(send_btn, send_btn_event_cb, LV_EVENT_CLICKED, this);
    lv_obj_set_style_bg_color(send_btn, lv_color_hex(0x005544), 0);
    lv_obj_set_style_border_color(send_btn, lv_color_hex(0x00FFCC), 0);
    lv_obj_set_style_border_width(send_btn, 1, 0);

    lv_obj_t *btn_lbl = lv_label_create(send_btn);
    lv_obj_set_style_text_font(btn_lbl, CHAT_HUD_FONT, 0);
    lv_label_set_text(btn_lbl, "SEND");
    lv_obj_set_style_text_color(btn_lbl, lv_color_hex(0x55FFDD), 0);
    lv_obj_center(btn_lbl);

    // Bàn phím ảo LVGL ở đáy (ẩn mặc định)
    kb = lv_keyboard_create(screen_obj);
    lv_obj_set_size(kb, 320, 118);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_event_cb(kb, kb_event_cb, LV_EVENT_ALL, this);
    lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
}

void AIChatScreen::updateChat(const String &response) {
    if (chat_textarea) {
        String block = response + "\n\n";
        appendChatLog(chat_textarea, block.c_str());
    }
}

void AIChatScreen::checkAIResponse() {
    if (has_new_ai_response && chat_textarea != nullptr) {
        has_new_ai_response = false;

        String text = pending_ai_response;
        chatManager.addMessage("model", text);
        pending_ai_response = String();

        String block = "Amadeus: " + text + "\n\n";
        appendChatLog(chat_textarea, block.c_str());
    }
}

void AIChatScreen::tick() {
    if (screen_obj == nullptr) return;

    if (s_goAmadeus) {   // giữ nút MIC: dừng thu (nếu đang thu) rồi chuyển Amadeus. switchScreen xóa màn này: không đụng thành viên sau đó
        s_goAmadeus = false;
        if (AIChatManager::getInstance().getState() == CHAT_LISTENING) AIChatManager::getInstance().stopAndSend();
        UIManager::getInstance().switchScreen(AppScreenType::AMADEUS);
        return;
    }

    checkAIResponse();

    if (s_recUiActive && AIChatManager::getInstance().getState() != CHAT_LISTENING) {
        resetMicUi(mic_lbl, mic_btn);
    }

    // Cập nhật badge trạng thái kết nối ngay góc trên phải
    if (s_connBadge) {
        bool conn = AICore::getInstance().isConnected();
        int st = AIChatManager::getInstance().getState();
        int8_t code = !conn ? 0 : (st == CHAT_LISTENING ? 2 : (st == CHAT_PROCESSING ? 3 : 1));
        if (code != s_lastConnState) {
            s_lastConnState = code;
            switch (code) {
                case 0: lv_label_set_text(s_connBadge, "[OFFLINE]");  lv_obj_set_style_text_color(s_connBadge, lv_color_hex(0xFF4444), 0); break;
                case 2: lv_label_set_text(s_connBadge, "[REC]");      lv_obj_set_style_text_color(s_connBadge, lv_color_hex(0xFF3377), 0); break;
                case 3: lv_label_set_text(s_connBadge, "[THINKING]"); lv_obj_set_style_text_color(s_connBadge, lv_color_hex(0xFFB000), 0); break;
                default: lv_label_set_text(s_connBadge, "[LIVE]");    lv_obj_set_style_text_color(s_connBadge, lv_color_hex(0x55FFDD), 0); break;
            }
        }
    }
}