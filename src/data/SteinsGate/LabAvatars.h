#pragma once
// SINH bởi scripts/make_lab_avatars.py - đừng sửa tay.
// Avatar thành viên Lab: LAB_AVATARS[i] là của thành viên id i+1 (LabMembers.h). 52x174, indexed 8-bit.
#include <lvgl.h>
#define LAB_AVATAR_COUNT 8
#define LAB_AVATAR_W 52
#define LAB_AVATAR_H 174
extern const lv_img_dsc_t *const LAB_AVATARS[LAB_AVATAR_COUNT];
