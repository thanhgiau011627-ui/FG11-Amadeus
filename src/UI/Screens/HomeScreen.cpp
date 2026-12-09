#include "HomeScreen.h"
#include "UIManager.h"
#include "TerminalWidget.h"   // chữ chạy cuối màn
#include "secrets.h"          // LAB_CODENAME, TARGET_WORLD_LINE
#include "TimeManager.h"
#include "FgStorage.h"
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <cstdio>

#if defined(LV_FONT_MONTSERRAT_28) && LV_FONT_MONTSERRAT_28
  #define HOME_CLK_FONT (&lv_font_montserrat_28)
#elif defined(LV_FONT_MONTSERRAT_22) && LV_FONT_MONTSERRAT_22
  #define HOME_CLK_FONT (&lv_font_montserrat_22)
#elif defined(LV_FONT_MONTSERRAT_16) && LV_FONT_MONTSERRAT_16
  #define HOME_CLK_FONT (&lv_font_montserrat_16)
#else
  #define HOME_CLK_FONT (LV_FONT_DEFAULT)
#endif

#if defined(LV_FONT_MONTSERRAT_10) && LV_FONT_MONTSERRAT_10
  #define HOME_SM_FONT (&lv_font_montserrat_10)
#else
  #define HOME_SM_FONT (LV_FONT_DEFAULT)
#endif

static lv_style_t stHero, stTile;
static bool stHomeReady = false;

static void initHomeStyles() {
    if (stHomeReady) return;
    stHomeReady = true;

    lv_style_init(&stHero);
    lv_style_set_bg_color(&stHero, lv_color_hex(0x060912));
    lv_style_set_border_color(&stHero, lv_color_hex(0xFF8C1A));
    lv_style_set_border_width(&stHero, 1);
    lv_style_set_radius(&stHero, 6);
    lv_style_set_pad_all(&stHero, 6);

    lv_style_init(&stTile);
    lv_style_set_bg_color(&stTile, lv_color_hex(0x070B14));
    lv_style_set_border_width(&stTile, 1);
    lv_style_set_radius(&stTile, 5);
    lv_style_set_pad_all(&stTile, 4);
}

struct HomeTileDef {
    const char   *icon;
    const char   *name;
    uint32_t      col;
    AppScreenType target;
};

static const HomeTileDef HOME_TILES[8] = {
    {LV_SYMBOL_CALL,       "AMADEUS",    0xFF3377, AppScreenType::AMADEUS},
    {LV_SYMBOL_EDIT,       "AI CHAT",    0x00E5CC, AppScreenType::AI_CHAT},
    {LV_SYMBOL_AUDIO,      "MUSIC",      0x00FF88, AppScreenType::MUSIC},
    {LV_SYMBOL_HOME,       "SMART HOME", 0xFF8C1A, AppScreenType::SMART_HOME},
    {LV_SYMBOL_VOLUME_MAX, "VOLUME",     0xFFB000, AppScreenType::VOLUME},
    {LV_SYMBOL_SETTINGS,   "CONFIG",     0x9B6BFF, AppScreenType::CONFIG},
    {LV_SYMBOL_REFRESH,    "RADAR",      0x00E5CC, AppScreenType::ANALOG_CLOCK},
    {LV_SYMBOL_PLUS,       "SUMMON",     0x446677, AppScreenType::SUMMON},       // Nút thứ 8 trang trí
};
#define HOME_TILE_COUNT 8

#define HOME_BTN_D      48
#define HOME_COLS       4
#define HOME_GRID_Y     80
#define HOME_ROW_PITCH  66

// ---- Chữ chạy 2 dòng cuối màn ----
static const char HOME_TERM[] =
    "#FF9922 root@lab11:~$# #00E5CC link --neural# #55FFDD handshake# #00FF88 [OK]# "
    "#9BE7FF mount /dev/amadeus# #00FF88 [OK]# #FFCC66 sync ntp# #00FF88 [OK]# "
    "#FFB000 world_line:# #FF3377 " TARGET_WORLD_LINE "# #9B6BFF attractor field# #55FFDD stable# "
    "#FF9922 root@lab11:~$# #00E5CC divergence --watch# #FF3377 steins;gate# #00FF88 [OK]# "
    "#00E5CC tt-tt-ru# #FF9922 " QUANTUM_ENCRYPTION_SALT "#";
#define HOME_TERM_COLS  56
#define HOME_TERM_LINES 2

static TerminalWidget s_term;      // widget chữ chạy (một HomeScreen tồn tại tại một thời điểm)

