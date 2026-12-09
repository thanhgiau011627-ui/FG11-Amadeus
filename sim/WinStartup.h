#pragma once
// Tiện ích Windows cho chế độ widget (sim/main_native.cpp): tự khởi động cùng Windows, một bản duy nhất, ẩn console.
// Trên hệ điều hành khác các hàm này chỉ in thông báo "không hỗ trợ" và trả false.
bool winStartupInstall();       // chép program.exe + DLL vào %LOCALAPPDATA%\FG11Amadeus rồi ghi khóa Run (HKCU) -> chạy "--widget" khi đăng nhập
bool winStartupRemove();        // xóa khóa Run (không xóa thư mục cài đặt)
bool winStartupInstalled();
bool winSingleInstance();       // false nếu đã có một bản widget khác đang chạy
void winHideConsole();          // widget chạy ngầm: đóng cửa sổ console đi kèm
void winUseDataDir();           // đặt FG11_NVS = %LOCALAPPDATA%\FG11Amadeus\fg11_nvs.txt (cấu hình không phụ thuộc thư mục chạy)

// Widget trong suốt (Windows): cửa sổ layered có alpha theo từng điểm ảnh, không hiện icon trên taskbar.
// Điểm ảnh RGB565 == key565 -> gần như trong suốt (alpha 2: vẫn bắt được chuột để kéo cửa sổ), còn lại đục.
#include <stdint.h>
bool winLayeredInit(void *hwnd);                                                       // gọi 1 lần sau khi tạo cửa sổ
void winLayeredPresent(void *hwnd, const uint16_t *fb565, int w, int h, int zoom, uint16_t key565);
