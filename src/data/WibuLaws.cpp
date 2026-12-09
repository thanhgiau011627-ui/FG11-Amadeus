#include "WibuLaws.h"
#include <string.h>
#include <stdio.h>

static const uint8_t  W_FX_RAYW[WIBU_RARITY_COUNT]   = WIBU_FX_RAY_WIDTH;
static const uint8_t  W_FX_FLASH[WIBU_RARITY_COUNT]  = WIBU_FX_FLASH_PEAK;
static const uint16_t W_FX_BURST[WIBU_RARITY_COUNT]  = WIBU_FX_BURST_MS;
static const char    *W_NAME[WIBU_RARITY_COUNT]      = WIBU_RARITY_NAMES;
static const uint32_t W_MAIN[WIBU_RARITY_COUNT]      = WIBU_RARITY_MAIN;
static const uint32_t W_CORE[WIBU_RARITY_COUNT]      = WIBU_RARITY_CORE;

int wibuLawIndexById(uint16_t id) {
    for (int i = 0; i < WIBU_LAW_COUNT; i++) if (WIBU_LAWS[i].id == id) return i;
    return -1;
}

int wibuRarityCardCount(int rarity) {
    int n = 0;
    for (int i = 0; i < WIBU_LAW_COUNT; i++) if (WIBU_LAWS[i].rarity == rarity) n++;
    return n;
}

static int clampR(int r) { return r < 0 ? 0 : (r >= WIBU_RARITY_COUNT ? WIBU_RARITY_COUNT - 1 : r); }
const char *wibuRarityName(int r) { return W_NAME[clampR(r)]; }
uint32_t    wibuRarityMain(int r) { return W_MAIN[clampR(r)]; }
uint32_t    wibuRarityCore(int r) { return W_CORE[clampR(r)]; }
uint16_t    wibuFxBurstMs(int r)  { return W_FX_BURST[clampR(r)]; }
uint8_t     wibuFxFlashPeak(int r){ return W_FX_FLASH[clampR(r)]; }
uint8_t     wibuFxRayWidth(int r) { return W_FX_RAYW[clampR(r)]; }

size_t wibuPartShort(int part, char *out, size_t outSize) {
    if (!out || outSize == 0) return 0;
    out[0] = 0;
    if (part < 0 || part >= WIBU_PART_COUNT) return 0;
    const char *p = WIBU_PARTS[part];
    const char *colon = strchr(p, ':');
    size_t n = colon ? (size_t)(colon - p) : strlen(p);
    if (n >= outSize) n = outSize - 1;
    memcpy(out, p, n);
    out[n] = 0;
    return n;
}

size_t wibuLawExpand(const char *tpl, int i, char *out, size_t outSize) {
    if (!out || outSize == 0) return 0;
    out[0] = 0;
    if (!tpl || i < 0 || i >= WIBU_LAW_COUNT) return 0;
    const WibuLaw &L = WIBU_LAWS[i];
    size_t n = 0;
    auto put = [&](const char *s) { while (*s && n + 1 < outSize) out[n++] = *s++; };
    char num[12];
    for (const char *p = tpl; *p; ) {
        if (*p == '{') {
            const char *e = strchr(p, '}');
            if (e) {
                size_t kl = (size_t)(e - p - 1);
                auto is = [&](const char *k) { return strlen(k) == kl && strncmp(p + 1, k, kl) == 0; };
                const char *val = nullptr;
                if (is("rarity")) val = wibuRarityName(L.rarity);
                else if (is("part")) val = WIBU_PARTS[L.part];
                else if (is("topic")) val = L.topic;
                else if (is("rule")) val = L.rule;
                else if (is("title")) val = WIBU_TITLE;
                else if (is("editor")) val = WIBU_EDITOR;
                else if (is("id")) { snprintf(num, sizeof(num), "%u", (unsigned)L.id); val = num; }
                if (val) { put(val); p = e + 1; continue; }   // trường lạ: giữ nguyên chữ
            }
        }
        if (n + 1 < outSize) out[n++] = *p;
        p++;
    }
    // Bị cắt giữa một ký tự UTF-8 nhiều byte thì bỏ nửa ký tự đó
    if (n > 0 && (outSize - 1 == n)) {
        size_t k = n;
        while (k > 0 && ((uint8_t)out[k - 1] & 0xC0) == 0x80) k--;
        if (k > 0) {
            uint8_t lead = (uint8_t)out[k - 1];
            size_t need = (lead >= 0xF0) ? 4 : (lead >= 0xE0) ? 3 : (lead >= 0xC0) ? 2 : 1;
            if (n - (k - 1) < need) n = k - 1;
        }
    }
    out[n] = 0;
    return n;
}

size_t wibuLawPrompt(int i, char *out, size_t outSize) { return wibuLawExpand(WIBU_LAW_PROMPT, i, out, outSize); }
