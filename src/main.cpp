#include <secrets.h>

#include "AudioDevice.h"
#include "DisplayDevice.h"
#include "AICore.h"
#include "UIManager.h"
#include "TaskManager.h"
#include "TimeManager.h"
#include "WifiManager.h"
#include "SmartHomeEx.h"
#include "WibuGachaEx.h"

void setup() {
    Serial.begin(115200);
    Serial.println("[System] Booting Amadeus Lab OS (FG#11)...");

    WifiManager::getInstance().init();
    AICore::getInstance().init(GEMINI_API_KEY);
    DisplayDevice::getInstance().init();
    AudioDevice::getInstance().init();
    TaskManager::getInstance().begin();
    TimeManager::init();
    SmartHomeEx::registerHooks();
    WibuGachaEx::registerHooks();   // thưởng/phạt tokens theo mood
    UIManager::getInstance().begin();

    // startBootupAnime();
    Serial.println("[System] Amadeus Lab OS booted successfully!");
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(10));
}