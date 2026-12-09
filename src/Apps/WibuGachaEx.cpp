#include "WibuGachaEx.h"
#include "FgPlatform.h"
#include "FgStorage.h"
#include <esp_system.h>     // esp_random
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "AmadeusMoods.h"
#include "MoodEvents.h"

static const uint16_t RATE_BP[WIBU_RARITY_COUNT] = WIBU_RATE_BP;
static const uint16_t CNT_MAX = 9999;

struct InvRec  { uint16_t id; uint16_t n; };
struct PoolRec { uint16_t id; uint16_t n; };

WibuGachaEx &WibuGachaEx::getInstance() {
    static WibuGachaEx inst;
    return inst;
}

std::atomic<int32_t> WibuGachaEx::pendingTok{0};
static uint32_t rnd() { return esp_random(); }

// ---------------------------------------------------------------- lưu / nạp
void WibuGachaEx::refillRarity(int r) {
    for (int i = 0; i < WIBU_LAW_COUNT; i++)
        if (WIBU_LAWS[i].rarity == r) pool[i] = (uint8_t)WIBU_POOL_COPIES(r);
}

void WibuGachaEx::refillAll() {
    for (int r = 0; r < WIBU_RARITY_COUNT; r++) refillRarity(r);
}

void WibuGachaEx::load() {
    if (loaded) return;
    loaded = true;
    tok = WIBU_TOKENS_START;
    dayClaimed = 0;
    moodDay = 0;
    moodGain = 0;
    moodScale = 100;
    moodCap = WIBU_MOOD_DAILY_CAP;
    memset(cnt, 0, sizeof(cnt));
    refillAll();

    Storage p;
    if (!p.begin("wibu", true)) return;
    if (p.isKey("tok")) tok = p.getInt("tok", WIBU_TOKENS_START);
    dayClaimed = p.getUInt("day", 0);
    moodDay = p.getUInt("mday", 0);
    moodGain = p.getInt("mgain", 0);
    moodScale = p.getInt("mscale", 100);
    moodCap = p.getInt("mcap", WIBU_MOOD_DAILY_CAP);

    InvRec  *inv = (InvRec *)malloc(sizeof(InvRec) * WIBU_LAW_COUNT);
    PoolRec *pl  = (PoolRec *)malloc(sizeof(PoolRec) * WIBU_LAW_COUNT);
    if (inv) {
        size_t got = p.getBytes("inv", inv, sizeof(InvRec) * WIBU_LAW_COUNT) / sizeof(InvRec);
        for (size_t k = 0; k < got; k++) {
            int i = wibuLawIndexById(inv[k].id);   // theo ID: thẻ bị xóa khỏi JSON thì bỏ, thẻ mới thì bắt đầu từ 0
            if (i >= 0) cnt[i] = inv[k].n > CNT_MAX ? CNT_MAX : inv[k].n;
        }
    }
    if (pl) {
        size_t got = p.getBytes("pool", pl, sizeof(PoolRec) * WIBU_LAW_COUNT) / sizeof(PoolRec);
        for (size_t k = 0; k < got; k++) {
            int i = wibuLawIndexById(pl[k].id);
            if (i < 0) continue;
            uint16_t mx = (uint16_t)WIBU_POOL_COPIES(WIBU_LAWS[i].rarity);
            pool[i] = (uint8_t)(pl[k].n > mx ? mx : pl[k].n);
        }
    }
    free(inv);
    free(pl);
    p.end();
}

void WibuGachaEx::save() {
    Storage p;
    if (!p.begin("wibu", false)) return;
    p.putInt("tok", tok);
    p.putUInt("day", dayClaimed);
    p.putUInt("mday", moodDay);
    p.putInt("mgain", moodGain);
    p.putInt("mscale", moodScale);
    p.putInt("mcap", moodCap);
    InvRec  *inv = (InvRec *)malloc(sizeof(InvRec) * WIBU_LAW_COUNT);
    PoolRec *pl  = (PoolRec *)malloc(sizeof(PoolRec) * WIBU_LAW_COUNT);
    if (inv && pl) {
        size_t ni = 0;
        for (int i = 0; i < WIBU_LAW_COUNT; i++) {
            if (cnt[i]) inv[ni++] = { WIBU_LAWS[i].id, cnt[i] };
            pl[i] = { WIBU_LAWS[i].id, pool[i] };
        }
        p.putBytes("inv", inv, sizeof(InvRec) * ni);
        p.putBytes("pool", pl, sizeof(PoolRec) * WIBU_LAW_COUNT);
    }
    free(inv);
    free(pl);
    p.end();
}

