import json
import os
import re
import urllib.error
import urllib.parse
import urllib.request

# ====================================
# DÁN YOUTUBE API KEY CỦA CẬU VÀO ĐÂY:
YOUTUBE_API_KEY = ""
# ====================================

QUERY = "cai luong"
MAX_RESULTS = 50
MAX_USED_IDS = 200  # Giới hạn số ID đã dùng để không phình file

TV_IP = "192.168.1.10"
DD_XML_URL = f"http://{TV_IP}:56790/dd.xml"
FALLBACK_APP_URL = f"http://{TV_IP}:56789/apps/"
STATE_FILE = "cai_luong_state.json"


def http_req(method: str, url: str, body: str | None = None, timeout: float = 6.0):
    headers = {"User-Agent": "Amadeus-CaiLuong-DIAL/1.0"}
    data = None
    if body is not None:
        data = body.encode("utf-8")
        headers["Content-Type"] = "text/plain; charset=utf-8"

    req = urllib.request.Request(url, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            text = resp.read().decode("utf-8", errors="replace")
            return resp.status, dict(resp.headers), text
    except urllib.error.HTTPError as e:
        text = e.read().decode("utf-8", errors="replace")
        return e.code, dict(e.headers), text
    except Exception as e:
        return -1, {}, str(e)


def load_state() -> dict:
    if not os.path.exists(STATE_FILE):
        return {"pool": [], "used": []}
    try:
        with open(STATE_FILE, "r", encoding="utf-8") as f:
            data = json.load(f)
            return {
                "pool": list(data.get("pool", [])),
                "used": list(data.get("used", [])),
            }
    except Exception:
        return {"pool": [], "used": []}


def save_state(state: dict) -> None:
    if len(state["used"]) > MAX_USED_IDS:
        state["used"] = state["used"][-MAX_USED_IDS:]
    with open(STATE_FILE, "w", encoding="utf-8") as f:
        json.dump(state, f, ensure_ascii=False, indent=2)


def fetch_cai_luong_ids(api_key: str, query: str = QUERY, max_results: int = MAX_RESULTS) -> list[str]:
    if not api_key or api_key == "AIzaSy...":
        raise RuntimeError("Hay dan YOUTUBE_API_KEY vao dong dau script truoc khi chay.")

    params = urllib.parse.urlencode({
        "part": "snippet",
        "q": query,
        "type": "video",
        "maxResults": max_results,
        "key": api_key,
    })
    url = f"https://www.googleapis.com/youtube/v3/search?{params}"
    status, _, body = http_req("GET", url, timeout=8.0)
    if status != 200:
        raise RuntimeError(f"YouTube search.list loi HTTP {status}: {body[:250]}")

    payload = json.loads(body)
    ids = []
    for item in payload.get("items", []):
        vid = (item.get("id") or {}).get("videoId")
        if vid and len(vid) == 11 and vid not in ids:
            ids.append(vid)
    return ids


def refill_pool_if_needed(state: dict, api_key: str) -> None:
    if state["pool"]:
        return

    print("[POOL] Het pool -> goi YouTube search.list lay them...")
    fetched = fetch_cai_luong_ids(api_key, QUERY, MAX_RESULTS)
    used_set = set(state["used"])
    fresh = [vid for vid in fetched if vid not in used_set]

    if not fresh and fetched:
        print("[POOL] Tat ca ID deu da co trong used -> reset used va nap lai pool.")
        state["used"] = []
        fresh = fetched

    state["pool"] = fresh
    print(f"[POOL] Nap duoc {len(state['pool'])} videoId moi (loc tu {len(fetched)} ket qua).")


def discover_app_url() -> str:
    status, headers, body = http_req("GET", DD_XML_URL, timeout=3.0)
    if status == 200:
        for k, v in headers.items():
            if k.lower() == "application-url":
                url = v.strip()
                return url if url.endswith("/") else url + "/"
        m = re.search(r"<Application-URL>(.*?)</Application-URL>", body, re.IGNORECASE)
        if m:
            url = m.group(1).strip()
            return url if url.endswith("/") else url + "/"
    return FALLBACK_APP_URL


def send_dial_video(video_id: str) -> bool:
    app_base = discover_app_url()
    yt_url = f"{app_base}YouTube"
    payload = f"v={video_id}"
    status, hdr, _ = http_req("POST", yt_url, body=payload, timeout=5.0)
    print(f"[DIAL] POST {yt_url} ({payload}) -> HTTP {status} | Location: {hdr.get('Location')}")
    return status in (200, 201, 204)


def main():
    state = load_state()

    refill_pool_if_needed(state, YOUTUBE_API_KEY)
    if not state["pool"]:
        print("[ERR] Khong co videoId nao de phat.")
        return

    video_id = state["pool"].pop(0)
    state["used"].append(video_id)
    save_state(state)

    print(f"[PLAY] Chon videoId={video_id} | Con lai trong pool={len(state['pool'])}, da dung={len(state['used'])}")
    ok = send_dial_video(video_id)
    print("[RESULT] Phat thanh cong!" if ok else "[RESULT] TV khong phan hoi thanh cong.")


if __name__ == "__main__":
    main()
