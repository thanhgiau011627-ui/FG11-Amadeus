#include "AudioDevice.h"
#include "TaskConfig.h"

#include <math.h>
#include "driver/dac_continuous.h"   // DAC DMA (ESP-IDF 5.x / Arduino-ESP32 core 3.x)
#include "esp_timer.h"

// ===================== CYD ESP32-2432S028 =====================
// Loa: đầu nối loa 2 chân có sẵn, nối qua mạch khuếch đại SC8002B vào GPIO26 (DAC kênh 2).
//   => KHÔNG cần mạch ngoài, cắm loa 8 ohm thẳng vào đầu nối. Âm thanh ra dạng ANALOG (DAC 8-bit).
//   GPIO25 (kênh DAC còn lại) là chân CLK của cảm ứng nên TUYỆT ĐỐI không bật kênh đó.
//   Mic (tùy chọn, CYD không có sẵn): INMP441 nối vào các chân mở rộng còn trống:
//   BCLK -> IO22 (CN1), WS -> IO27 (CN1), DOUT -> IO35 (P3, chân chỉ-đọc). Chân L/R của mic nối GND.
//   Thẻ nhớ: CS = GPIO5.
#define MIC_BCLK_PIN 22
#define MIC_WS_PIN   27
#define MIC_DIN_PIN  35

#define SPK_RATE         24000   // Gemini trả PCM 24 kHz => phát thẳng, không cần đổi tần số
// Thiết lập riêng của máy bạn: tạo file include/UserConfig.local.h (git bỏ qua, không bao giờ xung đột khi pull), ví dụ:
//   #define SPK_VOLUME_DEF 64
#if defined(__has_include)
#if __has_include("UserConfig.local.h")
#include "UserConfig.local.h"
#endif
#endif
#ifndef SPK_DITHER
#define SPK_DITHER 0             // 1 = dither TPDF + định hình nhiễu khi đổi 16->8 bit (thử nghiệm, có thể làm hiss to hơn); 0 = làm tròn thường
#endif
#ifndef SPK_LPF
#define SPK_LPF 1                // 1 = lọc chống aliasing khi hạ tần số nhạc 44,1/48 kHz -> 24 kHz; 0 = tắt (để so sánh)
#endif
#ifndef SPK_VOLUME_DEF
#define SPK_VOLUME_DEF   40      // Âm lượng loa mặc định 0-100 (DAC full-scale dễ rè, nên để < 100); đổi lúc chạy bằng setVolume()
#endif
#define AUDIO_NVS_NS     "audio"
#define BEEP_AMP         60      // Biên độ tiếng bíp (0-127)

// Độ khuếch đại mic: INMP441 xuất 24-bit nằm ở 24 bit cao của từ 32-bit.
//   >> 16 = gain 1x, >> 14 = gain 4x, >> 13 = gain 8x
#define MIC_GAIN_SHIFT 14

static bool micRunning = false;
static volatile int spkVolumePct = SPK_VOLUME_DEF;   // 0..100, đọc từ task SpkFeed/phát nhạc, ghi từ UI

// --- Trạng thái loa (DAC) ---
static dac_continuous_handle_t dacHandle = NULL;
static dac_continuous_config_t dacCfg = {};
static bool dacReady = false;                 // phần cứng DAC dùng được (cấu hình hợp lệ)
static bool dacOn = false;                    // kênh đang mở (đã tạo + enable)
static SemaphoreHandle_t spkMux = NULL;

// Tần số THỰC mà DMA/DAC tiêu thụ mẫu (mẫu/giây). Mặc định = SPK_RATE; spkFeedTask đo thật lúc boot rồi sửa lại,
// vì trên một số bản core DAC chạy gấp đôi freq_hz đã cấu hình (=> phát nhanh + ring cạn, đệm im lặng nghe "rè").
static volatile uint32_t dacRateActual = SPK_RATE;
static volatile bool dacRateMeasured = false;
static volatile uint32_t dacRateMeasuredHz = 0, dacEvtBuf = 0, dacLoadedLast = 0;
static volatile bool dacRateLogPending = false;

// In kết quả đo (một lần) từ task gọi phát, không phải từ SpkFeed. Chỉ dùng số nguyên.
static void spkReportRate() {
    if (!dacRateLogPending) return;
    dacRateLogPending = false;
}

