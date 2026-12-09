#pragma once
// ============================================================================
// VoiceCmdEngine.h - Lõi nhận diện MỘT từ khóa (command key) offline, thuần C++ (không Arduino/LVGL/I2S) nên chạy thử được trên PC.
//
// Cách làm (hợp ESP32 không PSRAM, không cần mạng, không cần model): so khớp mẫu giọng đã thu của chính bạn
//   16 kHz mono -> khung 512 mẫu, bước 256 (16 ms) -> log-mel 20 dải -> 12 hệ số cepstral (c1..c12) -> int8
//   Tách câu bằng năng lượng (VAD thích nghi theo nhiễu nền) -> trừ trung bình cepstral (CMN) -> DTW so với 3 mẫu đã lưu.
// Hạn chế (nói thẳng): nhận theo GIỌNG NGƯỜI ĐÃ THU (speaker-dependent), cần môi trường không quá ồn, từ khóa nên dài ~0,5-1 s
// (2-3 âm tiết) và có âm sắc đặc trưng; không bằng mạng nơ-ron KWS nhưng nhẹ (~14,5 KB RAM tĩnh (.bss, không đụng heap), ~8% một lõi) và hoạt động offline.
// ============================================================================
#include <stdint.h>
#include <string.h>
#include <math.h>

#define VC_RATE        16000
#define VC_FRAME       512
#define VC_HOP         256                 // 16 ms
#define VC_MEL         20
#define VC_CEP         12
#define VC_MAX_FRAMES  70                  // câu dài tối đa ~1,1 s
#define VC_MIN_FRAMES  8                   // ngắn hơn ~130 ms: bỏ (tiếng ho, gõ)
#define VC_TAKES       3                   // số lần thu mẫu
#define VC_RING        96
#define VC_CEP_SCALE   8.0f                // int8 = cepstral * 8

// ---- Tham số chỉnh được (hiệu chỉnh bằng log "[VCmd] dist=..." trên thiết bị thật) ----
#define VC_SNR_DB          9.0f            // khung được coi là "có tiếng" khi cao hơn nhiễu nền ngần này dB
#define VC_MIN_DB          -52.0f          // và phải cao hơn mức tuyệt đối này (dB so với full scale)
#define VC_START_FRAMES    3               // cần 3 khung có tiếng liên tiếp để bắt đầu một câu
#define VC_PRE_FRAMES      3               // lấy thêm khung trước lúc bắt đầu
#define VC_POST_FRAMES     2
#define VC_HANG_FRAMES     20              // im lặng 320 ms thì kết thúc câu
#define VC_ENROLL_MAX_D    20.0f           // 3 lần thu của bạn lệch nhau quá mức này (đơn vị int8) => báo thu không ổn định
#define VC_THR_MARGIN      1.1f            // ngưỡng = (khoảng cách gần nhất lớn nhất giữa các lần thu) * hệ số này + VC_THR_ADD
#define VC_THR_ADD         0.3f
#define VC_THR_MIN         2.0f
#define VC_THR_SINGLE      3.5f            // ngưỡng khi mới có 1 mẫu (chưa hiệu chỉnh được bằng cặp)
#define VC_LEN_MIN_RATIO   0.55f           // độ dài câu so với mẫu phải trong [0.55, 1.8]
#define VC_LEN_MAX_RATIO   1.80f

struct VcTemplate {
    uint8_t n = 0;
    int8_t  f[VC_MAX_FRAMES][VC_CEP];
};

struct VcModel {
    uint8_t    count = 0;                  // số mẫu hợp lệ (0 = chưa có command key)
    float      thr = 0;                    // ngưỡng chấp nhận (khoảng cách DTW chuẩn hóa), ở độ nhạy 50%
    VcTemplate t[VC_TAKES];
    float avgLen() const { if (!count) return 0; float s = 0; for (int i = 0; i < count; i++) s += t[i].n; return s / count; }
};

class VcEngine {
public:
    VcEngine() { init(); }

    void reset() { fc = 0; state = IDLE; run = 0; noiseDb = -55.0f; qLen = 0; memset(buf, 0, sizeof(buf)); prevLevel = 0; }

