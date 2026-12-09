// Storage cho bản mô phỏng PC (xem src/Platform/native/StorageNative.h)
// File lưu: mỗi dòng "namespace<TAB>khóa<TAB>kiểu<TAB>giá trị"; kiểu n = số (thập phân), s = chuỗi (hex), x = bytes (hex).
#include "FgStorage.h"
#include <map>
#include <vector>
#include <mutex>
#include <fstream>
#include <sstream>

namespace {
struct Entry { char type; std::string val; };
using Table = std::map<std::string, Entry>;          // khóa -> giá trị
std::map<std::string, Table> g_db;                   // namespace -> bảng
std::mutex g_mx;
bool g_loaded = false;

std::string filePath() {
    const char *p = getenv("FG11_NVS");
    return (p && *p) ? p : "fg11_nvs.txt";
}
std::string toHex(const std::string &s) {
    static const char *H = "0123456789abcdef";
    std::string o;
    for (unsigned char c : s) { o += H[c >> 4]; o += H[c & 15]; }
    return o;
}
std::string fromHex(const std::string &h) {
    std::string o;
    for (size_t i = 0; i + 1 < h.size(); i += 2) o += (char)strtol(h.substr(i, 2).c_str(), nullptr, 16);
    return o;
}
void loadLocked() {
    if (g_loaded) return;
    g_loaded = true;
    std::ifstream f(filePath());
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> t;
        std::stringstream ss(line);
        std::string part;
        while (std::getline(ss, part, '\t')) t.push_back(part);
        if (t.size() < 3) continue;
        std::string v = t.size() > 3 ? t[3] : "";
        g_db[t[0]][t[1]] = Entry{t[2][0], v};
    }
}
void saveLocked() {
    std::ofstream f(filePath(), std::ios::trunc);
    for (auto &n : g_db)
        for (auto &k : n.second)
            f << n.first << '\t' << k.first << '\t' << k.second.type << '\t' << k.second.val << '\n';
}
}  // namespace

bool Storage::begin(const char *name, bool readOnly) {
    if (!name || !*name) return false;
    std::lock_guard<std::mutex> l(g_mx);
    loadLocked();
    ns = name; ro = readOnly; open = true; dirty = false;
    g_db[ns];                                         // tạo namespace nếu chưa có (giống NVS)
    return true;
}

void Storage::end() {
    std::lock_guard<std::mutex> l(g_mx);
    if (open && dirty && !ro) saveLocked();
    open = false; dirty = false;
}

bool Storage::clear() {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open || ro) return false;
    g_db[ns].clear(); dirty = true;
    return true;
}
bool Storage::remove(const char *key) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open || ro) return false;
    bool had = g_db[ns].erase(key) > 0;
    if (had) dirty = true;
    return had;
}
bool Storage::isKey(const char *key) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open) return false;
    return g_db[ns].count(key) > 0;
}

// --- số ---
static size_t putNum(Storage *, bool open, bool ro, bool &dirty, const std::string &ns, const char *key, long long v, size_t sz) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open || ro) return 0;
    g_db[ns][key] = Entry{'n', std::to_string(v)};
    dirty = true;
    return sz;
}
static long long getNum(bool open, const std::string &ns, const char *key, long long def) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open) return def;
    auto &t = g_db[ns];
    auto it = t.find(key);
    if (it == t.end() || it->second.type != 'n') return def;
    return strtoll(it->second.val.c_str(), nullptr, 10);
}
size_t   Storage::putInt(const char *k, int32_t v)    { return putNum(this, open, ro, dirty, ns, k, v, 4); }
int32_t  Storage::getInt(const char *k, int32_t d)    { return (int32_t)getNum(open, ns, k, d); }
size_t   Storage::putUInt(const char *k, uint32_t v)  { return putNum(this, open, ro, dirty, ns, k, v, 4); }
uint32_t Storage::getUInt(const char *k, uint32_t d)  { return (uint32_t)getNum(open, ns, k, d); }
size_t   Storage::putUShort(const char *k, uint16_t v){ return putNum(this, open, ro, dirty, ns, k, v, 2); }
uint16_t Storage::getUShort(const char *k, uint16_t d){ return (uint16_t)getNum(open, ns, k, d); }
size_t   Storage::putBool(const char *k, bool v)      { return putNum(this, open, ro, dirty, ns, k, v ? 1 : 0, 1); }
bool     Storage::getBool(const char *k, bool d)      { return getNum(open, ns, k, d ? 1 : 0) != 0; }

// --- chuỗi / bytes ---
size_t Storage::putString(const char *key, const char *v) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open || ro) return 0;
    std::string s = v ? v : "";
    g_db[ns][key] = Entry{'s', toHex(s)};
    dirty = true;
    return s.size();
}
String Storage::getString(const char *key, const String &def) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open) return def;
    auto &t = g_db[ns];
    auto it = t.find(key);
    if (it == t.end() || it->second.type != 's') return def;
    return fromHex(it->second.val);
}
size_t Storage::putBytes(const char *key, const void *data, size_t len) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open || ro) return 0;
    g_db[ns][key] = Entry{'x', toHex(std::string((const char *)data, len))};
    dirty = true;
    return len;
}
size_t Storage::getBytes(const char *key, void *out, size_t maxLen) {
    std::lock_guard<std::mutex> l(g_mx);
    if (!open) return 0;
    auto &t = g_db[ns];
    auto it = t.find(key);
    if (it == t.end() || it->second.type != 'x') return 0;
    std::string b = fromHex(it->second.val);
    size_t n = b.size() < maxLen ? b.size() : maxLen;
    memcpy(out, b.data(), n);
    return b.size();                                   // như Preferences: trả kích thước thật đã lưu
}
