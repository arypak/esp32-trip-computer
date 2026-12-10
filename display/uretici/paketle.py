#!/usr/bin/env python3
# Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

"""arayuz.swift ciktisindan DWIN_SET klasoru ve ESP32 basligi uretir.

Kullanim: python3 paketle.py <build_klasoru> <DWIN_SET_cikis> <baslik.h>

Dosya bicimleri DGUS'un urettigi orneklerle (ilk_deneme/referans_DWIN_SET) dogrulandi:
  ICL : "DGUS_3" + CRC16/MODBUS(LE, bayt 8..son) + (boy-8, BE32) + 0x04 + max_id(BE16) + 0x00
        + max_id+1 adet BE32 ofset + bloklar [w h hl dl] + JPEG (SOS 4'e hizali) + dolgu + 8 sifir
  14  : 0x14 "DGUS_2" 0x10 + max_sayfa(BE16) + 6 sifir + 4092 x [adet(1) ofset(3)] + 32 baytlik kayitlar + 32 x FF
  13  : kayitlar + FF FF (dokunma kontrolu yok; dokunmayi ESP32 0x0016'dan okur)
"""
import io, json, os, struct, sys
from PIL import Image

JPEG_KALITE = 90
# Acilis animasyonu kutuphaneleri: hareketli karede kalite farki gorunmuyor, 23.ICL 9 bloga sigmali
ANIM_KALITE = 82
# ICL numarasi -> kullanabilecegi son blok (22 sabit ayar dosyasi, 32 arka planlar)
ICL_SON_BLOK = {16: 21, 23: 31, 32: 35, 36: 39, 40: 63}


def crc16_modbus(b):
    c = 0xFFFF
    for x in b:
        c ^= x
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
    return c


def jpeg_temizle(d):
    """SOI ... SOS basligi (hl) ve entropi verisi. APP1-15 ve COM atilir; sadece baseline."""
    assert d[:2] == b'\xff\xd8', 'JPEG degil'
    out = bytearray(b'\xff\xd8')
    i = 2
    sof0 = False
    while True:
        assert d[i] == 0xFF, 'segment bekleniyordu @%d' % i
        m = d[i + 1]
        n = struct.unpack('>H', d[i + 2:i + 4])[0]
        seg = d[i:i + 2 + n]
        if m == 0xC0:
            sof0 = True
        if m in (0xC1, 0xC2, 0xC3, 0xC5, 0xC6, 0xC7, 0xC9, 0xCA, 0xCB, 0xCD, 0xCE, 0xCF):
            raise ValueError('baseline olmayan JPEG (SOF%02X)' % m)
        if m == 0xDA:
            assert sof0, 'SOF0 yok'
            return bytes(out), bytes(seg), d[i + 2 + n:]
        if (0xE1 <= m <= 0xEF) or m == 0xFE:
            pass  # EXIF, ICC, yorum: at
        else:
            out += seg
        i += 2 + n


def icl_blok(jpg):
    bas, sos, veri = jpeg_temizle(jpg)
    # SOF0: boy ve en
    k = bas.find(b'\xff\xc0')
    h, w = struct.unpack('>HH', bas[k + 5:k + 9])
    # Tarama verisi blok icinde 4'e hizali baslasin: SOS'un sonuna sifir ekle, uzunlugu buyut
    hl = len(bas) + len(sos)
    r = (10 + hl) % 4
    if r:
        ek = 4 - r
        n = struct.unpack('>H', sos[2:4])[0] + ek
        sos = sos[:2] + struct.pack('>H', n) + sos[4:] + b'\x00' * ek
        hl += ek
    # Veri + EOI, 4'e tamamla, sonra 8 sifir
    r = (10 + hl + len(veri)) % 4
    veri = veri + b'\x00' * ((4 - r) % 4) + b'\x00' * 8
    return struct.pack('>HHHI', w, h, hl, len(veri)) + bas + sos + veri, w, h


# Ikon listesine (dosya basindaki ofset tablosu) sabit yer: yeni ikon eklenince tablo uzayip arkasindaki
# butun resimleri kaydirmasin. Yoksa WiFi ile yazarken (wifi_yaz.py, 32 KB bloklar) tek ikon eklemek bile
# butun dosyayi degistiriyordu (2026-12-09: 40.ICL'de 5 ikon -> 145 blogun hepsi). Kullanilmayan girisler 0
# (DGUS da eksik numaralara 0 yazar); dosya basi (blok 0), CRC ve sona eklenenler degisir.
ICL_TABLO = {16: 128, 32: 64, 40: 4096}


