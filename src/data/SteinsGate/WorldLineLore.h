#ifndef WORLD_LINE_LORE_H
#define WORLD_LINE_LORE_H

#include "FgPlatform.h"
#include <cstdio>

// Cấu trúc một nút không-thời gian (World Line Matrix Node)
struct WorldLineNode {
    const char* div;
    const char* title;
    const char* desc;
};

class WorldLineLore {
public:
    static constexpr uint8_t WORLD_LINE_COUNT = 11;

private:
    uint8_t currentWLIndex = 0; // Mặc định khởi tạo tại index 0 (1.130205 - Beta)

    WorldLineLore() = default;
    WorldLineLore(const WorldLineLore&) = delete;
    WorldLineLore& operator=(const WorldLineLore&) = delete;

    // Trên ESP32, mảng static const chứa string literal tự nằm trong Flash (.rodata)
    // Đặt trong hàm static để không bị nhân bản khi #include ở nhiều file .cpp
    static const WorldLineNode* getMatrix() {
        static const WorldLineNode matrix[WORLD_LINE_COUNT] = {
            { "1.130205", "Beta: Initial Beta Attractor",      "Dòng thời gian Beta nền tảng trước khi can thiệp sâu vào thời gian, nơi bóng mây Thế chiến III đè nặng và SERN chưa nắm quyền kiểm soát tuyệt đối." },
            { "0.571024", "Alpha: Initial Alpha Attractor",    "Điểm rẽ nhánh đầu tiên sang trường hội tụ Alpha ngay sau khi D-Mail đầu tiên bị hệ thống Echelon của SERN đánh chặn và ghi nhận." },
            { "0.571015", "Alpha: Lotto 6 Windfall",           "Hệ quả dây chuyền từ D-Mail trúng số độc đắc, làm biến đổi dòng tiền cá nhân và tạo ra những dịch chuyển nhân quả tinh vi quanh Lab." },
            { "0.523299", "Alpha: Moeka & IBN 5100 Hunt",      "Dòng thời gian bị cuốn theo cuộc truy lùng gắt gao chiếc máy tính cổ IBN 5100 của Moeka nhằm giải mã cơ sở dữ liệu tối mật của SERN." },
            { "0.456903", "Alpha: Lukako Gender Shift",        "Biến thiên phát sinh khi mẹ của Ruka nhận được D-Mail tư vấn chế độ ăn uống, làm xoay chuyển yếu tố sinh học trong toàn bộ chuỗi sự kiện." },
            { "0.409420", "Alpha: Faris & Moe Metropolis",     "Akihabara biến đổi thành thủ phủ văn hóa moe và trò chơi theo tầm nhìn của Faris sau khi D-Mail làm lệch quỹ đạo của cha cô." },
            { "0.337187", "Alpha: SERN Dystopia",              "Tương lai năm 2036 u ám dưới ách thống trị độc tài của SERN, nơi mạng lưới giám sát và cỗ máy thời gian giam cầm toàn bộ nhân loại." },
            { "0.571024", "Alpha: Re-Alpha Anchor",            "Khoảnh khắc bật ngược trở lại điểm neo Alpha sau chuỗi nỗ lực hủy bỏ các D-Mail trước đó nhưng chưa chạm tới ngưỡng thoát ly." },
            { "1.130242", "Beta: Re-Beta War Shift",           "Sự dịch chuyển của nhánh Beta khi các điều kiện xúc tác thay đổi, đẩy cuộc chạy đua vũ trang cỗ máy thời gian leo thang theo hướng khác." },
            { "1.129848", "Beta: Steins;Gate 0 (Amadeus)",     "Thế giới trầm mặc nơi Okabe từ bỏ việc cứu quá khứ và đối thoại cùng hệ thống AI Amadeus lưu giữ ký ức của Kurisu giữa bão tố chiến tranh." },
            { "1.048596", "Steins;Gate: World of Salvation",   "Điểm hội tụ tối thượng vượt qua cả Alpha lẫn Beta, nơi mọi thành viên Lab đều được cứu sống và bước vào tương lai bình yên.\nEl Psy Kongroo" }
        };
        return matrix;
    }

public:
    static WorldLineLore& getInstance() {
        static WorldLineLore instance;
        return instance;
    }

    // Tiến 1 dòng thời gian (dừng tại 10, việc chuyển màn hình xử lý ở UI)
    void nextWorldLine() {
        if (currentWLIndex < WORLD_LINE_COUNT - 1) {
            currentWLIndex++;
        }
    }

    // Lùi 1 dòng thời gian (dừng tại 0)
    void prevWorldLine() {
        if (currentWLIndex > 0) {
            currentWLIndex--;
        }
    }

    void setIndex(uint8_t index) {
        if (index >= WORLD_LINE_COUNT) index = WORLD_LINE_COUNT - 1;
        currentWLIndex = index;
    }

    uint8_t getCurrentIndex() const {
        return currentWLIndex;
    }

    bool isFirst() const {
        return currentWLIndex == 0;
    }

    bool isLast() const {
        return currentWLIndex >= WORLD_LINE_COUNT - 1;
    }

    // Trả về tham chiếu trực tiếp (tiện cho LVGL không cần cấp phát buffer phụ)
    const WorldLineNode& getNode(uint8_t index) const {
        if (index >= WORLD_LINE_COUNT) index = WORLD_LINE_COUNT - 1;
        return getMatrix()[index];
    }

    const WorldLineNode& getCurrentNode() const {
        return getNode(currentWLIndex);
    }

    // Giữ lại hàm copy ra buffer nhưng có kiểm tra kích thước an toàn
    void getLore(uint8_t index, char* outDiv, size_t divSize,
                 char* outTitle, size_t titleSize,
                 char* outDesc, size_t descSize) const {
        const WorldLineNode& node = getNode(index);

        if (outDiv && divSize > 0)     snprintf(outDiv, divSize, "%s", node.div);
        if (outTitle && titleSize > 0) snprintf(outTitle, titleSize, "%s", node.title);
        if (outDesc && descSize > 0)   snprintf(outDesc, descSize, "%s", node.desc);
    }
};

#endif