#pragma once
// ============================================================================
// AITools.h - TOÀN BỘ dữ liệu "AI điều khiển thiết bị" nằm ở đây:
//   1) Biểu cảm  (set_expression)  -> AMADEUS_MOOD_LIST (AmadeusMoods.h)
//   2) Chuyển màn (open_screen)    -> AMADEUS_SCREEN_LIST
//   3) Điều khiển TV LG qua DIAL (tv_control) -> TV_ACTION_LIST trong Apps/TvCtrlerEx.h
//   4) Khai báo tool gửi cho Gemini -> AMADEUS_TOOLS_JSON
// Prompt (theo vai) / model vẫn ở secrets.h.
//
// THÊM MỘT MÀN CHO AMADEUS MỞ (chỉ 2 chỗ):
//   a) AMADEUS_SCREEN_LIST bên dưới: thêm 1 dòng  X("ten_model_dung", TEN_TRONG_AppScreenType)  (nhớ dấu \ cuối dòng, trừ dòng cuối cùng)
//   b) secrets.h: nhắc trong AMADEUS_PROMPT_COMMON khi nào dùng (tùy chọn nhưng nên có)
//   Rồi nạp firmware và gõ  cfg reset  (setup đã lưu NVS sẽ ghi đè mặc định).
//   Enum của tool, AICore và AmadeusScreen tự đọc danh sách này, không phải sửa code.
//
// THÊM MỘT BIỂU CẢM: xem AmadeusMoods.h (1 dòng; nhớ nhắc trong prompt khi nào dùng).
//
// THÊM MỘT TOOL MỚI HẲN: thêm một object vào AMADEUS_TOOLS_JSON + một nhánh strcmp(name, ...) trong
//   handleLiveMessage() của AICore.cpp (và nhớ thêm tên đối số mới vào filter ở đầu hàm đó).
// ============================================================================
#include "FgPlatform.h"
#include <ArduinoJson.h>
#include <string.h>
#include "AmadeusMoods.h"      // AMADEUS_MOOD_LIST, AI_MOOD_*
#include "TvCtrlerEx.h"   // TV_ACTION_LIST (hành động của tool tv_control)
#include "Persona.h"       // danh sách vai (enum của tool set_persona)

// ---- 1) Biểu cảm: danh sách ở AmadeusMoods.h (AMADEUS_MOOD_LIST + chỉ số AI_MOOD_*) ----

// ---- 2) Màn hình AI được phép mở: X("tên model dùng", TÊN_TRONG_AppScreenType) ----
#define AMADEUS_SCREEN_LIST(X) \
  X("volume",      VOLUME) \
  X("steins_gate", STEINS_GATE) \
  X("lab_members", LAB_MEMBERS) \
  X("amadeus",     AMADEUS)

// ---- 3) Khai báo tool (functionDeclarations). Enum của "mood" và "screen" KHÔNG viết ở đây: tự điền từ hai danh sách trên ----
// Dùng static const char (không dùng #define: raw string trong macro nhiều dòng dễ lỗi). Không dùng thì compiler bỏ, không tốn flash.
__attribute__((unused)) static const char AMADEUS_TOOLS_JSON[] = R"JSON([
  {
    "name": "set_expression",
    "description": "Change the facial expression shown on the screen.",
    "parameters": {
      "type": "OBJECT",
      "properties": { "mood": { "type": "STRING" } },
      "required": ["mood"]
    }
  },
  {
    "name": "open_screen",
    "description": "Switch the device to another screen. Call only when the user clearly asks to open it. Choose the screen whose name best matches the request.",
    "parameters": {
      "type": "OBJECT",
      "properties": { "screen": { "type": "STRING" } },
      "required": ["screen"]
    }
  },
  {
    "name": "give_tokens",
    "description": "Give the user a small gift of gacha tokens for the summoning game. Call only when you genuinely want to reward or comfort me, or I sweetly asks. Maximum 50 per call, and only once per reply.",
    "parameters": {
      "type": "OBJECT",
      "properties": { "amount": { "type": "INTEGER" } },
      "required": ["amount"]
    }
  },
  {
    "name": "tv_control",
    "description": "Control the living-room TV on the same WiFi. Call only when the user clearly asks to turn the TV on, open YouTube (it starts playing a recommended video), or close YouTube. Volume and turning off are NOT supported.",
    "parameters": {
      "type": "OBJECT",
      "properties": { "action": { "type": "STRING" } },
      "required": ["action"]
    }
  },
  {
    "name": "set_persona",
    "description": "Switch to another character (voice, personality and avatar). Call only when the user says to connect to that character, e.g. connect to Frieren.",
    "parameters": {
      "type": "OBJECT",
      "properties": { "name": { "type": "STRING" } },
      "required": ["name"]
    }
  }
])JSON";

// ============================================================================
// Phần dưới là cơ chế thuần (không trạng thái), thường không cần sửa.
// Trạng thái kết quả AI (biểu cảm, yêu cầu chuyển màn, phụ đề...) KHÔNG nằm ở đây: lấy qua AmadeusManager / AICore.
// ============================================================================

// Thời gian giữ biểu cảm do AI chọn trước khi tự về "calm" (ms). AmadeusManager::expression() áp dụng.
#define AI_MOOD_HOLD    false
#define AI_MOOD_HOLD_MS 20000

// Tên biểu cảm -> chỉ số (0 nếu lạ)
static inline int aiMoodIndex(const char *name) {
  int idx = 0, found = 0;
#define X(n, a, t, c) { if (!found && strcmp(name, n) == 0) found = idx + 1; idx++; }
  AMADEUS_MOOD_LIST(X)
#undef X
  return found ? found - 1 : 0;
}

// Tên màn -> số thứ tự từ 1 (0 nếu không có trong danh sách)
static inline int aiScreenReqFromName(const char *name) {
  int idx = 0, req = 0;
#define X(n, e) { if (!req && strcmp(name, n) == 0) req = idx + 1; idx++; }
  AMADEUS_SCREEN_LIST(X)
#undef X
  return req;
}

// Điền enum cho "mood" và "screen" vào mảng functionDeclarations đã parse
static inline void aiToolsFillEnums(JsonArray decls) {
  for (JsonObject f : decls) {
    const char *name = f["name"] | "";
    if (strcmp(name, "set_expression") == 0) {
      JsonObject p = f["parameters"]["properties"]["mood"];
      p.remove("enum");
      JsonArray en = p.createNestedArray("enum");
#define X(n, a, t, c) en.add(n);
      AMADEUS_MOOD_LIST(X)
#undef X
    } else if (strcmp(name, "set_persona") == 0) {
      JsonObject p = f["parameters"]["properties"]["name"];
      p.remove("enum");
      JsonArray en = p.createNestedArray("enum");
      for (int i = 0; i < Persona::count(); i++) en.add(Persona::kList[i].id);
    } else if (strcmp(name, "open_screen") == 0) {
      JsonObject p = f["parameters"]["properties"]["screen"];
      p.remove("enum");
      JsonArray en = p.createNestedArray("enum");
#define X(n, e) en.add(n);
      AMADEUS_SCREEN_LIST(X)
#undef X
    } else if (strcmp(name, "tv_control") == 0) {
      JsonObject p = f["parameters"]["properties"]["action"];
      p.remove("enum");
      JsonArray en = p.createNestedArray("enum");
#define X(n, e) en.add(n);
      TV_ACTION_LIST(X)
#undef X
    }
  }
}