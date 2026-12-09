#include "AIConfigEditor.h"
#include "SDManager.h"


static const char *NAMES[AIConfigEditor::FIELD_COUNT] = {
    "Host", "Path", "API key", "Keepalive (ms)", "Setup JSON (raw)", "Model", "Voice",
    "System prompt", "Input transcript", "Thinking level", "Output", "API version"};
static const char *SHORTS[AIConfigEditor::FIELD_COUNT] = {
    "Host", "Path", "API key", "Keepalive", "Raw JSON", "Model", "Voice",
    "Prompt", "ASR in", "Thinking", "Output", "API ver"};

const char *AIConfigEditor::fieldName(int id)  { return (id >= 0 && id < FIELD_COUNT) ? NAMES[id] : ""; }
const char *AIConfigEditor::fieldShort(int id) { return (id >= 0 && id < FIELD_COUNT) ? SHORTS[id] : ""; }

void AIConfigEditor::syncFields() {
    if (!AIConfig::parseSetupFields(setup, f)) f = AIConfig::SetupFields();
}

void AIConfigEditor::load() {
    AIConfig &c = AIConfig::get();
    host = c.host();
    path = c.pathTemplate();
    key = c.apiKeyRaw();
    ka = String(c.keepaliveMs());
    setup = c.setupFrame();
    syncFields();
}

static String oneLine(const String &v, const char *emptyText) {
    if (v.length() == 0) return emptyText;
    String t = v;
    t.replace('\n', ' ');
    t.replace('\r', ' ');
    if (t.length() > 80) t = t.substring(0, 80);
    return t;
}

String AIConfigEditor::summary(int id) const {
    switch (id) {
        case F_HOST:      return oneLine(host, "(empty)");
        case F_PATH:      return oneLine(path, "(empty)");
        case F_KEY:       return key.length() ? "******** (tap to edit)" : "(none - use app key)";
        case F_KEEPALIVE: return ka + " ms";
        case F_RAW:       return String((unsigned)setup.length()) + " bytes - tap to edit";
        case F_MODEL:     return oneLine(f.model, "(none)");
        case F_VOICE:     return oneLine(f.voice, "(default)");
        case F_PROMPT:    return oneLine(f.systemPrompt, "(none)");
        case F_ASR:       return f.inputTranscription ? "ON" : "OFF";
        case F_THINKING:  return oneLine(f.thinkingLevel, "(none)");
        case F_OUTPUT:    return oneLine(f.output, "(none)");
        case F_VERSION:   return oneLine(AIConfig::pathVersion(path), "(none)");
    }
    return "";
}

String AIConfigEditor::text(int id) const {
    switch (id) {
        case F_HOST:      return host;
        case F_PATH:      return path;
        case F_KEY:       return key;
        case F_KEEPALIVE: return ka;
        case F_RAW:       return setup;
        case F_MODEL:     return f.model;
        case F_VOICE:     return f.voice;
        case F_PROMPT:    return f.systemPrompt;
        case F_THINKING:  return f.thinkingLevel;
        case F_OUTPUT:    return f.output;
        case F_VERSION:   return AIConfig::pathVersion(path);
    }
    return "";
}

bool AIConfigEditor::patch(const AIConfig::SetupFields &nf, String *err) {
    String out, e;
    if (!AIConfig::patchSetupFields(setup, nf, out, &e)) {
        if (err) *err = e;
        return false;
    }
    setup = out;
    f = nf;
    return true;
}

bool AIConfigEditor::commit(int id, const String &txtIn, String *err) {
    String txt = txtIn;
    if (!isMultiline(id)) txt.trim();
    AIConfig::SetupFields nf = f;
    switch (id) {
        case F_HOST: host = txt; return true;
        case F_PATH: path = txt; return true;
        case F_KEY:  key = txt;  return true;
        case F_KEEPALIVE: ka = txt; return true;
        case F_RAW:                                   // sửa thô: rút lại các trường từ setup mới
            setup = txtIn;
            syncFields();
            return true;
        case F_MODEL:    nf.model = txt; break;
        case F_VOICE:    nf.voice = txt; break;
        case F_PROMPT:   nf.systemPrompt = txtIn; break;
        case F_THINKING: nf.thinkingLevel = txt; break;
        case F_OUTPUT:   nf.output = txt; break;
        case F_VERSION: {
            if (!txt.length()) { if (err) *err = "version empty"; return false; }
            String p;
            if (!AIConfig::setPathVersion(path, txt, p, err)) return false;
            path = p;
            return true;
        }
        default:
            if (err) *err = "bad field";
            return false;
    }
    return patch(nf, err);
}

bool AIConfigEditor::toggle(int id, String *err) {
    if (id != F_ASR) { if (err) *err = "not a toggle"; return false; }
    AIConfig::SetupFields nf = f;
    nf.inputTranscription = !nf.inputTranscription;
    return patch(nf, err);
}

bool AIConfigEditor::apply(String *err) {
    AIConfig &c = AIConfig::get();
    uint32_t k = ka.length() ? (uint32_t)ka.toInt() : AIConfig::DEF_KEEPALIVE_MS;
    if (!c.setBasics(host, c.port(), path, key, k, true, err)) return false;
    if (setup != c.setupFrame()) {
        if (!c.setSetupText(setup, true, err)) return false;
    }
    return true;
}

bool AIConfigEditor::sdReady() const { return SDManager::getInstance().cachedMounted(); }

bool AIConfigEditor::saveSd(String *err) {
    SDManager &sd = SDManager::getInstance();
    if (!sd.ensureMounted()) { if (err) *err = "No SD card"; return false; }
    bool ok = apply(err) && AIConfig::get().saveToSd(err);
    sd.unmountIfLazy();                      // trả heap cho TLS
    return ok;
}

bool AIConfigEditor::loadSd(String *err) {
    SDManager &sd = SDManager::getInstance();
    if (!sd.ensureMounted()) { if (err) *err = "No SD card"; return false; }
    bool ok = AIConfig::get().loadFromSd(err);
    sd.unmountIfLazy();
    if (ok) load();
    return ok;
}

void AIConfigEditor::reset() {
    AIConfig::get().resetToDefaults(true);
    load();
}