// ============================================================================
// Mô phỏng PC (SDL2) 320x240. Có thể chạy như WIDGET Windows (khởi động cùng Windows).
//   program.exe            -> chạy AnalogScreen THẬT (đồng hồ, radar, visualizer, bấm mũi tên N -> goBack)
//   program.exe --widget   -> chế độ widget: không viền, luôn trên cùng, NỀN TRONG SUỐT (Windows), không icon taskbar,
//                             nhấn giữ và kéo bất kỳ đâu để dời (chạm nhẹ = bấm), nhớ vị trí, chỉ một bản chạy,
//                             ẩn console, Esc không thoát (Ctrl+Q để thoát)
//   program.exe --install-startup    -> chép program.exe + DLL vào %LOCALAPPDATA%\FG11Amadeus và tự chạy "--widget" khi đăng nhập Windows
//   program.exe --uninstall-startup  -> bỏ khởi động cùng Windows
//   program.exe --status             -> cho biết đã cài khởi động cùng Windows chưa
//   program.exe --zoom N             -> phóng to cửa sổ N lần (mặc định 1)
//   program.exe selftest   -> tự kiểm tra shim FreeRTOS/esp_timer (không mở cửa sổ)
//   program.exe widgets    -> chỉ hai widget Radar + Visualizer trên nền đen (cảnh thử cũ)
//   Phím:  W = bật/tắt WiFi giả   M = bật/tắt "đang phát nhạc"   Esc = thoát   Chuột = chạm
//   goBack(): màn bị hủy, 1 giây sau dựng lại (giả lập UIManager quay lại rồi tự vào Analog).
// Build: pio run -e native     Chạy: .pio/build/native/program
// Cần SDL2 dev (Windows: MSYS2 mingw-w64-x86_64-SDL2; Ubuntu: libsdl2-dev; macOS: brew install sdl2).
// ============================================================================
#include <SDL.h>
#include <lvgl.h>
#include "FgPlatform.h"
#include "RadarWidget.h"
#include "VisualizerWidget.h"
#include "MxPlayer.h"
#include "WiFi.h"
#include "AnalogScreen.h"
#include <string.h>
#include "FgStorage.h"
#include "WinStartup.h"
#ifdef _WIN32
#include <SDL_syswm.h>
#endif
#include <stdlib.h>

bool g_simGoBack = false;
bool g_simWifiOk = true;
bool g_simPlaying = false;
WiFiStub WiFi;

static const int W = 320, H = 240;
static int ZOOM = 1;                       // --zoom N
static bool s_dragging = false;           // chế độ widget: đang kéo cửa sổ -> LVGL không nhận chạm
static bool s_fbDirty = true;
static const uint16_t KEY565 = 0xF81F;     // magenta: màu nền = trong suốt
static const uint32_t KEY_HEX = 0xFF00FF;
static SDL_Window   *s_win = nullptr;
static SDL_Renderer *s_ren = nullptr;
static SDL_Texture  *s_tex = nullptr;
static uint16_t      s_fb[W * H];

static lv_disp_draw_buf_t s_drawBuf;
static lv_color_t         s_buf[W * H];
static lv_disp_drv_t      s_dispDrv;
static lv_indev_drv_t     s_indevDrv;

static void flushCb(lv_disp_drv_t *drv, const lv_area_t *a, lv_color_t *px) {
    for (int y = a->y1; y <= a->y2; y++)
        for (int x = a->x1; x <= a->x2; x++)
            s_fb[y * W + x] = px[(y - a->y1) * lv_area_get_width(a) + (x - a->x1)].full;
    s_fbDirty = true;
    lv_disp_flush_ready(drv);
}

