#pragma once

#include "FgPlatform.h"
#include <pgmspace.h>
#include <cstdint>
#include <cstring>

namespace fg11 {

struct LabMemberRecord {
    uint8_t id;
    const char* codename;
    const char* fullName;
    const char* roleTitle;
    const char* divergenceNote;
    const char* iconicLine;
    uint32_t accentHex;
};

// Đặt trong namespace fg11, thay thế cho static const LAB_MEMBER_DB[] cũ:
inline const LabMemberRecord* getLabMemberDb() {
    static const LabMemberRecord DB[] PROGMEM = {
        {
            1,
            "HOUOUIN KYOUMA",
            "Okabe Rintarou",
            "Founder / Mad Scientist",
            "Reading Steiner @ 1.048596%",
            "Deceive the world. That is what you must do to deceive yourself.",
            0xFF3B5C
        },
        {
            2,
            "HOSTAGE / MAYUSHII",
            "Shiina Mayuri",
            "Lab Mem 002 / Hostage",
            "Tutturu~ Pocket Watch Anchor",
            "Mayushii desu~ Tutturu~!",
            0xFFB347
        },
        {
            3,
            "SUPER HACKER",
            "Hashida Itaru (Daru)",
            "Lab Mem 003 / IBN 5100 Link",
            "SERN Backdoor & Divergence Plotter",
            "Hacking to the Gate!",
            0x4EA8DE
        },
        {
            4,
            "CHRISTINA",
            "Makise Kurisu",
            "Lab Mem 004 / Amadeus Core",
            "Time Leap Machine & Amadeus Sync",
            "I am NOT your assistant! And don't call me Christina!",
            0xE056FD
        },
        {
            5,
            "SHINING FINGER",
            "Kiryu Moeka",
            "Lab Mem 005 / FB Courier",
            "IBN 5100 Pursuit & Rounder Link",
            "D-Mail... must be traced.",
            0xBB8FCE
        },
        {
            6,
            "FAIRY",
            "Urushibara Luka",
            "Lab Mem 006 / Yanabayashi",
            "D-Mail Butterflies Across Worldlines",
            "El Psy Kongroo...",
            0xA3E4D7
        },
        {
            7,
            "FAIRIST",
            "Faris NyanNyan (Akiha Rumiho)",
            "Lab Mem 007 / Akiba Queen",
            "RaiNet & Original IBN 5100 Keeper",
            "Nyan~ Akiba's rule is mine, Okabe-chan!",
            0xFF69B4
        },
        {
            8,
            "PART-TIME WARRIOR",
            "Amane Suzuha",
            "Lab Mem 008 / Time Traveler",
            "2036 Delta / Alpha Descent",
            "See you in another worldline, Uncle Okarin.",
            0x52B788
        }
    };
    return DB;
}

static constexpr size_t LAB_MEMBER_COUNT = 8;

class LabMembers {
public:
    static constexpr size_t count() { return LAB_MEMBER_COUNT; }

    // Đọc 1 bản ghi từ PROGMEM ra struct RAM tạm (gọn, chỉ dùng khi hiển thị)
    static bool getRecord(size_t index, LabMemberRecord& out) {
        if (index >= LAB_MEMBER_COUNT) return false;
        memcpy_P(&out, &getLabMemberDb()[index], sizeof(LabMemberRecord));
        return true;
    }

    // Tìm theo số hiệu Lab Member (1..8)
    static bool findById(uint8_t id, LabMemberRecord& out) {
        for (size_t i = 0; i < LAB_MEMBER_COUNT; ++i) {
            LabMemberRecord tmp;
            memcpy_P(&tmp, &getLabMemberDb()[i], sizeof(LabMemberRecord));
            if (tmp.id == id) {
                out = tmp;
                return true;
            }
        }
        return false;
    }

