#pragma once
// Sự kiện mood: màn hình phát, module khác đăng ký (UI không cần biết ai nghe).
//   onAngryExit : thoát màn Amadeus khi đang GIẬN (SmartHomeEx tắt hết relay/đèn)
//   onExit      : thoát màn Amadeus, kèm mood lúc thoát (chỉ số AI_MOOD_*, AmadeusMoods.h)
//   onChange    : mood đổi từ from -> to khi đang ở màn Amadeus
// Chỉ gọi từ UI_Task (đăng ký lúc setup()), nên không cần khóa.
#include <stdint.h>

class MoodEvents {
public:
    typedef void (*Fn)();
    typedef void (*ExitFn)(int mood);
    typedef void (*ChangeFn)(int from, int to);
    static const uint8_t MAX = 4;

    static bool onAngryExit(Fn fn)       { return add(angry(), nA(), fn); }
    static bool onExit(ExitFn fn)        { return add(exits(), nE(), fn); }
    static bool onChange(ChangeFn fn)    { return add(changes(), nC(), fn); }

    static void fireAngryExit()          { for (uint8_t i = 0; i < nA(); i++) angry()[i](); }
    static void fireExit(int mood)       { for (uint8_t i = 0; i < nE(); i++) exits()[i](mood); }
    static void fireChange(int from, int to) { for (uint8_t i = 0; i < nC(); i++) changes()[i](from, to); }

private:
    template <class F> static bool add(F *l, uint8_t &n, F fn) {
        if (!fn || n >= MAX) return false;
        l[n++] = fn;
        return true;
    }
    static Fn *angry()            { static Fn l[MAX]; return l; }
    static ExitFn *exits()        { static ExitFn l[MAX]; return l; }
    static ChangeFn *changes()    { static ChangeFn l[MAX]; return l; }
    static uint8_t &nA() { static uint8_t c = 0; return c; }
    static uint8_t &nE() { static uint8_t c = 0; return c; }
    static uint8_t &nC() { static uint8_t c = 0; return c; }
};
