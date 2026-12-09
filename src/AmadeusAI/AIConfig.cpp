#include "AIConfig.h"
#include <ArduinoJson.h>
#include "FgStorage.h"

#define AICFG_NS            "aicfg"
#define AICFG_MAX_FILE      6000     // giới hạn kích thước file/chuỗi JSON nạp vào
#define AICFG_MAX_SETUP     3900     // NVS lưu chuỗi tối đa ~4000 byte

#include "Persona.h"   // vai (prompt + avatar) từ AMADEUS_PERSONA_LIST trong secrets.h
// ---------------- Giá trị mặc định (giống bản cũ khi còn cứng trong code) ----------------
static const char *DEF_HOST   = "generativelanguage.googleapis.com";
static const char *DEF_PATH   = "/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent?key={KEY}";
static const char *DEF_ORIGIN = "file://";
// Gói setup mặc định được DỰNG từ secrets.h (AMADEUS_*), không còn nằm cứng ở đây.
// ArduinoJson tự escape nên prompt có dấu ", xuống dòng... đều an toàn.
#ifndef AMADEUS_MODEL
#define AMADEUS_MODEL "models/gemini-4-live"
#endif

#include "AITools.h"   // AMADEUS_TOOLS_JSON + danh sách biểu cảm / màn hình

static String buildDefaultSetup() {
    const char *PROMPT = Persona::def().prompt;          // vai đang chọn (NVS), mặc định vai đầu tiên
    const size_t toolsLen = strlen(AMADEUS_TOOLS_JSON);
    DynamicJsonDocument doc(strlen(PROMPT) + toolsLen * 4 + 1024);
    JsonObject su = doc.createNestedObject("setup");
    su["model"] = AMADEUS_MODEL;
    su.createNestedObject("generationConfig").createNestedArray("responseModalities").add("AUDIO");
    su.createNestedObject("inputAudioTranscription");
    su.createNestedObject("systemInstruction").createNestedArray("parts").createNestedObject()["text"] = PROMPT;

    // Tools: đọc từ AMADEUS_TOOLS_JSON (AITools.h)
    {
        DynamicJsonDocument td(toolsLen * 2 + 768);
        DeserializationError te = deserializeJson(td, AMADEUS_TOOLS_JSON);
        if (te || td.overflowed() || !td.is<JsonArray>()) {
            Serial.printf("[AIConfig] AMADEUS_TOOLS_JSON loi (%s) -> setup khong co tool\n",
                          te ? te.c_str() : (td.overflowed() ? "het bo nho" : "khong phai mang"));
        } else {
            aiToolsFillEnums(td.as<JsonArray>());   // enum mood/screen lấy từ AITools.h
            su.createNestedArray("tools").createNestedObject()["functionDeclarations"] = td.as<JsonArray>();
        }
    }
    String out;
    serializeJson(doc, out);
    if (out.length() > AICFG_MAX_SETUP)
        Serial.printf("[AIConfig] CANH BAO: setup mac dinh %u byte vuot gioi han %u\n", (unsigned)out.length(), (unsigned)AICFG_MAX_SETUP);
    return out;
}


AIConfig &AIConfig::get() {
    static AIConfig inst;
    return inst;
}

void AIConfig::setDefaults() {
    cHost = DEF_HOST;
    cPort = 443;
    cPath = DEF_PATH;
    cOrigin = DEF_ORIGIN;
    cKey = "";
    cSetup = buildDefaultSetup();
    cKeepalive = DEF_KEEPALIVE_MS;
}

void AIConfig::ensure() {
    if (!inited) begin();
}

