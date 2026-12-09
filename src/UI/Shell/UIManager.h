#pragma once

#include <lvgl.h>
#include "BaseScreen.h"

enum class AppScreenType {
  AMADEUS,
  BOOT,
  HOME,
  AI_CHAT,
  ANALOG_CLOCK,
  CONFIG,
  STEINS_GATE,
  MUSIC,
  VOLUME,
  LAB_MEMBERS,
  SMART_HOME,
  SUMMON,   // Màn hình triệu hồi phép thuật (vẽ vòng tròn + sao + hạt sáng)
};

class UIManager {
private:
  static UIManager* instance;
  BaseScreen* current_screen = nullptr;
  AppScreenType current_type = AppScreenType::BOOT;

  // Lịch sử màn hình để vuốt trái quay lại (BOOT không được ghi vào)
  static const uint8_t HISTORY_MAX = 8;
  AppScreenType history[HISTORY_MAX];
  uint8_t history_count = 0;

  UIManager(); // Singleton Pattern

public:
  static UIManager& getInstance();

  // Khởi chạy UI Manager
  void begin();

  // Hàm chuyển đổi Screen OOP chuẩn. record=false: không ghi màn hình hiện tại vào lịch sử (dùng khi quay lại)
  void switchScreen(AppScreenType new_screen_type, bool record = true);

  // Quay lại màn hình trước trong lịch sử (không làm gì nếu lịch sử trống)
  void goBack();

  // Xử lý cử chỉ vuốt toàn cục (GestureNav::Dir): lên = HOME, xuống = CONFIG, trái = quay lại
  void handleGesture(int dir);

  void tick(); // Gọi tick() của màn hình hiện tại nếu có

  // 0 = sáng (mặc định UITheme), 1 = tối (cosmic): theo giờ mặt trời mọc/lặn
  static int getCurrentTimeThemeMode();
  // Đè nền màn bằng ảnh thưởng tới khi đổi buổi (nullptr = bỏ đè ngay)
  void setWallOverride(const lv_img_dsc_t *img);

  // Lấy màn hình hiện tại (nếu cần gọi phương thức riêng của Screen đó)
  BaseScreen* getCurrentScreen() const { return current_screen; }
  AppScreenType getCurrentScreenType() const { return current_type; }
};