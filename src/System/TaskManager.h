#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include "FgPlatform.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

class TaskManager {
public:
    // Singleton Pattern để quản lý duy nhất một instance TaskManager
    static TaskManager& getInstance();

    // Khởi tạo và kích hoạt các FreeRTOS Task
    void begin();

    // Xóa copy constructor và operator để đảm bảo tính duy nhất của Singleton
    TaskManager(const TaskManager&) = delete;
    TaskManager& operator=(const TaskManager&) = delete;

private:
    TaskManager() = default;
    ~TaskManager() = default;

    // Các hàm tĩnh (static) đóng vai trò là Entry Point cho FreeRTOS Task
    static void uiTaskEntry(void *pvParameters);
    static void aiWsTaskEntry(void *pvParameters);

    // Task Handles quản lý tiến trình
    TaskHandle_t uiTaskHandle = nullptr;
    TaskHandle_t aiWsTaskHandle = nullptr;
};

#endif