void WibuGachaEx::resetAll() {
    Storage p;
    if (p.begin("wibu", false)) { p.clear(); p.end(); }
    loaded = false;
    load();
}

// ---------------------------------------------------------------- tokens
void WibuGachaEx::postTokens(int32_t delta) { pendingTok.fetch_add(delta); }
bool WibuGachaEx::hasPendingTokens() { return pendingTok.load() != 0; }

void WibuGachaEx::drainPending() {
    int32_t d = pendingTok.exchange(0);
    if (d == 0) return;
    int64_t v = (int64_t)tok + d;
    tok = v < 0 ? 0 : (v > 2000000000LL ? 2000000000 : (int32_t)v);
    save();
}

int32_t WibuGachaEx::tokens() { load(); drainPending(); return tok; }

void WibuGachaEx::addTokens(int32_t delta) {
    load();
    drainPending();
    int64_t v = (int64_t)tok + delta;
    if (v < 0) v = 0;
    if (v > 2000000000LL) v = 2000000000LL;
    tok = (int32_t)v;
    save();
}

bool WibuGachaEx::canPull(int n) {
    load();
    drainPending();
    return n > 0 && (int64_t)tok >= (int64_t)n * WIBU_PULL_COST;
}

// ---------------------------------------------------------------- mood
int WibuGachaEx::moodExitDelta(int mood) {
    switch (mood) {
        case AI_MOOD_ANGRY: return WIBU_MOOD_EXIT_ANGRY;
        case AI_MOOD_SAD:   return WIBU_MOOD_EXIT_SAD;
        case AI_MOOD_HAPPY: return WIBU_MOOD_EXIT_HAPPY;
        default:            return 0;
    }
}

int WibuGachaEx::moodChangeDelta(int from, int to) {
    if (from == to) return 0;
    if (from == AI_MOOD_ANGRY) return WIBU_MOOD_MAKEUP;                                    // làm hòa
    if (from == AI_MOOD_SAD && (to == AI_MOOD_HAPPY || to == AI_MOOD_SHY)) return WIBU_MOOD_CHEER;   // dỗ được
    if (to == AI_MOOD_HAPPY) return WIBU_MOOD_HAPPY_GAIN;
    return 0;
}

void WibuGachaEx::applyMood(int delta) {
    if (delta == 0) return;
    load();
    drainPending();
    if (delta > 0) {
        uint32_t d = today();
        if (d == 0) return;                                  // chưa có giờ: không thưởng (tránh lách trần theo ngày)
        if (moodDay != d) { moodDay = d; moodGain = 0; }
        delta = (int)(((int64_t)delta * moodScale + 50) / 100);   // hệ số thưởng do Okabe chỉnh
        if (delta <= 0) return;
        int32_t room = moodCap - moodGain;
        if (room <= 0) return;
        if (delta > room) delta = room;
        moodGain += delta;
    }
    int64_t v = (int64_t)tok + delta;
    tok = v < 0 ? 0 : (v > 2000000000LL ? 2000000000 : (int32_t)v);
    save();
}

int WibuGachaEx::moodScalePct() { load(); return moodScale; }
int WibuGachaEx::moodDailyCap() { load(); return moodCap; }
void WibuGachaEx::setMoodConfig(int scalePct, int dailyCap) {
    load();
    moodScale = scalePct < 0 ? 0 : (scalePct > 300 ? 300 : scalePct);
    moodCap   = dailyCap < 0 ? 0 : (dailyCap > 1000 ? 1000 : dailyCap);
    save();
}

// ---------------------------------------------------------------- Okabe: NVS
void WibuGachaEx::nvsView(NvsView *v) {
    if (!v) return;
    load(); drainPending();
    v->tok = tok; v->dayClaimed = dayClaimed; v->today = today(); v->moodDay = moodDay;
    v->moodGain = moodGain; v->moodScale = moodScale; v->moodCap = moodCap;
    v->kinds = 0; v->total = 0;
    for (int i = 0; i < WIBU_LAW_COUNT; i++) if (cnt[i]) { v->kinds++; v->total += cnt[i]; }
}

