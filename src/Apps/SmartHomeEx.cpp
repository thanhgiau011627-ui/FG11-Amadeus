#include "SmartHomeEx.h"
#include "TaskConfig.h"
#include "MoodEvents.h"
#include "secrets.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <new>

#ifndef MQTT_HOST
  #define MQTT_HOST "io.adafruit.com"
#endif
#ifndef MQTT_PORT
  #define MQTT_PORT 1883
#endif
#ifndef MQTT_USER
  #define MQTT_USER "dzes"
#endif
#ifndef MQTT_KEY
  #define MQTT_KEY ""
#endif

static constexpr char MQTT_CMD_TOPIC[]   = "dzes/feeds/MyHome";     // gửi lệnh
static constexpr char MQTT_STATE_TOPIC[] = "dzes/feeds/YourHome";   // nhận trạng thái {"r":[..4..],"fx":0/1}

#define SH_RETRY_MS       4000    // thử kết nối lại MQTT
#define SH_CMD_GAP_MS     350     // giãn cách giữa hai lệnh đảo relay (chờ thiết bị báo lại trạng thái)
#define SH_RAW_GAP_MS     120
#define SH_SYNC_RETRY_MS  3000    // chưa biết trạng thái thì xin lại ("Ard")
#define SH_MAX_TRIES      3
#define SH_ECHO_WAIT_MS   3000    // chờ thiết bị báo trạng thái mới tối đa chừng này mới coi là lệnh mất

void SmartHomeEx::registerHooks() {
    MoodEvents::onAngryExit([]() { SmartHomeEx::getInstance().allOff(); });
}

SmartHomeEx &SmartHomeEx::getInstance() {
    static SmartHomeEx inst;       // chỉ vài chục byte, không cấp phát heap
    return inst;
}

// ---------------------------------------------------------------------------------------------
// JSON trạng thái: đọc tay (không cần ArduinoJson) -> nhẹ, chịu được khoảng trắng
bool SmartHomeEx::parseState(const char *s, size_t n, uint8_t r[SH_RELAYS], int *fx) {
    if (!s || !n) return false;
    char buf[128];
    if (n >= sizeof(buf)) n = sizeof(buf) - 1;
    memcpy(buf, s, n);
    buf[n] = 0;
    bool got = false;
    const char *p = strstr(buf, "\"r\"");
    if (p && (p = strchr(p, '['))) {
        int i = 0;
        for (p++; *p && *p != ']' && i < SH_RELAYS; p++) {
            if (*p == '0' || *p == '1') r[i++] = (*p == '1') ? 1 : 0;
            else if (*p >= '2' && *p <= '9') r[i++] = 1;
        }
        got = (i == SH_RELAYS);
    }
    if (fx) {
        const char *q = strstr(buf, "\"fx\"");
        if (q && (q = strchr(q, ':'))) {
            while (*++q == ' ') {}
            *fx = (*q == '1' || *q == 't') ? 1 : 0;
        } else *fx = -1;
    }
    return got;
}

void SmartHomeEx::onMessage(char *topic, uint8_t *payload, unsigned int len) {
    (void)topic;
    SmartHomeEx &m = getInstance();
    uint8_t r[SH_RELAYS];
    int fx = -1;
    bool gotR = parseState((const char *)payload, len, r, &fx);
    if (!gotR && fx < 0) return;
    if (gotR) for (int i = 0; i < SH_RELAYS; i++) m.rs[i] = r[i];
    if (fx >= 0) m.fxs = (uint8_t)fx;
    if (gotR) m.stateKnown = true;
    m.seq = m.seq + 1;
    m.lastAct = millis();
}

// ---------------------------------------------------------------------------------------------
// API lệnh: chỉ ghi yêu cầu rồi đánh thức task
void SmartHomeEx::touch() {
    lastAct = lastReq = millis();
    ensureTask();
}