void AIConfig::begin() {
    if (inited) return;
    inited = true;
    mtx = xSemaphoreCreateMutex();
    setDefaults();

    bool loaded = false;
    Storage p;
    if (p.begin(AICFG_NS, false)) {
        loaded = p.isKey("setup") || p.isKey("host");
        if (p.isKey("host"))   cHost = p.getString("host", cHost);
        if (p.isKey("port"))   cPort = p.getUShort("port", cPort);
        if (p.isKey("path"))   cPath = p.getString("path", cPath);
        if (p.isKey("origin")) cOrigin = p.getString("origin", cOrigin);
        if (p.isKey("key"))    cKey = p.getString("key", cKey);
        if (p.isKey("setup"))  cSetup = p.getString("setup", cSetup);
        if (p.isKey("kalive")) cKeepalive = p.getUInt("kalive", cKeepalive);
        p.end();
    }
    Serial.printf("[AIConfig] host=%s port=%u setup=%u byte keepalive=%ums (%s)\n",
                  cHost.c_str(), (unsigned)cPort, (unsigned)cSetup.length(), (unsigned)cKeepalive,
                  loaded ? "đã nạp" : "mặc định");
}

bool AIConfig::persistAll() {
    Storage p;
    if (!p.begin(AICFG_NS, false)) return false;
    bool ok = true;
    ok &= p.putString("host", cHost) > 0;
    ok &= p.putUShort("port", cPort) > 0;
    ok &= p.putString("path", cPath) > 0;
    ok &= p.putString("origin", cOrigin) > 0;
    p.putString("key", cKey);                       // có thể rỗng
    ok &= p.putString("setup", cSetup) > 0;
    ok &= p.putUInt("kalive", cKeepalive) > 0;
    p.end();
    return ok;
}

// ---------------- Phân tích ----------------

bool AIConfig::parseUrl(const String &url, String &host, uint16_t &port, String &path, String *err) {
    String u = url;
    u.trim();
    if (u.startsWith("ws://")) {
        if (err) *err = "ws:// (khong ma hoa) chua ho tro, hay dung wss://";
        return false;
    }
    if (!u.startsWith("wss://")) {
        if (err) *err = "url phai bat dau bang wss://";
        return false;
    }
    u = u.substring(6);
    int slash = u.indexOf('/');
    String hp = slash < 0 ? u : u.substring(0, slash);
    String p = slash < 0 ? String("/") : u.substring(slash);
    int colon = hp.indexOf(':');
    String h = colon < 0 ? hp : hp.substring(0, colon);
    long pt = colon < 0 ? 443 : hp.substring(colon + 1).toInt();
    if (h.length() == 0 || pt < 1 || pt > 65535) {
        if (err) *err = "url sai host/port";
        return false;
    }
    host = h;
    port = (uint16_t)pt;
    path = p;
    return true;
}

// Nhận {"setup":{...}} hoặc chỉ {...} (phần bên trong), trả về frame đầy đủ {"setup":{...}}
bool AIConfig::normalizeSetup(const String &in, String &out, String *err) {
    if (in.length() == 0 || in.length() > AICFG_MAX_SETUP) {
        if (err) *err = "setup rong hoac qua dai (toi da ~3900 byte)";
        return false;
    }
    DynamicJsonDocument doc(in.length() * 2 + 512);
    DeserializationError e = deserializeJson(doc, in, DeserializationOption::NestingLimit(24));
    if (e || doc.overflowed()) {
        if (err) *err = String("setup khong phai JSON hop le: ") + (e ? e.c_str() : "het bo nho");
        return false;
    }
    if (!doc.is<JsonObject>()) {
        if (err) *err = "setup phai la doi tuong JSON";
        return false;
    }
    if (doc["setup"].is<JsonObject>()) {
        out = in;                                  // đã có lớp bọc "setup"
    } else {
        out = String("{\"setup\":") + in + "}";    // tự bọc
    }
    return true;
}