void WibuGachaEx::nvsEdit(int32_t newTokens, bool clearDaily, bool clearMoodToday) {
    load(); drainPending();
    if (newTokens >= 0) tok = newTokens > 2000000000 ? 2000000000 : newTokens;
    if (clearDaily) dayClaimed = 0;                 // vào Summon lần tới nhận lại quà ngày
    if (clearMoodToday) { moodDay = 0; moodGain = 0; }
    save();
}

// ---------------------------------------------------------------- Daru
static const uint8_t DARU_REWARD[WIBU_RARITY_COUNT] = WIBU_DARU_REWARD;

int WibuGachaEx::daruRewardFor(int idx) {
    return (idx >= 0 && idx < WIBU_LAW_COUNT) ? DARU_REWARD[WIBU_LAWS[idx].rarity] : WIBU_REWARD_NONE;
}

int WibuGachaEx::pickDaruWant() {
    int n = 0;
    for (int i = 0; i < WIBU_LAW_COUNT; i++) if (daruRewardFor(i)) n++;
    if (n == 0) return -1;
    int pick = (int)(rnd() % (uint32_t)n);
    for (int i = 0; i < WIBU_LAW_COUNT; i++)
        if (daruRewardFor(i) && pick-- == 0) return i;
    return -1;
}

int WibuGachaEx::daruTrade(int idx) {
    load();
    int r = daruRewardFor(idx);
    if (r == WIBU_REWARD_NONE || cnt[idx] == 0) return WIBU_REWARD_NONE;
    cnt[idx]--;
    save();
    return r;
}

void WibuGachaEx::registerHooks() {
    MoodEvents::onExit([](int mood) { getInstance().applyMood(moodExitDelta(mood)); });
    MoodEvents::onChange([](int from, int to) { getInstance().applyMood(moodChangeDelta(from, to)); });
}

// ---------------------------------------------------------------- ngày / rate-up
uint32_t WibuGachaEx::today() {
    time_t t = time(nullptr);
    if (t < 1700000000) return 0;   // chưa đồng bộ giờ
    return (uint32_t)((t + WIBU_TZ_OFFSET_SEC) / 86400);
}

int WibuGachaEx::rateUpIdx() {
    int n = 0;
    for (int i = 0; i < WIBU_LAW_COUNT; i++) if (WIBU_LAWS[i].rarity == WIBU_RARITY_UR) n++;
    if (n == 0) return -1;
    uint32_t h = (today() * 2654435761u) >> 8;   // trộn số ngày để các ngày liền nhau không ra thẻ liền kề
    int pick = (int)(h % (uint32_t)n);
    for (int i = 0; i < WIBU_LAW_COUNT; i++) {
        if (WIBU_LAWS[i].rarity != WIBU_RARITY_UR) continue;
        if (pick-- == 0) return i;
    }
    return -1;
}

// ---------------------------------------------------------------- chọn thẻ
int WibuGachaEx::pickRarity() {
    uint32_t w[WIBU_RARITY_COUNT], total = 0;
    for (int r = 0; r < WIBU_RARITY_COUNT; r++) { w[r] = wibuRarityCardCount(r) ? RATE_BP[r] : 0; total += w[r]; }
    if (total == 0) return 0;
    uint32_t roll = rnd() % total;
    for (int r = 0; r < WIBU_RARITY_COUNT; r++) {
        if (roll < w[r]) return r;
        roll -= w[r];
    }
    return 0;
}

