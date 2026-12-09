#pragma once
// ============================================================================
// YouTubeEx - kho videoId YouTube (pool / used trong NVS) + gọi YouTube Data API, tách khỏi TvCtrlerEx.
//
// Luồng (mỗi lần nạp 50 ID):
//   1) Kiểm tra kho: đọc "pool" (ID chưa dùng) từ NVS.
//        - Pool còn ID: KHÔNG mở WiFi/TLS. takeVideoId() lấy 1 ID cho lượt này, chuyển sang "used" (đã xem), lưu NVS. Xong.
//        - Pool rỗng: mở TLS, gọi đúng 1 request search (maxResults=50), sang bước 2.
//   2) Lọc trùng: ID trong phản hồi mà đã có trong "used" (hoặc đã nằm trong pool) thì bỏ, ID mới nhét vào pool.
//        Nếu pool < 10 sau trang 1: gọi thêm trang 2 (nextPageToken). Xong thì ĐÓNG TLS ngay để trả heap cho Gemini.
//   3) Reset thông minh: "used" quá 50 ID thì tự xóa các ID CŨ NHẤT.
//
// Khi nạp được (không có khóa API, thiếu heap lúc đang có phiên Gemini, mạng lỗi...), takeVideoId() dùng danh sách dự phòng
// YT_FALLBACK_IDS (không ghi vào used) để vẫn có video phát.
//
// Cấu hình trong secrets.h: YT_API_KEY (bắt buộc để nạp), YT_QUERY (từ khóa đã mã hóa URL, mặc định "cải lương"),
// YT_FALLBACK_IDS (danh sách dự phòng, cách nhau dấu phẩy). NVS namespace "ytpool": khóa "pool", "used".
// ============================================================================
#include "FgPlatform.h"
#include <stddef.h>
#include <stdint.h>

#define YT_ID_LEN        11        // videoId luôn 11 ký tự
#define YT_PAGE_SIZE     50        // maxResults mỗi request
#define YT_POOL_MAX      100       // pool tối đa (trang 1 + trang 2)
#define YT_POOL_REFILL_MIN 10      // sau trang 1 mà pool < số này thì xin trang 2
#define YT_USED_MAX      50        // used > số này: xóa bớt các ID cũ nhất
#define YT_LIST_TEXT_MAX (YT_POOL_MAX * (YT_ID_LEN + 1) + 8)   // đủ cho listGet của pool đầy

class YouTubeEx {
public:
    static YouTubeEx &getInstance();

    // Gọi MỘT lần sau khi có WiFi (WifiManager::update): nếu pool rỗng thì nạp ở task nền (sau khi WiFi/SNTP ổn định, còn đủ heap).
    // Pool còn ID thì không làm gì (không mở TLS).
    void bootCheck();

    // Trạng thái nạp kho lúc khởi động (chỉ để tra cứu/log; luồng boot không chờ nó):
    //   IDLE: chưa gọi bootCheck | WAITING: chờ WiFi/SNTP ổn định | RUNNING: đang gọi API | DONE: nạp xong
    //   SKIPPED: không cần (kho còn ID hoặc không có khóa API) | FAILED: hết thời gian / lỗi mạng / thiếu heap
    enum class BootState : uint8_t { IDLE, WAITING, RUNNING, DONE, SKIPPED, FAILED };
    BootState bootState() const { return bs; }
    bool bootPending() const { return bs == BootState::WAITING || bs == BootState::RUNNING; }

    // Quy trình 3 bước cho mỗi lần mở YouTube (ID chỉ sang "used" khi TV ĐÃ nhận lệnh):
    //   nextVideoId : lấy ID đầu pool (KHÔNG đổi kho). Pool rỗng thì thử nạp (cần task đủ stack cho TLS >= 8 KB); vẫn không có thì
    //                 lấy ID dự phòng (YT_FALLBACK_IDS, không bao giờ ghi vào kho). Trả false nếu không có ID nào.
    //   checkExists : hỏi YouTube (oEmbed, một request TLS ngắn) xem video còn tồn tại. NO chỉ khi YouTube trả 404; thiếu heap/mạng
    //                 hoặc lỗi khác = UNKNOWN (cứ gửi cho TV).
    //   markUsed    : TV đã nhận lệnh -> chuyển ID từ pool sang used (lưu NVS; quá YT_USED_MAX thì xóa ID cũ nhất)
    //   dropId      : ID không còn tồn tại -> xóa khỏi pool (không vào used), lần nextVideoId sau trả ID khác
    enum class Exist : uint8_t { YES, NO, UNKNOWN };
    bool  nextVideoId(char *out, size_t outSize);
    Exist checkExists(const char *id);
    void  markUsed(const char *id);
    void  dropId(const char *id);

    int poolCount();
    int usedCount();

    // Xem/sửa kho ID bằng tay (LabMember Luka). Văn bản: mỗi ID một dòng.
    //   listGet : ghi danh sách pool (used=false) hoặc used (used=true) vào out, cách nhau '\n'. Trả số ID.
    //   listSet : thay cả danh sách bằng `text` (tách bằng xuống dòng / dấu phẩy / khoảng trắng); chỉ nhận ID 11 ký tự [A-Za-z0-9_-],
    //             bỏ trùng; pool tối đa YT_POOL_MAX, used tối đa YT_USED_MAX. *invalid (tuỳ chọn) = số mục bị bỏ vì sai dạng.
    //             Trả số ID đã lưu, -1 nếu không ghi được (kho đang bận / NVS lỗi).
    int  listGet(bool used, char *out, size_t outSize);
    int  listSet(bool used, const char *text, int *invalid = nullptr);

    // Công tắc "tự mở YouTube sau khi khởi động" (lưu NVS ytpool/auto, mặc định tắt): bật thì 8 giây sau khi WiFi nối
    // WifiManager gửi TvCtrlerEx::OPEN_YOUTUBE một lần (video lấy từ kho như mọi lần mở).
    bool autoOpen();
    void setAutoOpen(bool on);

private:
    YouTubeEx() {}
    volatile BootState bs = BootState::IDLE;
    volatile bool busy = false;      // đang có luồng đọc/ghi kho hoặc nạp (bootCheck và takeVideoId không chạy chồng nhau)
    bool lock(uint32_t waitMs);
    void unlock() { busy = false; }
    bool refill();                   // bước 2: gọi API, lọc trùng, cập nhật pool (đang giữ khóa)
    static void bootTask(void *arg);
};
