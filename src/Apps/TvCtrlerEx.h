#pragma once
// ============================================================================
// TvCtrlerEx - điều khiển TV LG "Simple Smart" (43UN7000PTA, không phải webOS) qua giao thức DIAL trong mạng WiFi chung.
//
//   TvCtrlerEx::getInstance().request(TvAction::OPEN_YOUTUBE);   // không chặn: task nền tự tạo, làm xong tự hủy
//
// DIAL là HTTP thuần: TV trả lời SSDP (loại urn:dial-multiscreen-org:service:dial:1) kèm LOCATION, từ đó lấy "Application-URL"
// (CỔNG THAY ĐỔI mỗi lần TV khởi động, nên luôn dò lại), rồi POST <Application-URL>/YouTube để mở app, DELETE .../YouTube/run để đóng.
// Task nền làm:
//   1) Tìm TV: SSDP, nhận ra TV bằng MAC trong header WAKEUP (hoặc đúng IP đã lưu). IP mới lưu lại NVS (DHCP có thể đổi).
//   2) Không thấy / mở app thất bại và lệnh cần TV bật: gửi Wake-on-LAN tới MAC rồi chờ TV khởi động, thử lại.
//   3) Gửi lệnh. Giao thức DIAL KHÔNG có âm lượng, tắt TV hay bấm phím => chưa hỗ trợ (cần IR).
//
// Video để phát: do YouTubeEx cấp (kho pool/used trong NVS, nạp từ YouTube Data API). TvCtrlerEx chỉ nhận 1 videoId cho mỗi lượt mở.
// Cấu hình: NVS namespace "tv" (khóa "ip", "mac"); mặc định lấy từ TV_IP / TV_MAC (đặt lại trong secrets.h nếu cần).
// Tiết kiệm RAM: không có đối tượng tĩnh tốn heap; socket chỉ tồn tại trong lúc task chạy.
// ============================================================================
#include "FgPlatform.h"
#include <stdint.h>

// Danh sách hành động AI được gọi: X("tên model dùng", TÊN_ENUM). Enum của tool tv_control tự đọc danh sách này (AITools.h).
#define TV_ACTION_LIST(X) \
    X("open_youtube",  OPEN_YOUTUBE) \
    X("close_youtube", CLOSE_YOUTUBE) \
    X("power_on",      POWER_ON)

enum class TvAction : uint8_t {
#define X(n, e) e,
    TV_ACTION_LIST(X)
#undef X
    NONE
};

class TvCtrlerEx {
public:
    static TvCtrlerEx &getInstance();

    // Tên model dùng -> hành động (NONE nếu lạ)
    static TvAction actionFromName(const char *name);

    // Xếp một lệnh (không chặn). Trả false nếu đang bận lệnh trước / chưa có WiFi.
    bool request(TvAction a);
    bool busy() const { return running; }

    // Kết quả lần chạy gần nhất (AI hỏi để trả toolResponse trung thực)
    enum class Result : uint8_t { NONE, RUNNING, OK, FAILED };
    Result lastResult() const { return res; }
    static const char *resultName(Result r) {
        switch (r) { case Result::RUNNING: return "running"; case Result::OK: return "ok";
                     case Result::FAILED: return "failed"; default: return "none"; }
    }

private:
    TvCtrlerEx() {}
    volatile bool running = false;
    TvAction      action  = TvAction::NONE;
    volatile Result res   = Result::NONE;

    static void taskEntry(void *arg);
    void run();
};