// --- Lọc thông thấp chống chồng phổ (aliasing) khi HẠ tần số: nhạc 44,1/48 kHz -> 24 kHz ---
// Nội suy tuyến tính KHÔNG lọc nên phần 12-22 kHz của mp3 bị gập xuống dải nghe được => tiếng "rè". Lọc Butterworth bậc 4
// (2 biquad nối tiếp) cắt ở 0,45 x tần số ra TRƯỚC khi nội suy. Chỉ bật khi tần số nguồn cao hơn tần số ra.
struct Biquad { float b0, b1, b2, a1, a2, z1, z2; };
static Biquad lpf[2];
static uint32_t lpfKey = 0;                      // (rate nguồn, rate ra) đã tính hệ số
static void lpfDesign(uint32_t srcRate, uint32_t outRate) {
    uint32_t key = srcRate * 31u + outRate;
    if (key == lpfKey) return;
    lpfKey = key;
    const float fc = 0.45f * (float)outRate;
    const float K = tanf((float)M_PI * fc / (float)srcRate);
    const float Q[2] = {0.5412f, 1.3066f};
    for (int i = 0; i < 2; i++) {
        float norm = 1.0f / (1.0f + K / Q[i] + K * K);
        lpf[i].b0 = K * K * norm;
        lpf[i].b1 = 2.0f * lpf[i].b0;
        lpf[i].b2 = lpf[i].b0;
        lpf[i].a1 = 2.0f * (K * K - 1.0f) * norm;
        lpf[i].a2 = (1.0f - K / Q[i] + K * K) * norm;
        lpf[i].z1 = lpf[i].z2 = 0;
    }
}
static inline float lpfRun(float x) {
    for (int i = 0; i < 2; i++) {
        Biquad &q = lpf[i];
        float y = q.b0 * x + q.z1;
        q.z1 = q.b1 * x - q.a1 * y + q.z2;
        q.z2 = q.b2 * x - q.a2 * y;
        x = y;
    }
    return x;
}
static void lpfReset() { for (int i = 0; i < 2; i++) lpf[i].z1 = lpf[i].z2 = 0; }

// --- Trạng thái bộ đổi tần số (cho phát WAV từ SD) ---
static struct { int32_t pos; int16_t prev; } rs = {0, 0};

AudioDevice::AudioDevice() : tx_handle(NULL), rx_handle(NULL) {}

// ---------- Hàm nội bộ cho loa ----------

// 16-bit -> 8-bit cho DAC. DAC chỉ có 8 bit nên lượng tử hóa thô sinh méo/"rè" nhất là khi âm lượng thấp.
// Giảm bằng: (1) dither tam giác TPDF (biến méo thành nhiễu đều), (2) định hình nhiễu bậc 1 (đẩy nhiễu lên dải cao,
// nơi tai và loa nhỏ ít nhạy). Trạng thái chia sẻ vì mọi ghi loa đều đi qua spkMux.
static int32_t  qErr = 0;                       // sai số lượng tử của mẫu trước (đơn vị 1/256 bậc 8-bit)
static uint32_t qRng = 0x1234567u;
static inline int32_t qRand() { qRng ^= qRng << 13; qRng ^= qRng >> 17; qRng ^= qRng << 5; return (int32_t)(qRng & 0xFF); }

static inline uint8_t pcm16ToU8(int32_t s) {
    s = (s * spkVolumePct) / 100;               // 16-bit có dấu; 1 bậc 8-bit = 256 đơn vị
#if !SPK_DITHER
    int32_t v = ((s + 128) >> 8) + 128;         // làm tròn thường
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    return (uint8_t)v;
#else
    int32_t target = s + qErr;
    int32_t dither = (qRand() - qRand()) >> 1;   // TPDF nhẹ, ±127 (~±0,5 bậc): đủ phá méo mà không thổi hiss lúc im
    int32_t q = (target + dither + 128) >> 8;   // làm tròn về bậc 8-bit
    if (q < -128) q = -128;
    if (q > 127) q = 127;
    int32_t e = target - (q << 8);
    if (e > 512) e = 512;                       // chống trôi khi bị clip
    if (e < -512) e = -512;
    qErr = e;
    return (uint8_t)(q + 128);
#endif
}

