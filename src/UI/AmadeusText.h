#pragma once
// ============================================================================
// AmadeusText.h - xử lý CHỮ cho màn Amadeus, thuần logic (không LVGL, không đụng AI/mạng).
// Màn hình đưa dữ liệu vào, nhận lại chuỗi để gán cho nhãn:
//   CaptionTypewriter : phụ đề AI gõ từng chữ (nguồn: AmadeusManager::readCaption)
//   ConnectTerminal   : "terminal" chạy dòng lệnh từ prompt khi đang CONNECTING
// ============================================================================
#include "FgPlatform.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>

#define CAPTION_SRC_MAX    256    // bằng AI_CAPTION_MAX trong AICore.h
#define CAPTION_TAIL_CHARS 250    // trần ký tự lấy từ cuối chữ; việc cắt cho vừa đúng 3 dòng do AmadeusScreen::fitCaption() đo bằng LVGL (130 cũ chỉ đủ ~2,7 dòng nên dòng 3 cụt)
#define CAPTION_TYPE_MS    22     // chu kỳ gõ (ms)

class CaptionTypewriter {
public:
    // Chữ đã có sẵn (seq hiện tại) coi như đã đọc: không gõ lại khi mới mở màn.
    void reset(uint32_t currentSeq) {
        src[0] = 0;
        shown = 0;
        seq = currentSeq & ~1u;
        lastMs = 0;
        dirty = false;
    }

    // Nhận bản chữ mới nhất từ nguồn (gọi mỗi tick sau khi đọc được). Bỏ qua nếu seq không đổi.
    void feed(const char *text, uint32_t newSeq) {
        if (newSeq == seq) return;
        seq = newSeq;
        size_t oldLen = strlen(src), newLen = strlen(text);
        // Còn nối tiếp chữ đang hiện thì gõ tiếp; lượt mới (chữ khác hẳn) thì gõ lại từ đầu;
        // nếu chữ dài bị cắt đầu (cuộn) thì hiện luôn phần đã có, khỏi gõ lại.
        if (shown > 0 && (shown > oldLen || strncmp(text, src, shown) != 0)) {
            shown = (newLen >= CAPTION_SRC_MAX - 8) ? newLen : 0;
        }
        if (newLen > CAPTION_SRC_MAX - 1) newLen = CAPTION_SRC_MAX - 1;
        memcpy(src, text, newLen);
        src[newLen] = 0;
        dirty = true;
    }

    // Gõ thêm theo thời gian. Trả true khi `view` có nội dung mới cần gán lên nhãn.
    bool tick(uint32_t now, char *view, size_t viewSize) {
        size_t total = strlen(src);
        if (shown < total && (now - lastMs) >= CAPTION_TYPE_MS) {
            lastMs = now;
            int n = 1 + (int)((total - shown) / 24);        // càng tụt xa càng gõ nhanh để bắt kịp
            while (n-- > 0 && shown < total) {
                shown++;
                while (shown < total && ((uint8_t)src[shown] & 0xC0) == 0x80) shown++;   // đủ trọn một ký tự UTF-8
            }
            dirty = true;
        }
        if (!dirty) return false;
        dirty = false;

        // Lấy CAPTION_TAIL_CHARS ký tự cuối của phần đã gõ
        size_t start = shown;
        int chars = 0;
        while (start > 0 && chars < CAPTION_TAIL_CHARS) {
            start--;
            if (((uint8_t)src[start] & 0xC0) != 0x80) chars++;
        }
        bool cut = (start > 0);
        while (start < shown && ((uint8_t)src[start] & 0xC0) == 0x80) start++;

        int k = snprintf(view, viewSize, cut ? "> ..." : "> ");
        size_t n = shown - start;
        if (k < 0 || (size_t)k + n + 1 >= viewSize) return false;
        memcpy(view + k, src + start, n);
        view[k + n] = 0;
        return true;
    }

private:
    char     src[CAPTION_SRC_MAX] = {0};   // chữ đích
    size_t   shown = 0;                     // số byte đã "gõ"
    uint32_t seq = 0;                       // phiên bản đã đọc
    uint32_t lastMs = 0;
    bool     dirty = false;
};

