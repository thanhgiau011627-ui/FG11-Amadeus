package com.example.data

data class WorldLineNode(
    val divergence: String,
    val title: String,
    val description: String
)

object WorldLineLoreRepo {
    val nodes: List<WorldLineNode> = listOf(
        WorldLineNode(
            "1.130205",
            "Beta: Initial Beta Attractor",
            "Dòng thời gian Beta nền tảng trước khi can thiệp sâu vào thời gian, nơi bóng mây Thế chiến III đè nặng và SERN chưa nắm quyền kiểm soát tuyệt đối."
        ),
        WorldLineNode(
            "0.571024",
            "Alpha: Initial Alpha Attractor",
            "Điểm rẽ nhánh đầu tiên sang trường hội tụ Alpha ngay sau khi D-Mail đầu tiên bị hệ thống Echelon của SERN đánh chặn và ghi nhận."
        ),
        WorldLineNode(
            "0.571015",
            "Alpha: Lotto 6 Windfall",
            "Hệ quả dây chuyền từ D-Mail trúng số độc đắc, làm biến đổi dòng tiền cá nhân và tạo ra những dịch chuyển nhân quả tinh vi quanh Lab."
        ),
        WorldLineNode(
            "0.523299",
            "Alpha: Moeka & IBN 5100 Hunt",
            "Dòng thời gian bị cuốn theo cuộc truy lùng gắt gao chiếc máy tính cổ IBN 5100 của Moeka nhằm giải mã cơ sở dữ liệu tối mật của SERN."
        ),
        WorldLineNode(
            "0.456903",
            "Alpha: Lukako Gender Shift",
            "Biến thiên phát sinh khi mẹ của Ruka nhận được D-Mail tư vấn chế độ ăn uống, làm xoay chuyển yếu tố sinh học trong toàn bộ chuỗi sự kiện."
        ),
        WorldLineNode(
            "0.409420",
            "Alpha: Faris & Moe Metropolis",
            "Akihabara biến đổi thành thủ phủ văn hóa moe và trò chơi theo tầm nhìn của Faris sau khi D-Mail làm lệch quỹ đạo của cha cô."
        ),
        WorldLineNode(
            "0.337187",
            "Alpha: SERN Dystopia",
            "Tương lai năm 2036 u ám dưới ách thống trị độc tài của SERN, nơi mạng lưới giám sát và cỗ máy thời gian giam cầm toàn bộ nhân loại."
        ),
        WorldLineNode(
            "0.571024",
            "Alpha: Re-Alpha Anchor",
            "Khoảnh khắc bật ngược trở lại điểm neo Alpha sau chuỗi nỗ lực hủy bỏ các D-Mail trước đó nhưng chưa chạm tới ngưỡng thoát ly."
        ),
        WorldLineNode(
            "1.130242",
            "Beta: Re-Beta War Shift",
            "Sự dịch chuyển của nhánh Beta khi các điều kiện xúc tác thay đổi, đẩy cuộc chạy đua vũ trang cỗ máy thời gian leo thang theo hướng khác."
        ),
        WorldLineNode(
            "1.129848",
            "Beta: Steins;Gate 0 (Amadeus)",
            "Thế giới trầm mặc nơi Okabe từ bỏ việc cứu quá khứ và đối thoại cùng hệ thống AI Amadeus lưu giữ ký ức của Kurisu giữa bão tố chiến tranh."
        ),
        WorldLineNode(
            "1.048596",
            "Steins;Gate: World of Salvation",
            "Điểm hội tụ tối thượng vượt qua cả Alpha lẫn Beta, nơi mọi thành viên Lab đều được cứu sống và bước vào tương lai bình yên.\nEl Psy Kongroo"
        )
    )
}