// ---------------------------------------------------------------------------------------------
// Đường phát: ring buffer + task nạp DMA (chế độ "async" của dac_continuous).
// Lý do: ghi đồng bộ dac_continuous_write() bị "Get available descriptor timeout" mỗi khi DMA cạn dữ liệu
// (mạng trễ, audio tới theo cụm). Ở chế độ async, driver báo từng descriptor vừa phát xong; task SpkFeed lấy
// dữ liệu từ ring buffer, thiếu thì đệm im lặng (128), nên DMA luôn có dữ liệu và không bao giờ cạn.
// Kênh DAC mở MỘT LẦN lúc boot và không bao giờ đóng/tạo lại (cũng hết phân mảnh heap).
// ---------------------------------------------------------------------------------------------
#define SPK_RING_BYTES 4096                     // lũy thừa của 2; 4096 byte ~ 0,17 s ở 24 kHz (nhỏ để chừa heap cho TLS)
#define SPK_RING_MASK  (SPK_RING_BYTES - 1)

static uint8_t *spkRing = NULL;
static volatile uint32_t spkHead = 0;           // số byte đã ghi (chỉ task ghi tăng)
static volatile uint32_t spkTail = 0;           // số byte đã đọc (chỉ task SpkFeed tăng)
static volatile uint32_t spkLastWriteMs = 0;   // lần cuối có audio mới vào ring (để xả phần đuôi khi hết đoạn)
#define SPK_PREBUF 2048                         // đệm trước (byte ~85 ms) sau mỗi lần ring cạn: chống ngắt quãng khi mạng giật
static volatile bool spkFlushReq = false;
static volatile uint32_t spkFlushTo = 0;
static QueueHandle_t spkEvtQ = NULL;
static TaskHandle_t spkTask = NULL;

static bool IRAM_ATTR spkOnConvDone(dac_continuous_handle_t, const dac_event_data_t *event, void *) {
    BaseType_t woken = pdFALSE;
    if (spkEvtQ) xQueueSendFromISR(spkEvtQ, event, &woken);
    return woken == pdTRUE;
}

static void spkFeedTask(void *) {
    static uint8_t tmp[1024];                   // >= evt.buf_size (đo thực tế: 1024; descriptor chỉ chứa 512 mẫu)
    dac_event_data_t evt;
    int64_t mT0 = 0;                            // đo tần số thật (xem dưới)
    uint32_t mCnt = 0;
    int mSkip = 4;
    bool buffering = true;                      // đang chờ đủ đệm trước khi phát (phát im lặng trong lúc chờ)
    for (;;) {
        if (xQueueReceive(spkEvtQ, &evt, portMAX_DELAY) != pdTRUE) continue;
        size_t want = evt.buf_size;
        if (want > sizeof(tmp)) want = sizeof(tmp);

        if (spkFlushReq) {                      // nói chen: bỏ phần audio đã xếp hàng trước thời điểm flush
            uint32_t ft = spkFlushTo;
            if ((int32_t)(ft - spkTail) > 0) spkTail = ft;
            spkFlushReq = false;
            buffering = true;
        }
        uint32_t t = spkTail;
        uint32_t avail = spkHead - t;
        if (buffering && (avail >= SPK_PREBUF || (avail > 0 && (uint32_t)(millis() - spkLastWriteMs) > 120))) buffering = false;
        size_t n = buffering ? 0 : (avail < want ? avail : want);
        for (size_t i = 0; i < n; i++) tmp[i] = spkRing[(t + i) & SPK_RING_MASK];
        if (n < want) memset(tmp + n, 128, want - n);   // thiếu dữ liệu: im lặng (mức giữa)

        // Driver CHỈ nhận được `loaded` mẫu (descriptor có thể nhỏ hơn evt.buf_size). Chỉ trừ ring đúng số mẫu đã nạp,
        // nếu không phần còn lại bị bỏ rơi => audio mất nửa, nghe nhanh + rè.
        size_t loaded = 0;
        dac_continuous_write_asynchronously(dacHandle, (uint8_t *)evt.buf, evt.buf_size, tmp, want, &loaded);
        size_t used = loaded < n ? loaded : n;
        spkTail = t + (uint32_t)used;
        if (!buffering && (uint32_t)(spkHead - spkTail) == 0) buffering = true;   // ring cạn -> đệm lại trước khi phát tiếp

        // Đo tần số thật của DAC: số mẫu nạp vào mỗi descriptor / thời gian giữa các sự kiện, trong ~0,6 s đầu
        if (!dacRateMeasured && loaded > 0) {
            if (mSkip > 0) mSkip--;
            else {
                int64_t now = esp_timer_get_time();
                if (!mT0) { mT0 = now; mCnt = 0; }
                else {
                    mCnt += (uint32_t)loaded;
                    int64_t dt = now - mT0;
                    if (dt >= 600000) {
                        double measured = (double)mCnt * 1e6 / (double)dt;
                        double ratio = measured / (double)SPK_RATE;
                        static const double cand[] = {0.5, 1.0, 2.0, 3.0, 4.0};
                        double best = 0, bestErr = 1e9;
                        for (double c : cand) { double e = fabs(ratio - c) / c; if (e < bestErr) { bestErr = e; best = c; } }
                        double rate = (bestErr < 0.10) ? best * SPK_RATE : measured;   // gần bội số nguyên thì làm tròn
                        if (rate < 8000) rate = 8000;
                        if (rate > 192000) rate = 192000;
                        dacRateActual = (uint32_t)rate;
                        dacRateMeasured = true;
                        dacRateMeasuredHz = (uint32_t)measured;      // KHÔNG printf ở đây: stack SpkFeed chỉ 2 KB
                        dacEvtBuf = (uint32_t)evt.buf_size;
                        dacLoadedLast = (uint32_t)loaded;
                        dacRateLogPending = true;
                    }
                }
            }
        }
    }
}