static void mouseCb(lv_indev_drv_t *, lv_indev_data_t *d) {
    int mx, my;
    uint32_t b = SDL_GetMouseState(&mx, &my);
    d->point.x = mx / ZOOM;
    d->point.y = my / ZOOM;
    d->state = (!s_dragging && (b & SDL_BUTTON(SDL_BUTTON_LEFT))) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

int runShimSelfTest();

// Đảm bảo vị trí cửa sổ còn nằm trong một màn hình (đổi màn hình/độ phân giải có thể làm lạc)
static bool posOnScreen(int x, int y, int w, int h) {
    int n = SDL_GetNumVideoDisplays();
    for (int i = 0; i < n; i++) {
        SDL_Rect r;
        if (SDL_GetDisplayUsableBounds(i, &r) != 0) continue;
        if (x + w / 2 >= r.x && x + w / 2 < r.x + r.w && y + 20 >= r.y && y + 20 < r.y + r.h) return true;
    }
    return false;
}

static void savePos(SDL_Window *win) {
    int x, y;
    SDL_GetWindowPosition(win, &x, &y);
    Storage p;
    if (p.begin("sim", false)) { p.putInt("wx", x); p.putInt("wy", y); p.end(); }
}

int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "selftest") == 0) return runShimSelfTest();   // kiểm tra shim FreeRTOS, không mở cửa sổ
    bool widgetsOnly = false, widgetMode = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "widgets") == 0) widgetsOnly = true;
        else if (strcmp(argv[i], "--widget") == 0) widgetMode = true;
        else if (strcmp(argv[i], "--zoom") == 0 && i + 1 < argc) { ZOOM = atoi(argv[++i]); if (ZOOM < 1) ZOOM = 1; if (ZOOM > 6) ZOOM = 6; }
        else if (strcmp(argv[i], "--install-startup") == 0)   return winStartupInstall() ? 0 : 1;
        else if (strcmp(argv[i], "--uninstall-startup") == 0) { winStartupRemove(); return 0; }
        else if (strcmp(argv[i], "--status") == 0) { printf("[Startup] %s\n", winStartupInstalled() ? "da cai khoi dong cung Windows" : "chua cai"); return 0; }
    }
    if (widgetMode) {
        if (!winSingleInstance()) return 0;       // đã có một widget đang chạy
        winUseDataDir();                          // cấu hình lưu cố định ở %LOCALAPPDATA%\FG11Amadeus
    }
    {   // Thử Storage: đếm số lần chạy, lưu vào fg11_nvs.txt (xóa file đó để đếm lại từ đầu)
        Storage p;
        int runs = 0;
        if (p.begin("sim", false)) {
            runs = p.getInt("runs", 0) + 1;
            p.putInt("runs", runs);
            p.end();
        }
        printf("[Storage] lan chay thu %d (file: fg11_nvs.txt)\n", runs);
    }
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    Uint32 winFlags = widgetMode ? (SDL_WINDOW_BORDERLESS | SDL_WINDOW_ALWAYS_ON_TOP) : 0;
    s_win = SDL_CreateWindow("FG#11 Amadeus", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W * ZOOM, H * ZOOM, winFlags);
    if (!s_win) { fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()); return 1; }
    if (widgetMode) {
        Storage p;
        int wx = 0, wy = 0;
        bool have = false;
        if (p.begin("sim", true)) { have = p.isKey("wx") && p.isKey("wy"); wx = p.getInt("wx", 0); wy = p.getInt("wy", 0); p.end(); }
        if (!have || !posOnScreen(wx, wy, W * ZOOM, H * ZOOM)) {   // lần đầu / vị trí cũ không còn: góc dưới-phải màn hình chính
            SDL_Rect r;
            if (SDL_GetDisplayUsableBounds(0, &r) == 0) { wx = r.x + r.w - W * ZOOM - 16; wy = r.y + r.h - H * ZOOM - 16; }
        }
        SDL_SetWindowPosition(s_win, wx, wy);
        winHideConsole();                          // sau khi đã in xong thông báo khởi động
    }
    void *hwnd = nullptr;
    bool layered = false;                          // Windows + --widget: nền trong suốt, ẩn icon taskbar
#ifdef _WIN32
    if (widgetMode) {
        SDL_SysWMinfo wm;
        SDL_VERSION(&wm.version);
        if (SDL_GetWindowWMInfo(s_win, &wm)) { hwnd = (void *)wm.info.win.window; layered = winLayeredInit(hwnd); }
    }
