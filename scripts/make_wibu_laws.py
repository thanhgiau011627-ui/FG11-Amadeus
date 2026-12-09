#!/usr/bin/env python3
"""assets/wibu_laws_v2.json -> src/data/WibuLawsData.{h,cpp} (thẻ luật Wibu nằm trong flash, 0 byte RAM).

  python scripts/make_wibu_laws.py [assets/wibu_laws_v2.json]
      [--rarity-map 1=0,2=1,3=2,4=3,5=4]   part_id -> độ hiếm 0..4 (N,R,SR,SSR,UR)
      [--id-key chapter] [--topic-key topic] [--rule-key rule]   tên trường trong JSON của một thẻ

THÊM THẺ: thêm một đối tượng vào "chapters" của phần mong muốn (id = số "chapter", PHẢI duy nhất), chạy lại script. Xong.
  - Độ hiếm mặc định lấy theo phần (--rarity-map). Muốn một thẻ riêng lẻ khác độ hiếm của phần: thêm trường
    "rarity" vào thẻ đó (số 0..4 hoặc tên N/R/SR/SSR/UR).
  - Thêm phần mới: thêm vào --rarity-map (vd 6=2) hoặc ghi "rarity" ở từng thẻ của phần đó.
  - Kho thẻ người dùng lưu theo ID (không theo thứ tự) nên thêm/bớt/sắp lại thẻ không làm lệch dữ liệu đã lưu.
Em dash (U+2014) không có trong font vietnamese_font nên đổi thành "-". Đừng sửa tay file sinh ra.
"""
import argparse, json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NAMES = ["N", "R", "SR", "SSR", "UR"]


def cstr(s: str) -> str:
    s = s.replace("\u2014", "-").replace("\u2013", "-").replace("\u2019", "'").replace("\u201c", '"').replace("\u201d", '"')
    s = s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
    return '"' + s + '"'


def rarity_of(v):
    if isinstance(v, str):
        if v.upper() not in NAMES:
            raise SystemExit(f'"rarity" lạ: {v!r} (dùng 0..4 hoặc {NAMES})')
        return NAMES.index(v.upper())
    v = int(v)
    if not 0 <= v <= 4:
        raise SystemExit(f'"rarity" ngoài 0..4: {v}')
    return v


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("json", nargs="?", default=str(ROOT / "assets/wibu_laws_v2.json"))
    ap.add_argument("--rarity-map", default="1=0,2=1,3=2,4=3,5=4")
    ap.add_argument("--id-key", default="chapter")
    ap.add_argument("--topic-key", default="topic")
    ap.add_argument("--rule-key", default="rule")
    a = ap.parse_args()
    d = json.load(open(a.json, encoding="utf-8"))
    rmap = {int(k): int(v) for k, v in (kv.split("=") for kv in a.rarity_map.split(","))}
    rows, parts, ids = [], [], set()
    for p in d["parts"]:
        pid = p["part_id"]
        parts.append(p["part_name"])
        for ch in p["chapters"]:
            cid = int(ch[a.id_key])
            if not 0 < cid < 65536:
                raise SystemExit(f"id {cid} ngoài 1..65535")
            if cid in ids:
                raise SystemExit(f"id {cid} bị trùng")
            ids.add(cid)
            if "rarity" in ch:
                r = rarity_of(ch["rarity"])
            elif pid in rmap:
                r = rmap[pid]
            else:
                raise SystemExit(f"Phần {pid} chưa có trong --rarity-map và thẻ {cid} không có trường \"rarity\"")
            rows.append((cid, r, len(parts) - 1, ch[a.topic_key], ch[a.rule_key]))
    counts = [sum(1 for r in rows if r[1] == k) for k in range(5)]
    if not rows:
        raise SystemExit("Không có thẻ nào")

    hdr = f"""// Tự sinh bởi scripts/make_wibu_laws.py từ {Path(a.json).name} - đừng sửa tay.
#pragma once
#include <stdint.h>

#define WIBU_LAW_COUNT   {len(rows)}
#define WIBU_PART_COUNT  {len(parts)}

struct WibuLaw {{
    uint16_t    id;        // số chương, duy nhất: khóa lưu NVS và số hiện trên thẻ
    uint8_t     rarity;    // 0..4 = N, R, SR, SSR, UR
    uint8_t     part;      // chỉ số trong WIBU_PARTS
    const char *topic;
    const char *rule;
}};

extern const char *const WIBU_TITLE;
extern const char *const WIBU_EDITOR;
extern const char *const WIBU_TARGET;
extern const char *const WIBU_PARTS[WIBU_PART_COUNT];
extern const WibuLaw WIBU_LAWS[WIBU_LAW_COUNT];
// Số thẻ mỗi độ hiếm: {", ".join(map(str, counts))}
"""
    body = [f"// Tự sinh bởi scripts/make_wibu_laws.py từ {Path(a.json).name} - đừng sửa tay.",
            '#include "WibuLawsData.h"', ""]
    body.append(f"const char *const WIBU_TITLE  = {cstr(d.get('title',''))};")
    body.append(f"const char *const WIBU_EDITOR = {cstr(d.get('editor',''))};")
    body.append(f"const char *const WIBU_TARGET = {cstr(d.get('target',''))};")
    body.append("const char *const WIBU_PARTS[WIBU_PART_COUNT] = {")
    body += [f"    {cstr(p)}," for p in parts]
    body.append("};\n")
    body.append("const WibuLaw WIBU_LAWS[WIBU_LAW_COUNT] = {")
    for cid, r, pi, t, ru in rows:
        body.append(f"    {{ {cid}, {r}, {pi}, {cstr(t)},\n      {cstr(ru)} }},")
    body.append("};")
    out = ROOT / "src/data"
    out.mkdir(exist_ok=True)
    (out / "WibuLawsData.h").write_text(hdr, encoding="utf-8")
    (out / "WibuLawsData.cpp").write_text("\n".join(body) + "\n", encoding="utf-8")
    size = sum(len(t.encode()) + len(ru.encode()) + 2 for _, _, _, t, ru in rows) + sum(len(p.encode()) + 1 for p in parts) + len(rows) * 16
    print(f"{len(rows)} thẻ, {len(parts)} phần; N/R/SR/SSR/UR = {counts}; ~{size/1024:.1f} KB flash")


if __name__ == "__main__":
    main()