void SmartHomeEx::ensureTask() {
    bool need;
    portENTER_CRITICAL(&mux);
    need = !taskAlive;
    if (need) taskAlive = true;
    portEXIT_CRITICAL(&mux);
    if (!need) return;
    if (xTaskCreatePinnedToCore(taskEntry, "SmartHome", TASK_SMARTHOME_STACK, this, TASK_SMARTHOME_PRIO, NULL, TASK_SMARTHOME_CORE) != pdPASS) {
        portENTER_CRITICAL(&mux);
        taskAlive = false;
        portEXIT_CRITICAL(&mux);
        Serial.println("[SmartHome] Không tạo được task (hết heap?)");
    }
}

void SmartHomeEx::setRelay(int idx, bool on) {
    if (idx < 0 || idx >= SH_RELAYS) return;
    tries[idx] = 0;
    want[idx] = on ? 1 : 0;
    touch();
}

void SmartHomeEx::toggleRelay(int idx) {
    char c[5];
    snprintf(c, sizeof(c), "w%d", idx);
    if (idx >= 0 && idx < SH_RELAYS) sendRaw(c);
}

void SmartHomeEx::allOff() {
    if (SH_CMD_ALL_OFF[0]) { sendRaw(SH_CMD_ALL_OFF); return; }          // lệnh tắt-hết của thiết bị: chạy được dù chưa biết trạng thái
    for (int i = 0; i < SH_RELAYS; i++) { tries[i] = 0; want[i] = 0; }
    touch();
}
void SmartHomeEx::allOn()  { for (int i = 0; i < SH_RELAYS; i++) { tries[i] = 0; want[i] = 1; } touch(); }

void SmartHomeEx::sendRaw(const char *cmd) {
    if (!cmd || !cmd[0]) return;
    portENTER_CRITICAL(&mux);
    if (rCount < 4) {
        char *d = ring[(rHead + rCount) & 3];
        strlcpy(d, cmd, 5);
        rCount = rCount + 1;
    }
    portEXIT_CRITICAL(&mux);
    touch();
}

void SmartHomeEx::keepAlive(bool on) {
    keep = on;
    touch();                    // thoát màn hình cũng tính là hoạt động: kết nối còn SH_IDLE_MS rồi mới tự ngắt
}

bool SmartHomeEx::pendingWork() const {
    if (rCount) return true;
    for (int i = 0; i < SH_RELAYS; i++) if (want[i] >= 0) return true;
    return false;
}

bool SmartHomeEx::wantConn() const {
    uint32_t now = millis();
    if (keep) return true;
    if (pendingWork() && (uint32_t)(now - lastReq) < SH_PENDING_MAX_MS) return true;   // còn lệnh chưa xong
    return (uint32_t)(now - lastAct) < SH_IDLE_MS;                                      // xong việc: nán lại ngắn rồi ngắt
}

// ---------------------------------------------------------------------------------------------
void SmartHomeEx::taskEntry(void *arg) {
    static_cast<SmartHomeEx *>(arg)->run();
    vTaskDelete(NULL);
}

