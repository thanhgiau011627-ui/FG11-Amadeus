#include "TimeManager.h"
#include <time.h>
#include <math.h>

// Khởi tạo giá trị mặc định phòng hờ chưa gọi được API
int TimeManager::sunriseHour = 6;
int TimeManager::sunriseMinute = 0;
int TimeManager::sunsetHour = 18;
int TimeManager::sunsetMinute = 0;

void TimeManager::init(long gmtOffset_sec, int daylightOffset_sec, const char* ntpServer) {
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer, "time.nist.gov");
    Serial.println("[Time Manager] Native ESP32 NTP Client initialized via <time.h>.");
}

bool TimeManager::getTimeStruct(struct tm *timeinfo) {
    if (!timeinfo) return false;
    time_t now;
    time(&now);
    localtime_r(&now, timeinfo);
    return (timeinfo->tm_year > (2016 - 1900));
}

// Giờ mặt trời mọc/lặn tính tại chỗ bằng công thức NOAA (Solar Calculator), KHÔNG dùng mạng.
// Trước đây gọi HTTPS tới api.sunrise-sunset.org: dựng TLS lúc ~10 s sau khi nối WiFi làm vỡ heap (maxAlloc 78 KB -> 39 KB).
// Sai số khoảng 1-2 phút so với API (đủ cho việc đổi theme sáng/tối). Cần giờ hệ thống đã đồng bộ NTP để biết hôm nay là ngày thứ mấy.
// Giữ nguyên tên hàm và chữ ký để chỗ gọi cũ không phải sửa.
bool TimeManager::fetchSolarTimes(double lat, double lng) {
    struct tm t;
    if (!getTimeStruct(&t)) {
        Serial.println("[TimeManager] Chua co gio NTP, chua tinh duoc gio mat troi (giu gia tri mac dinh).");
        return false;
    }
    const double RAD = M_PI / 180.0;
    const int TZ_OFFSET_MIN = 7 * 60;                       // giờ Việt Nam (UTC+7)
    const int N = t.tm_yday + 1;                            // ngày thứ N trong năm (1..366)

    // Góc năm (radian), lấy tại 12:00
    double g = 2.0 * M_PI / 365.0 * (N - 1);
    // Phương trình thời gian (phút) và độ lệch mặt trời (radian)
    double eqtime = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g)
                              - 0.014615 * cos(2 * g) - 0.040849 * sin(2 * g));
    double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g)
                - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g)
                - 0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);

    double latR = lat * RAD;
    // Góc giờ lúc mặt trời mọc/lặn (zenith 90,833 độ: tính cả khúc xạ và bán kính đĩa mặt trời)
    double c = cos(90.833 * RAD) / (cos(latR) * cos(decl)) - tan(latR) * tan(decl);
    if (c < -1.0 || c > 1.0) {
        Serial.println("[TimeManager] Vi do cuc: khong co binh minh/hoang hon hom nay (giu gia tri mac dinh).");
        return false;
    }
    double haDeg = acos(c) / RAD;

    // Phút UTC trong ngày, cộng múi giờ, đưa về 0..1439
    int rise = (int)lround(720.0 - 4.0 * (lng + haDeg) - eqtime) + TZ_OFFSET_MIN;
    int set  = (int)lround(720.0 - 4.0 * (lng - haDeg) - eqtime) + TZ_OFFSET_MIN;
    rise = ((rise % 1440) + 1440) % 1440;
    set  = ((set  % 1440) + 1440) % 1440;

    sunriseHour = rise / 60;  sunriseMinute = rise % 60;
    sunsetHour  = set / 60;   sunsetMinute  = set % 60;
    Serial.printf("[TimeManager] Binh minh: %02d:%02d | Hoang hon: %02d:%02d (Gio VN)\n",
                  sunriseHour, sunriseMinute, sunsetHour, sunsetMinute);
    return true;
}