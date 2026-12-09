#include "VoiceCommand.h"
#include "AudioDevice.h"
#include "TaskConfig.h"
#include <Preferences.h>
#include <ctype.h>

#define VC_NVS_NS     "vcmd"
#define VC_MAGIC      0x31434D56u        // 'VMC1'
#define VC_COOLDOWN_MS 1500
#define VC_DEBUG      1                  // 1 = in khoảng cách DTW mỗi câu nghe được (để chỉnh độ nhạy/ngưỡng)

VoiceCommand &VoiceCommand::getInstance() {
    static VoiceCommand inst;
    return inst;
}

// ---------------------------------------------------------------------------------------------
// Lưu/nạp: khóa "meta" (magic, số mẫu, độ dài từng mẫu, ngưỡng) + "t0".."t2" (n*12 byte mỗi mẫu, ghi/đọc THẲNG từ mdl.t[]).
// Không dùng bộ đệm trung gian => không tốn thêm RAM tĩnh (trước đây 2 blob x 2,5 KB làm tràn dram0_0_seg).
// ---------------------------------------------------------------------------------------------
struct VcMeta { uint32_t magic; uint8_t count; uint8_t lens[VC_TAKES]; float thr; };

static const char *tplKey(int i) { static const char *k[VC_TAKES] = {"t0", "t1", "t2"}; return k[i]; }

bool VoiceCommand::saveModel() {
    VcMeta m;
    memset(&m, 0, sizeof(m));
    m.magic = VC_MAGIC;
    m.count = mdl.count;
    m.thr = mdl.thr;
    for (int i = 0; i < mdl.count; i++) m.lens[i] = mdl.t[i].n;
    Preferences p;
    if (!p.begin(VC_NVS_NS, false)) return false;
    bool ok = true;
    for (int i = 0; i < VC_TAKES && ok; i++) {
        if (i < mdl.count) ok = p.putBytes(tplKey(i), mdl.t[i].f, (size_t)mdl.t[i].n * VC_CEP) == (size_t)mdl.t[i].n * VC_CEP;
        else p.remove(tplKey(i));
    }
    if (ok) ok = p.putBytes("meta", &m, sizeof(m)) == sizeof(m);     // meta ghi SAU CÙNG: mất điện giữa chừng thì key cũ vẫn hợp lệ
    p.end();
    return ok;
}

bool VoiceCommand::loadModel() {
    mdl.count = 0;
    Preferences p;
    if (!p.begin(VC_NVS_NS, true)) return false;
    bool ok = false;
    VcMeta m;
    if (p.getBytesLength("meta") == sizeof(m) && p.getBytes("meta", &m, sizeof(m)) == sizeof(m) &&
        m.magic == VC_MAGIC && m.count >= 1 && m.count <= VC_TAKES) {
        ok = true;
        for (int i = 0; i < m.count && ok; i++) {
            size_t want = (size_t)m.lens[i] * VC_CEP;
            if (m.lens[i] < VC_MIN_FRAMES || m.lens[i] > VC_MAX_FRAMES || p.getBytesLength(tplKey(i)) != want ||
                p.getBytes(tplKey(i), mdl.t[i].f, want) != want) ok = false;
            else mdl.t[i].n = m.lens[i];
        }
        if (ok) { mdl.count = m.count; mdl.thr = m.thr; }
    }
    sens = p.getInt("sens", 50);
    String t = p.getString("txt", "");
    strlcpy(txtKey, t.c_str(), sizeof(txtKey));
    p.end();
    return ok;
}

// ---------------------------------------------------------------------------------------------
bool VoiceCommand::begin() {
    if (running) return true;
    loadModel();
    Serial.printf("[VCmd] key giọng: %s (%d mẫu, ngưỡng %.2f), độ nhạy %d%%, key chữ: \"%s\"\n",
                  mdl.count ? "có" : "chưa", (int)mdl.count, mdl.thr, (int)sens, txtKey);
    running = true;
    taskAlive = true;
    if (!createTask()) { running = false; taskAlive = false; Serial.println("[VCmd] Không tạo được task"); return false; }
    return true;
}