bool AIConfig::loadFromJson(const char *json, bool persist, String *err) {
    ensure();
    String dummy;
    String &er = err ? *err : dummy;
    er = "";

    size_t len = json ? strlen(json) : 0;
    if (len == 0 || len > AICFG_MAX_FILE) {
        er = "JSON rong hoac qua dai (toi da 6000 byte)";
        return false;
    }
    DynamicJsonDocument doc(len * 2 + 512);
    DeserializationError e = deserializeJson(doc, json, DeserializationOption::NestingLimit(24));
    if (e) { er = String("JSON loi: ") + e.c_str(); return false; }
    if (doc.overflowed()) { er = "het bo nho khi phan tich JSON"; return false; }
    if (!doc.is<JsonObject>()) { er = "JSON phai la doi tuong {...}"; return false; }

    // Làm việc trên bản nháp; sai thì không đổi gì
    String nHost, nPath, nOrigin, nKey, nSetup;
    uint16_t nPort;
    uint32_t nKa;
    xSemaphoreTake(mtx, portMAX_DELAY);
    nHost = cHost; nPath = cPath; nOrigin = cOrigin; nKey = cKey; nSetup = cSetup; nPort = cPort; nKa = cKeepalive;
    xSemaphoreGive(mtx);

    if (doc.containsKey("url")) {
        if (!parseUrl(doc["url"].as<String>(), nHost, nPort, nPath, &er)) return false;
    }
    if (doc.containsKey("host")) nHost = doc["host"].as<String>();
    if (doc.containsKey("port")) nPort = (uint16_t)(doc["port"].as<long>());
    if (doc.containsKey("path")) nPath = doc["path"].as<String>();
    if (doc.containsKey("origin")) nOrigin = doc["origin"].as<String>();
    if (doc.containsKey("api_key")) nKey = doc["api_key"].as<String>();
    if (doc.containsKey("keepalive_ms")) nKa = doc["keepalive_ms"].as<uint32_t>();

    if (doc.containsKey("setup")) {
        JsonVariant sv = doc["setup"];
        String txt;
        if (sv.is<JsonObject>()) serializeJson(sv, txt);
        else if (sv.is<const char *>()) txt = sv.as<String>();
        else { er = "setup phai la doi tuong JSON hoac chuoi JSON"; return false; }
        String norm;
        if (!normalizeSetup(txt, norm, &er)) return false;
        nSetup = norm;
    }

    nHost.trim(); nPath.trim(); nOrigin.trim(); nKey.trim();
    if (nHost.length() == 0 || nHost.indexOf('/') >= 0 || nHost.indexOf(' ') >= 0) { er = "host khong hop le"; return false; }
    if (nPort < 1) { er = "port khong hop le"; return false; }
    if (nPath.length() == 0 || nPath[0] != '/') { er = "path phai bat dau bang /"; return false; }
    if (nKa < 5000) nKa = 5000;
    if (nKa > 110000) nKa = 110000;

    xSemaphoreTake(mtx, portMAX_DELAY);
    cHost = nHost; cPort = nPort; cPath = nPath; cOrigin = nOrigin; cKey = nKey; cSetup = nSetup; cKeepalive = nKa;
    ver+=1;
    xSemaphoreGive(mtx);

    bool saved = persist ? persistAll() : true;
    Serial.printf("[AIConfig] Da nap cau hinh moi: host=%s port=%u setup=%u byte%s\n", nHost.c_str(), (unsigned)nPort,
                  (unsigned)nSetup.length(), persist ? (saved ? ", da luu NVS" : ", LUU NVS LOI") : "");
    if (persist && !saved) er = "da ap dung nhung khong luu duoc vao NVS";
    return true;
}

bool AIConfig::loadFromFile(fs::FS &fs, const char *path, bool persist, String *err) {
    String dummy;
    String &er = err ? *err : dummy;
    File f = fs.open(path, "r");
    if (!f || f.isDirectory()) { er = String("khong mo duoc file ") + path; return false; }
    size_t n = f.size();
    if (n == 0 || n > AICFG_MAX_FILE) { f.close(); er = "file rong hoac qua lon (toi da 6000 byte)"; return false; }
    String body;
    body.reserve(n + 1);
    while (f.available()) body += (char)f.read();
    f.close();
    return loadFromJson(body.c_str(), persist, err);
}

void AIConfig::resetToDefaults(bool persist) {
    ensure();
    xSemaphoreTake(mtx, portMAX_DELAY);
    setDefaults();
    ver+=1;
    xSemaphoreGive(mtx);
    if (persist) {
        Storage p;
        if (p.begin(AICFG_NS, false)) { p.clear(); p.end(); }
    }
    Serial.println("[AIConfig] Da ve cau hinh mac dinh");
}