// ---- Kéo thả sắp xếp lại 8 icon + lưu NVS ----
static uint8_t   s_order[HOME_TILE_COUNT] = {0, 1, 2, 3, 4, 5, 6, 7};
static bool      s_orderLoaded = false;
static lv_obj_t *s_btns[HOME_TILE_COUNT]  = {nullptr};
static lv_obj_t *s_names[HOME_TILE_COUNT] = {nullptr};
static int8_t    s_dragSlot  = -1;
static bool      s_longFired = false;

static void loadTileOrder() {
    if (s_orderLoaded) return;
    s_orderLoaded = true;
    Storage prefs;
    prefs.begin("home_cfg", true);
    uint8_t tmp[HOME_TILE_COUNT];
    size_t got = prefs.getBytes("ord", tmp, sizeof(tmp));
    prefs.end();

    if (got == sizeof(tmp)) {
        bool seen[HOME_TILE_COUNT] = {false};
        bool ok = true;
        for (int i = 0; i < HOME_TILE_COUNT; i++) {
            if (tmp[i] >= HOME_TILE_COUNT || seen[tmp[i]]) { ok = false; break; }
            seen[tmp[i]] = true;
        }
        if (ok) memcpy(s_order, tmp, sizeof(s_order));
    }
}

static void saveTileOrder() {
    Storage prefs;
    prefs.begin("home_cfg", false);
    prefs.putBytes("ord", s_order, sizeof(s_order));
    prefs.end();
}

static void slotCenter(int slot, int &cx, int &cy) {
    int col = slot % HOME_COLS;
    int row = slot / HOME_COLS;
    cx = 40 + col * 80;
    cy = HOME_GRID_Y + row * HOME_ROW_PITCH + HOME_BTN_D / 2;
}

static void placeSlot(int slot) {
    if (slot < 0 || slot >= HOME_TILE_COUNT || !s_btns[slot]) return;
    int cx, cy;
    slotCenter(slot, cx, cy);
    lv_obj_set_pos(s_btns[slot], cx - HOME_BTN_D / 2, cy - HOME_BTN_D / 2);
    if (s_names[slot]) lv_obj_align_to(s_names[slot], s_btns[slot], LV_ALIGN_OUT_BOTTOM_MID, 0, 2);
}

static int findSlotByBtn(lv_obj_t *btn) {
    for (int i = 0; i < HOME_TILE_COUNT; i++) {
        if (s_btns[i] == btn) return i;
    }
    return -1;
}

static void home_drag_cb(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *btn = lv_event_get_target(e);

    if (code == LV_EVENT_LONG_PRESSED) {
        int slot = findSlotByBtn(btn);
        if (slot < 0) return;
        s_dragSlot = (int8_t)slot;
        s_longFired = true;
        lv_obj_move_foreground(btn);
        if (s_names[slot]) lv_obj_move_foreground(s_names[slot]);
        lv_obj_set_style_border_width(btn, 2, 0);
        lv_obj_set_style_border_color(btn, lv_color_hex(0xFFFFFF), 0);
    } else if (code == LV_EVENT_PRESSING && s_dragSlot >= 0) {
        lv_point_t pt;
        lv_indev_get_point(lv_indev_get_act(), &pt);
        lv_area_t sc;
        lv_obj_get_content_coords(lv_scr_act(), &sc);
        int lx = pt.x - sc.x1;
        int ly = pt.y - sc.y1;

        int bx = lx - HOME_BTN_D / 2;
        int by = ly - HOME_BTN_D / 2;
        if (bx < 0) bx = 0;
        if (bx > 320 - HOME_BTN_D) bx = 320 - HOME_BTN_D;
        if (by < HOME_GRID_Y - 8) by = HOME_GRID_Y - 8;
        if (by > 205 - HOME_BTN_D) by = 205 - HOME_BTN_D;

        lv_obj_set_pos(s_btns[s_dragSlot], bx, by);
        if (s_names[s_dragSlot]) lv_obj_align_to(s_names[s_dragSlot], s_btns[s_dragSlot], LV_ALIGN_OUT_BOTTOM_MID, 0, 2);

        // Kiểm tra xem ngón tay đang lướt qua ô khác nào để hoán đổi trực tiếp
        for (int k = 0; k < HOME_TILE_COUNT; k++) {
            if (k == s_dragSlot) continue;
            int cx, cy;
            slotCenter(k, cx, cy);
            int dx = lx - cx;
            int dy = ly - cy;
            if (dx * dx + dy * dy < 32 * 32) {
                uint8_t tmpOrd = s_order[s_dragSlot];
                s_order[s_dragSlot] = s_order[k];
                s_order[k] = tmpOrd;

                lv_obj_t *tmpBtn = s_btns[s_dragSlot];
                s_btns[s_dragSlot] = s_btns[k];
                s_btns[k] = tmpBtn;

                lv_obj_t *tmpNm = s_names[s_dragSlot];
                s_names[s_dragSlot] = s_names[k];
                s_names[k] = tmpNm;

                placeSlot(s_dragSlot);   // ô cũ tự nhảy về vị trí mới
                s_dragSlot = (int8_t)k;
                break;
            }
        }
    } else if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && s_dragSlot >= 0) {
        int slot = s_dragSlot;
        s_dragSlot = -1;
        placeSlot(slot);
        if (s_btns[slot]) {
            lv_obj_set_style_border_width(s_btns[slot], 1, 0);
            lv_obj_set_style_border_color(s_btns[slot], lv_color_hex(HOME_TILES[s_order[slot]].col), 0);
        }
        saveTileOrder();
    }
}

