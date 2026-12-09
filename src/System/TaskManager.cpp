#include "TaskManager.h"
#include "TaskConfig.h"
#include "UIManager.h"
#include "AICore.h"
#include "AIChatManager.h"
#include "AmadeusManager.h"
#include "AmadeusScreen.h"
#include "TimeManager.h"
#include "WifiManager.h"

namespace {

} // namespace

TaskManager& TaskManager::getInstance() {
    static TaskManager instance;
    return instance;
}

void TaskManager::begin() {
    // 1. Task UI & Render (Core 1 - App CPU, 100Hz)
    xTaskCreatePinnedToCore(
        uiTaskEntry,
        "UI_Task",
        TASK_UI_STACK,
        nullptr,
        TASK_UI_PRIO,
        &uiTaskHandle,
        TASK_UI_CORE
    );

    // 2. Task AI + Microphone + WebSocket gop chung (Core 0, tick 5ms)
    // Giu 8192B stack vi mang ca TLS/WebSocket framing + AI/Mic logic
    xTaskCreatePinnedToCore(
        aiWsTaskEntry,
        "AI_WS_Task",
        TASK_AIWS_STACK,
        nullptr,
        TASK_AIWS_PRIO,
        &aiWsTaskHandle,
        TASK_AIWS_CORE
    );

}

// ----------------------------------------------------
// Task 1: UI & Render (Core 1 - 10ms)
// ----------------------------------------------------
void TaskManager::uiTaskEntry(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xFrequency = pdMS_TO_TICKS(10);

    while (true) {
        lv_timer_handler();
        UIManager::getInstance().tick();
        WifiManager::getInstance().update();
        vTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

// ----------------------------------------------------
// Task 2: AI + Mic + WebSocket (Core 0 - WS moi 5ms, AI/Mic moi 20ms)
// ----------------------------------------------------
void TaskManager::aiWsTaskEntry(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t wsFrequency = pdMS_TO_TICKS(5);

    TickType_t lastAiTick = xTaskGetTickCount();
    const TickType_t aiInterval = pdMS_TO_TICKS(20);

    while (true) {
        TickType_t now = xTaskGetTickCount();

        // Luong WebSocket chay nhip nhanh (5ms)
        AICore::getInstance().pollWebSocket();

        // Luong AI + Mic + Serial chay nhip 20ms
        if ((now - lastAiTick) >= aiInterval) {
            lastAiTick = now;
            AIChatManager::getInstance().update();
            AIChatManager::getInstance().pollMicrophone();
            AmadeusManager::getInstance().micStep();   // vòng mic Amadeus chạy cùng task với socket (giống AIChat)

            static bool solarSynced = false;
            static uint32_t lastSolarTry = 0;
            if (!solarSynced && WiFi.status() == WL_CONNECTED && (millis() - lastSolarTry > 10000)) {
                lastSolarTry = millis();
                if (TimeManager::fetchSolarTimes()) solarSynced = true;
            }
        }
        vTaskDelayUntil(&xLastWakeTime, wsFrequency);
    }
}