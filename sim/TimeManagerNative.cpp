// TimeManager cho bản mô phỏng PC: lấy giờ từ hệ điều hành, giờ mặt trời mọc/lặn cố định (không gọi mạng).
#include "TimeManager.h"
#include <time.h>

int TimeManager::sunriseHour = 6;
int TimeManager::sunriseMinute = 0;
int TimeManager::sunsetHour = 18;
int TimeManager::sunsetMinute = 0;

void TimeManager::init(long, int, const char *) {}

bool TimeManager::getTimeStruct(struct tm *timeinfo) {
    time_t t = time(nullptr);
    struct tm *l = localtime(&t);
    if (!l || !timeinfo) return false;
    *timeinfo = *l;
    return true;
}

bool TimeManager::fetchSolarTimes(double, double) { return false; }
