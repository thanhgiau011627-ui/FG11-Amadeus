// Cài đặt FreeRTOS / esp_timer giả cho bản chạy PC (xem src/Platform/native/FreeRtosShim.h)
#include "FgPlatform.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------- Task
struct FgTask {
    TaskFunction_t fn = nullptr;
    void *arg = nullptr;
    std::string name;
    std::atomic<bool> killReq{false};
};
struct FgTaskExit {};                       // ném bởi vTaskDelete(NULL), bắt ở hàm gốc của luồng
static thread_local FgTask *t_self = nullptr;

static void taskThread(FgTask *t) {
    t_self = t;
    try { t->fn(t->arg); }
    catch (const FgTaskExit &) {}
    // FreeRTOS: task thoát khỏi hàm mà không tự xóa là lỗi; ở mô phỏng thì cứ để luồng kết thúc
}

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t, void *arg, UBaseType_t,
                                   TaskHandle_t *out, BaseType_t) {
    if (!fn) return pdFAIL;
    FgTask *t = new FgTask();               // không giải phóng: handle còn có thể bị đọc sau khi task xong (như FreeRTOS)
    t->fn = fn; t->arg = arg; t->name = name ? name : "";
    if (out) *out = t;                      // gán TRƯỚC khi luồng chạy: task có thể đọc handle của chính nó
    try { std::thread(taskThread, t).detach(); }
    catch (...) { if (out) *out = nullptr; delete t; return pdFAIL; }
    return pdPASS;
}

void vTaskDelete(TaskHandle_t h) {
    if (!h || h == t_self) throw FgTaskExit();
    h->killReq = true;
    fprintf(stderr, "[FreeRtosShim] vTaskDelete(task '%s') từ luồng khác: chỉ đánh dấu, không dừng được\n", h->name.c_str());
}

void vTaskDelay(TickType_t ticks) { std::this_thread::sleep_for(std::chrono::milliseconds(ticks)); }

TickType_t xTaskGetTickCount(void) { return millis(); }

void vTaskDelayUntil(TickType_t *prev, TickType_t inc) {
    TickType_t target = *prev + inc;
    int32_t wait = (int32_t)(target - millis());
    if (wait > 0) std::this_thread::sleep_for(std::chrono::milliseconds(wait));
    *prev = target;
}

void fgTaskYield(void) { std::this_thread::yield(); }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 4096; }

// ---------------------------------------------------------------- Mutex
struct FgSem { std::recursive_timed_mutex m; };

SemaphoreHandle_t xSemaphoreCreateMutex(void)          { return new FgSem(); }
SemaphoreHandle_t xSemaphoreCreateRecursiveMutex(void) { return new FgSem(); }
void vSemaphoreDelete(SemaphoreHandle_t s)             { delete s; }

BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t ticks) {
    if (!s) return pdFALSE;
    if (ticks == portMAX_DELAY) { s->m.lock(); return pdTRUE; }
    return s->m.try_lock_for(std::chrono::milliseconds(ticks)) ? pdTRUE : pdFALSE;
}
BaseType_t xSemaphoreGive(SemaphoreHandle_t s) { if (!s) return pdFALSE; s->m.unlock(); return pdTRUE; }
BaseType_t xSemaphoreTakeRecursive(SemaphoreHandle_t s, TickType_t t) { return xSemaphoreTake(s, t); }
BaseType_t xSemaphoreGiveRecursive(SemaphoreHandle_t s)               { return xSemaphoreGive(s); }

// ---------------------------------------------------------------- Queue
struct FgQueue {
    size_t len, itemSize;
    std::deque<std::vector<uint8_t>> q;
    std::mutex m;
    std::condition_variable notEmpty, notFull;
};

QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t itemSize) {
    FgQueue *q = new FgQueue();
    q->len = length; q->itemSize = itemSize;
    return q;
}

BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t ticks) {
    if (!q || !item) return pdFALSE;
    std::unique_lock<std::mutex> l(q->m);
    auto ready = [&] { return q->q.size() < q->len; };
    if (!ready()) {
        if (ticks == 0) return pdFALSE;
        if (ticks == portMAX_DELAY) q->notFull.wait(l, ready);
        else if (!q->notFull.wait_for(l, std::chrono::milliseconds(ticks), ready)) return pdFALSE;
    }
    q->q.emplace_back((const uint8_t *)item, (const uint8_t *)item + q->itemSize);
    q->notEmpty.notify_one();
    return pdTRUE;
}