def icl_yaz(resimler, yol, tablo=0):
    """resimler: {id: jpeg_bayt}; tablo: ofset tablosu en az bu kadar giris (yer ayirma)"""
    max_id = max(max(resimler), tablo - 1)
    bas = 16 + 4 * (max_id + 1)
    ofsetler = [0] * (max_id + 1)
    govde = bytearray()
    for i in sorted(resimler):
        blok, w, h = icl_blok(resimler[i])
        assert len(blok) <= 253942, 'ikon %d cok buyuk (%d bayt)' % (i, len(blok))
        ofsetler[i] = bas + len(govde)
        govde += blok
    toplam = bas + len(govde)
    d = bytearray(b'DGUS_3\x00\x00')
    d += struct.pack('>I', toplam - 8)
    d += bytes([4]) + struct.pack('>H', max_id) + b'\x00'
    for o in ofsetler:
        d += struct.pack('>I', o)
    d += govde
    d[6:8] = struct.pack('<H', crc16_modbus(bytes(d[8:])))
    open(yol, 'wb').write(d)
    return len(d)


def w16(v):
    return struct.pack('>H', v & 0xFFFF)


def kayit(c):
    t = c['type']
    if t == 'art':
        b = (w16(0x5A03) + w16(c['sp']) + w16(0x0009) + w16(c['vp']) + w16(c['x']) + w16(c['y']) + w16(c['icon0'])
             + bytes([c['lib'], c['mode'], c['int'], c['dec'], c['vpmode'], c['align'], 0, 0, 0, 0]))
    elif t == 'varicon':
        b = (w16(0x5A00) + w16(c['sp']) + w16(0x000A) + w16(c['vp']) + w16(c['x']) + w16(c['y'])
             + w16(c['vmin']) + w16(c['vmax']) + w16(c['iconmin']) + w16(c['iconmax'])
             + bytes([c['lib'], c['mode'], 0, 0, 0, c.get('filter', 0)]))   # mod 0 = seffaf, filtre esigi 0x01-0x3F
    elif t == 'bar':
        b = (w16(0x5A23) + w16(c['sp']) + w16(0x000D) + w16(c['vp']) + w16(c['xs']) + w16(c['ys']) + w16(c['xe']) + w16(c['ye'])
             + w16(c['border']) + w16(c['fg']) + w16(c['bg']) + w16(c['vmax']) + w16(c['vmin'])
             + bytes([c['mode'], c['dir'], 0, 0]) + w16(0))
    else:
        raise ValueError(t)
    assert len(b) <= 32, (t, len(b))
    return b + b'\x00' * (32 - len(b))


def yaz14(sayfalar, yol):
    max_sayfa = max(sayfalar)
    d = bytearray(b'\x14DGUS_2\x10') + w16(max_sayfa) + b'\x00' * 6
    veri = bytearray()
    index = []
    for p in range(4092):
        ks = sayfalar.get(p, [])
        assert len(ks) <= 255
        index.append((len(ks), 0x4000 + len(veri)))
        for c in ks:
            veri += kayit(c)
    for n, o in index:
        d += bytes([n]) + o.to_bytes(3, 'big')
    assert len(d) == 0x4000
    d += veri + b'\xff' * 32
    open(yol, 'wb').write(d)
    return len(d)


def baslik(j, yol):
    L = ['// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer', '// Copyright (C) 2026 Arda', '// SPDX-License-Identifier: GPL-3.0-or-later', '',
         '// paketle.py tarafindan uretildi; elle degistirme.', '#pragma once', '#include <stdint.h>', '']
    L.append('#define DWIN_ICON_LIB  40')
    L.append('#define DWIN_ARC_N     %d' % j['arc_n'])
    L.append('')
    for k, v in sorted(j['vp'].items(), key=lambda x: x[1]):
        L.append('#define VP_%-22s 0x%04X' % (k.upper(), v))
    L.append('')
    for k, v in sorted(j['sp'].items(), key=lambda x: x[1]):
        L.append('#define SP_%-22s 0x%04X' % (k.upper(), v))
    for k, v in sorted(j.get('iconbases', {}).items()):
        L.append('#define ICON_%-20s %d' % (k.upper(), v))
    for k, v in sorted(j.get('defines', {}).items()):
        if k != 'DWIN_ARC_N':
            L.append('#define %-25s %d' % (k, v))
    L.append('')
    L.append('struct DwinDigits { uint16_t icon0; uint8_t h; uint8_t w[12]; };   // [0-9 - .]')
    for k, v in sorted(j['digits'].items()):
        L.append('static const DwinDigits DIG_%s = { %d, %d, { %s } };' % (k.upper(), v['icon0'], v['h'], ', '.join(str(x) for x in v['w'])))
    tb = j.get('tablolar')
    if tb:
        L.append('')
        L.append('// Tablolar (arayuz.swift): yay karolari, hazir renk kombinasyonlari')
        for ad, v in sorted(tb.items()):
            if v and isinstance(v[0], list):
                assert all(0 <= x < 256 for r in v for x in r)
                rows = ['{ %s }' % ', '.join(str(x) for x in r) for r in v]
                L.append('static const uint8_t %s[%d][%d] = {\n  %s\n};' % (ad, len(v), len(v[0]), ',\n  '.join(rows)))
            else:
                assert all(0 <= x < 256 for x in v)
                L.append('static const uint8_t %s[%d] = { %s };' % (ad, len(v), ', '.join(str(x) for x in v)))
    a = j.get('acilis')
    if a:
        L.append('')
        L.append('// Acilis animasyonu: 10 ms adimli kare tablolari (acilis.swift)')
        L.append('#define ACILIS_SURE_MS   %d' % a['sure_ms'])
        L.append('#define ACILIS_ADIM_N    %d' % len(a['sol']))
        L.append('#define ACILIS_SOL_SON   %d' % a['sol_son'])
        L.append('#define ACILIS_SAG_SON   %d' % a['sag_son'])
        L.append('#define ACILIS_ROZET_SON %d' % a['rozet_son'])
        for ad in ('sol', 'sag', 'rozet'):
            v = a[ad]
            assert max(v) < 256
            satirlar = [', '.join(str(x) for x in v[i:i + 24]) for i in range(0, len(v), 24)]
            L.append('static const uint8_t ACILIS_%s[%d] = {\n  %s\n};' % (ad.upper(), len(v), ',\n  '.join(satirlar)))
    open(yol, 'w').write('\n'.join(L) + '\n')