// Mở kênh DAC (chỉ gọi lúc boot, khi ĐANG giữ spkMux)
static bool spkOpenLocked() {
    if (dacOn) return true;
    if (!spkRing) spkRing = (uint8_t *)malloc(SPK_RING_BYTES);
    if (!spkRing) return false;
    if (!spkEvtQ) spkEvtQ = xQueueCreate(8, sizeof(dac_event_data_t));
    if (!spkEvtQ) return false;
    if (dac_continuous_new_channels(&dacCfg, &dacHandle) != ESP_OK) { dacHandle = NULL; return false; }

    dac_event_callbacks_t cbs = {};
    cbs.on_convert_done = spkOnConvDone;
    bool ok = dac_continuous_register_event_callback(dacHandle, &cbs, NULL) == ESP_OK;
    if (ok && !spkTask) {
        ok = xTaskCreatePinnedToCore(spkFeedTask, "SpkFeed", TASK_SPKFEED_STACK, NULL, TASK_SPKFEED_PRIO, &spkTask, TASK_SPKFEED_CORE) == pdPASS;
    }
    if (ok) ok = dac_continuous_enable(dacHandle) == ESP_OK;
    if (ok) ok = dac_continuous_start_async_writing(dacHandle) == ESP_OK;
    if (!ok) {
        dac_continuous_disable(dacHandle);
        dac_continuous_del_channels(dacHandle);
        dacHandle = NULL;
        return false;
    }
    dacOn = true;
    return true;
}