HomeScreen::HomeScreen() {}

HomeScreen::~HomeScreen() {
    destroy();
}

void HomeScreen::destroy() {
    clock_lbl  = nullptr;
    date_lbl   = nullptr;
    meta_lbl   = nullptr;
    s_dragSlot = -1;
    for (int i = 0; i < HOME_TILE_COUNT; i++) {
        s_btns[i]  = nullptr;
        s_names[i] = nullptr;
    }
    s_term.destroy();
    BaseScreen::destroy();
}

void HomeScreen::tile_click_cb(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    if (s_longFired) { s_longFired = false; return; }
    int slot = findSlotByBtn(lv_event_get_target(e));
    if (slot < 0) return;
    AppScreenType target = HOME_TILES[s_order[slot]].target;
    if (target == AppScreenType::HOME) return;   // Nút "+" không chuyển màn
    UIManager::getInstance().switchScreen(target);
}

void HomeScreen::build(lv_obj_t *parent) {
    initHomeStyles();
    loadTileOrder();

    s_dragSlot  = -1;
    s_longFired = false;

    screen_obj = lv_obj_create(parent);
    lv_obj_set_size(screen_obj, 320, 240);
    lv_obj_set_style_border_width(screen_obj, 0, 0);
    lv_obj_set_style_pad_all(screen_obj, 0, 0);
    lv_obj_clear_flag(screen_obj, LV_OBJ_FLAG_SCROLLABLE);

    // ------------------------------------------------------------------------
    // 1. HERO NIXIE CLOCK (312x72 tại x=4, y=4)
    // ------------------------------------------------------------------------
    lv_obj_t *hero = lv_obj_create(screen_obj);
    lv_obj_set_pos(hero, 4, 4);
    lv_obj_set_size(hero, 312, 64);
    lv_obj_add_style(hero, &stHero, 0);
    lv_obj_clear_flag(hero, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(hero, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *hero_hdr = lv_label_create(hero);
    lv_obj_set_style_text_font(hero_hdr, HOME_SM_FONT, 0);
    lv_obj_set_style_text_color(hero_hdr, lv_color_hex(0xFF9922), 0);
    lv_label_set_text(hero_hdr, ">" LAB_CODENAME "::" TARGET_WORLD_LINE);
    lv_obj_align(hero_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    clock_lbl = lv_label_create(hero);
    lv_obj_set_style_text_font(clock_lbl, HOME_CLK_FONT, 0);
    lv_obj_set_style_text_color(clock_lbl, lv_color_hex(0x55FFDD), 0);
    lv_label_set_text(clock_lbl, "--:--:-- --");
    lv_obj_align(clock_lbl, LV_ALIGN_BOTTOM_LEFT, 2, -10);

    date_lbl = lv_label_create(hero);
    lv_obj_set_style_text_font(date_lbl, HOME_SM_FONT, 0);
    lv_obj_set_style_text_color(date_lbl, lv_color_hex(0x9BE7FF), 0);
    lv_label_set_text(date_lbl, "SYNCING NTP...");
    lv_obj_align(date_lbl, LV_ALIGN_BOTTOM_LEFT, 2, 2);

    meta_lbl = lv_label_create(hero);
    lv_obj_set_style_text_font(meta_lbl, HOME_SM_FONT, 0);
    lv_obj_set_style_text_color(meta_lbl, lv_color_hex(0xFFCC66), 0);
    lv_obj_set_style_text_align(meta_lbl, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_text(meta_lbl, "RAM --K|--K");
    lv_obj_align(meta_lbl, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

    // ------------------------------------------------------------------------
    // 2. LƯỚI 8 NÚT TRÒN 4x2 (nhấn giữ & kéo để đổi vị trí)
    // ------------------------------------------------------------------------
    for (int slot = 0; slot < HOME_TILE_COUNT; slot++) {
        const HomeTileDef &t = HOME_TILES[s_order[slot]];

        lv_obj_t *btn = lv_btn_create(screen_obj);
        lv_obj_set_size(btn, HOME_BTN_D, HOME_BTN_D);
        lv_obj_add_style(btn, &stTile, 0);
        lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_pad_all(btn, 0, 0);
        lv_obj_set_style_border_color(btn, lv_color_hex(t.col), 0);
        lv_obj_add_event_cb(btn, tile_click_cb, LV_EVENT_CLICKED, nullptr);
        lv_obj_add_event_cb(btn, home_drag_cb, LV_EVENT_LONG_PRESSED, nullptr);
        lv_obj_add_event_cb(btn, home_drag_cb, LV_EVENT_PRESSING, nullptr);
        lv_obj_add_event_cb(btn, home_drag_cb, LV_EVENT_RELEASED, nullptr);
        lv_obj_add_event_cb(btn, home_drag_cb, LV_EVENT_PRESS_LOST, nullptr);

        lv_obj_t *ico = lv_label_create(btn);
        lv_obj_set_style_text_color(ico, lv_color_hex(t.col), 0);
        lv_label_set_text(ico, t.icon);
        lv_obj_center(ico);

        lv_obj_t *name = nullptr;
        if (t.name && t.name[0]) {
            name = lv_label_create(screen_obj);
            lv_obj_set_style_text_font(name, HOME_SM_FONT, 0);
            lv_obj_set_style_text_color(name, lv_color_hex(0xE6F7FF), 0);
            lv_label_set_text(name, t.name);
            lv_obj_set_width(name, 80);
            lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_clear_flag(name, LV_OBJ_FLAG_CLICKABLE);
        }

        s_btns[slot]  = btn;
        s_names[slot] = name;
        placeSlot(slot);
    }

    // ------------------------------------------------------------------------
    // 3. CHỮ CHẠY 2 DÒNG CUỐI MÀN
    // ------------------------------------------------------------------------
    TerminalCfg tc;
    tc.x = 6; tc.y = 213; tc.w = 308; tc.h = 26;
    tc.font  = HOME_SM_FONT;
    tc.color = 0x9BE7FF;
    tc.style = termStyleOneLine(HOME_TERM_COLS);
    tc.style.maxLines  = HOME_TERM_LINES;
    tc.style.stepChars = 2;
    tc.style.stepMs    = 30;
    s_term.build(screen_obj, tc);
    s_term.setSource(HOME_TERM);

    last_sec = -1;
    tick();
}

static const char *ordSuffix(int d) {
    if (d >= 11 && d <= 13) return "th";
    switch (d % 10) { case 1: return "st"; case 2: return "nd"; case 3: return "rd"; default: return "th"; }
}

void HomeScreen::tick() {
    if (!screen_obj) return;

    s_term.tick(millis());

    struct tm ti;
    bool synced = TimeManager::getTimeStruct(&ti);
    int curSec = synced ? ti.tm_sec : (int)((millis() / 1000) % 60);
    if (curSec == last_sec) return;
    last_sec = curSec;

    if (synced) {
        if (clock_lbl) {
            int h12 = ti.tm_hour % 12;
            if (h12 == 0) h12 = 12;
            lv_label_set_text_fmt(clock_lbl, "%02d:%02d:%02d %s", h12, ti.tm_min, ti.tm_sec, ti.tm_hour < 12 ? "AM" : "PM");
        }
        if (date_lbl) {
            static const char *wday[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
            static const char *mon[]  = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
            lv_label_set_text_fmt(date_lbl, "%s, %s %d%s %d",
                                  wday[ti.tm_wday % 7], mon[ti.tm_mon % 12], ti.tm_mday, ordSuffix(ti.tm_mday), ti.tm_year + 1900);
        }
    }
    if (meta_lbl) {
        unsigned kb  = (unsigned)(ESP.getFreeHeap() / 1024);
        unsigned big = (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024);
        lv_label_set_text_fmt(meta_lbl, "RAM %uK|%uK", kb, big);
    }
}