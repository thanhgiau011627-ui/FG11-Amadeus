#ifndef BOOT_SCREEN_H
#define BOOT_SCREEN_H

#include "BaseScreen.h"

class BootScreen : public BaseScreen {
private:
  lv_timer_t* boot_timer = nullptr;

  lv_obj_t *bar = nullptr;
  lv_obj_t *status_lbl = nullptr;
  lv_obj_t *title_lbl = nullptr;
  lv_obj_t *sub_lbl = nullptr;

  // Animation logo sau khi thanh tiến trình đầy (BootAnim.cpp); hủy cùng màn boot
  lv_obj_t *anim_img = nullptr;
  lv_timer_t* anim_timer = nullptr;
  uint16_t anim_idx = 0;
  void startAnim();
  static void anim_timer_cb(lv_timer_t* timer);

  // Callback tĩnh xử lý sự kiện hết giờ boot
  static void boot_timer_cb(lv_timer_t* timer);

public:
  BootScreen();
  ~BootScreen();

  bool showStatusBar() const override { return false; }
  
  void build(lv_obj_t* parent = nullptr) override;
  void destroy() override;

};

#endif