void SmartHomeEx::run() {
    WiFiClient   *cli = nullptr;
    PubSubClient *mq = nullptr;
    uint32_t lastTry = 0, lastCmd = 0, lastSync = 0;
    bool everTried = false;

    for (;;) {
        // ---- Hết việc: dọn sạch (trả heap) rồi thoát; nếu trong lúc dọn có yêu cầu mới thì chạy tiếp ----
        if (!wantConn()) {
            if (mq) { if (mq->connected()) mq->disconnect(); delete mq; mq = nullptr; }
            if (cli) { cli->stop(); delete cli; cli = nullptr; }
            cs = CONN_IDLE;
            stateKnown = false;
            bool quit = false;
            portENTER_CRITICAL(&mux);
            if (!wantConn()) {                                          // không có yêu cầu mới chen vào: thoát, bỏ lệnh quá hạn
                for (int i = 0; i < SH_RELAYS; i++) want[i] = -1;
                rCount = 0;
                taskAlive = false;
                quit = true;
            }
            portEXIT_CRITICAL(&mux);
            if (quit) return;
            everTried = false;
        }

        if (!mq) {
            cli = new (std::nothrow) WiFiClient();
            mq = cli ? new (std::nothrow) PubSubClient(*cli) : nullptr;
            if (!cli || !mq) {
                delete mq; mq = nullptr;
                delete cli; cli = nullptr;
                Serial.println("[SmartHome] Hết heap, thử lại");
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
            mq->setServer(MQTT_HOST, MQTT_PORT);
            mq->setCallback(onMessage);
        }

        uint32_t now = millis();
        if (WiFi.status() != WL_CONNECTED) {
            cs = CONN_NO_WIFI;
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        if (!mq->connected()) {
            cs = CONN_CONNECTING;
            stateKnown = false;
            if (!everTried || (uint32_t)(now - lastTry) >= SH_RETRY_MS) {
                everTried = true;
                lastTry = now;
                char cid[24];
                snprintf(cid, sizeof(cid), "CYD_%06X", (unsigned)(esp_random() & 0xFFFFFF));
                bool ok = (strlen(MQTT_USER) > 0) ? mq->connect(cid, MQTT_USER, MQTT_KEY) : mq->connect(cid);
                if (ok) {
                    mq->subscribe(MQTT_STATE_TOPIC);
                    mq->publish(MQTT_CMD_TOPIC, "Ard");             // xin trạng thái hiện tại
                    lastSync = millis();
                    Serial.println("[SmartHome] MQTT đã kết nối");
                } else {
                    Serial.printf("[SmartHome] MQTT lỗi, state=%d\n", mq->state());
                }
            }
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        cs = CONN_OK;
        mq->loop();
        now = millis();

        // Chưa biết trạng thái relay thì xin lại định kỳ
        if (!stateKnown && (uint32_t)(now - lastSync) >= SH_SYNC_RETRY_MS) {
            lastSync = now;
            mq->publish(MQTT_CMD_TOPIC, "Ard");
        }

        // Lệnh thô (xếp hàng)
        if (rCount && (uint32_t)(now - lastCmd) >= SH_RAW_GAP_MS) {
            char c[5];
            portENTER_CRITICAL(&mux);
            strlcpy(c, ring[rHead], sizeof(c));
            rHead = (rHead + 1) & 3;
            rCount = rCount - 1;
            portEXIT_CRITICAL(&mux);
            mq->publish(MQTT_CMD_TOPIC, c);
            lastCmd = now;
            lastAct = now;
        }
        // Đặt trạng thái relay: thiết bị chỉ có lệnh ĐẢO, nên đảo từng relay còn lệch rồi chờ thiết bị báo lại (tối đa SH_MAX_TRIES lần)
        else if (stateKnown && (uint32_t)(now - lastCmd) >= SH_CMD_GAP_MS) {
            // Vừa đảo mà thiết bị CHƯA báo lại (qua MQTT cloud có thể mất > 1 s): chờ, KHÔNG đảo tiếp (đảo lần hai sẽ trả relay về như cũ)
            if (waitEcho && seq == sentSeq && (uint32_t)(now - sentAt) < SH_ECHO_WAIT_MS) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }
            waitEcho = false;
            for (int i = 0; i < SH_RELAYS; i++) {
                if (want[i] < 0) continue;
                if (rs[i] == (uint8_t)want[i]) { want[i] = -1; tries[i] = 0; continue; }
                if (tries[i] >= SH_MAX_TRIES) { Serial.printf("[SmartHome] relay %d không đạt trạng thái %d\n", i, (int)want[i]); want[i] = -1; tries[i] = 0; continue; }
                char c[5];
                snprintf(c, sizeof(c), "w%d", i);
                mq->publish(MQTT_CMD_TOPIC, c);
                tries[i]++;
                waitEcho = true; sentSeq = seq; sentAt = now;
                lastCmd = now;
                lastAct = now;
                break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}