BaseType_t xQueueSendFromISR(QueueHandle_t q, const void *item, BaseType_t *woken) {
    if (woken) *woken = pdFALSE;
    return xQueueSend(q, item, 0);
}

BaseType_t xQueueReceive(QueueHandle_t q, void *out, TickType_t ticks) {
    if (!q || !out) return pdFALSE;
    std::unique_lock<std::mutex> l(q->m);
    auto ready = [&] { return !q->q.empty(); };
    if (!ready()) {
        if (ticks == 0) return pdFALSE;
        if (ticks == portMAX_DELAY) q->notEmpty.wait(l, ready);
        else if (!q->notEmpty.wait_for(l, std::chrono::milliseconds(ticks), ready)) return pdFALSE;
    }
    memcpy(out, q->q.front().data(), q->itemSize);
    q->q.pop_front();
    q->notFull.notify_one();
    return pdTRUE;
}

// ---------------------------------------------------------------- Critical
static std::recursive_mutex g_crit;
void fgEnterCritical(void) { g_crit.lock(); }
void fgExitCritical(void)  { g_crit.unlock(); }

// ---------------------------------------------------------------- esp_timer
struct FgTimer {
    esp_timer_cb_t cb = nullptr;
    void *arg = nullptr;
    std::mutex m;
    std::condition_variable cv;
    bool armed = false, periodic = false, quit = false;
    uint64_t periodUs = 0;
    Clock::time_point due;
    std::thread th;
};

static void timerLoop(FgTimer *t) {
    std::unique_lock<std::mutex> l(t->m);
    while (!t->quit) {
        if (!t->armed) { t->cv.wait(l); continue; }
        auto due = t->due;
        if (t->cv.wait_until(l, due) != std::cv_status::timeout) continue;   // bị đánh thức: xem lại trạng thái
        if (t->quit || !t->armed || Clock::now() < t->due) continue;
        if (t->periodic) t->due += std::chrono::microseconds(t->periodUs);
        else t->armed = false;
        esp_timer_cb_t cb = t->cb; void *arg = t->arg;
        l.unlock();
        if (cb) cb(arg);                                                       // callback chạy ngoài khóa (được phép gọi stop/start)
        l.lock();
    }
}

esp_err_t esp_timer_create(const esp_timer_create_args_t *a, esp_timer_handle_t *out) {
    if (!a || !a->callback || !out) return ESP_FAIL;
    FgTimer *t = new FgTimer();
    t->cb = a->callback; t->arg = a->arg;
    t->th = std::thread(timerLoop, t);
    *out = t;
    return ESP_OK;
}

static esp_err_t timerStart(FgTimer *t, uint64_t us, bool periodic) {
    if (!t) return ESP_FAIL;
    {
        std::lock_guard<std::mutex> l(t->m);
        t->periodic = periodic; t->periodUs = us ? us : 1;
        t->due = Clock::now() + std::chrono::microseconds(us);
        t->armed = true;
    }
    t->cv.notify_all();
    return ESP_OK;
}
esp_err_t esp_timer_start_once(esp_timer_handle_t t, uint64_t us)     { return timerStart(t, us, false); }
esp_err_t esp_timer_start_periodic(esp_timer_handle_t t, uint64_t us) { return timerStart(t, us, true); }

esp_err_t esp_timer_stop(esp_timer_handle_t t) {
    if (!t) return ESP_FAIL;
    { std::lock_guard<std::mutex> l(t->m); t->armed = false; }
    t->cv.notify_all();
    return ESP_OK;
}

esp_err_t esp_timer_delete(esp_timer_handle_t t) {
    if (!t) return ESP_FAIL;
    { std::lock_guard<std::mutex> l(t->m); t->quit = true; t->armed = false; }
    t->cv.notify_all();
    if (t->th.joinable()) t->th.join();     // không được gọi từ chính callback của timer đó
    delete t;
    return ESP_OK;
}

int64_t esp_timer_get_time(void) {
    return (int64_t)std::chrono::duration_cast<std::chrono::microseconds>(Clock::now().time_since_epoch()).count();
}