// Đổi chuỗi JSON (vd. gói setup gửi Gemini) thành chữ hiển thị trên terminal:
//  - xuống dòng sau  { [ ,  và trước  } ] (chỉ ngoài chuỗi "...") để nhìn như log, không thụt lề (màn hẹp)
//  - bỏ byte không phải ASCII (font HUD không có glyph), đổi '#' thành '*' (nhãn đang bật recolor)
//  - elideKey: giá trị chuỗi của khóa này được thay bằng `placeholder` (bỏ prompt dài, chỉ giữ cấu trúc).
//    Truyền nullptr để giữ nguyên mọi giá trị.
// Trả số byte đã ghi (không tính '\0'). Dài quá outSize thì cắt.
inline size_t jsonToTerminalText(const char *in, char *out, size_t outSize,
                                 const char *elideKey = "text", const char *placeholder = "[PROMPT]") {
    if (!out || outSize == 0) return 0;
    size_t o = 0;
    bool inStr = false, esc = false;
    char key[16];                 // nội dung chuỗi đang đọc (chỉ để so với elideKey)
    size_t keyLen = 0;
    bool keyOverflow = false;
    bool armed = false;           // vừa gặp khóa == elideKey, đang chờ ':' rồi tới giá trị
    bool skipping = false;        // đang bỏ qua giá trị chuỗi
    auto put = [&](char c) { if (o + 1 < outSize) out[o++] = c; };
    for (size_t i = 0; in && in[i]; i++) {
        uint8_t c = (uint8_t)in[i];
        if (c >= 0x80) continue;
        if (c == '#') c = '*';
        if (inStr) {
            if (skipping) {                      // bỏ nội dung, chỉ theo dõi dấu nháy đóng
                if (esc) esc = false;
                else if (c == '\\') esc = true;
                else if (c == '"') { inStr = false; skipping = false; put('"'); }
                continue;
            }
            if (c == '\n' || c == '\r') c = ' ';
            put((char)c);
            if (esc) {
                esc = false;
                if (keyLen < sizeof(key) - 1) key[keyLen++] = (char)c; else keyOverflow = true;
            } else if (c == '\\') {
                esc = true;
            } else if (c == '"') {
                inStr = false;
                key[keyLen] = 0;
                armed = (elideKey && !keyOverflow && strcmp(key, elideKey) == 0);
            } else {
                if (keyLen < sizeof(key) - 1) key[keyLen++] = (char)c; else keyOverflow = true;
            }
            continue;
        }
        if (c == '"') {
            inStr = true; keyLen = 0; keyOverflow = false;
            put('"');
            if (armed) {                         // đây là giá trị của khóa cần bỏ: ghi placeholder rồi bỏ qua phần còn lại
                for (const char *q = placeholder; q && *q; q++) put(*q);
                armed = false;
                skipping = true;
            }
            continue;
        }
        if (c == '}' || c == ']') { if (o && out[o - 1] != '\n') put('\n'); put((char)c); continue; }
        if (c != ':' && c != ' ' && c != '\t') armed = false;   // khóa đã qua mà không phải dạng "key": giá trị
        put((char)c);
        if (c == '{' || c == '[' || c == ',') put('\n');
    }
    out[o] = 0;
    return o;
}

// ---------------------------------------------------------------------------------------------
// Bộ đệm chữ DÙNG CHUNG cho mọi terminal (mỗi lúc chỉ một màn hình tồn tại): các màn không phải cấp mảng riêng.
// Nhãn gán bằng lv_label_set_text_static(lbl, terminalView()) => không cấp phát heap lúc đổi chữ.
// Chỉ một terminal được hiển thị tại một thời điểm; hai terminal cùng lúc thì cho mỗi cái một mảng riêng.
// ---------------------------------------------------------------------------------------------
#define TERM_VIEW_SIZE 384
inline char *terminalView() { static char v[TERM_VIEW_SIZE]; return v; }

