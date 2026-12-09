#pragma once
// ============================================================================
// SmartHomeEx - kết nối MQTT nền tới ESP8266 (4 relay + FX), dùng chung cho mọi màn hình / AI.
//
//   SmartHomeEx &sh = SmartHomeEx::getInstance();
//   sh.allOff();                 // tắt cả 4 relay (Amadeus nổi giận...). Không chặn: lệnh xếp hàng, task nền lo phần còn lại
//   sh.setRelay(2, true);        // ĐẶT trạng thái (thiết bị chỉ có lệnh đảo "w<i>", module tự đọc trạng thái rồi đảo nếu cần)
//   sh.toggleRelay(1);           // đảo
//   sh.sendRaw("K");             // lệnh thô: "K" (FX), "Led", "Ard" (xin trạng thái)
//   sh.relay(0), sh.fx(), sh.conn(), sh.stateSeq()   // đọc trạng thái (tăng stateSeq mỗi khi có thay đổi -> UI vẽ lại)
//   sh.keepAlive(true/false);    // màn SmartHome giữ kết nối khi đang mở
//
// Tiết kiệm RAM (CYD rất chật, TLS của Amadeus cần heap): KHÔNG có đối tượng tĩnh nào tốn heap. Task + WiFiClient + PubSubClient
// chỉ được tạo khi có lệnh/được giữ kết nối, và TỰ HỦY sau SH_IDLE_MS không dùng (trả ~6 KB heap).
// Mọi hàm gọi được từ bất kỳ task nào, không chặn.
// ============================================================================
#include "FgPlatform.h"

#ifndef SH_IDLE_MS
#define SH_IDLE_MS            2500      // sau lần hoạt động cuối (lệnh gửi, trạng thái nhận, rời màn) chừng này thì ngắt MQTT và hủy task
#define SH_PENDING_MAX_MS     12000     // lệnh chưa xong (relay chưa đạt trạng thái) được giữ kết nối tối đa chừng này rồi bỏ
#endif
#define SH_RELAYS             4
#ifndef SH_CMD_ALL_OFF
#define SH_CMD_ALL_OFF        ""        // lệnh ESP8266 tắt hết [ARY]. Rỗng "" = dùng cách đảo từng relay
#endif

class SmartHomeEx {
public:
    enum Conn : uint8_t { CONN_NO_WIFI = 0, CONN_CONNECTING = 1, CONN_OK = 2, CONN_IDLE = 3 };

    static SmartHomeEx &getInstance();
    static void registerHooks();            // gọi 1 lần ở setup(): đăng ký nghe MoodEvents (thoát màn khi giận -> allOff)

    // ---- Lệnh (không chặn) ----
    void setRelay(int idx, bool on);
    void toggleRelay(int idx);
    void allOff();
    void allOn();
    void sendRaw(const char *cmd);          // tối đa 4 ký tự
    void requestSync() { sendRaw("Ard"); }
    void keepAlive(bool on);                // true: giữ kết nối (màn SmartHome); false: để tự ngắt sau SH_IDLE_MS

    // ---- Trạng thái ----
    Conn     conn() const { return cs; }
    bool     known() const { return stateKnown; }           // đã nhận trạng thái từ thiết bị chưa
    bool     relay(int i) const { return (i >= 0 && i < SH_RELAYS) ? rs[i] != 0 : false; }
    bool     fx() const { return fxs != 0; }
    uint32_t stateSeq() const { return seq; }

    // Phân tích JSON trạng thái {"r":[0,1,0,0],"fx":1} (công khai để test). true nếu đọc được mảng r.
    static bool parseState(const char *s, size_t n, uint8_t r[SH_RELAYS], int *fx);

private:
    SmartHomeEx() {}
    void touch();                           // đánh dấu có hoạt động + đảm bảo task chạy
    void ensureTask();
    bool wantConn() const;
    void run();
    static void taskEntry(void *arg);
    static void onMessage(char *topic, uint8_t *payload, unsigned int len);

    volatile uint8_t  rs[SH_RELAYS] = {0, 0, 0, 0};
    volatile uint8_t  fxs = 0;
    volatile uint32_t seq = 0;
    volatile bool     stateKnown = false;
    volatile Conn     cs = CONN_IDLE;

    volatile int8_t   want[SH_RELAYS] = {-1, -1, -1, -1};   // trạng thái mong muốn (-1 = không đổi)
    uint8_t           tries[SH_RELAYS] = {0, 0, 0, 0};
    char              ring[4][5];
    volatile uint8_t  rHead = 0, rCount = 0;
    portMUX_TYPE      mux = portMUX_INITIALIZER_UNLOCKED;

    volatile bool     keep = false;
    volatile uint32_t lastAct = 0;          // hoạt động gần nhất (gửi lệnh / nhận trạng thái / rời màn)
    volatile uint32_t lastReq = 0;
    uint32_t          sentSeq = 0, sentAt = 0;   // chờ thiết bị báo lại sau khi đảo relay (tránh đảo hai lần)
    bool              waitEcho = false;          // lần có yêu cầu lệnh gần nhất
    bool pendingWork() const;
    volatile bool     taskAlive = false;
};