// Đẩy PCM 8-bit 24 kHz vào ring buffer; ring đầy thì chờ (tối đa 1,5 s). Gọi khi ĐANG giữ spkMux.
static bool spkWriteLocked(uint8_t *buf, size_t len) {
    if (!dacReady || !dacOn || len == 0) return false;
    size_t off = 0;
    uint32_t t0 = millis();
    while (off < len) {
        uint32_t h = spkHead;
        uint32_t freeB = SPK_RING_BYTES - (h - spkTail);
        if (freeB == 0) {
            if ((uint32_t)(millis() - t0) > 1500) return false;
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        size_t n = len - off;
        if (n > freeB) n = freeB;
        for (size_t i = 0; i < n; i++) spkRing[(h + i) & SPK_RING_MASK] = buf[off + i];
        __sync_synchronize();                    // dữ liệu phải ghi xong trước khi công bố head
        spkHead = h + (uint32_t)n;
        spkLastWriteMs = millis();
        off += n;
    }
    return true;
}

static bool spkWrite(uint8_t *buf, size_t len) {
    if (!spkMux || xSemaphoreTake(spkMux, pdMS_TO_TICKS(1500)) != pdTRUE) return false;
    bool ok = spkWriteLocked(buf, len);
    xSemaphoreGive(spkMux);
    return ok;
}

// PCM 16-bit (mono hoặc stereo, tần số bất kỳ 8-48 kHz) -> mono 24 kHz 8-bit, nội suy tuyến tính.
// rs.pos / rs.prev giữ vị trí giữa các lần gọi để không bị tiếng "lạch tạch" ở mối nối chunk.
static bool spkResampleWrite(const int16_t *in, size_t frames, int ch, uint32_t rate) {
    if (!dacReady || !spkMux) return false;
    spkReportRate();
    if (rate < 8000) rate = 8000;
    if (rate > 48000) rate = 48000;
    const int32_t step = (int32_t)(((uint64_t)rate << 16) / dacRateActual);   // mẫu nguồn / mẫu ra, Q16 (theo tần số THẬT của DAC)

    if (xSemaphoreTake(spkMux, pdMS_TO_TICKS(1500)) != pdTRUE) return false;

    const bool lowpass = SPK_LPF && rate * 10 > dacRateActual * 11;   // nguồn cao hơn ra hơn 10% -> lọc
    if (lowpass) lpfDesign(rate, dacRateActual);

    bool ok = true;
    size_t done = 0;
    int16_t mono[256];
    uint8_t out[1024];

    while (done < frames && ok) {
        size_t n = frames - done;
        if (n > 256) n = 256;
        {   // tăng tần số mạnh (vd 24k -> 96k) thì mỗi mẫu vào ra nhiều mẫu: giới hạn n để `out` không bị cụt
            int32_t maxIn = (int32_t)(((int64_t)(sizeof(out) - 2) * step) >> 16) - 2;
            if (maxIn < 2) maxIn = 2;
            if (n > (size_t)maxIn) n = (size_t)maxIn;
        }

        for (size_t i = 0; i < n; i++) {
            mono[i] = (ch == 1)
                ? in[done + i]
                : (int16_t)(((int32_t)in[2 * (done + i)] + (int32_t)in[2 * (done + i) + 1]) / 2);
        }
        if (lowpass) {                            // hạ tần số: lọc chống aliasing trước khi nội suy
            for (size_t i = 0; i < n; i++) {
                float y = lpfRun((float)mono[i]);
                if (y > 32767.0f) y = 32767.0f;
                if (y < -32768.0f) y = -32768.0f;
                mono[i] = (int16_t)y;
            }
        }

        size_t o = 0;
        int32_t p = rs.pos;
        while ((p >> 16) <= (int32_t)n - 2 && o < sizeof(out)) {
            int32_t idx  = p >> 16;
            int32_t frac = p & 0xFFFF;
            int32_t a = (idx < 0) ? rs.prev : mono[idx];
            int32_t b = mono[idx + 1];
            int32_t s = a + (int32_t)(((int64_t)(b - a) * frac) >> 16);
            out[o++] = pcm16ToU8(s);
            p += step;
        }
        rs.pos = p - ((int32_t)n << 16);
        rs.prev = mono[n - 1];

        if (o > 0) ok = spkWriteLocked(out, o);
        done += n;
    }

    xSemaphoreGive(spkMux);
    return ok;
}

// ---------- Khởi tạo ----------

void AudioDevice::init() {
    // 1. Thẻ SD: KHÔNG mount ở đây. SDManager mount khi cần (lazy): mount SD tốn ~30 KB heap, làm TLS của Gemini Live hết bộ nhớ.


    // Âm lượng đã lưu (NVS); chưa có thì dùng mặc định
    {
        Storage p;
        if (p.begin(AUDIO_NVS_NS, true)) {
            int v = p.getInt("vol", SPK_VOLUME_DEF);
            p.end();
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            spkVolumePct = v;
        }
    }

    // 2. Loa trên board: DAC DMA, CHỈ kênh GPIO26
    spkMux = xSemaphoreCreateMutex();

    dacCfg = {};
    dacCfg.chan_mask = DAC_CHANNEL_MASK_CH1;        // CH1 = GPIO26 (CH0 = GPIO25 là CLK cảm ứng, không dùng)
    dacCfg.desc_num  = 3;
    dacCfg.buf_size  = 1024;
    dacCfg.freq_hz   = SPK_RATE;                    // DAC mặc định hỗ trợ từ ~19.6 kHz trở lên
    dacCfg.offset    = 0;
    dacCfg.clk_src   = DAC_DIGI_CLK_SRC_DEFAULT;
    dacCfg.chan_mode = DAC_CHANNEL_MODE_SIMUL;

    esp_err_t err = ESP_OK;
    if (xSemaphoreTake(spkMux, portMAX_DELAY) == pdTRUE) {
        // Mở kênh DAC một lần (giữ mở vĩnh viễn), nạp DMA bằng task SpkFeed
        if (!spkOpenLocked()) {
            err = ESP_FAIL;
            Serial.println("[AudioDevice] Mở kênh DAC lỗi");
        } else {
            dacReady = true;
        }
        xSemaphoreGive(spkMux);
    }

    // 3. Mic INMP441 (tùy chọn). DAC DMA chiếm I2S0 trên ESP32 nên mic dùng I2S1.
    i2s_chan_config_t rx_chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    err = i2s_new_channel(&rx_chan_cfg, NULL, &rx_handle);
    if (err != ESP_OK) {
        Serial.printf("[AudioDevice] i2s_new_channel (mic) lỗi: %d\n", err);
        rx_handle = NULL;
    } else {
        i2s_std_config_t rx_std_cfg = {
            .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(16000),
            .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
            .gpio_cfg = {
                .mclk = I2S_GPIO_UNUSED,
                .bclk = (gpio_num_t)MIC_BCLK_PIN,
                .ws   = (gpio_num_t)MIC_WS_PIN,
                .dout = I2S_GPIO_UNUSED,
                .din  = (gpio_num_t)MIC_DIN_PIN,
            },
        };
        err = i2s_channel_init_std_mode(rx_handle, &rx_std_cfg);
        if (err != ESP_OK) Serial.printf("[AudioDevice] init mic lỗi: %d\n", err);
    }
    micRunning = false;   // mic chỉ bật khi bấm MIC

}

// ---------- Âm lượng ----------
void AudioDevice::setVolume(int pct, bool persist) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    if (pct == spkVolumePct) return;
    spkVolumePct = pct;                              // có hiệu lực ngay ở mẫu kế tiếp (không cần khóa)
    if (persist) {
        Storage p;
        if (p.begin(AUDIO_NVS_NS, false)) {
            p.putInt("vol", pct);
            p.end();
        }
    }
}

