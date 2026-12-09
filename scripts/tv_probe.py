#!/usr/bin/env python3
# Dò xem TV LG 43UN7000PTA mở cổng/giao thức điều khiển nào. Chạy trên máy tính cùng WiFi với TV:  python tv_probe.py 192.168.1.10
import socket, sys, urllib.request, urllib.error

IP = sys.argv[1] if len(sys.argv) > 1 else "192.168.1.10"

print("== 1) Cổng TCP ==")
for port, note in [(3000, "webOS SSAP"), (3001, "webOS SSAP (wss)"), (8008, "DIAL/Cast"), (8009, "Chromecast"),
                   (36866, "LG ThinQ/Simple"), (1900, "UPnP"), (9955, "LG"), (9956, "LG"), (8060, "Roku"), (80, "HTTP"), (8080, "HTTP")]:
    s = socket.socket(); s.settimeout(1.2)
    try:
        s.connect((IP, port)); print(f"  MỞ    {port:<6} {note}")
    except Exception:
        print(f"  đóng  {port:<6} {note}")
    finally:
        s.close()

print("\n== 2) SSDP (UPnP / DIAL), nghe 4 giây ==")
STS = ["ssdp:all", "urn:dial-multiscreen-org:service:dial:1", "urn:lge-com:service:webos-second-screen:1"]
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.settimeout(1.0)
for st in STS:
    msg = ("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: %s\r\n\r\n" % st).encode()
    sock.sendto(msg, ("239.255.255.250", 1900))
seen = {}
import time
t0 = time.time()
while time.time() - t0 < 4:
    try:
        data, addr = sock.recvfrom(2048)
    except socket.timeout:
        continue
    if addr[0] != IP:
        continue
    txt = data.decode(errors="replace")
    key = (txt.split("\r\n\r\n")[0])
    if key not in seen:
        seen[key] = 1
        print("  --- từ", addr[0]); print("  " + key.replace("\r\n", "\n  "))
if not seen:
    print("  (TV không trả lời SSDP)")

print("\n== 3) DIAL: Application-URL ==")
app_url = None
for blk in seen:
    for line in blk.split("\r\n"):
        if line.lower().startswith("location:"):
            try:
                r = urllib.request.urlopen(line.split(":", 1)[1].strip(), timeout=3)
                app_url = r.headers.get("Application-URL")
                print("  Application-URL =", app_url)
            except Exception as e:
                print("  không đọc được", e)
if app_url:
    try:
        u = app_url.rstrip("/") + "/YouTube"
        r = urllib.request.urlopen(u, timeout=3)
        print("  GET", u, "->", r.status); print("  " + r.read(400).decode(errors="replace").replace("\n", "\n  "))
    except urllib.error.HTTPError as e:
        print("  GET /YouTube ->", e.code)
    except Exception as e:
        print("  lỗi", e)
print("\nXong. Gửi lại toàn bộ kết quả này cho mình.")
