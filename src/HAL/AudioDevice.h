#pragma once
#include "FgPlatform.h"
#include <SD.h>
#include <driver/i2s_std.h>
#include "FgStorage.h"

class AudioDevice {
private:
    i2s_chan_handle_t tx_handle;
    i2s_chan_handle_t rx_handle;
    
    AudioDevice(); // Singleton Constructor riêng tư

public:
    // Truy xuất instance duy nhất theo chuẩn Singleton
    static AudioDevice& getInstance() {
        static AudioDevice instance;
        return instance;
    }

    void init();
    void playBeep(int frequency, int duration);

    // Âm lượng loa 0..100 (%). Lưu vào NVS khi persist = true (đọc lại ở init()).
    void setVolume(int pct, bool persist = true);
    int volume() const;

    // Cho MxPlayer (audio + video)
    bool writePcm16(const int16_t *samples, size_t frames, int ch, uint32_t rate);  // chan khi ring day
    void resetResampler();
    void drainSpeaker(uint32_t timeoutMs);
    
    // Các phương thức điều khiển I2S cho AI Chat / Micro / Loa
    void flushSpeaker();
    void startMicStream();
    void stopMicStream();
    bool readMicBuffer(uint8_t *dest, size_t size, size_t *readBytes);
    bool writeSpeakerAudio24kMono(const uint8_t *src, size_t size);
};