#pragma once
// ============================================================================
// Persona.h - các VAI của AI (prompt + avatar + giọng). Danh sách nằm ở secrets.h (AMADEUS_PERSONA_LIST, xem secrets.h.example).
//   Nói "kết nối với <tên>" -> AI gọi tool set_persona -> Persona::apply(): lưu vai vào NVS ("aicfg"/"persona"), thay system prompt (và giọng nếu
//   vai có khai báo) trong setup đã lưu, AIConfig tăng version nên AICore tự nối lại phiên Gemini Live; AmadeusScreen đổi avatar theo Persona::avatar().
// Chỉ số vai = thứ tự dòng X trong AMADEUS_PERSONA_LIST (vai 0 là mặc định). Chỉ số avatar = AmadeusAvatarId (AmadeusFrames.h).
// ============================================================================
#include "FgPlatform.h"
#include "FgStorage.h"
#include <string.h>
#include <secrets.h>   // AMADEUS_PERSONA_LIST, AMADEUS_PROMPT_COMMON, AMADEUS_PROMPT_<VAI>, AMADEUS_MODEL
#include "AIConfig.h"

#ifndef AMADEUS_PERSONA_LIST       // secrets.h cũ chưa có danh sách vai: dùng bộ mặc định
#define AMADEUS_PERSONA_LIST(X) \
    X("kurisu",  0, "Kurisu",  "", "You are Kurisu Makise (Amadeus) from Steins;Gate, a brilliant neuroscientist. Call set_expression first in every reply, then answer once.") \
    X("frieren", 1, "Frieren", "", "You are Frieren, the calm, dry, thousand-year-old elf mage. Call set_expression first in every reply, then answer once.")
#endif

struct PersonaDef {
    const char *id;       // tên gọi chữ thường (enum của tool set_persona)
    uint8_t avatar;       // AmadeusAvatarId
    const char *label;    // tên hiển thị
    const char *voice;    // giọng Gemini, "" = giữ nguyên giọng hiện có
    const char *prompt;   // system prompt đầy đủ
};

#define PERSONA_NVS_NS  "aicfg"
#define PERSONA_NVS_KEY "persona"

namespace Persona {

static const PersonaDef kList[] = {
#define X(id, av, label, voice, prompt) { id, (uint8_t)(av), label, voice, prompt },
    AMADEUS_PERSONA_LIST(X)
#undef X
};
static inline int count() { return (int)(sizeof(kList) / sizeof(kList[0])); }

// Vai theo tên (không phân biệt hoa thường, bỏ qua khoảng trắng đầu/cuối); -1 nếu không có
static inline int indexOf(const char *name) {
    if (!name) return -1;
    while (*name == ' ') name++;
    for (int i = 0; i < count(); i++)
        if (strncasecmp(name, kList[i].id, strlen(kList[i].id)) == 0 && (name[strlen(kList[i].id)] == 0 || name[strlen(kList[i].id)] == ' ')) return i;
    return -1;
}

// Vai đang dùng (đọc NVS; chưa lưu hoặc chỉ số hỏng -> 0). Lưu đệm trong RAM, apply() cập nhật.
static inline int &cache() { static int c = -2; return c; }   // hàm inline: một bản dùng chung mọi file .cpp
static inline int current() {
    int &s_cur = cache();
    if (s_cur == -2) {
        s_cur = 0;
        Storage p;
        if (p.begin(PERSONA_NVS_NS, true)) {
            int v = (int)p.getUShort(PERSONA_NVS_KEY, 0);
            if (v >= 0 && v < count()) s_cur = v;
            p.end();
        }
    }
    return s_cur;
}
static inline const PersonaDef &def() { return kList[current()]; }
static inline uint8_t avatar() { return def().avatar; }

static inline bool save(int idx) {
    if (idx < 0 || idx >= count()) return false;
    Storage p;
    if (!p.begin(PERSONA_NVS_NS, false)) return false;
    bool ok = p.putUShort(PERSONA_NVS_KEY, (uint16_t)idx) > 0;
    p.end();
    if (ok) cache() = idx;
    return ok;
}

// Đổi vai: lưu NVS + thay prompt/giọng trong setup đã lưu (AIConfig tăng version -> AICore nối lại). true nếu đã đổi.
static inline bool apply(int idx) {
    if (idx < 0 || idx >= count()) return false;
    if (idx == current()) return false;
    AIConfig &cfg = AIConfig::get();
    AIConfig::SetupFields f;
    String frame = cfg.setupFrame(), out;
    if (!AIConfig::parseSetupFields(frame, f)) return false;
    f.systemPrompt = kList[idx].prompt;
    if (kList[idx].voice && kList[idx].voice[0]) f.voice = kList[idx].voice;
    if (!AIConfig::patchSetupFields(frame, f, out)) return false;
    String err;
    if (!cfg.setSetupText(out, true, &err)) { Serial.printf("[Persona] setup loi: %s\n", err.c_str()); return false; }
    save(idx);
    Serial.printf("[Persona] vai -> %s\n", kList[idx].id);
    return true;
}

}  // namespace Persona