int AudioDevice::volume() const {
    return spkVolumePct;
}

// ---------- Bíp: sinh sóng sin 24 kHz, phát qua loa trên board ----------
// Có đoạn tăng/giảm biên độ 4 ms ở hai đầu để tránh tiếng "tạch".
void AudioDevice::playBeep(int frequency, int duration) {
    if (!dacReady || frequency <= 0 || duration <= 0) return;
    spkReportRate();

    const uint32_t R = dacRateActual;
    const size_t total = (size_t)R * (size_t)duration / 1000;
    const size_t fade  = (size_t)R * 4 / 1000;
    const float inc = 2.0f * (float)M_PI * (float)frequency / (float)R;

    uint8_t buf[256];
    float phase = 0.0f;
    size_t done = 0;

    while (done < total) {
        size_t n = total - done;
        if (n > sizeof(buf)) n = sizeof(buf);

        for (size_t i = 0; i < n; i++) {
            size_t k = done + i;
            float env = 1.0f;
            if (k < fade) env = (float)k / (float)fade;
            else if (total - k < fade) env = (float)(total - k) / (float)fade;

            buf[i] = (uint8_t)(128 + (int)(sinf(phase) * env * BEEP_AMP));
            phase += inc;
            if (phase > 2.0f * (float)M_PI) phase -= 2.0f * (float)M_PI;
        }
        if (!spkWrite(buf, n)) break;
        done += n;
    }

    // Chốt về mức giữa để lần phát sau không bị nhảy mức
    memset(buf, 128, 64);
    spkWrite(buf, 64);
}

// ==========================================
// ĐIỀU KHIỂN MIC & SPEAKER CHO AI CHAT
// ==========================================

// DC blocker (INMP441 có điện áp lệch DC) - trạng thái giữ giữa các lần đọc
static float dcPrevIn = 0.0f, dcPrevOut = 0.0f;

void AudioDevice::startMicStream() {
    if (!rx_handle || micRunning) return;
    dcPrevIn = 0.0f;
    dcPrevOut = 0.0f;
    if (i2s_channel_enable(rx_handle) == ESP_OK) micRunning = true;
    else Serial.println("[AudioDevice] Không bật được RX");
}

void AudioDevice::stopMicStream() {
    if (!rx_handle || !micRunning) return;
    i2s_channel_disable(rx_handle);
    micRunning = false;
}

