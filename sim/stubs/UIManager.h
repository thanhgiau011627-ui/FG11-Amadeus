#pragma once
// Giả lập UIManager cho bản mô phỏng PC: chỉ có goBack() (đặt cờ g_simGoBack, sim/main_native.cpp xử lý)
#include <stdio.h>
extern bool g_simGoBack;
class UIManager {
public:
    static UIManager &getInstance() { static UIManager u; return u; }
    void goBack() { printf("[UI] goBack()\n"); g_simGoBack = true; }
};