String AIConfig::toJson(bool hideKey) {
    ensure();
    String h, pa, o, k, s;
    uint16_t pt; uint32_t ka;
    xSemaphoreTake(mtx, portMAX_DELAY);
    h = cHost; pa = cPath; o = cOrigin; k = cKey; s = cSetup; pt = cPort; ka = cKeepalive;
    xSemaphoreGive(mtx);
    DynamicJsonDocument doc(s.length() + 1024);
    doc["host"] = h;
    doc["port"] = pt;
    doc["path"] = pa;
    doc["origin"] = o;
    doc["api_key"] = k.length() == 0 ? "" : (hideKey ? "***" : k.c_str());
    doc["keepalive_ms"] = ka;
    doc["setup"] = serialized(s);          // s còn sống tới hết hàm
    String out;
    serializeJsonPretty(doc, out);
    return out;
}

// ---------------- Lệnh Serial ----------------
bool AIConfig::handleCommand(const String &lineIn) {
    String line = lineIn;
    line.trim();
    if (!line.startsWith("cfg")) return false;
    if (line.length() > 3 && line[3] != ' ') return false;     // "cfgx" không phải lệnh
    String rest = line.length() > 3 ? line.substring(4) : "";
    rest.trim();

    if (rest == "show" || rest.length() == 0) {
        Serial.println(toJson(true));
    } else if (rest == "reset") {
        resetToDefaults(true);
    } else if (rest.startsWith("set ")) {
        String err;
        String json = rest.substring(4);
        json.trim();
        if (loadFromJson(json.c_str(), true, &err)) { Serial.print("[AIConfig] OK"); if (err.length()) { Serial.print(" ("); Serial.print(err); Serial.print(")"); } Serial.println(); }
        else { Serial.print("[AIConfig] LOI: "); Serial.println(err); }
    } else if (rest.startsWith("file ")) {
        String path = rest.substring(5);
        path.trim();
        if (!fileSystem) {
            Serial.println("[AIConfig] LOI: chua co the nho (SDManager::begin())");
        } else {
            String err;
            if (loadFromFile(*fileSystem, path.c_str(), true, &err)) Serial.println("[AIConfig] OK");
            else { Serial.print("[AIConfig] LOI: "); Serial.println(err); }
        }
    } else {
        Serial.println("[AIConfig] Lenh: cfg show | cfg reset | cfg set <json> | cfg file <duong dan>");
    }
    return true;
}

// ---------------- Đọc ----------------
#define AICFG_GET(T, expr) \
    ensure(); xSemaphoreTake(mtx, portMAX_DELAY); T v = (expr); xSemaphoreGive(mtx); return v;

String AIConfig::host()        { AICFG_GET(String, cHost) }
uint16_t AIConfig::port()      { AICFG_GET(uint16_t, cPort) }
String AIConfig::origin()      { AICFG_GET(String, cOrigin) }
String AIConfig::setupFrame()  { AICFG_GET(String, cSetup) }
uint32_t AIConfig::keepaliveMs() { AICFG_GET(uint32_t, cKeepalive) }
uint32_t AIConfig::version()   { ensure(); return ver; }

String AIConfig::buildPath(const String &fallbackKey) {
    ensure();
    xSemaphoreTake(mtx, portMAX_DELAY);
    String p = cPath;
    String key = cKey.length() ? cKey : fallbackKey;
    xSemaphoreGive(mtx);
    p.replace("{KEY}", key);
    return p;
}

bool AIConfig::keyAvailable(const String &fallbackKey) {
    ensure();
    xSemaphoreTake(mtx, portMAX_DELAY);
    bool ok = cKey.length() > 0 || fallbackKey.length() > 0 || cPath.indexOf("{KEY}") < 0;
    xSemaphoreGive(mtx);
    return ok;
}