bool VoiceCommand::createTask() {
    return 0; // xTaskCreatePinnedToCore(taskEntry, "VoiceCmd", TASK_VOICECMD_STACK, this, TASK_VOICECMD_PRIO, NULL, TASK_VOICECMD_CORE) == pdPASS;
}

// Bật nghe; nếu task đã tự hủy (lúc tắt) thì tạo lại. Chỉ UI task gọi.
void VoiceCommand::wake() {
    if (!running) return;
    bool need;
    portENTER_CRITICAL(&mux);
    en = true;
    need = !taskAlive;
    if (need) taskAlive = true;
    portEXIT_CRITICAL(&mux);
    if (need && !createTask()) { portENTER_CRITICAL(&mux); taskAlive = false; portEXIT_CRITICAL(&mux); Serial.println("[VCmd] Không tạo lại được task"); }
}

void VoiceCommand::taskEntry(void *arg) {
    static_cast<VoiceCommand *>(arg)->run();
    vTaskDelete(NULL);
}

void VoiceCommand::setEnabled(bool on) { if (on) wake(); else en = false; }

bool VoiceCommand::pause(uint32_t waitMs) {
    en = false;
    uint32_t t0 = millis();
    while (owned && (millis() - t0) < waitMs) vTaskDelay(pdMS_TO_TICKS(10));
    return !owned;
}

void VoiceCommand::pttBegin() {
    if (!running) return;
    wake();                                         // ghi key thì phải nghe
    pDone = false;
    pWant = true;
    pReq = true;
}

void VoiceCommand::pttEnd() { pWant = false; }

bool VoiceCommand::pttResult(bool *ok) {
    if (!pDone) return false;
    pDone = false;
    if (ok) *ok = pOk;
    return true;
}

bool VoiceCommand::poll() {
    if (!hit) return false;
    hit = false;
    return true;
}

void VoiceCommand::setSensitivity(int pct, bool persist) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    sens = pct;
    if (persist) { Preferences p; if (p.begin(VC_NVS_NS, false)) { p.putInt("sens", pct); p.end(); } }
}

bool VoiceCommand::startEnroll() {
    if (!running || enReq || enState == EN_WAIT || enState == EN_TAKE_OK) return false;
    enTake = 0;
    enMsg[0] = 0;
    enState = EN_WAIT;
    enReq = true;
    wake();                                          // thu key thì phải nghe
    return true;
}

void VoiceCommand::cancelEnroll() { if (enState == EN_WAIT || enState == EN_TAKE_OK) enCancel = true; }

bool VoiceCommand::clearKey() {
    mdl.count = 0;
    Preferences p;
    if (!p.begin(VC_NVS_NS, false)) return false;
    p.remove("meta");
    for (int i = 0; i < VC_TAKES; i++) p.remove(tplKey(i));
    p.end();
    return true;
}

// ---------------------------------------------------------------------------------------------
// Key dạng chữ
// ---------------------------------------------------------------------------------------------
static void normText(const char *in, char *out, size_t outSize) {
    size_t o = 0;
    bool sp = true;
    for (size_t i = 0; in && in[i] && o + 1 < outSize; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c < 0x80) {
            if (isalnum(c)) { out[o++] = (char)tolower(c); sp = false; }
            else if (!sp) { out[o++] = ' '; sp = true; }
        } else { out[o++] = (char)c; sp = false; }    // byte UTF-8 (tiếng Việt có dấu) giữ nguyên
    }
    while (o > 0 && out[o - 1] == ' ') o--;
    out[o] = 0;
}

