#ifndef BASE_SCREEN_H
#define BASE_SCREEN_H

#include "FgPlatform.h"
#include <lvgl.h>

// Hướng vuốt toàn cục được phép ở một màn hình (ghép bằng |), dùng trong gestureMask()
enum : uint8_t { GM_NONE = 0, GM_UP = 1, GM_DOWN = 2, GM_LEFT = 4, GM_ALL = 7 };

// Mục hiện trên thanh trạng thái (ghép bằng |), dùng trong statusBarItems()
enum : uint8_t {
  SI_NONE = 0, SI_CLOCK = 1, SI_WIFI = 2, SI_SD = 4, SI_AI = 8, SI_BATTERY = 16, SI_HEAP = 32,
  SI_DEFAULT = SI_CLOCK | SI_WIFI | SI_SD | SI_AI | SI_HEAP,   // bỏ SI_HEAP khỏi đây nếu muốn tắt mặc định
  SI_ALL = SI_DEFAULT | SI_BATTERY
};

extern bool g_uiInTick;   // UIManager.cpp: true trong lúc UIManager::tick() đang chạy

class BaseScreen {
protected:
  lv_obj_t* screen_obj = nullptr;

public:
  virtual ~BaseScreen() {
    destroy();
  }

  virtual void tick() {}

  // ---- Tùy chọn riêng từng màn hình (UIManager đọc sau khi build) ----
  // BaseScreen và các màn con CHỈ tự quản: thanh trạng thái + cử chỉ tùy biến.
  // Việc chuyển ANALOG khi im lặng, nền theo buổi, nghe key bằng giọng do UIManager quyết định theo bảng UI_SCREEN_POLICY
  // (UIManager.cpp), không có hàm ảo tương ứng ở đây.
  // Hiện thanh trạng thái? (false: nội dung dùng trọn 320x240)
  virtual bool showStatusBar() const     { return true; }
  // Các mục hiện trên thanh
  virtual uint8_t statusBarItems() const { return SI_DEFAULT; }
  // Các hướng vuốt toàn cục được phép
  virtual uint8_t gestureMask() const    { return GM_ALL; }
  // false = màn này tắt chạm đúp mặc định
  virtual bool doubleTapClock() const    { return false; }
  // true = màn tự xử lý, không goBack nữa
  virtual bool onDoubleTap()             { return false; }

  // Khởi tạo giao diện của Screen này
  virtual void build(lv_obj_t* parent = nullptr) = 0;

  // Lấy đối tượng LVGL root của screen
  lv_obj_t* getRoot() const { return screen_obj; }

  // Hủy giao diện và dọn dẹp bộ nhớ RAM
  virtual void destroy() {
    if (screen_obj != nullptr) {
      Serial.printf("[UI] destroy root=%p\n", screen_obj);
      // Trong UIManager::tick (ngoài mọi sự kiện LVGL) giải phóng NGAY mọi widget con để RAM trống trước khi dựng màn mới (LV_MEM chỉ
      // 32 KB: xóa trễ thì màn cũ và màn mới cùng tồn tại -> hết bộ nhớ). Chính root thì vẫn xóa trễ: nó còn là màn hình ĐANG HIỆN
      // của LVGL cho tới khi lv_scr_load() màn mới (xóa ngay root đang hiện sẽ làm lv_scr_load crash vì không còn màn hiện hành).
      if (g_uiInTick) lv_obj_clean(screen_obj);
      lv_obj_del_async(screen_obj);
      screen_obj = nullptr;
    }
  }
};

#endif