    // Nạp đúng 256 mẫu 16-bit. Trả: 0 = không có gì, 1 = vừa thu xong một câu (xem query()/queryLen()), 2 = câu bị bỏ (quá ngắn/dài)
    // ---- Chế độ GIỮ NÚT để ghi (push-to-talk): ghi từ lúc bấm đến lúc nhả, không dùng VAD ----
    // pttBegin() -> nhiều lần pttFeed(hop) -> pttEnd(): trả số khung (đã cắt đầu/đuôi im lặng và CMN, đọc bằng query()), -1 = quá ngắn, -2 = giữ quá lâu.
    void pttBegin() { pLen = 0; pOver = false; }
    void pttFeed(const int16_t *hop) {
        int8_t feat[VC_CEP];
        float eDb;
        pushHop(hop, feat, &eDb);
        curDb = eDb;
        if (pLen < VC_MAX_FRAMES) { memcpy(q[pLen], feat, VC_CEP); qDb[pLen] = eDb; pLen++; }
        else pOver = true;
    }
    int pttEnd() {
        qLen = 0;
        if (pOver) return -2;
        if (pLen < VC_MIN_FRAMES) return -1;
        float mx = -120.0f;
        for (int i = 0; i < pLen; i++) if (qDb[i] > mx) mx = qDb[i];
        float thr = mx - 28.0f;                       // bỏ khung nhỏ hơn đỉnh 28 dB ở hai đầu (tiếng bấm nút, im lặng)
        if (thr < -80.0f) thr = -80.0f;
        int s0 = 0, e0 = pLen - 1;
        while (s0 < pLen && qDb[s0] < thr) s0++;
        while (e0 > s0 && qDb[e0] < thr) e0--;
        s0 = s0 > 2 ? s0 - 2 : 0;                     // chừa lề 2 khung đầu, 1 khung cuối
        e0 = e0 + 1 < pLen ? e0 + 1 : pLen - 1;
        int len = e0 - s0 + 1;
        if (len < VC_MIN_FRAMES) return -1;
        if (s0 > 0) memmove(q, q[s0], (size_t)len * VC_CEP);
        qLen = len;
        cmn(q, qLen);
        return len;
    }

    int feed(const int16_t *hop) {
        float eDb;
        int8_t feat[VC_CEP];
        pushHop(hop, feat, &eDb);
        curDb = eDb;

        int slot = fc % VC_RING;
        memcpy(ring[slot], feat, VC_CEP);
        ringDb[slot] = eDb;

        bool speech = (eDb > noiseDb + VC_SNR_DB) && (eDb > VC_MIN_DB);
        if (state == IDLE) {
            if (!speech) { noiseDb += (eDb - noiseDb) * 0.05f; if (noiseDb < -90) noiseDb = -90; if (noiseDb > -30) noiseDb = -30; }
            run = speech ? run + 1 : 0;
            if (run >= VC_START_FRAMES) {
                state = IN;
                int64_t s = (int64_t)fc - (run - 1) - VC_PRE_FRAMES;
                startFc = s < 0 ? 0 : (uint32_t)s;
                lastSpeechFc = fc;
            }
        } else {
            if (speech) lastSpeechFc = fc;
            uint32_t span = fc - startFc + 1;
            if (span > (uint32_t)(VC_RING - 4) || span > VC_MAX_FRAMES + VC_HANG_FRAMES + 4) {   // quá dài: bỏ, chờ im lặng
                fc++; state = IDLE; run = 0; return 2;
            }
            if (fc - lastSpeechFc >= VC_HANG_FRAMES) {
                uint32_t endFc = lastSpeechFc + VC_POST_FRAMES;
                if (endFc > fc) endFc = fc;
                int len = (int)(endFc - startFc + 1);
                state = IDLE; run = 0;
                fc++;
                if (len < VC_MIN_FRAMES || len > VC_MAX_FRAMES) return 2;
                for (int i = 0; i < len; i++) memcpy(q[i], ring[(startFc + i) % VC_RING], VC_CEP);
                qLen = len;
                cmn(q, qLen);
                return 1;
            }
        }
        fc++;
        return 0;
    }

    const int8_t (*query() const)[VC_CEP] { return q; }
    int   queryLen() const { return qLen; }
    float levelDb() const { return curDb; }
    float noiseFloorDb() const { return noiseDb; }
    bool  inUtterance() const { return state == IN; }

    // ---- DTW: khoảng cách chuẩn hóa giữa hai chuỗi (đơn vị int8 trung bình mỗi hệ số mỗi bước) ----
    static float dtw(const int8_t (*a)[VC_CEP], int n, const int8_t (*b)[VC_CEP], int m) {
        static int32_t prev[VC_MAX_FRAMES + 1], cur[VC_MAX_FRAMES + 1];
        const int32_t INF = 0x3FFFFFFF;
        int w = (n > m ? n : m) * 30 / 100; if (w < 6) w = 6;
        int dn = n > m ? n - m : m - n; if (w < dn + 2) w = dn + 2;
        for (int j = 0; j <= m; j++) prev[j] = INF;
        prev[0] = 0;
        for (int i = 1; i <= n; i++) {
            for (int j = 0; j <= m; j++) cur[j] = INF;
            int center = (int)((int64_t)i * m / n);
            int j0 = center - w; if (j0 < 1) j0 = 1;
            int j1 = center + w; if (j1 > m) j1 = m;
            for (int j = j0; j <= j1; j++) {
                int32_t d = 0;
                for (int k = 0; k < VC_CEP; k++) { int x = (int)a[i - 1][k] - (int)b[j - 1][k]; d += x < 0 ? -x : x; }
                int32_t best = prev[j - 1] + 2 * d;                       // chéo (tính gấp đôi: kiểu symmetric2)
                int32_t v1 = prev[j] + d; if (v1 < best) best = v1;
                int32_t v2 = cur[j - 1] + d; if (v2 < best) best = v2;
                cur[j] = best > INF ? INF : best;
            }
            memcpy(prev, cur, (m + 1) * sizeof(int32_t));
        }
        if (prev[m] >= INF) return 1e9f;
        return (float)prev[m] / (float)(n + m) / (float)VC_CEP;
    }

