#pragma once
// ============================================================================
// TaskConfig.h - Bảng core / ưu tiên / stack của MỌI task FreeRTOS trong dự án. Chỉ chỉnh ở đây (không đặt macro TASK_* nơi khác).
//
// Task thường trực:
//   Core 1 : UI_Task (LVGL + UIManager + Wifi, nhịp 10 ms)
//   Core 0 : AI_WS_Task (WebSocket 5 ms; AI + mic AIChat/Amadeus 20 ms), SpkFeed (nạp DMA loa)
// Task theo nhu cầu (tạo khi cần, tự hủy khi xong):
//   Core 0 : MxPlayer (giải mã MP3/WAV/AVI), SmartHome (MQTT), TvCtrl (lệnh TV), YtBoot (nạp kho ID YouTube lúc khởi động)
//
// Lưu ý ưu tiên trên core 0: SpkFeed (5) và MxPlayer (3 nếu chỉnh) cao hơn AI_WS_Task (2) => khi đang giải mã MP3, WebSocket có thể bị trễ.
// Nếu thấy giật/đứt kết nối lúc vừa nghe nhạc vừa nói chuyện: hạ TASK_MXPLAYER_PRIO xuống 2 hoặc nâng TASK_AIWS_PRIO lên 3.
// Nếu LVGL/cảm ứng bị trễ khi phát nhạc: kiểm tra không có task nặng nào ở core 1 (TASK_UI_CORE).
// Các task nền theo nhu cầu (SmartHome, TvCtrl, YtBoot) để ưu tiên 1, thấp hơn AI_WS_Task, để không làm trễ audio.
// Stack của MxPlayer tính động (MP3 18 KB, wav/avi 8 KB) nên để trong MxPlayer.cpp.
// ============================================================================

// ---- Task thường trực -------------------------------------------------------------------------------------------------

// UI_Task: lv_timer_handler + UIManager::tick + WifiManager::update
#define TASK_UI_CORE        1
#define TASK_UI_PRIO        3
#define TASK_UI_STACK       4096

// AI_WS_Task: AICore::pollWebSocket + AIChatManager update/pollMicrophone + AmadeusManager::micStep + Serial
#define TASK_AIWS_CORE      0
#define TASK_AIWS_PRIO      2
#define TASK_AIWS_STACK     6144

// SpkFeed: nạp DMA cho DAC loa (AudioDevice.cpp)
#define TASK_SPKFEED_CORE   0
#define TASK_SPKFEED_PRIO   5
#define TASK_SPKFEED_STACK  2048

// ---- Task theo nhu cầu ------------------------------------------------------------------------------------------------

// MxPlayer: phát MP3/WAV/AVI (MxPlayer.cpp). Stack do MxPlayer tự tính.
#define TASK_MXPLAYER_CORE  0
#define TASK_MXPLAYER_PRIO  2

// SmartHome: MQTT điều khiển relay, tự hủy sau SH_IDLE_MS không dùng (SmartHomeEx.cpp)
#define TASK_SMARTHOME_CORE   0
#define TASK_SMARTHOME_PRIO   1
#define TASK_SMARTHOME_STACK  4096

// TvCtrl: một lệnh TV (SSDP, DIAL, Wake-on-LAN); có thể kéo theo một lần TLS của YouTubeEx nên stack lớn (TvCtrlerEx.cpp)
#define TASK_TVCTRL_CORE    0
#define TASK_TVCTRL_PRIO    1
#define TASK_TVCTRL_STACK   8192

// YtBoot: kiểm tra/nạp kho videoId YouTube một lần sau khi có WiFi (YouTubeEx.cpp); một lần TLS nên stack lớn
#define TASK_YTBOOT_CORE    0
#define TASK_YTBOOT_PRIO    1
#define TASK_YTBOOT_STACK   8192
