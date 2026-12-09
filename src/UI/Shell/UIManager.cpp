#include "UIManager.h"
#include "MxPlayer.h"
#include "AICore.h"
#include "GestureNav.h"
#include "StatusBar.h"
#include "TimeManager.h"
#include "FgStorage.h"
#include "DisplayDevice.h"
#include "UITheme.h"
#include "MusicEx.h"
#include "AmadeusManager.h"
#include "VoiceKey.h"
#include "AITools.h"
#include "BootScreen.h"
#include "HomeScreen.h"
#include "AIChatScreen.h"
#include "ConfigScreen.h"
#include "AnalogScreen.h"
#include "AmadeusScreen.h"
#include "SteinsGateScreen.h"
#include "MusicScreen.h"
#include "VolumeScreen.h"
#include "LabMembersScreen.h"
#include "SmartHomeScreen.h"
#include "SummonScreen.h"

UIManager* UIManager::instance = nullptr;

UIManager::UIManager() {}

UIManager& UIManager::getInstance() {
  if (!instance) {
    instance = new UIManager();
  }
  return *instance;
}

// LVGL không an toàn đa luồng: UI_Task (ưu tiên 3) chạy lv_timer_handler() ngay khi TaskManager::begin() tạo nó,
// có thể chen vào giữa lúc setup() đang dựng StatusBar/BootScreen -> trắng màn hình, thanh trạng thái lỗi (lúc được lúc không).
// Nên begin() chỉ đánh dấu; việc dựng thật làm trong tick() (cùng luồng với lv_timer_handler).
static volatile bool g_uiBegun = false;     // begin() đã được gọi
static bool g_uiStarted = false;            // đã dựng StatusBar + BootScreen (chỉ UI_Task đụng)

void UIManager::begin() {
  g_uiBegun = true;
}

LV_IMG_DECLARE(cosmic_vibrant_deep_space);

// Nền theo giờ chỉ còn 2 buổi, theo giờ mặt trời mọc/lặn (TimeManager):
//   0 = SÁNG (mọc <= bây giờ < lặn): không đặt gì, màn dùng nền mặc định của UITheme
//   1 = TỐI  (còn lại, hoặc chưa có giờ): ảnh nền cosmic_vibrant_deep_space
// Phần thưởng (vd Daru đổi thẻ SR) có thể đè bằng ảnh khác: setWallOverride(); tự mất khi đổi buổi.
static int8_t g_lastThemeMode = -1;
static const lv_img_dsc_t *s_wallOverride = nullptr;
// Nền thưởng được NHỚ qua lần reset CYD (NVS "wall": id 1 = ahri_10, mode = buổi lúc nhận). Vẫn mất khi đổi buổi, nhưng chỉ xét khi đã có giờ
// (chưa đồng bộ NTP thì giữ nguyên, tránh xóa nhầm vì "chưa có giờ" bị coi là tối).
LV_IMG_DECLARE(ahri_10);
static int8_t s_wallMode = -1;            // buổi (0 sáng / 1 tối) lúc nhận nền; -1 = nhận khi chưa có giờ, chốt ở lần có giờ đầu tiên

static void wallSave() {
  Storage p;
  if (!p.begin("wall", false)) return;
  p.putInt("id", s_wallOverride == &ahri_10 ? 1 : 0);
  p.putInt("mode", s_wallMode);
  p.end();
}

static void wallRestore() {
  Storage p;
  if (!p.begin("wall", true)) return;
  int id = p.getInt("id", 0);
  int md = p.getInt("mode", -1);
  p.end();
  if (id == 1) { s_wallOverride = &ahri_10; s_wallMode = (int8_t)md; }
}