    // Tìm nhanh theo từ khóa tên / biệt danh / vai trò (không dùng String)
    static int findIndexByKeyword(const char* keyword) {
        if (!keyword || keyword[0] == '\0') return -1;

        char lowerKey[32];
        toLowerCopy(keyword, lowerKey, sizeof(lowerKey));

        for (size_t i = 0; i < LAB_MEMBER_COUNT; ++i) {
            LabMemberRecord tmp;
            memcpy_P(&tmp, &getLabMemberDb()[i], sizeof(LabMemberRecord));

            if (containsIgnoreCase(tmp.codename, lowerKey) ||
                containsIgnoreCase(tmp.fullName, lowerKey) ||
                containsIgnoreCase(tmp.roleTitle, lowerKey)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    // Gọi cho màn hình Lab Members: chọn member theo câu thoại/chủ đề của Amadeus
    static size_t resolveFocusMember(const char* contextText) {
        if (!contextText || contextText[0] == '\0') {
            return 3; // Mặc định focus Lab Mem 004 (Kurisu / Amadeus)
        }

        if (containsIgnoreCase(contextText, "mayuri") || containsIgnoreCase(contextText, "tutturu")) {
            return 1; // Mem 002
        }
        if (containsIgnoreCase(contextText, "daru") || containsIgnoreCase(contextText, "hashida") || containsIgnoreCase(contextText, "hack")) {
            return 2; // Mem 003
        }
        if (containsIgnoreCase(contextText, "kurisu") || containsIgnoreCase(contextText, "christina") || containsIgnoreCase(contextText, "amadeus")) {
            return 3; // Mem 004
        }
        if (containsIgnoreCase(contextText, "moeka") || containsIgnoreCase(contextText, "shining finger") || containsIgnoreCase(contextText, "fb")) {
            return 4; // Mem 005
        }
        if (containsIgnoreCase(contextText, "luka") || containsIgnoreCase(contextText, "ruka") || containsIgnoreCase(contextText, "fairy")) {
            return 5; // Mem 006
        }
        if (containsIgnoreCase(contextText, "faris") || containsIgnoreCase(contextText, "fairist") || containsIgnoreCase(contextText, "nyan") || containsIgnoreCase(contextText, "akiha")) {
            return 6; // Mem 007
        }
        if (containsIgnoreCase(contextText, "suzuha") || containsIgnoreCase(contextText, "time travel") || containsIgnoreCase(contextText, "2036")) {
            return 7; // Mem 008
        }
        if (containsIgnoreCase(contextText, "okabe") || containsIgnoreCase(contextText, "kyouma") || containsIgnoreCase(contextText, "hououin")) {
            return 0; // Mem 001
        }

        return 3;
    }

    // Định dạng tiêu đề chuẩn hồ sơ kiểu: "LAB MEM #004 // MAKISE KURISU"
    static void formatHeaderLine(const LabMemberRecord& rec, char* dst, size_t dstSize) {
        if (!dst || dstSize == 0) return;
        snprintf(dst, dstSize, "LAB MEM #%03u // %s",
                 static_cast<unsigned>(rec.id),
                 rec.fullName ? rec.fullName : "UNKNOWN");
    }

    // Định dạng dòng Reading Steiner / Worldline cho màn hình
    static void formatWorldlineTag(const LabMemberRecord& rec, char* dst, size_t dstSize) {
        if (!dst || dstSize == 0) return;
        snprintf(dst, dstSize, "[WL 1.048596] %s",
                 rec.divergenceNote ? rec.divergenceNote : "");
    }

    // Chuyển vòng tròn sang thành viên kế tiếp (dùng cho nút Next / swipe)
    static size_t nextIndex(size_t currentIdx) {
        if (LAB_MEMBER_COUNT == 0) return 0;
        return (currentIdx + 1) % LAB_MEMBER_COUNT;
    }

    // Chuyển vòng tròn về thành viên trước đó
    static size_t prevIndex(size_t currentIdx) {
        if (LAB_MEMBER_COUNT == 0) return 0;
        return (currentIdx == 0) ? (LAB_MEMBER_COUNT - 1) : (currentIdx - 1);
    }

private:
    static void toLowerCopy(const char* src, char* dst, size_t dstSize) {
        size_t j = 0;
        for (size_t i = 0; src[i] != '\0' && j + 1 < dstSize; ++i) {
            char c = src[i];
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
            dst[j++] = c;
        }
        dst[j] = '\0';
    }

    static bool containsIgnoreCase(const char* haystack, const char* lowerNeedle) {
        if (!haystack || !lowerNeedle || lowerNeedle[0] == '\0') return false;

        for (size_t i = 0; haystack[i] != '\0'; ++i) {
            size_t k = 0;
            while (lowerNeedle[k] != '\0' && haystack[i + k] != '\0') {
                char hc = haystack[i + k];
                if (hc >= 'A' && hc <= 'Z') hc = static_cast<char>(hc + ('a' - 'A'));
                if (hc != lowerNeedle[k]) break;
                ++k;
            }
            if (lowerNeedle[k] == '\0') return true;
        }
        return false;
    }
};

} // namespace fg11