#pragma once
// Giả lập MxPlayer: chỉ trả trạng thái "đang phát" (phím M bật/tắt g_simPlaying)
extern bool g_simPlaying;
class MxPlayer {
public:
    static MxPlayer &getInstance() { static MxPlayer m; return m; }
    bool isPlaying() const { return g_simPlaying; }
};