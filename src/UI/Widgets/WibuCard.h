#pragma once
// ============================================================================
// WibuCard - hiển thị một thẻ luật Wibu (dùng ở SummonScreen và SummonCards).
// Kiểu thẻ (viền 1 px, bo nhẹ, nền mờ WIBU_CARD_BG_OPA, màu theo độ hiếm) lấy từ macro trong data/WibuLaws.h.
//   create()    : hộp thẻ rỗng (clickable, không cuộn)
//   fillBig()   : thẻ lớn  (đầu thẻ: độ hiếm [id] Phần; góc phải: NEW / xN; chủ đề chạy chữ; nội dung luật)
//   fillTile()  : ô nhỏ    (độ hiếm [id] + NEW / xN), dùng khi hiện nhiều thẻ một lúc
// fillBig/fillTile xóa con cũ của hộp rồi dựng lại, nên một hộp có thể tái sử dụng cho thẻ khác (tiết kiệm RAM LVGL).
// ============================================================================
#include <lvgl.h>
#include "data/WibuLaws.h"

namespace WibuCard {
lv_obj_t *create(lv_obj_t *parent, int x, int y, int w, int h);
void fillBig(lv_obj_t *card, int idx, int count, bool isNew);
// Như fillBig nhưng dựng lại thẻ một lần nữa sau ~60 ms (lần dựng đầu có lúc chưa hiện avatar + chữ cho tới khi vẽ lại). Chỉ một thẻ chờ tại một thời điểm.
void fillBigKick(lv_obj_t *card, int idx, int count, bool isNew);
void fillTile(lv_obj_t *card, int idx, int count, bool isNew);
}
