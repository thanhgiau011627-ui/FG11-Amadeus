#ifndef TIME_MANAGER_H
#define TIME_MANAGER_H

#include "FgPlatform.h"

class TimeManager {
private:
    static int sunriseHour;
    static int sunriseMinute;
    static int sunsetHour;
    static int sunsetMinute;

public:
    // Khởi động NTP native
    static void init(long gmtOffset_sec = 25200, int daylightOffset_sec = 0, const char* ntpServer = "pool.ntp.org");
    
    // Lấy cấu trúc tm chuẩn
    static bool getTimeStruct(struct tm *timeinfo);

    // Tích hợp lấy giờ mặt trời mọc/lặn trực tuyến (Truyền vào Lat, Lng của khu vực)
    static bool fetchSolarTimes(double lat = 10.7769, double lng = 106.7009); // Mặc định TP.HCM

    // Các hàm getter để Theme Engine gọi tới
    static int getSunriseHour() { return sunriseHour; }
    static int getSunriseMinute() { return sunriseMinute; }
    static int getSunsetHour() { return sunsetHour; }
    static int getSunsetMinute() { return sunsetMinute; }
};

#endif