bool VoiceCommand::setTextKey(const char *key) {
    char n[sizeof(txtKey)];
    normText(key, n, sizeof(n));
    strlcpy(txtKey, n, sizeof(txtKey));
    Preferences p;
    if (!p.begin(VC_NVS_NS, false)) return false;
    bool ok = p.putString("txt", txtKey) > 0 || txtKey[0] == 0;
    p.end();
    return ok;
}

bool VoiceCommand::matchText(const char *transcript) const {
    if (!txtKey[0] || !transcript) return false;
    static char n[200];
    normText(transcript, n, sizeof(n));
    return strstr(n, txtKey) != nullptr;
}

// ---------------------------------------------------------------------------------------------
// Task
// ---------------------------------------------------------------------------------------------
void VoiceCommand::finishEnroll() {
    const char *err = nullptr;
    float mp = 0;
    // dựng tại chỗ (không tạo VcModel thứ hai trên stack 4 KB); hỏng thì nạp lại key cũ từ flash
    bool ok = VcEngine::buildModel(mdl.t, VC_TAKES, mdl, &err, &mp);
    if (ok) {
        if (saveModel()) { enState = EN_DONE; strlcpy(enMsg, "saved", sizeof(enMsg)); }
        else { enState = EN_FAIL; strlcpy(enMsg, "flash write failed", sizeof(enMsg)); loadModel(); }
        Serial.printf("[VCmd] Thu key xong: lệch lớn nhất %.2f, ngưỡng %.2f\n", mp, mdl.thr);
    } else {
        enState = EN_FAIL;
        strlcpy(enMsg, err ? err : "failed", sizeof(enMsg));
        Serial.printf("[VCmd] Thu key hỏng: %s (lệch %.2f)\n", enMsg, mp);
        loadModel();                                  // khôi phục key cũ từ flash
    }
}

// Kết thúc một lần giữ nút: len = số khung (query() đã CMN) hoặc -1/-2 nếu lỗi
void VoiceCommand::finishPtt(int len) {
    pOk = false;
    pMsg[0] = 0;
    if (len < 0) {
        strlcpy(pMsg, len == -2 ? "hold shorter" : "too short", sizeof(pMsg));
    } else {
        int idx = (mdl.count >= VC_TAKES) ? 0 : mdl.count;          // đủ 3 mẫu: lần này làm lại từ đầu
        int oldCount = mdl.count;
        VcTemplate save;
        if (idx < oldCount) save = mdl.t[idx];
        mdl.t[idx].n = (uint8_t)len;
        memcpy(mdl.t[idx].f, engine.query(), (size_t)len * VC_CEP);
        const char *err = nullptr;
        float mp = 0;
        bool ok = true;
        if (idx == 0) {                                              // mẫu đầu: ngưỡng mặc định
            mdl.count = 1;
            mdl.thr = VC_THR_SINGLE;
        } else {
            ok = VcEngine::buildModel(mdl.t, idx + 1, mdl, &err, &mp);   // dựng tại chỗ; hỏng thì giữ nguyên các mẫu trước
            if (!ok) { mdl.count = (uint8_t)oldCount; strlcpy(pMsg, err ? "too different" : "failed", sizeof(pMsg)); }
        }
        if (ok) {
            if (saveModel()) pOk = true;
            else { strlcpy(pMsg, "flash write failed", sizeof(pMsg)); loadModel(); }
            Serial.printf("[VCmd] Ghi key (giữ nút): mẫu %d/%d, %d khung, ngưỡng %.2f (lệch %.2f)\n", (int)mdl.count, VC_TAKES, len, mdl.thr, mp);
        } else if (idx < oldCount) {
            mdl.t[idx] = save;                                       // trả lại mẫu cũ ở vị trí này
        }
    }
    pDone = true;
}