// usePool=true: theo kho (rút); false: đều nhau (kết quả ghép)
int WibuGachaEx::pickCard(int rarity, bool usePool) {
    int up = (rarity == WIBU_RARITY_UR) ? rateUpIdx() : -1;
    int others = 0;
    for (int i = 0; i < WIBU_LAW_COUNT; i++) if (WIBU_LAWS[i].rarity == rarity && i != up) others++;

    // UR: phần lớn lượt rơi vào thẻ rate-up
    if (up >= 0 && (others == 0 || (rnd() % 10000) < WIBU_UR_RATEUP_BP)) return up;

    for (int attempt = 0; attempt < 2; attempt++) {
        uint32_t total = 0;
        for (int i = 0; i < WIBU_LAW_COUNT; i++) {
            if (WIBU_LAWS[i].rarity != rarity || i == up) continue;
            total += usePool ? pool[i] : 1;
        }
        if (total == 0) {
            if (usePool && attempt == 0) { refillRarity(rarity); continue; }   // kho độ hiếm này cạn: làm đầy lại
            break;
        }
        uint32_t roll = rnd() % total;
        for (int i = 0; i < WIBU_LAW_COUNT; i++) {
            if (WIBU_LAWS[i].rarity != rarity || i == up) continue;
            uint32_t wgt = usePool ? pool[i] : 1;
            if (roll < wgt) return i;
            roll -= wgt;
        }
    }
    return up >= 0 ? up : 0;
}

void WibuGachaEx::addCard(int idx, WibuPull *out) {
    bool isNew = (cnt[idx] == 0);
    if (cnt[idx] < CNT_MAX) cnt[idx]++;
    if (out) { out->idx = (int16_t)idx; out->rarity = WIBU_LAWS[idx].rarity; out->isNew = isNew; }
}

int WibuGachaEx::drawOne() {
    int r = pickRarity();
    int idx = pickCard(r, true);
    if (pool[idx] > 0) pool[idx]--;
    if (r == WIBU_RARITY_UR) refillAll();   // rút ra UR: làm đầy lại mọi kho
    return idx;
}

// ---------------------------------------------------------------- API
int WibuGachaEx::pull(int n, WibuPull *out) {
    load();
    drainPending();
    if (!out || n <= 0 || !canPull(n)) return 0;
    tok -= n * WIBU_PULL_COST;
    for (int k = 0; k < n; k++) addCard(drawOne(), &out[k]);
    save();
    return n;
}

bool WibuGachaEx::dailyReady() {
    load();
    uint32_t d = today();
    return d != 0 && dayClaimed != d;
}

bool WibuGachaEx::claimDaily(WibuPull *card, int32_t *tokensGiven) {
    if (!dailyReady()) return false;
    dayClaimed = today();
    int64_t v = (int64_t)tok + WIBU_DAILY_TOKENS;
    tok = v > 2000000000LL ? 2000000000 : (int32_t)v;
    addCard(drawOne(), card);
    if (tokensGiven) *tokensGiven = WIBU_DAILY_TOKENS;
    save();
    return true;
}

uint16_t WibuGachaEx::count(int idx) {
    load();
    return (idx >= 0 && idx < WIBU_LAW_COUNT) ? cnt[idx] : 0;
}

int WibuGachaEx::rarityTotal(int rarity) {
    load();
    int n = 0;
    for (int i = 0; i < WIBU_LAW_COUNT; i++) if (WIBU_LAWS[i].rarity == rarity) n += cnt[i];
    return n;
}

int WibuGachaEx::ownedKinds() {
    load();
    int n = 0;
    for (int i = 0; i < WIBU_LAW_COUNT; i++) if (cnt[i]) n++;
    return n;
}

int WibuGachaEx::listOwned(int16_t *out, int max) {
    load();
    int n = 0;
    for (int r = 0; r < WIBU_RARITY_COUNT; r++)
        for (int i = 0; i < WIBU_LAW_COUNT && n < max; i++)
            if (WIBU_LAWS[i].rarity == r && cnt[i]) out[n++] = (int16_t)i;
    return n;
}

bool WibuGachaEx::canMerge(int idx) {
    load();
    return idx >= 0 && idx < WIBU_LAW_COUNT && WIBU_LAWS[idx].rarity < WIBU_RARITY_UR &&
           cnt[idx] >= WIBU_MERGE_NEED && wibuRarityCardCount(WIBU_LAWS[idx].rarity + 1) > 0;
}

int WibuGachaEx::mergeAll(int idx, WibuPull *out, int maxOut) {
    int n = 0;
    while (out && n < maxOut && merge(idx, &out[n])) n++;
    return n;
}

bool WibuGachaEx::merge(int idx, WibuPull *out) {
    if (!out || !canMerge(idx)) return false;
    cnt[idx] -= WIBU_MERGE_NEED;
    addCard(pickCard(WIBU_LAWS[idx].rarity + 1, false), out);
    save();
    return true;
}
