#ifndef AI_CHAT_SCREEN_H
#define AI_CHAT_SCREEN_H

#include "BaseScreen.h"

class AIChatScreen : public BaseScreen {
private:
    lv_obj_t *chat_container = nullptr;
    lv_obj_t *chat_textarea = nullptr;
    lv_obj_t *input_textarea = nullptr;
    lv_obj_t *mic_btn; // Thêm nút Micro giao diện
    lv_obj_t *mic_lbl;
    lv_obj_t *kb; // Bàn phím ảo LVGL

    // Hàm tĩnh xử lý sự kiện nút bấm (Cầu nối giữa LVGL C-style callback và C++ OOP)
    static void send_btn_event_cb(lv_event_t *e);
    static void mic_btn_event_cb(lv_event_t *e); // Callback cho nút Mic
    static void input_ta_event_cb(lv_event_t *e);
    static void kb_event_cb(lv_event_t *e);

public:
    AIChatScreen();
    ~AIChatScreen();

    
    // Override phương thức build từ BaseScreen
    void build(lv_obj_t *parent = nullptr) override;

    // Các hàm cập nhật phản hồi từ AI Core
    void updateChat(const String &response);
    void checkAIResponse();

    // Hàm gọi liên tục trong vòng lặp chính để cập nhật trạng thái AI & UI
    void tick();
};

#endif