static void applyThemeToScreen(AppScreenType type, lv_obj_t *root, int mode) {
  if (!root || type == AppScreenType::BOOT) return;   // không đè màn hình Boot

  const lv_img_dsc_t *img = s_wallOverride ? s_wallOverride : (mode == 1 ? &cosmic_vibrant_deep_space : nullptr);
  if (img) {
    lv_obj_set_style_bg_img_src(root, img, 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
  } else {
    // Sáng: bỏ các style riêng để UITheme (nền mặc định) có hiệu lực trở lại
    lv_obj_remove_local_style_prop(root, LV_STYLE_BG_IMG_SRC, 0);
    lv_obj_remove_local_style_prop(root, LV_STYLE_BG_OPA, 0);
    lv_obj_remove_local_style_prop(root, LV_STYLE_BG_COLOR, 0);
  }
}

int UIManager::getCurrentTimeThemeMode() {
  struct tm timeinfo;
  if (!TimeManager::getTimeStruct(&timeinfo)) {
    return 1; // Chưa sync được NTP: coi là tối
  }

  int nowMin  = timeinfo.tm_hour * 60 + timeinfo.tm_min;
  int riseMin = TimeManager::getSunriseHour() * 60 + TimeManager::getSunriseMinute();
  int setMin  = TimeManager::getSunsetHour()  * 60 + TimeManager::getSunsetMinute();

  // Phòng hờ nếu chưa tải được giờ mặt trời
  if (setMin <= riseMin) {
    riseMin = 6 * 60;
    setMin  = 18 * 60;
  }
  return (nowMin >= riseMin && nowMin < setMin) ? 0 : 1;
}

// true trong lúc chính cơ chế hết giờ đang chuyển sang ANALOG_CLOCK (lúc đó KHÔNG được đặt lại bộ đếm không hoạt động)
static bool s_idleSwitching = false;

// Nhạc chạy nền: hết giờ khi đang phát ở màn MUSIC thì đặt g_uiKeepMusic = true ngay trước khi chuyển; MusicScreen::destroy()
// đọc cờ này (khai báo extern bool g_uiKeepMusic;) và bỏ qua MusicEx::release(). s_musicBackground = nhạc đang chạy
// mà không có MusicScreen: tick() tiếp tục gọi MusicEx::update() (tự sang bài kế); rời sang màn khác MUSIC/ANALOG_CLOCK
// (cần heap cho TLS/...) thì dừng nhạc.
bool g_uiKeepMusic = false;
static bool s_musicBackground = false;

// ============================================================================
// CHÍNH SÁCH THEO MÀN HÌNH - UIManager quyết định, màn hình con không có hàm ảo cho các việc này:
//   idle  : hết thời gian không chạm thì tự chuyển ANALOG_CLOCK + giảm sáng (ANALOG_CLOCK luôn được giảm sáng khi im lặng)
//   theme : UIManager tô nền màn theo buổi trong ngày (0 = màn tự lo nền)
//   voice : giữ phiên Gemini NGHE NỀN trên màn này (cần đã có key và không có nhạc nền)
// Chỉ liệt kê màn KHÁC mặc định. Màn không có dòng dùng mặc định idle=1, theme=1, voice=0
// (hiện là CONFIG, STEINS_GATE, MUSIC, VOLUME, SMART_HOME, SUMMON). Thêm màn mới: chỉ thêm dòng nếu cần khác mặc định.
// ============================================================================
//         màn            idle theme voice
#define UI_SCREEN_POLICY(X) \
    X(AMADEUS,           0,   1,    0) \
    X(BOOT,              0,   1,    0) \
    X(HOME,              1,   1,    1) \
    X(AI_CHAT,           0,   1,    0) \
    X(ANALOG_CLOCK,      1,   0,    0) \
    X(LAB_MEMBERS,       1,   1,    1)

struct ScreenPolicy { bool idleToAnalog, themeBackground, voiceListen; };

static ScreenPolicy policyOf(AppScreenType t) {
#define X(n, i, th, v) if (t == AppScreenType::n) return { (bool)(i), (bool)(th), (bool)(v) };
  UI_SCREEN_POLICY(X)
#undef X
  return { true, true, false };
}

void UIManager::setWallOverride(const lv_img_dsc_t *img) {
  s_wallOverride = img;
  struct tm ti;
  s_wallMode = TimeManager::getTimeStruct(&ti) ? (int8_t)getCurrentTimeThemeMode() : (int8_t)-1;
  wallSave();
  if (current_screen && policyOf(current_type).themeBackground)
    applyThemeToScreen(current_type, current_screen->getRoot(), g_lastThemeMode < 0 ? getCurrentTimeThemeMode() : g_lastThemeMode);
}

// ============================================================================
// Phiên Gemini NGHE NỀN ("voice key") - UIManager quản lý giống StatusBar
//   - Màn nào giữ phiên: cột voice của UI_SCREEN_POLICY ở trên.
//   - Chỉ chạy khi đã có key (VoiceKey, sửa bằng cách chạm avatar của Kurisu ở LabMembersScreen).
//   - Phiên nền dùng cùng AmadeusManager (mic + TLS) nhưng ở chế độ "nghe": Gemini im lặng, loa bị tắt, nghe đúng key thì gọi
//     open_screen(amadeus) -> chuyển sang màn AMADEUS (phiên nền đóng, màn AMADEUS mở phiên hội thoại thật).
//   - Tốn heap cho TLS: không bật khi đang phát nhạc nền; rời màn nghe là đóng phiên ngay.
// ============================================================================
static bool s_listening = false;   // phiên nghe nền đang mở (chỉ UI_Task đụng)

static bool voiceScreenListed(AppScreenType t) { return policyOf(t).voiceListen; }

static void voiceStop() {
  if (!s_listening) return;
  s_listening = false;
  AmadeusManager::getInstance().stop();   // đóng phiên + trả heap TLS
}

static void voiceStartIfWanted(AppScreenType t) {
  if (s_listening || !voiceScreenListed(t) || !VoiceKey::has()) return;
  if (s_musicBackground || MusicEx::getInstance().state() == MusicEx::ST_PLAYING) return;   // nhạc đang chạy: không đủ heap cho TLS
  char key[VOICE_KEY_MAX + 1];
  VoiceKey::get(key, sizeof(key));
  AmadeusManager::getInstance().startListen(key);
  s_listening = true;
}

// Chỉ số trong AMADEUS_SCREEN_LIST (từ 1) -> AppScreenType
static bool screenFromReq(int req, AppScreenType &out) {
  int idx = 0;
#define X(n, e) { if (++idx == req) { out = AppScreenType::e; return true; } }
  AMADEUS_SCREEN_LIST(X)
#undef X
  return false;
}

bool g_uiInTick = false;
static bool s_pendingSw = false;
static AppScreenType s_pendingType = AppScreenType::HOME;
static bool s_pendingRecord = true;

void UIManager::switchScreen(AppScreenType new_screen_type, bool record) {
  // Gọi từ sự kiện LVGL (nút bấm...): không xóa/dựng màn ngay trong sự kiện; hẹn cho UIManager::tick (sau lv_timer_handler) làm,
  // lúc đó màn cũ được xóa ĐỒNG BỘ nên không bị chồng bộ nhớ với màn mới.
  if (!g_uiInTick) {
    s_pendingSw = true; s_pendingType = new_screen_type; s_pendingRecord = record;
    return;
  }
  // Đã ở Amadeus mà AI lại gọi open_screen(amadeus): bỏ qua (mở lại là xóa màn + nối lại phiên)
  if (new_screen_type == AppScreenType::AMADEUS && current_type == AppScreenType::AMADEUS && current_screen != nullptr) return;
  if (s_listening && !voiceScreenListed(new_screen_type)) voiceStop();   // rời màn nghe: đóng phiên TRƯỚC khi dựng màn mới (nhả heap + mic)

  if (s_musicBackground && new_screen_type != AppScreenType::MUSIC && new_screen_type != AppScreenType::ANALOG_CLOCK) {
    MusicEx::getInstance().release();   // nhạc nền không còn chỗ: dừng và trả heap
    s_musicBackground = false;
  }
  if (new_screen_type == AppScreenType::MUSIC) s_musicBackground = false;   // MusicScreen nhận lại phiên (scan() không quét lại)

  // Ghi màn hình đang mở vào lịch sử trước khi xóa nó
  if (record && current_screen != nullptr && current_type != new_screen_type &&
      current_type != AppScreenType::BOOT) {
    if (history_count == HISTORY_MAX) {
      memmove(history, history + 1, (HISTORY_MAX - 1) * sizeof(history[0]));
      history_count = HISTORY_MAX - 1;
    }
    history[history_count++] = current_type;
  }

  // 1. DỌN DẸP RAM: Nếu màn hình cũ đang tồn tại, gọi destructor để xóa triệt để widget
  lv_indev_reset(NULL, NULL);
  if (current_screen != nullptr) {
    delete current_screen; 
    current_screen = nullptr;
  }
  lv_mem_buf_free_all();   // trả các bộ đệm tạm của LVGL (lv_mem_buf, giữ lại sau khi vẽ ảnh/chữ lớn) về LV_MEM trước khi dựng màn mới
  {
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    Serial.printf("[LVMEM] before build screen %d: free=%u biggest=%u used=%u%% frag=%u%% peak=%uB\n", (int)new_screen_type,
                  (unsigned)mon.free_size, (unsigned)mon.free_biggest_size, (unsigned)mon.used_pct, (unsigned)mon.frag_pct,
                  (unsigned)mon.max_used);
  }

  current_type = new_screen_type;

  // Đổi màn hình = có hoạt động: đặt lại bộ đếm hết giờ. Nếu không, màn do AI (Amadeus) mở thay vì chạm tay sẽ thừa hưởng thời gian
  // im lặng đã đếm từ lúc ở màn trước và bị chuyển sang ANALOG_CLOCK gần như ngay. Riêng lần chuyển do chính hết giờ thì không đặt lại.
  if (!s_idleSwitching) lv_disp_trig_activity(NULL);

  // 2. KHỞI TẠO MÀN HÌNH MỚI: Tùy theo yêu cầu mà tạo ra Object Class tương ứng
  switch (new_screen_type) {
    case AppScreenType::AMADEUS:
      current_screen = new AmadeusScreen();   // Màn hình Live: tự nghe, nói chen, ảnh động Listen/Talk
      break;

    case AppScreenType::BOOT:
      current_screen = new BootScreen();
      break;

    case AppScreenType::HOME:
      current_screen = new HomeScreen();
      break;

    case AppScreenType::AI_CHAT:
      current_screen = new AIChatScreen(); // Mở khóa khi làm tới màn hình Chat
      break;

    case AppScreenType::CONFIG:
      current_screen = new ConfigScreen(); // Gọi class ConfigScreen vừa đóng gói!
      break;

    case AppScreenType::ANALOG_CLOCK:
      current_screen = new AnalogScreen();
      break;

    case AppScreenType::STEINS_GATE:
      current_screen = new SteinsGateScreen();
      break;

    case AppScreenType::MUSIC:
      current_screen = new MusicScreen();
      break;

    case AppScreenType::VOLUME:
      current_screen = new VolumeScreen();
      break;

    case AppScreenType::LAB_MEMBERS:
      current_screen = new LabMembersScreen();
      break;

    case AppScreenType::SMART_HOME:
      current_screen = new SmartHomeScreen();
      break;
    case AppScreenType::SUMMON:
      current_screen = new SummonScreen();
      break;

    default:
      break;
  }

  // 3. BUILD & RENDER: Xây dựng giao diện và nạp lên màn hình LVGL
  if (current_screen != nullptr) {
    current_screen->build(); // Gọi hàm build() của màn hình đó
    
    lv_obj_t *root = current_screen->getRoot();
    if (root != nullptr) {
      // Thanh trạng thái: màn hình nào bật thì đẩy toàn bộ nội dung xuống StatusBar::HEIGHT để không bị đè
      bool sb = current_screen->showStatusBar() && new_screen_type != AppScreenType::BOOT;
      lv_obj_set_style_pad_top(root, sb ? StatusBar::HEIGHT : 0, 0);
      StatusBar::get().setItems(current_screen->statusBarItems());
      StatusBar::get().setVisible(sb);
      g_lastThemeMode = (int8_t)getCurrentTimeThemeMode();
      if (policyOf(new_screen_type).themeBackground) applyThemeToScreen(new_screen_type, root, g_lastThemeMode);   // màn tự lo nền thì bỏ qua
      lv_scr_load(root); // Load lên màn hình hiển thị chính của CYD
    }
  }
  {
    lv_mem_monitor_t mon;                    // đo đỉnh: peak = số byte LV_MEM đã từng dùng nhiều nhất từ lúc boot (dùng để chọn LV_MEM_SIZE)
    lv_mem_monitor(&mon);
    Serial.printf("[LVMEM] after build screen %d: used=%uB free=%uB peak=%uB of %uB\n", (int)new_screen_type,
                  (unsigned)(mon.total_size - mon.free_size), (unsigned)mon.free_size, (unsigned)mon.max_used, (unsigned)mon.total_size);
  }
  voiceStartIfWanted(new_screen_type);   // màn mới có voice=1 trong UI_SCREEN_POLICY và đã có key: mở phiên nghe nền
}

void UIManager::goBack() {
  if (history_count == 0) return;
  switchScreen(history[--history_count], false);
}

void UIManager::handleGesture(int dir) {
  if (current_type == AppScreenType::BOOT) return;
  if (current_screen == nullptr) return;
  uint8_t mask = current_screen->gestureMask();   // hướng nào màn hình này cho phép
  switch (dir) {
    case GestureNav::UP:
      if ((mask & GM_UP) && current_type != AppScreenType::HOME) switchScreen(AppScreenType::HOME);
      break;
    case GestureNav::DOWN:
      if ((mask & GM_DOWN) && current_type != AppScreenType::CONFIG) switchScreen(AppScreenType::CONFIG);
      break;
    case GestureNav::LEFT:
      if (mask & GM_LEFT) goBack();
      break;
    case GestureNav::DOUBLE:
      // Chạm đúp: màn hình tự xử lý trước (onDoubleTap trả true = đã xử lý); không thì mặc định goBack nếu màn cho phép.
      // Đang nhập liệu (ô văn bản đang giữ focus) thì bỏ qua để gõ phím liên tiếp không bị hiểu nhầm là chạm đúp.
#if LV_USE_TEXTAREA
      {
        lv_group_t *g = lv_group_get_default();
        lv_obj_t *f = g ? lv_group_get_focused(g) : nullptr;
        if (f && lv_obj_check_type(f, &lv_textarea_class)) break;
      }
#endif
      if (current_screen->onDoubleTap()) break;
      if (current_screen->doubleTapClock()) switchScreen(AppScreenType::ANALOG_CLOCK);
      break;
  }
}

// ---- Hết thời gian không chạm: chuyển ANALOG, tắt tự chỉnh sáng và đặt độ sáng 10% ----
// Đếm bằng thời gian không hoạt động của LVGL (lv_disp_get_inactive_time: lần cuối có chạm/kéo). Chạm lại: khôi phục độ sáng
// và chế độ tự chỉnh sáng cũ (màn hình vẫn ở ANALOG). Màn hình nào không muốn bị chuyển (đang nói chuyện bằng giọng, phát nhạc/video,
// đang nhập liệu...) thì đặt idle=0 ở UI_SCREEN_POLICY. Tắt hẳn tính năng: UI_IDLE_ANALOG_MS = 0.
#define UI_IDLE_ANALOG_MS   60000UL    // time out
#define UI_IDLE_BRIGHTNESS  10         // %
static bool    s_idleActive = false;
static int     s_idleSavedBrightness = 40;
static bool    s_idleSavedAuto = true;

static void idleAnalogTick(UIManager &ui) {
#if UI_IDLE_ANALOG_MS > 0
  BaseScreen *cur = ui.getCurrentScreen();
  AppScreenType type = ui.getCurrentScreenType();
  // Mọi thao tác trên màn hình (chạm, GIỮ, kéo/vuốt) đều tính là hoạt động: LVGL chỉ tự ghi nhận ở một số thời điểm (nhấn/nhả),
  // nên giữ ngón tay hoặc kéo lâu vẫn bị tính là im lặng. Thấy bất kỳ thiết bị trỏ nào đang ở trạng thái nhấn thì đặt lại bộ đếm.
  for (lv_indev_t *d = lv_indev_get_next(NULL); d; d = lv_indev_get_next(d)) {
    if (d->proc.state == LV_INDEV_STATE_PRESSED) { lv_disp_trig_activity(NULL); break; }
  }
  uint32_t idle = lv_disp_get_inactive_time(NULL);
  DisplayDevice &dd = DisplayDevice::getInstance();

  if (s_idleActive) {
    if (idle < 1000) {   // có chạm: thức dậy
      s_idleActive = false;
      dd.setAutoBrightness(s_idleSavedAuto, false);
      dd.setBrightness(s_idleSavedBrightness, false);
    }
    return;
  }
  if (!cur || type == AppScreenType::BOOT) return;
  if (!policyOf(type).idleToAnalog) return;   // ANALOG_CLOCK có idle=1: luôn được giảm sáng khi im lặng
  if (idle < UI_IDLE_ANALOG_MS) return;

  s_idleSavedBrightness = dd.brightness();
  s_idleSavedAuto = dd.autoBrightness();
  s_idleActive = true;
  dd.setAutoBrightness(false, false);
  dd.setBrightness(UI_IDLE_BRIGHTNESS, false);
  if (type != AppScreenType::ANALOG_CLOCK) {
    bool keepMusic = (type == AppScreenType::MUSIC && MusicEx::getInstance().state() == MusicEx::ST_PLAYING);
    g_uiKeepMusic = keepMusic;                      // MusicScreen::destroy() sẽ không dừng nhạc
    s_idleSwitching = true;
    ui.switchScreen(AppScreenType::ANALOG_CLOCK);   // xóa màn hiện tại: không đụng `cur` sau đây
    s_idleSwitching = false;
    g_uiKeepMusic = false;
    s_musicBackground = keepMusic;
  }
#endif
}

namespace { struct InTickGuard { InTickGuard() { g_uiInTick = true; } ~InTickGuard() { g_uiInTick = false; } }; }

void UIManager::tick() {
  InTickGuard inTick;
  if (!g_uiBegun) return;                   // chưa được phép dựng giao diện
  if (!g_uiStarted) {
    g_uiStarted = true;
    wallRestore();     // nền thưởng (Daru) còn lại sau reset
    UITheme::init();   // mặc định chung (trong suốt + màu chung): phải trước khi tạo bất kỳ đối tượng nào
    StatusBar::get().begin();
    switchScreen(AppScreenType::BOOT);
    return;
  }
  if (s_pendingSw) {                         // yêu cầu chuyển màn đến từ sự kiện LVGL
    s_pendingSw = false;
    switchScreen(s_pendingType, s_pendingRecord);
    return;
  }
  static uint32_t lastThemeCheckMs = 0;
  uint32_t nowMs = millis();
  if (nowMs - lastThemeCheckMs >= 10000) {
    lastThemeCheckMs = nowMs;
    int m = getCurrentTimeThemeMode();
    if (s_wallOverride) {                       // đổi buổi (đã có giờ): nền thưởng biến mất, xóa luôn khỏi NVS
      struct tm ti;
      if (TimeManager::getTimeStruct(&ti)) {
        if (s_wallMode < 0) { s_wallMode = (int8_t)m; wallSave(); }
        else if (m != s_wallMode) { s_wallOverride = nullptr; wallSave(); if (current_screen && policyOf(current_type).themeBackground) applyThemeToScreen(current_type, current_screen->getRoot(), m); }
      }
    }
    if (m != g_lastThemeMode) {
      g_lastThemeMode = (int8_t)m;
      if (current_screen != nullptr && policyOf(current_type).themeBackground) {
        applyThemeToScreen(current_type, current_screen->getRoot(), m);
      }
    }
  }
  MxPlayer::uiPoll();   // hết video -> vẽ lại LVGL
  if (s_musicBackground) MusicEx::getInstance().update();   // nhạc nền: hết bài tự sang bài kế (khi không có MusicScreen)
  idleAnalogTick(*this);
  // Phiên nghe nền: Gemini nghe đúng key thì gọi open_screen -> chỉ nhận yêu cầu mở AMADEUS
  if (s_listening) {
    AICore &ai = AICore::getInstance();
    int req = ai.screenRequest();
    if (req) {
      ai.clearScreenRequest();
      AppScreenType target;
      if (screenFromReq(req, target) && target == AppScreenType::AMADEUS) { switchScreen(AppScreenType::AMADEUS); return; }
    }
  }
  int g = GestureNav::take();
  if (g) { handleGesture(g); return; }
  if (current_screen != nullptr) current_screen->tick();
}