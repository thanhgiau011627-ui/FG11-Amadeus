#ifndef AI_CHAT_MANAGER_H
#define AI_CHAT_MANAGER_H

#include "FgPlatform.h"
#include <vector>

enum ChatState {
    CHAT_IDLE,
    CHAT_LISTENING, // Đang mở mic thu âm
    CHAT_PROCESSING,// Đang gọi API Gemini qua Core 0
    CHAT_SPEAKING   // Đang phát âm thanh qua loa
};

struct ChatMessage {
    String role; // "user" hoặc "model"
    String text;
};

class AIChatManager {
private:
    std::vector<ChatMessage> history;
    const size_t max_history_turns = 4; // Giới hạn cửa sổ trượt tối đa 4 cặp hội thoại

    ChatState currentState;
    String currentTranscript;

public:
    AIChatManager(); // Singleton pattern

    static AIChatManager& getInstance() {
        static AIChatManager instance;
        return instance;
    }

    void update(); // Chạy trong vòng lặp chính hoặc UI task
    
    void startListening(); // Tự động bật mic
    void stopAndSend();    // Dừng thu và gửi prompt lên AICore
    void pollMicrophone(); // Gọi liên tục trong vòng lặp để đọc dữ liệu từ mic

    ChatState getState() { return currentState; }

    void addMessage(const String& role, const String& text);
    void clearHistory();
};

// Khai báo instance toàn cục để dễ dàng gọi xuyên suốt hệ thống
extern AIChatManager chatManager;

#endif