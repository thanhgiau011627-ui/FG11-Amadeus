#pragma once
// MusicEx (System): toàn bộ backend của trình phát nhạc, KHÔNG đụng LVGL.
// Quét SD ("/" và "/music" + 1 cấp thư mục con), giữ danh sách bài, bài hiện tại, chế độ lặp,
// next/prev/shuffle, điều khiển MxPlayer, làm mượt visualizer, tiến độ, trạng thái + lỗi.
// MusicScreen chỉ gọi các hàm ở đây rồi vẽ.

#include "FgPlatform.h"

#ifndef MUS_MAX_TRACKS
#define MUS_MAX_TRACKS 48      // số bài tối đa
#endif
#ifndef MUS_PATH_LEN
#define MUS_PATH_LEN   90      // độ dài đường dẫn tối đa (MxPlayer::curPath = 96)
#endif
#define MUS_BANDS 16

class MusicEx {
public:
    enum Repeat : uint8_t { REP_ALL, REP_ONE, REP_SHUFFLE };
    enum State  : uint8_t { ST_NO_MUSIC, ST_READY, ST_PLAYING, ST_PAUSED, ST_STOPPED, ST_ERROR };

    static MusicEx &getInstance();

    // ---- Danh sách ----
    uint16_t scan();                         // gắn SD (lazy), quét lại danh sách, trả số bài
    void release();                          // dừng nhạc, bỏ callback, trả heap (free danh sách, unmount lazy)
    uint16_t count() const { return trackCount; }
    int current() const { return cur; }
    void setCurrent(int idx);                // chỉ đổi bài đang chọn, không phát
    const char *path(int idx) const;
    void displayName(int idx, char *out, size_t cap) const;   // bỏ thư mục + đuôi, ký tự ngoài ASCII -> '?'
    size_t listText(char *dst, size_t cap) const;             // "01  tên\n02  tên..." cho roller

    // ---- Điều khiển ----
    bool play(int idx);                      // phát bài idx (vòng quanh), true nếu mở được
    bool playCurrent() { return play(cur); }
    void togglePlay();                       // đang phát -> pause/resume; chưa phát -> phát bài hiện tại
    void next(bool fromEnd = false);         // fromEnd: hết bài tự chuyển (REP_ONE lặp lại bài này)
    void prev();                             // đã phát >3% -> về đầu bài, còn lại bài trước
    Repeat repeat() const { return rep; }
    Repeat cycleRepeat();
    const char *repeatLabel() const;         // "ALL" / "ONE" / "SHUF"

    // ---- Gọi định kỳ từ UI (luồng LVGL) ----
    bool update();                           // hết bài -> tự sang bài kế; true nếu vừa đổi bài
    void levels(uint8_t out[MUS_BANDS]);     // 16 dải phổ đã làm mượt (tăng tức thì, giảm dần)
    uint8_t progress() const;                // 0..100
    State state() const;
    const char *errorText() const;           // "" nếu không có lỗi

private:
    MusicEx() = default;
    void scanDir(const char *dir, int depth);

    char (*paths)[MUS_PATH_LEN] = nullptr;
    uint16_t trackCount = 0;
    int cur = 0;
    bool started = false;
    bool failed = false;
    Repeat rep = REP_ALL;
    uint8_t shown[MUS_BANDS] = {0};
};