String AIConfig::pathTemplate() { AICFG_GET(String, cPath) }
String AIConfig::apiKeyRaw()    { AICFG_GET(String, cKey) }

bool AIConfig::setBasics(const String &host, uint16_t port, const String &path, const String &apiKey,
                             uint32_t keepaliveMs, bool persist, String *err) {
    DynamicJsonDocument d(host.length() + path.length() + apiKey.length() + 256);
    d["host"] = host;
    d["port"] = port;
    d["path"] = path;
    d["api_key"] = apiKey;
    d["keepalive_ms"] = keepaliveMs;
    String js;
    serializeJson(d, js);
    return loadFromJson(js.c_str(), persist, err);      // dùng chung phần kiểm tra hợp lệ
}

bool AIConfig::setSetupText(const String &text, bool persist, String *err) {
    DynamicJsonDocument d(text.length() + 256);
    d["setup"] = text;                                   // chuỗi JSON thô, loadFromJson tự kiểm tra và bọc "setup" nếu thiếu
    String js;
    serializeJson(d, js);
    return loadFromJson(js.c_str(), persist, err);
}

bool AIConfig::saveToFile(fs::FS &fs, const char *path, String *err) {
    String dummy;
    String &er = err ? *err : dummy;
    String js = toJson(false);
    String tmp = String(path) + ".tmp";
    File f = fs.open(tmp.c_str(), "w");
    if (!f) { er = "khong tao duoc file tam tren the nho"; return false; }
    size_t w = f.print(js);
    f.close();
    if (w != js.length()) {
        fs.remove(tmp.c_str());
        er = "ghi file loi (day the / the nho?)";
        return false;
    }
    if (fs.exists(path)) fs.remove(path);
    if (!fs.rename(tmp.c_str(), path)) { er = "khong doi ten file tam"; return false; }
    Serial.printf("[AIConfig] Da luu %s (%u byte)\n", path, (unsigned)js.length());
    return true;
}

bool AIConfig::saveToSd(String *err) {
    if (!fileSystem) { if (err) *err = "chua co the nho (SDManager::begin())"; return false; }
    if (fileLock && xSemaphoreTakeRecursive(fileLock, pdMS_TO_TICKS(2000)) != pdTRUE) { if (err) *err = "the nho dang ban"; return false; }
    bool ok = saveToFile(*fileSystem, sdPath(), err);
    if (fileLock) xSemaphoreGiveRecursive(fileLock);
    return ok;
}

bool AIConfig::loadFromSd(String *err) {
    if (!fileSystem) { if (err) *err = "chua co the nho (SDManager::begin())"; return false; }
    if (fileLock && xSemaphoreTakeRecursive(fileLock, pdMS_TO_TICKS(2000)) != pdTRUE) { if (err) *err = "the nho dang ban"; return false; }
    bool ok = loadFromFile(*fileSystem, sdPath(), true, err);
    if (fileLock) xSemaphoreGiveRecursive(fileLock);
    return ok;
}

// ---------------- Các trường cần thiết của gói setup ----------------
bool AIConfig::parseSetupFields(const String &frame, SetupFields &out) {
    out = SetupFields();
    if (frame.length() == 0) return false;
    DynamicJsonDocument doc(frame.length() * 2 + 512);
    if (deserializeJson(doc, frame, DeserializationOption::NestingLimit(24)) || doc.overflowed()) return false;
    JsonObject su = doc["setup"];
    if (su.isNull()) return false;
    out.model = su["model"] | "";
    out.systemPrompt = su["systemInstruction"]["parts"][0]["text"] | "";
    out.voice = su["generationConfig"]["speechConfig"]["voiceConfig"]["prebuiltVoiceConfig"]["voiceName"] | "";
    out.inputTranscription = su.containsKey("inputAudioTranscription");
    out.thinkingLevel = su["generationConfig"]["thinkingConfig"]["thinkingLevel"] | "";
    out.output = su["generationConfig"]["responseModalities"][0] | "";
    return true;
}

