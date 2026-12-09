#ifndef XPT2046_SOFT_H
#define XPT2046_SOFT_H

#include "FgPlatform.h"

// Đọc cảm ứng XPT2046 bằng bit-bang (không dùng phần cứng SPI), để bus VSPI dành riêng cho thẻ SD.
// Giao diện giống XPT2046_Touchscreen đủ để thay trong DisplayDevice: begin(), setRotation(), touched(), getPoint().
struct TS_Point {
    int16_t x = 0, y = 0, z = 0;
};

class XPT2046Soft {
public:
    XPT2046Soft(uint8_t clk, uint8_t miso, uint8_t mosi, uint8_t cs, uint8_t irq)
        : pClk(clk), pMiso(miso), pMosi(mosi), pCs(cs), pIrq(irq) {}

    void begin() {
        pinMode(pClk, OUTPUT);
        pinMode(pMosi, OUTPUT);
        pinMode(pCs, OUTPUT);
        pinMode(pMiso, INPUT);
        pinMode(pIrq, INPUT);          // GPIO36 chỉ vào, không có pull-up nội: module CYD đã có sẵn
        digitalWrite(pCs, HIGH);
        digitalWrite(pClk, LOW);
    }
    void setRotation(uint8_t r) { rot = r & 3; }

    // IRQ kéo xuống thấp khi có chạm; sau đó đọc thử để loại nhiễu
    bool touched() {
        if (digitalRead(pIrq) != LOW) return false;
        return sample();
    }
    TS_Point getPoint() { return last; }

private:
    uint8_t pClk, pMiso, pMosi, pCs, pIrq;
    uint8_t rot = 1;
    TS_Point last;

    // Gửi 1 byte lệnh rồi nhận 16 xung: [bit rỗng][12 bit dữ liệu][3 bit đệm]. Chế độ SPI 0:
    // chip đổi bit DOUT ở sườn xuống, ta đọc ở sườn lên (đọc lúc CLK đang cao).
    uint16_t xfer(uint8_t cmd) {
        uint16_t v = 0;
        for (int i = 7; i >= 0; i--) {
            digitalWrite(pMosi, (cmd >> i) & 1);
            delayMicroseconds(1);
            digitalWrite(pClk, HIGH);
            delayMicroseconds(1);
            digitalWrite(pClk, LOW);
        }
        delayMicroseconds(1);
        for (int i = 0; i < 16; i++) {
            digitalWrite(pClk, HIGH);
            delayMicroseconds(1);
            v = (v << 1) | (digitalRead(pMiso) ? 1 : 0);
            digitalWrite(pClk, LOW);
            delayMicroseconds(1);
        }
        return (v >> 3) & 0x0FFF;      // bỏ 3 bit đệm; còn [rỗng][12 bit] -> lấy 12 bit
    }
    static uint16_t median3(uint16_t a, uint16_t b, uint16_t c) {
        if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
        if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
        return c;
    }

    bool sample() {
        uint16_t xs[3], ys[3];
        digitalWrite(pCs, LOW);
        xfer(0x90);                    // bỏ lần đo đầu (hay nhiễu)
        for (int i = 0; i < 3; i++) {
            xs[i] = xfer(0x90);        // x của XPT2046_Touchscreen = kênh lệnh 0x90 (A2A1A0=001)
            ys[i] = xfer(0xD0);        // y của XPT2046_Touchscreen = kênh lệnh 0xD0 (A2A1A0=101)
        }
        xfer(0x00);                    // chuẩn bị tắt, giữ PENIRQ bật
        digitalWrite(pCs, HIGH);

        uint16_t rx = median3(xs[0], xs[1], xs[2]);
        uint16_t ry = median3(ys[0], ys[1], ys[2]);
        if (rx < 50 || ry < 50 || rx > 4050 || ry > 4050) return false;   // chạm hụt/nhiễu

        int16_t x, y;
        switch (rot) {                 // trùng với XPT2046_Touchscreen::setRotation
            case 0:  x = 4095 - ry; y = rx; break;
            case 1:  x = rx;        y = ry; break;
            case 2:  x = ry;        y = 4095 - rx; break;
            default: x = 4095 - rx; y = 4095 - ry; break;
        }
        last.x = x; last.y = y; last.z = 1000;
        return true;
    }
};

#endif