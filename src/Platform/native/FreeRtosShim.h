#pragma once
// ============================================================================
// FreeRtosShim - phần FreeRTOS / esp_timer mà dự án đang dùng, cài bằng std::thread cho bản chạy trên PC.
// Mục đích: code ESP32 (TaskManager, SmartHomeEx, AmadeusManager, AICore...) biên dịch NGUYÊN VĂN trên PC,
// không phải sửa dòng nào. Trên ESP32 file này KHÔNG được dùng (FgPlatform.h chỉ include nó khi PLATFORM_NATIVE).
// Cài đặt ở sim/FreeRtosShim.cpp. Chỉ hỗ trợ những hàm dự án thật sự gọi:
//   Task     : xTaskCreatePinnedToCore, vTaskDelete, vTaskDelay, vTaskDelayUntil, xTaskGetTickCount, taskYIELD,
//              uxTaskGetStackHighWaterMark
//   Mutex    : xSemaphoreCreateMutex / CreateRecursiveMutex, Take/Give (+Recursive), vSemaphoreDelete
//   Queue    : xQueueCreate, xQueueSend, xQueueSendFromISR, xQueueReceive
//   Critical : portMUX_TYPE, portENTER_CRITICAL / portEXIT_CRITICAL
//   Timer    : esp_timer_create / start_once / start_periodic / stop / delete / get_time
// Khác biệt so với FreeRTOS thật (chấp nhận được cho mô phỏng):
//   - 1 tick = 1 ms. Ưu tiên (prio), core, stack bị bỏ qua. uxTaskGetStackHighWaterMark luôn trả 4096.
//   - vTaskDelete(NULL) kết thúc luồng hiện tại bằng ngoại lệ (destructor chạy bình thường).
//     vTaskDelete(handle của luồng KHÁC) chỉ đánh dấu và in cảnh báo, không giết được luồng.
//   - Mutex thường cũng là mutex đệ quy (lấy lại trong cùng luồng không treo như FreeRTOS thật).
//   - Handle của task không được giải phóng (giống handle dangling ở FreeRTOS: code đã tự kiểm tra bằng cờ).
// ============================================================================
#include <stdint.h>
#include <stddef.h>

#ifndef IRAM_ATTR
  #define IRAM_ATTR
#endif

typedef int      BaseType_t;
typedef unsigned UBaseType_t;
typedef uint32_t TickType_t;
typedef uint8_t  StackType_t;

#define pdTRUE        1
#define pdFALSE       0
#define pdPASS        1
#define pdFAIL        0
#define portMAX_DELAY 0xFFFFFFFFu
#define portTICK_PERIOD_MS 1
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))

// ---- Task ----
struct FgTask;
typedef FgTask *TaskHandle_t;
typedef void (*TaskFunction_t)(void *);

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t stack, void *arg,
                                   UBaseType_t prio, TaskHandle_t *out, BaseType_t core);
void       vTaskDelete(TaskHandle_t h);                 // NULL = chính luồng đang chạy
void       vTaskDelay(TickType_t ticks);
TickType_t xTaskGetTickCount(void);
void       vTaskDelayUntil(TickType_t *prevWake, TickType_t inc);
void       fgTaskYield(void);
#define taskYIELD() fgTaskYield()
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t h);

// ---- Mutex ----
struct FgSem;
typedef FgSem *SemaphoreHandle_t;
SemaphoreHandle_t xSemaphoreCreateMutex(void);
SemaphoreHandle_t xSemaphoreCreateRecursiveMutex(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t ticks);
BaseType_t xSemaphoreGive(SemaphoreHandle_t s);
BaseType_t xSemaphoreTakeRecursive(SemaphoreHandle_t s, TickType_t ticks);
BaseType_t xSemaphoreGiveRecursive(SemaphoreHandle_t s);
void       vSemaphoreDelete(SemaphoreHandle_t s);

// ---- Queue ----
struct FgQueue;
typedef FgQueue *QueueHandle_t;
QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t itemSize);
BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t ticks);
BaseType_t xQueueSendFromISR(QueueHandle_t q, const void *item, BaseType_t *woken);
BaseType_t xQueueReceive(QueueHandle_t q, void *out, TickType_t ticks);

// ---- Critical section ----
struct FgMux { };
typedef FgMux portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {}
void fgEnterCritical(void);
void fgExitCritical(void);
#define portENTER_CRITICAL(m) fgEnterCritical()
#define portEXIT_CRITICAL(m)  fgExitCritical()

// ---- esp_timer ----
typedef int esp_err_t;
#define ESP_OK   0
#define ESP_FAIL (-1)
typedef void (*esp_timer_cb_t)(void *);
typedef enum { ESP_TIMER_TASK = 0 } esp_timer_dispatch_t;
typedef struct {
    esp_timer_cb_t       callback;
    void                *arg;
    esp_timer_dispatch_t dispatch_method;
    const char          *name;
    bool                 skip_unhandled_events;
} esp_timer_create_args_t;
struct FgTimer;
typedef FgTimer *esp_timer_handle_t;
esp_err_t esp_timer_create(const esp_timer_create_args_t *args, esp_timer_handle_t *out);
esp_err_t esp_timer_start_once(esp_timer_handle_t t, uint64_t timeoutUs);
esp_err_t esp_timer_start_periodic(esp_timer_handle_t t, uint64_t periodUs);
esp_err_t esp_timer_stop(esp_timer_handle_t t);
esp_err_t esp_timer_delete(esp_timer_handle_t t);
int64_t   esp_timer_get_time(void);