bool AIConfig::patchSetupFields(const String &frame, const SetupFields &f, String &out, String *err) {
    String dummy;
    String &er = err ? *err : dummy;
    DynamicJsonDocument doc(frame.length() * 2 + f.systemPrompt.length() + f.model.length() + f.voice.length() + f.thinkingLevel.length() + f.output.length() + 1024);
    DeserializationError e = deserializeJson(doc, frame, DeserializationOption::NestingLimit(24));
    if (e || doc.overflowed()) { er = String("setup hien tai khong doc duoc: ") + (e ? e.c_str() : "het bo nho"); return false; }
    JsonObject su = doc["setup"];
    if (su.isNull()) { er = "setup thieu khoa \"setup\""; return false; }

    if (f.model.length()) su["model"] = f.model;

    su.remove("systemInstruction");
    if (f.systemPrompt.length()) {
        JsonObject si = su.createNestedObject("systemInstruction");
        JsonArray parts = si.createNestedArray("parts");
        parts.createNestedObject()["text"] = f.systemPrompt;
    }

    JsonObject gc = su["generationConfig"];
    if (gc.isNull()) gc = su.createNestedObject("generationConfig");
    if (f.voice.length()) {
        gc["speechConfig"]["voiceConfig"]["prebuiltVoiceConfig"]["voiceName"] = f.voice;
    } else {
        JsonObject sc = gc["speechConfig"];
        if (!sc.isNull()) {
            sc.remove("voiceConfig");
            if (sc.size() == 0) gc.remove("speechConfig");
        }
    }

    // Output (responseModalities): rỗng thì mặc định AUDIO
    {
        String o = f.output;
        o.trim();
        o.toUpperCase();
        if (o.length() == 0) o = "AUDIO";
        gc.remove("responseModalities");
        JsonArray rm = gc.createNestedArray("responseModalities");
        rm.add(o);
    }
    // Mức suy nghĩ (thinkingLevel): rỗng thì bỏ khỏi gói setup
    {
        String t = f.thinkingLevel;
        t.trim();
        t.toLowerCase();
        if (t.length()) {
            gc["thinkingConfig"]["thinkingLevel"] = t;
        } else {
            JsonObject tc = gc["thinkingConfig"];
            if (!tc.isNull()) {
                tc.remove("thinkingLevel");
                if (tc.size() == 0) gc.remove("thinkingConfig");
            }
        }
    }

    if (f.inputTranscription) {
        if (!su.containsKey("inputAudioTranscription")) su.createNestedObject("inputAudioTranscription");
    } else {
        su.remove("inputAudioTranscription");
    }

    String res;
    serializeJson(doc, res);
    if (res.length() > AICFG_MAX_SETUP) { er = "setup qua dai (toi da ~3900 byte)"; return false; }
    out = res;
    return true;
}

// ---------------- Phiên bản API trong path ----------------
static bool findVersionSpan(const String &path, int &a, int &b) {
    static const char *KEY = "generativelanguage.";
    a = path.indexOf(KEY);
    if (a < 0) return false;
    a += (int)strlen(KEY);
    b = path.indexOf('.', a);
    return b > a;
}

String AIConfig::pathVersion(const String &path) {
    int a, b;
    return findVersionSpan(path, a, b) ? path.substring(a, b) : String();
}

bool AIConfig::setPathVersion(const String &path, const String &verIn, String &out, String *err) {
    String ver = verIn;
    ver.trim();
    ver.toLowerCase();
    if (ver.length() < 2 || ver.length() > 24) { if (err) *err = "phien ban 2-24 ky tu (vd v1beta, v1alpha, v1)"; return false; }
    for (size_t i = 0; i < ver.length(); i++) {
        char ch = ver[i];
        if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_')) { if (err) *err = "phien ban chi gom a-z, 0-9, _"; return false; }
    }
    int a, b;
    if (!findVersionSpan(path, a, b)) { if (err) *err = "path khong co dang 'generativelanguage.<ver>.' (sua path truc tiep)"; return false; }
    out = path.substring(0, a) + ver + path.substring(b);
    return true;
}