void VoiceCommand::handleUtterance(int r) {
    if (enState == EN_WAIT) {
        if (r == 2) { strlcpy(enMsg, "too short/long, say again", sizeof(enMsg)); return; }
        int k = enTake;
        VcTemplate &t = mdl.t[k];
        t.n = (uint8_t)engine.queryLen();
        memcpy(t.f, engine.query(), (size_t)t.n * VC_CEP);
        enTake = k + 1;
        enMsg[0] = 0;
        Serial.printf("[VCmd] Thu lần %d/%d (%d khung)\n", enTake, VC_TAKES, (int)t.n);
        if (enTake >= VC_TAKES) { finishEnroll(); enReq = false; }
        else enState = EN_WAIT;
        return;
    }
    if (r != 1 || !mdl.count || (millis() - lastHitMs) < VC_COOLDOWN_MS) return;
    float d = VcEngine::matchScore(mdl, engine.query(), engine.queryLen());
    float thr = mdl.thr * (0.7f + 0.6f * sens / 100.0f);
    lastDist = d;
#if VC_DEBUG
    Serial.printf("[VCmd] dist=%.2f thr=%.2f len=%d (mẫu ~%.0f) -> %s\n", d, thr, engine.queryLen(), mdl.avgLen(), d < thr ? "MATCH" : "no");
#endif
    if (d < thr) { hit = true; nDet = nDet + 1; lastHitMs = millis(); }
}

void VoiceCommand::run() {
    AudioDevice &audio = AudioDevice::getInstance();
    static int16_t hop[VC_HOP];
    size_t have = 0;
    int fails = 0;
    engine.reset();

    for (;;) {
        if (enCancel) { enCancel = false; enReq = false; if (enState == EN_WAIT || enState == EN_TAKE_OK) { enState = EN_IDLE; loadModel(); } }
        if (!en) {
            if (owned) { audio.stopMicStream(); owned = false; engine.reset(); have = 0; }
            if (pActive || pReq) { pActive = false; pReq = false; strlcpy(pMsg, "mic busy", sizeof(pMsg)); pOk = false; pDone = true; }
            st = OFF; lvl = 0;
            bool quit = false;                       // tắt hẳn: tự hủy task để trả stack cho heap
            portENTER_CRITICAL(&mux);
            if (!en) { taskAlive = false; quit = true; }
            portEXIT_CRITICAL(&mux);
            if (quit) return;
            continue;
        }
        if (!owned) {
            audio.startMicStream();
            owned = true;
            engine.reset();
            have = 0; fails = 0;
        }

        size_t got = 0;
        if (!audio.readMicBuffer(((uint8_t *)hop) + have * 2, (VC_HOP - have) * 2, &got) || got < 2) {
            if (++fails > 20) { owned = false; vTaskDelay(pdMS_TO_TICKS(200)); }   // mic bị ai đó tắt: thử bật lại vòng sau
            else vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        fails = 0;
        have += got / 2;
        if (have < VC_HOP) continue;
        have = 0;

        // Giữ nút để ghi key: ghi thẳng từ lúc bấm đến lúc nhả (không VAD, không nhận diện)
        if (pReq && !pActive) { pReq = false; pActive = true; engine.pttBegin(); }
        if (pActive) {
            engine.pttFeed(hop);
            float db0 = engine.levelDb();
            int l0 = (int)((db0 + 70.0f) * 100.0f / 50.0f);
            lvl = (uint8_t)(l0 < 0 ? 0 : (l0 > 100 ? 100 : l0));
            st = ENROLL;
            if (!pWant) {
                pActive = false;
                finishPtt(engine.pttEnd());
                engine.reset();
                have = 0;
            }
            continue;
        }

        int r = engine.feed(hop);
        float db = engine.levelDb();
        int l = (int)((db + 70.0f) * 100.0f / 50.0f);
        lvl = (uint8_t)(l < 0 ? 0 : (l > 100 ? 100 : l));
        st = (enState == EN_WAIT) ? ENROLL : (engine.inUtterance() ? CAPTURE : LISTEN);
        if (r) handleUtterance(r);
    }
}