#endif
    if (!layered) {
        s_ren = SDL_CreateRenderer(s_win, -1, 0);
        s_tex = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, W, H);
    }

    // Widget trong suốt: bỏ hình nền, tô nền bằng màu key (magenta) -> winLayeredPresent biến thành alpha ~0
    auto makeBgTransparent = [&]() {
        if (!layered) return;
        lv_obj_t *scr = lv_scr_act();
        lv_obj_set_style_bg_color(scr, lv_color_hex(KEY_HEX), 0);
        lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
        uint32_t n = lv_obj_get_child_cnt(scr);
        for (uint32_t i = 0; i < n; i++) {
            lv_obj_t *c = lv_obj_get_child(scr, i);
            lv_obj_set_style_bg_img_src(c, NULL, 0);
            lv_obj_set_style_bg_color(c, lv_color_hex(KEY_HEX), 0);
            lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        }
    };

    lv_init();
    lv_disp_draw_buf_init(&s_drawBuf, s_buf, nullptr, W * H);
    lv_disp_drv_init(&s_dispDrv);
    s_dispDrv.hor_res = W; s_dispDrv.ver_res = H;
    s_dispDrv.flush_cb = flushCb;
    s_dispDrv.draw_buf = &s_drawBuf;
    lv_disp_drv_register(&s_dispDrv);
    lv_indev_drv_init(&s_indevDrv);
    s_indevDrv.type = LV_INDEV_TYPE_POINTER;
    s_indevDrv.read_cb = mouseCb;
    lv_indev_drv_register(&s_indevDrv);

    // ---- Cảnh 1: AnalogScreen thật ----
    AnalogScreen *analog = nullptr;
    uint32_t rebuildAt = 0;
    if (!widgetsOnly) {
        analog = new AnalogScreen();
        analog->build(lv_scr_act());
        makeBgTransparent();
    }

    // ---- Cảnh 2: chỉ hai widget (anchor = một "mặt đồng hồ" giả 196x196) ----
    RadarWidget      radar;
    VisualizerWidget viz;
    lv_obj_t *info = nullptr;
    uint32_t hitMs = 0;
    if (widgetsOnly) {
        lv_obj_t *scr = lv_obj_create(lv_scr_act());
        lv_obj_remove_style_all(scr);
        lv_obj_set_size(scr, W, H);
        lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
        lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *dial = lv_obj_create(scr);
        lv_obj_remove_style_all(dial);
        lv_obj_set_size(dial, 196, 196);
        lv_obj_center(dial);
        lv_obj_clear_flag(dial, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

        radar.build(scr, dial, &lv_font_montserrat_14);
        viz.build(scr, dial);
        lv_obj_move_foreground(dial);

        info = lv_label_create(scr);
        lv_obj_set_style_text_color(info, lv_color_hex(0xAAAAAA), 0);
        lv_label_set_text(info, "W: wifi  M: music  click N arrow: goBack");
        lv_obj_align(info, LV_ALIGN_BOTTOM_LEFT, 4, -2);
    }

    bool run = true;
    int dragGx = 0, dragGy = 0, dragWx = 0, dragWy = 0;
    bool dragArmed = false;
    uint32_t posDirtyAt = 0;                       // widget: lưu vị trí sau khi ngừng kéo ~1 giây
    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) run = false;
            if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_MOVED) posDirtyAt = millis();
            if (widgetMode) {   // kéo cửa sổ: nhấn trái rồi rê > 6 px (chạm nhẹ vẫn là bấm bình thường, vd mũi tên N)
                if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                    SDL_GetGlobalMouseState(&dragGx, &dragGy);
                    SDL_GetWindowPosition(s_win, &dragWx, &dragWy);
                    dragArmed = true;
                    s_dragging = false;
                }
                if (e.type == SDL_MOUSEMOTION && dragArmed) {
                    int gx, gy;
                    SDL_GetGlobalMouseState(&gx, &gy);
                    if (!s_dragging && (abs(gx - dragGx) > 6 || abs(gy - dragGy) > 6)) s_dragging = true;
                    if (s_dragging) SDL_SetWindowPosition(s_win, dragWx + gx - dragGx, dragWy + gy - dragGy);
                }
                if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) { dragArmed = false; s_dragging = false; }
            }
            if (e.type == SDL_KEYDOWN) {
                if (e.key.keysym.sym == SDLK_ESCAPE && !widgetMode) run = false;
                if (e.key.keysym.sym == SDLK_q && (SDL_GetModState() & KMOD_CTRL)) run = false;
                if (e.key.keysym.sym == SDLK_w) { g_simWifiOk = !g_simWifiOk; printf("wifi=%d\n", g_simWifiOk); }
                if (e.key.keysym.sym == SDLK_m) { g_simPlaying = !g_simPlaying; printf("playing=%d\n", g_simPlaying); }
            }
        }
        uint32_t now = millis();
        if (widgetsOnly) {
            radar.tick(now, MxPlayer::getInstance().isPlaying());
            viz.tick(now);
            if (radar.takeNorthHit()) { hitMs = now; lv_label_set_text(info, "N ARROW -> goBack()"); }
            if (hitMs && now - hitMs > 1500) { hitMs = 0; lv_label_set_text(info, "W: wifi  M: music  click N arrow: goBack"); }
        } else {
            if (analog) analog->tick();
            if (g_simGoBack) {                         // giả lập UIManager::goBack(): hủy màn, 1 giây sau vào lại
                g_simGoBack = false;
                delete analog;
                analog = nullptr;
                rebuildAt = now + 1000;
            }
            if (!analog && now >= rebuildAt) {
                analog = new AnalogScreen();
                analog->build(lv_scr_act());
                makeBgTransparent();
            }
        }

        if (widgetMode && posDirtyAt && millis() - posDirtyAt > 1000) { posDirtyAt = 0; savePos(s_win); }

        lv_timer_handler();
        if (layered) {
            if (s_fbDirty) { s_fbDirty = false; winLayeredPresent(hwnd, s_fb, W, H, ZOOM, KEY565); }
        } else {
            SDL_UpdateTexture(s_tex, nullptr, s_fb, W * 2);
            SDL_RenderClear(s_ren);
            SDL_RenderCopy(s_ren, s_tex, nullptr, nullptr);
            SDL_RenderPresent(s_ren);
        }
        SDL_Delay(widgetMode ? 16 : 5);            // widget chạy lâu dài: nhẹ CPU
    }
    if (widgetMode) savePos(s_win);
    SDL_Quit();
    return 0;
}