// Kiểu hiển thị của terminal. Mặc định = terminal CONNECTING của Amadeus (nhiều dòng, tiêu đề cam, gõ 2 ký tự / 25 ms).
struct TermStyle {
    const char *header   = "#FF9922 root@amadeus:~$ link\n";  // dòng đầu (có thể chứa mã màu); nullptr = không có
    uint8_t     maxLines = 11;     // số dòng tối đa hiện cùng lúc (1 = một dòng chạy ngang, chữ cũ trôi sang trái)
    uint8_t     cols     = 28;     // số cột ước lượng của nhãn (để tính dòng gãy; với 1 dòng = số ký tự nhìn thấy tối đa)
    uint8_t     stepChars = 2;     // số ký tự mỗi nhịp gõ
    uint16_t    stepMs   = 25;     // chu kỳ gõ (ms)
    uint16_t    blinkMs  = 350;    // chu kỳ nháy con trỏ khi gõ xong
    uint8_t     endBlinks = 16;    // số lần nháy trước khi chạy lại từ đầu
    bool        colors   = false;  // true: nguồn có mã màu LVGL "#RRGGBB chữ#" (nhãn phải bật recolor); '#' khác không dùng được
};

// Cấu hình dựng sẵn: một dòng chạy ngang ở cuối màn Home, nhiều màu. Nguồn viết dạng:  "#FF9922 root@lab:~$# #00E5CC link ok#"
inline TermStyle termStyleOneLine(uint8_t cols = 48) {
    TermStyle st;
    st.header = nullptr;
    st.maxLines = 1;
    st.cols = cols;
    st.stepChars = 1;
    st.stepMs = 40;
    st.colors = true;
    return st;
}

// Terminal "nạp neural link": gõ dần `src`, hết thì nháy con trỏ rồi lặp lại.
// Dùng:  ConnectTerminal t;  t.setStyle(...) (tuỳ chọn);  if (t.update(active, src, millis(), terminalView(), TERM_VIEW_SIZE)) lv_label_set_text_static(lbl, terminalView());
// Nhãn nhận chuỗi có mã màu recolor (cần lv_label_set_recolor(true)).
class ConnectTerminal {
public:
    void setStyle(const TermStyle &s) { st = s; was = false; }

    // Trả true khi `view` có nội dung mới cần gán lên nhãn. connecting=false: reset để lần sau gõ lại từ đầu.
    bool update(bool connecting, const char *src, uint32_t now, char *view, size_t viewSize) {
        if (!connecting) { was = false; return false; }

        const size_t total = strlen(src);
        if (!was) {
            was = true;
            pos = 0;
            lastMs = now;
            cursor = true;
            endBlinks = 0;
            if (st.maxLines <= 1) {
                snprintf(view, viewSize, "_");
            } else {
                snprintf(view, viewSize, "%s_", st.header ? st.header : "");
            }
            return true;
        }

        if (pos < total) {
            if (now - lastMs < st.stepMs) return false;
            lastMs = now;
            for (int step = 0; step < st.stepChars && pos < total; step++) {
                skipColorTag(src, total);          // không dừng giữa mã màu "#RRGGBB "
                if (pos < total) pos++;
                while (pos < total && ((uint8_t)src[pos] & 0xC0) == 0x80) pos++;
            }
            skipColorTag(src, total);
        } else {
            if (now - lastMs < st.blinkMs) return false;
            lastMs = now;
            cursor = !cursor;
            if (++endBlinks >= st.endBlinks) { endBlinks = 0; pos = 0; }
        }

        if (viewSize < 48) return false;
        if (st.maxLines <= 1) return buildOneLine(src, view, viewSize, total);
        if (st.colors)        return buildWrapColor(src, view, viewSize, total);
        return buildMultiLine(src, view, viewSize, total);
    }

private:
    TermStyle st;
    size_t   pos = 0;
    uint32_t lastMs = 0;
    bool     was = false;
    bool     cursor = true;
    uint8_t  endBlinks = 0;