    // Khoảng cách nhỏ nhất giữa câu vừa thu và các mẫu của model (kèm kiểm tra tỉ lệ độ dài). 1e9 nếu độ dài lệch quá.
    static float matchScore(const VcModel &mdl, const int8_t (*qq)[VC_CEP], int ql) {
        if (!mdl.count) return 1e9f;
        float avg = mdl.avgLen();
        if (ql < avg * VC_LEN_MIN_RATIO || ql > avg * VC_LEN_MAX_RATIO) return 1e9f;
        float best = 1e9f;
        for (int i = 0; i < mdl.count; i++) {
            float d = dtw(mdl.t[i].f, mdl.t[i].n, qq, ql);
            if (d < best) best = d;
        }
        return best;
    }

    // Dựng model từ các lần thu (đã CMN). Trả true nếu ổn định; err nhận lý do nếu hỏng. maxPair: khoảng cách lớn nhất giữa các cặp.
    static bool buildModel(const VcTemplate *takes, int k, VcModel &out, const char **err, float *maxPair = nullptr) {
        if (k < 2) { if (err) *err = "need >= 2 takes"; return false; }
        // dmax: cặp xa nhất (kiểm tra ổn định); loo: với mỗi lần thu, khoảng cách tới lần thu GẦN NHẤT còn lại (giống cách chấm lúc nhận diện,
        // vì lúc nhận diện lấy khoảng cách nhỏ nhất tới các mẫu). Ngưỡng bám theo loo lớn nhất, có biên an toàn.
        float dmax = 0, looMax = 0;
        for (int i = 0; i < k; i++) {
            float best = 1e9f;
            for (int j = 0; j < k; j++) {
                if (i == j) continue;
                float d = dtw(takes[i].f, takes[i].n, takes[j].f, takes[j].n);
                if (d > dmax) dmax = d;
                if (d < best) best = d;
            }
            if (best > looMax) looMax = best;
        }
        if (maxPair) *maxPair = dmax;
        if (dmax > VC_ENROLL_MAX_D) { if (err) *err = "takes too different"; return false; }
        out.count = (uint8_t)k;
        for (int i = 0; i < k; i++) if (&out.t[i] != &takes[i]) out.t[i] = takes[i];   // cho phép dựng tại chỗ (takes == out.t)
        float thr = looMax * VC_THR_MARGIN + VC_THR_ADD;
        if (thr < VC_THR_MIN) thr = VC_THR_MIN;
        out.thr = thr;
        return true;
    }

private:
    enum { IDLE, IN } state = IDLE;
    int16_t  buf[VC_FRAME];
    int8_t   ring[VC_RING][VC_CEP];
    float    ringDb[VC_RING];
    int8_t   q[VC_MAX_FRAMES][VC_CEP];
    float    qDb[VC_MAX_FRAMES];       // năng lượng từng khung của chế độ giữ nút (để cắt đầu/đuôi)
    int      pLen = 0;
    bool     pOver = false;
    int      qLen = 0;
    uint32_t fc = 0, startFc = 0, lastSpeechFc = 0;
    int      run = 0;
    float    noiseDb = -55.0f, curDb = -90.0f, prevLevel = 0;

    // bảng tính sẵn (dùng chung mọi đối tượng)
    static float *cosTab()  { static float c[VC_FRAME / 2]; return c; }
    static float *sinTab()  { static float s[VC_FRAME / 2]; return s; }
    static float *dctTab()  { static float d[VC_CEP * VC_MEL]; return d; }
    static float *melEdge() { static float e[VC_MEL + 2]; return e; }
    static bool &ready()    { static bool r = false; return r; }