// Đọc mic rồi đổi thành PCM 16-bit, mono, little-endian, 16 kHz đúng format Gemini Live yêu cầu.
// `size` là số byte ĐẦU RA mong muốn (tối đa 1024 byte = 512 mẫu); *readBytes là số byte đầu ra thực tế.
bool AudioDevice::readMicBuffer(uint8_t *dest, size_t size, size_t *readBytes) {
    *readBytes = 0;
    if (!rx_handle || !micRunning) return false;

    static int32_t raw[512];                       // 512 mẫu 32-bit = 2048 byte
    size_t maxSamples = size / 2;
    if (maxSamples > 512) maxSamples = 512;
    if (maxSamples == 0) return false;

    size_t gotBytes = 0;
    esp_err_t err = i2s_channel_read(rx_handle, raw, maxSamples * sizeof(int32_t), &gotBytes, pdMS_TO_TICKS(100));
    if (gotBytes == 0) {
        static uint32_t lastLog = 0;
        if (millis() - lastLog > 1000) {
            lastLog = millis();
            Serial.printf("[Mic] i2s_channel_read không có dữ liệu: err=%d (%s)\n", err, esp_err_to_name(err));
        }
        return false;
    }

    size_t n = gotBytes / sizeof(int32_t);
    for (size_t i = 0; i < n; i++) {
        float x = (float)(raw[i] >> MIC_GAIN_SHIFT);       // khuếch đại
        float y = x - dcPrevIn + 0.995f * dcPrevOut;       // lọc thành phần DC
        dcPrevIn = x;
        dcPrevOut = y;

        int32_t s = (int32_t)y;
        if (s > 32767) s = 32767;                          // chống tràn (clip)
        if (s < -32768) s = -32768;

        dest[2 * i]     = (uint8_t)(s & 0xFF);             // little-endian
        dest[2 * i + 1] = (uint8_t)((s >> 8) & 0xFF);
    }

    *readBytes = n * 2;
    return n > 0;
}

// Audio trả về từ Gemini Live: PCM 16-bit MONO 24 kHz. Đi qua bộ nội suy để khớp tần số THẬT của DAC.
bool AudioDevice::writeSpeakerAudio24kMono(const uint8_t *src, size_t size) {
    if (!dacReady || !src) return false;

    size_t total = size / 2;
    size_t done = 0;
    int16_t pcm[128];                              // copy ra mảng căn lề (src có thể lẻ địa chỉ)

    while (done < total) {
        size_t n = total - done;
        if (n > 128) n = 128;
        for (size_t i = 0; i < n; i++) {
            size_t b = 2 * (done + i);
            pcm[i] = (int16_t)(src[b] | (src[b + 1] << 8));
        }
        if (!spkResampleWrite(pcm, n, 1, SPK_RATE)) return false;
        done += n;
    }
    return true;
}

// ---------- Cho MxPlayer (audio + video): đẩy PCM 16-bit bất kỳ (mono/stereo, 8-48 kHz) ra loa ----------
// Chặn khi ring đầy => tự giãn nhịp theo thời gian thực (người gọi không cần tự delay).
bool AudioDevice::writePcm16(const int16_t *samples, size_t frames, int ch, uint32_t rate) {
    if (!samples || frames == 0 || (ch != 1 && ch != 2)) return false;
    return spkResampleWrite(samples, frames, ch, rate);
}

// Đặt lại bộ nội suy (gọi đầu mỗi bài / mỗi video để không dính mẫu cuối của bài trước)
void AudioDevice::resetResampler() {
    rs.pos = 0;
    rs.prev = 0;
    lpfReset();
}

// Chờ loa phát hết phần đã xếp (ring + DMA), tối đa timeoutMs. Dùng khi hết bài để không cắt đuôi.
void AudioDevice::drainSpeaker(uint32_t timeoutMs) {
    uint32_t t0 = millis();
    while ((uint32_t)(spkHead - spkTail) > 0 && (uint32_t)(millis() - t0) < timeoutMs) vTaskDelay(pdMS_TO_TICKS(5));
    vTaskDelay(pdMS_TO_TICKS(150));   // phần còn trong DMA (~3 x 1024 mẫu)
}

// Dừng loa NGAY (nói chen): bỏ toàn bộ audio đang xếp trong ring buffer (task SpkFeed thực hiện ở descriptor kế tiếp,
// trễ tối đa ~40 ms; phần đã nằm trong DMA ~170 ms vẫn phát nốt). Không cần khóa nên gọi từ task nào cũng được.
void AudioDevice::flushSpeaker() {
    if (!dacReady) return;
    rs.pos = 0;
    rs.prev = 0;
    lpfReset();
    spkFlushTo = spkHead;
    __sync_synchronize();
    spkFlushReq = true;
}