    // true nếu tại src[i] bắt đầu mã mở màu "#RRGGBB " (8 ký tự)
    static bool isOpenTag(const char *src, size_t total, size_t i) {
        if (i + 8 > total || src[i] != '#' || src[i + 7] != ' ') return false;
        for (int k = 1; k <= 6; k++) if (!isxdigit((unsigned char)src[i + k])) return false;
        return true;
    }
    // Nếu vị trí hiện tại là đầu mã mở màu thì nhảy qua cả mã (chỉ khi st.colors)
    void skipColorTag(const char *src, size_t total) {
        if (st.colors && isOpenTag(src, total, pos)) pos += 8;
    }

    // ---- Nhiều dòng (Amadeus): giữ nguyên cách cũ ----
    bool buildMultiLine(const char *src, char *view, size_t viewSize, size_t total) {
        // Lùi ngược từ pos lấy tối đa ~maxLines dòng gần nhất (tính cả '\n' và gãy dòng ~cols ký tự)
        size_t start = pos;
        int lines = 0, col = 0;
        while (start > 0 && (pos - start) < 340) {
            start--;
            char c = src[start];
            if (c == '\n') { lines++; col = 0; }
            else if (((uint8_t)c & 0xC0) != 0x80) {
                col++;
                if (col >= st.cols) { lines++; col = 0; }
            }
            if (lines >= st.maxLines) {
                start++;
                while (start < pos && ((uint8_t)src[start] & 0xC0) == 0x80) start++;
                break;
            }
        }

        size_t n = pos - start;
        if (n > viewSize - 40) n = viewSize - 40;
        int hlen = snprintf(view, viewSize, "%s", st.header ? st.header : "");
        if (hlen < 0 || (size_t)hlen + n + 2 >= viewSize) return false;
        memcpy(view + hlen, src + start, n);
        view[hlen + n]     = (pos < total || cursor) ? '_' : ' ';
        view[hlen + n + 1] = '\0';
        return true;
    }

    // ---- Nhiều dòng có màu, tự ngắt dòng ở `cols` ký tự: hết dòng 1 gõ xuống dòng 2, hết `maxLines` thì cuộn lên (như Amadeus) ----
    // Ngắt dòng bằng '\n' thật (nhãn nên để LV_LABEL_LONG_CLIP, không tự gãy). Đoạn màu bị ngắt ngang dòng được đóng '#' cuối dòng
    // và mở lại mã màu ở đầu dòng kế; cửa sổ bắt đầu giữa đoạn màu thì mở lại mã màu ở đầu.
    bool buildWrapColor(const char *src, char *view, size_t viewSize, size_t total) {
        struct LineStart { size_t idx; char tag[8]; bool open; };
        LineStart ls[4];
        int lcount = 0;
        const int keep = (st.maxLines > 4) ? 4 : st.maxLines;
        char tag[8] = {0};
        bool open = false;
        int col = 0;
        auto pushLine = [&](size_t idx) {
            LineStart &l = ls[lcount & 3];
            l.idx = idx; l.open = open; memcpy(l.tag, tag, 8);
            lcount++;
        };
        pushLine(0);
        for (size_t i = 0; i < pos; ) {
            if (isOpenTag(src, total, i)) { memcpy(tag, src + i, 8); open = true; i += 8; continue; }
            if (src[i] == '#') { open = false; i++; continue; }
            uint8_t c = (uint8_t)src[i];
            if (c == '\n') { i++; col = 0; pushLine(i); continue; }
            if ((c & 0xC0) != 0x80) {
                if (col >= st.cols) { pushLine(i); col = 0; }
                col++;
            }
            i++;
        }
        int first = lcount - keep;
        if (first < 0) first = 0;
        const LineStart &f = ls[first & 3];

        size_t o = 0;
        auto put = [&](char c) { if (o + 4 < viewSize) view[o++] = c; };
        auto putTag = [&](const char *t) { for (int k = 0; k < 8; k++) put(t[k]); };
        char cur[8]; memcpy(cur, f.tag, 8);
        open = f.open;
        if (open) putTag(cur);
        col = 0;
        for (size_t i = f.idx; i < pos; ) {
            if (isOpenTag(src, total, i)) { memcpy(cur, src + i, 8); open = true; putTag(cur); i += 8; continue; }
            if (src[i] == '#') { if (open) put('#'); open = false; i++; continue; }
            uint8_t c = (uint8_t)src[i];
            if (c == '\n') { if (open) put('#'); put('\n'); if (open) putTag(cur); col = 0; i++; continue; }
            if ((c & 0xC0) != 0x80) {
                if (col >= st.cols) { if (open) put('#'); put('\n'); if (open) putTag(cur); col = 0; }
                col++;
            }
            put((char)c);
            i++;
        }
        if (open) put('#');
        put((pos < total || cursor) ? '_' : ' ');
        view[o] = '\0';
        return true;
    }