    static void init() {
        if (ready()) return;
        ready() = true;
        for (int i = 0; i < VC_FRAME / 2; i++) { cosTab()[i] = cosf(6.2831853f * i / VC_FRAME); sinTab()[i] = -sinf(6.2831853f * i / VC_FRAME); }
        for (int n = 0; n < VC_CEP; n++)
            for (int k = 0; k < VC_MEL; k++) dctTab()[n * VC_MEL + k] = (2.0f / VC_MEL) * cosf(3.14159265f * (n + 1) * (k + 0.5f) / VC_MEL);
        float mLo = 2595.0f * log10f(1.0f + 100.0f / 700.0f), mHi = 2595.0f * log10f(1.0f + 7600.0f / 700.0f);
        for (int i = 0; i < VC_MEL + 2; i++) {
            float m = mLo + (mHi - mLo) * i / (VC_MEL + 1);
            float f = 700.0f * (powf(10.0f, m / 2595.0f) - 1.0f);
            melEdge()[i] = f * VC_FRAME / VC_RATE;
        }
    }

    // Trượt cửa sổ thêm một bước (256 mẫu) rồi tính đặc trưng của khung hiện tại
    void pushHop(const int16_t *hop, int8_t *feat, float *eDb) {
        memmove(buf, buf + VC_HOP, (VC_FRAME - VC_HOP) * sizeof(int16_t));
        memcpy(buf + (VC_FRAME - VC_HOP), hop, VC_HOP * sizeof(int16_t));
        frameFeatures(buf, feat, eDb);
    }

    // Hamming tuần hoàn: 0.54 - 0.46*cos(2*pi*i/N), lấy cos từ bảng cosTab (đã có cho FFT) => không cần mảng 2 KB riêng
    static float hamming(int i) {
        float c = (i < VC_FRAME / 2) ? cosTab()[i] : (i == VC_FRAME / 2 ? -1.0f : cosTab()[VC_FRAME - i]);
        return 0.54f - 0.46f * c;
    }

    static void fft(float *re, float *im) {
        const int N = VC_FRAME;
        for (int i = 1, j = 0; i < N; i++) {                       // đảo bit
            int bit = N >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
        }
        for (int len = 2; len <= N; len <<= 1) {
            int step = N / len;
            for (int i = 0; i < N; i += len)
                for (int k = 0; k < len / 2; k++) {
                    float wr = cosTab()[k * step], wi = sinTab()[k * step];
                    int a = i + k, b = i + k + len / 2;
                    float tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                    re[b] = re[a] - tr; im[b] = im[a] - ti;
                    re[a] += tr;        im[a] += ti;
                }
        }
    }

    static void frameFeatures(const int16_t *x, int8_t *out, float *eDb) {
        static float re[VC_FRAME], im[VC_FRAME];
        double sq = 0;
        float prev = 0;
        for (int i = 0; i < VC_FRAME; i++) {
            float s = x[i] * (1.0f / 32768.0f);
            sq += (double)s * s;
            re[i] = (s - 0.97f * prev) * hamming(i);               // pre-emphasis + cửa sổ Hamming (tính từ bảng cos, không tốn bảng riêng)
            im[i] = 0;
            prev = s;
        }
        *eDb = 10.0f * log10f((float)(sq / VC_FRAME) + 1e-10f);
        fft(re, im);
        static float lm[VC_MEL];
        for (int k = 0; k < VC_MEL; k++) {
            float lo = melEdge()[k], ce = melEdge()[k + 1], hi = melEdge()[k + 2];
            int b0 = (int)ceilf(lo), b1 = (int)floorf(hi);
            float sum = 0;
            for (int b = b0; b <= b1 && b < VC_FRAME / 2; b++) {
                float w = (b < ce) ? (b - lo) / (ce - lo) : (hi - b) / (hi - ce);
                if (w < 0) w = 0;
                float p = (re[b] * re[b] + im[b] * im[b]) * (1.0f / ((float)VC_FRAME * VC_FRAME));
                sum += w * p;
            }
            lm[k] = logf(sum + 1e-9f);
        }
        for (int n = 0; n < VC_CEP; n++) {
            float c = 0;
            for (int k = 0; k < VC_MEL; k++) c += dctTab()[n * VC_MEL + k] * lm[k];
            int v = (int)lrintf(c * VC_CEP_SCALE);
            out[n] = (int8_t)(v > 127 ? 127 : (v < -127 ? -127 : v));
        }
    }

public:
    // Trừ trung bình từng hệ số trên cả câu (CMN): bỏ ảnh hưởng của mic/phòng/âm lượng
    static void cmn(int8_t (*m)[VC_CEP], int n) {
        for (int k = 0; k < VC_CEP; k++) {
            int32_t s = 0;
            for (int i = 0; i < n; i++) s += m[i][k];
            int32_t mean = (s >= 0 ? s + n / 2 : s - n / 2) / n;
            for (int i = 0; i < n; i++) { int v = m[i][k] - mean; m[i][k] = (int8_t)(v > 127 ? 127 : (v < -127 ? -127 : v)); }
        }
    }
};