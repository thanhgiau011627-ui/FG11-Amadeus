#include "AIChatManager.h"
#include "AudioDevice.h"
#include "AICore.h"

// Cờ do AICore.cpp đặt khi server gửi serverContent.turnComplete hoặc khi mất kết nối
extern volatile bool live_turn_complete;

AIChatManager chatManager;

// Thời điểm bắt đầu chờ server trả lời (timeout chống kẹt state)
static uint32_t processingSince = 0;

// Thống kê mic mỗi lần thu (in ra khi dừng). Xóa được khi đã kiểm tra xong mic.
static uint32_t micPolls = 0, micFrames = 0, micBytes = 0;
static int micPeak = 0;

AIChatManager::AIChatManager() {
    currentState = CHAT_IDLE;
    currentTranscript = String();
}

// Gọi đều đặn từ vòng lặp chính.
// Lưu ý: has_new_ai_response/pending_ai_response chỉ do AIChatScreen::checkAIResponse() xử lý
// (hiển thị chữ + lưu lịch sử). Ở đây KHÔNG đọc cờ đó nữa để tránh hai nơi tranh nhau.
void AIChatManager::update() {
    // 1) Model nói xong hoặc mất kết nối => cho phép bấm MIC lần tiếp theo
    if (live_turn_complete) {
        live_turn_complete = false;
        if (currentState != CHAT_LISTENING) {
            currentState = CHAT_IDLE;
        }
    }

    // 2) Mất kết nối trong lúc đang thu âm => tắt mic, về IDLE
    if (currentState == CHAT_LISTENING && !AICore::getInstance().isConnected()) {
        Serial.println("[AI Chat Manager] Mất kết nối khi đang thu -> dừng mic, về IDLE");
        AudioDevice::getInstance().stopMicStream();
        AICore::getInstance().stopAudioStreaming();
        currentState = CHAT_IDLE;
    }

    // 3) Chống kẹt: 20 giây không có turnComplete thì tự về IDLE
    if (currentState == CHAT_PROCESSING && (millis() - processingSince) > 20000) {
        currentState = CHAT_IDLE;
        Serial.println("[AI Chat Manager] Timeout chờ phản hồi -> IDLE");
    }
}

void AIChatManager::startListening() {
    if (!AICore::getInstance().isConnected()) {
        Serial.println("[Audio Manager] WS chưa sẵn sàng, không thể thu âm.");
        return;
    }

    currentState = CHAT_LISTENING;

    micPolls = 0; micFrames = 0; micBytes = 0; micPeak = 0;

    // Bật phần cứng micro (INMP441) qua I2S RX
    AudioDevice::getInstance().startMicStream();

    // Mở van truyền audio qua WebSocket đang mở sẵn
    AICore::getInstance().startAudioStreaming();
}

void AIChatManager::pollMicrophone() {
    if (currentState == CHAT_LISTENING) {
        micPolls++;

        // 1024 byte = 512 mẫu 16-bit = 32 ms ở 16 kHz
        uint8_t tempChunk[1024];
        size_t bytesRead = 0;

        if (AudioDevice::getInstance().readMicBuffer(tempChunk, sizeof(tempChunk), &bytesRead)) {
            if (bytesRead > 0) {
                // readMicBuffer() đã trả PCM 16-bit mono 16 kHz little-endian
                for (size_t i = 0; i + 1 < bytesRead; i += 2) {
                    int v = (int16_t)(tempChunk[i] | (tempChunk[i + 1] << 8));
                    if (v < 0) v = -v;
                    if (v > micPeak) micPeak = v;
                }
                micFrames++;
                micBytes += bytesRead;
                AICore::getInstance().sendAudioChunk(tempChunk, bytesRead);
                vTaskDelay(pdMS_TO_TICKS(1));
            }
        }
    }
}

void AIChatManager::stopAndSend() {
    currentState = CHAT_PROCESSING;
    processingSince = millis();

    AudioDevice::getInstance().stopMicStream();

    // Đóng van + gửi audioStreamEnd; WS vẫn mở để nhận câu trả lời
    AICore::getInstance().stopAudioStreaming();
}

void AIChatManager::addMessage(const String& role, const String& text) {
    history.push_back({role, text});
    if (history.size() > (max_history_turns * 2)) {
        history.erase(history.begin(), history.begin() + 2);
    }
}

void AIChatManager::clearHistory() {
    std::vector<ChatMessage>().swap(history);   // ép giải phóng hoàn toàn heap của vector
    currentTranscript = String();
}