    // ---- Một dòng chạy ngang, có màu: hiện tối đa `cols` ký tự nhìn thấy cuối cùng của phần đã gõ ----
    // Mã màu được giữ nguyên vẹn: nếu cửa sổ bắt đầu giữa một đoạn màu thì chèn lại mã mở, nếu kết thúc giữa đoạn thì đóng '#'.
    bool buildOneLine(const char *src, char *view, size_t viewSize, size_t total) {
        // Bước 1: đếm số ký tự nhìn thấy trong [0,pos) để biết phải bỏ bao nhiêu ký tự đầu
        size_t vis = 0;
        for (size_t i = 0; i < pos; ) {
            if (st.colors && isOpenTag(src, total, i)) { i += 8; continue; }
            if (st.colors && src[i] == '#') { i++; continue; }          // mã đóng
            if (((uint8_t)src[i] & 0xC0) != 0x80) vis++;
            i++;
        }
        size_t skipVis = (vis > st.cols) ? vis - st.cols : 0;

        size_t o = 0;
        auto put = [&](char c) { if (o + 4 < viewSize) view[o++] = c; };
        char curTag[8] = {0};                 // mã mở màu đang có hiệu lực ("#RRGGBB ")
        bool open = false;                    // đang trong một đoạn màu (theo nguồn)
        bool started = false;                 // đã bắt đầu xuất ký tự ra view
        size_t seen = 0;                      // số ký tự nhìn thấy đã duyệt qua
        for (size_t i = 0; i < pos; ) {
            if (st.colors && isOpenTag(src, total, i)) {
                memcpy(curTag, src + i, 8);
                open = true;
                if (started) for (int k = 0; k < 8; k++) put(curTag[k]);
                i += 8;
                continue;
            }
            if (st.colors && src[i] == '#') {                            // mã đóng
                if (open && started) put('#');
                open = false;
                i++;
                continue;
            }
            uint8_t c = (uint8_t)src[i];
            if ((c & 0xC0) != 0x80) {                                   // byte đầu của một ký tự nhìn thấy
                if (seen >= skipVis && !started) {
                    started = true;
                    if (open) for (int k = 0; k < 8; k++) put(curTag[k]);   // cửa sổ bắt đầu giữa đoạn màu: mở lại màu
                }
                seen++;
            }
            if (started) put((char)c);
            i++;
        }
        if (open && started) put('#');                                   // đóng đoạn màu còn dở
        put((pos < total || cursor) ? '_' : ' ');
        view[o] = '\0';
        return true;
    }
};