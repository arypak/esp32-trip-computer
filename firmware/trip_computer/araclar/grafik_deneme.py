# ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

# Surus grafigi sayfasini Mac'te denemek: grafik_sayfa.h'daki sayfayi (her istekte yeniden okur) ve sahte bir
# 20 dk'lik kaydi (10 Hz, tur guzergah, dur-kalk ve sehirlerarasi, isinma, boost, 20 sn GPS kopmasi) sunar.
#   python3 grafik_deneme.py [port]      ->  http://127.0.0.1:8765/kayit/grafik?no=42   (ABD birimi: &us=1)
# Cihazdakiyle ayni adresler: /kayit/grafik ve /kayit/ham. Liste ve indirme cihazda (kayit.ino).
import http.server, math, os, re, struct, sys

SAYFA_H = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'grafik_sayfa.h')


def sahte_kayit():
    # Sahte surus kaydi (.srk, KayitBaslik 32 + KayitSatir 39 bayt): 20 dk, 10 Hz
    N = 12000
    bas = struct.pack('<4sBBBBHBBBBBIB12s', b'SRK1', 1, 39, 0, 1, 2026, 12, 12, 11, 35, 0, 2000, 0, b'\0' * 12)
    assert len(bas) == 32
    # Guzergah: yuvarlak koseli dikdortgen + iki egri (yaklasik 15 km), bir tur
    pts = []
    for k in range(2000):
        a = k / 2000 * 2 * math.pi
        r = 1 + 0.25 * math.sin(3 * a) + 0.1 * math.cos(7 * a)
        pts.append((39.92 + 0.035 * r * math.sin(a), 32.85 + 0.06 * r * math.cos(a)))
    def uzunluk():
        s = [0.0]
        for i in range(1, len(pts)):
            dy = (pts[i][0] - pts[i-1][0]) * 111320
            dx = (pts[i][1] - pts[i-1][1]) * 111320 * math.cos(math.radians(39.92))
            s.append(s[-1] + math.hypot(dx, dy))
        return s
    S = uzunluk(); TOP = S[-1]
    def konum(m):
        m %= TOP
        lo, hi = 0, len(S) - 1
        while lo < hi:
            md = (lo + hi) // 2
            if S[md] < m: lo = md + 1
            else: hi = md
        return pts[lo]
    rows = []; yol = 0.0; hiz = 0.0
    for i in range(N):
        t = i / 10
        # hiz profili: dur-kalk (ilk 6 dk), sehirlerarasi (6-14 dk), sehir (14-20 dk)
        if t < 360:   hedef = 0 if (t % 90) < 15 else 50 + 10 * math.sin(t / 7)
        elif t < 840: hedef = 105 + 12 * math.sin(t / 23)
        else:         hedef = 0 if (t % 75) < 12 else 45 + 8 * math.sin(t / 5)
        ivme = max(-4.0, min(2.5, (hedef - hiz) * 0.6))
        hiz = max(0.0, hiz + ivme * 0.1 * 3.6 / 3.6)
        yol += hiz / 3.6 * 0.1
        vites = 1 if hiz < 20 else 2 if hiz < 40 else 3 if hiz < 60 else 4 if hiz < 85 else 5
        oran = [0, 120, 70, 48, 36, 29][vites]
        rpm = 850 + 20 * math.sin(t) if hiz < 3 else hiz * oran + 300
        tps = max(0, min(100, 8 + ivme * 25 + (hiz / 4 if hiz > 3 else 0)))
        mapk = 35 + tps * 0.8 + (75 * max(0, ivme) if rpm > 2500 else 0)
        clt = min(92, 40 + t / 8) + (3 * math.sin(t / 40) if t > 400 else 0) + (9 if 700 < t < 760 else 0)
        iat = 28 + 8 * math.sin(t / 300) + (6 if mapk > 120 else 0)
        aku = 14.0 + 0.15 * math.sin(t / 50)
        avans = 12 + min(22, rpm / 250) - (6 if mapk > 120 else 0)
        lph = 0.8 if hiz < 3 else 0.5 + rpm * mapk / 45000
        gps_yok = 5000 <= i < 5200
        la, lo = konum(yol)
        rows.append(struct.pack('<IHHhbBBBHBhBBBHHHiihB',
            2000 + i * 100, int(rpm), int(mapk * 10), int(round(clt)), int(round(iat)), int(tps), int(round(aku * 10)), 75,
            int(250 + tps * 4), int(min(100, rpm / 70)), int(round(avans * 10)), 100, 100, 30, 0x41,
            int(round(lph * 100)), 0xFFFF if gps_yok else int(round(hiz * 10)),
            0 if gps_yok else int(round(la * 1e7)), 0 if gps_yok else int(round(lo * 1e7)), 0 if gps_yok else 900, 0 if gps_yok else 11))
        assert len(rows[-1]) == 39
    return bas + b''.join(rows)


def sayfa():
    return re.search(r'R"SAYFA\((.*)\)SAYFA"', open(SAYFA_H, encoding='utf-8').read(), re.S).group(1).encode('utf-8')


KAYIT = sahte_kayit()


class Sunucu(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.startswith('/kayit/grafik'): self.gonder('text/html; charset=utf-8', sayfa())
        elif self.path.startswith('/kayit/ham'):  self.gonder('application/octet-stream', KAYIT)
        else: self.gonder('text/html; charset=utf-8', b'<a href="/kayit/grafik?no=42">grafik</a> &middot; <a href="/kayit/grafik?no=42&us=1">US</a>')

    def gonder(self, tip, veri):
        self.send_response(200)
        self.send_header('Content-Type', tip)
        self.send_header('Content-Length', str(len(veri)))
        self.end_headers()
        self.wfile.write(veri)

    def log_message(self, *a):
        pass


if __name__ == '__main__':
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
    print('http://127.0.0.1:%d/kayit/grafik?no=42  (%d bayt sahte kayit)' % (port, len(KAYIT)))
    http.server.HTTPServer(('127.0.0.1', port), Sunucu).serve_forever()
