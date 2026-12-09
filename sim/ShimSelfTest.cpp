// Tự kiểm tra FreeRtosShim: chạy bằng  program.exe selftest  (không cần SDL/LVGL). Trả 0 nếu đạt hết.
#include "FgPlatform.h"
#include <atomic>

static std::atomic<int> g_counter{0};
static std::atomic<bool> g_taskDone{false}, g_afterDelete{false};
static int s_shared = 0;
static SemaphoreHandle_t s_mx;
static std::atomic<int> g_tOnce{0}, g_tPer{0};

static void selfDeleteTask(void *arg) {
    *(int *)arg = 42;
    vTaskDelay(pdMS_TO_TICKS(20));
    g_taskDone = true;
    vTaskDelete(NULL);
    g_afterDelete = true;                    // KHÔNG được chạy tới đây
}
static void lockTask(void *) {
    for (int i = 0; i < 20000; i++) { xSemaphoreTake(s_mx, portMAX_DELAY); s_shared++; xSemaphoreGive(s_mx); }
    g_counter++;
    vTaskDelete(NULL);
}
static void onceCb(void *) { g_tOnce++; }
static void perCb(void *) { g_tPer++; }

#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (dòng %d)\n", #c, __LINE__); fails++; } else printf("ok   : %s\n", #c); } while (0)

int runShimSelfTest() {
    int fails = 0;

    // Task tự xóa
    int val = 0; TaskHandle_t h = nullptr;
    CHECK(xTaskCreatePinnedToCore(selfDeleteTask, "t1", 2048, &val, 1, &h, 0) == pdPASS && h != nullptr);
    vTaskDelay(pdMS_TO_TICKS(100));
    CHECK(val == 42 && g_taskDone && !g_afterDelete);

    // Mutex: hai luồng cùng tăng biến chung
    s_mx = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(lockTask, "l1", 2048, nullptr, 1, nullptr, 0);
    xTaskCreatePinnedToCore(lockTask, "l2", 2048, nullptr, 1, nullptr, 1);
    for (int i = 0; i < 200 && g_counter < 2; i++) vTaskDelay(pdMS_TO_TICKS(10));
    CHECK(s_shared == 40000);
    // Take có timeout khi bị giữ bởi luồng khác
    SemaphoreHandle_t rm = xSemaphoreCreateRecursiveMutex();
    CHECK(xSemaphoreTakeRecursive(rm, 10) == pdTRUE);
    CHECK(xSemaphoreTakeRecursive(rm, 10) == pdTRUE);      // đệ quy cùng luồng
    xSemaphoreGiveRecursive(rm); xSemaphoreGiveRecursive(rm);

    // Queue
    QueueHandle_t q = xQueueCreate(2, sizeof(int));
    int a = 7, b = 8, c = 9, out = 0; BaseType_t woken = 1;
    CHECK(xQueueSend(q, &a, 0) == pdTRUE && xQueueSendFromISR(q, &b, &woken) == pdTRUE && woken == pdFALSE);
    CHECK(xQueueSend(q, &c, 0) == pdFALSE);                // đầy
    CHECK(xQueueReceive(q, &out, 0) == pdTRUE && out == 7);
    CHECK(xQueueReceive(q, &out, 0) == pdTRUE && out == 8);
    CHECK(xQueueReceive(q, &out, 30) == pdFALSE);          // rỗng, hết thời gian chờ

    // Critical
    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    portENTER_CRITICAL(&mux); portENTER_CRITICAL(&mux); portEXIT_CRITICAL(&mux); portEXIT_CRITICAL(&mux);
    CHECK(true);

    // vTaskDelayUntil giữ nhịp
    TickType_t last = xTaskGetTickCount(), t0 = last;
    for (int i = 0; i < 5; i++) vTaskDelayUntil(&last, 10);
    TickType_t el = xTaskGetTickCount() - t0;
    CHECK(el >= 48 && el < 120);

    // esp_timer
    esp_timer_create_args_t ta = {};
    ta.callback = onceCb; ta.dispatch_method = ESP_TIMER_TASK; ta.name = "once";
    esp_timer_handle_t t1 = nullptr, t2 = nullptr;
    CHECK(esp_timer_create(&ta, &t1) == ESP_OK);
    esp_timer_start_once(t1, 30 * 1000);
    vTaskDelay(pdMS_TO_TICKS(120));
    CHECK(g_tOnce == 1);
    esp_timer_start_once(t1, 60 * 1000);
    esp_timer_stop(t1);                                    // dừng trước khi nổ
    vTaskDelay(pdMS_TO_TICKS(120));
    CHECK(g_tOnce == 1);
    esp_timer_start_once(t1, 30 * 1000);                   // đặt lại bộ đếm kiểu dispScheduleSave
    esp_timer_stop(t1);
    esp_timer_start_once(t1, 30 * 1000);
    vTaskDelay(pdMS_TO_TICKS(120));
    CHECK(g_tOnce == 2);
    ta.callback = perCb; ta.name = "per";
    CHECK(esp_timer_create(&ta, &t2) == ESP_OK);
    esp_timer_start_periodic(t2, 20 * 1000);
    vTaskDelay(pdMS_TO_TICKS(210));
    esp_timer_stop(t2);
    int n = g_tPer;
    CHECK(n >= 6 && n <= 12);
    vTaskDelay(pdMS_TO_TICKS(80));
    CHECK(g_tPer == n);                                    // đã dừng thật
    CHECK(esp_timer_delete(t1) == ESP_OK && esp_timer_delete(t2) == ESP_OK);
    int64_t us0 = esp_timer_get_time(); vTaskDelay(pdMS_TO_TICKS(20));
    CHECK(esp_timer_get_time() - us0 >= 19000);

    printf(fails ? "SELFTEST: %d lỗi\n" : "SELFTEST: đạt hết\n", fails);
    return fails ? 1 : 0;
}