# Ayni VP kelimesini iki farkli degisken kullanmasin: 32 bitlik sanatsal degisken (vpmode 1 / 6) iki kelime,
# 64 bit (4) dort kelime kaplar. Ayni taban adresi paylasan kontroller (ayni deger, cok sayfa) sorun degil.
# 2026-12-09: surum (0x52CA, 32 bit) ikinci kelimesi yuzde ortusuyle (0x52CB) cakisti, ikisi titredi.
def vp_cakisma_denetle(j):
    sahip = {}
    for s in j['pages']:
        for c in s['controls']:
            n = 4 if (c['type'] == 'art' and c.get('vpmode') == 4) else 2 if (c['type'] == 'art' and c.get('vpmode') in (1, 6)) else 1
            for k in range(n):
                sahip.setdefault(c['vp'] + k, set()).add(c['vp'])
    hatalar = ['0x%04X: %s' % (w, ', '.join('0x%04X' % b for b in sorted(t))) for w, t in sorted(sahip.items()) if len(t) > 1]
    assert not hatalar, 'VP cakismasi (kelime: tabanlar):\n  ' + '\n  '.join(hatalar)


def main():
    build, cikis, h = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(cikis, exist_ok=True)
    j = json.load(open(os.path.join(build, 'kontroller.json')))
    vp_cakisma_denetle(j)

    def oku(klasor, kalite):
        # PNG -> baseline JPEG (libjpeg): restart isareti yok, DQT ve DHT ayri segmentler, 4:4:4
        r = {}
        for f in os.listdir(klasor):
            if f.endswith('.png'):
                b = io.BytesIO()
                Image.open(os.path.join(klasor, f)).convert('RGB').save(b, 'JPEG', quality=kalite, subsampling=0,
                                                                        optimize=False, progressive=False)
                d = b.getvalue()
                assert b'\xff\xdd' not in d[:d.find(b'\xff\xda')], 'restart isareti var: ' + f
                r[int(f[:-4])] = d
        return r

    blok = lambda n: (n + 0x3FFFF) // 0x40000
    for no in sorted(ICL_SON_BLOK):
        klasor = os.path.join(build, str(no))
        if not os.path.isdir(klasor):
            continue
        n = icl_yaz(oku(klasor, ANIM_KALITE if no in (23, 36) else JPEG_KALITE), os.path.join(cikis, '%d.ICL' % no), ICL_TABLO.get(no, 0))
        son = no + blok(n) - 1
        print('%d.ICL %d bayt, blok %d..%d (sinir %d)' % (no, n, no, son, ICL_SON_BLOK[no]))
        assert son <= ICL_SON_BLOK[no], '%d.ICL sonraki dosyanin alanina tasiyor' % no
    sayfalar = {s['page']: s['controls'] for s in j['pages']}
    n14 = yaz14(sayfalar, os.path.join(cikis, '14ShowFile.bin'))
    open(os.path.join(cikis, '13TouchFile.bin'), 'wb').write(b'\xff\xff')
    baslik(j, h)
    print('14ShowFile %d bayt' % n14)
    for p in sorted(sayfalar):
        print('  sayfa %d: %d kontrol' % (p, len(sayfalar[p])))


if __name__ == '__main__':
    main()
