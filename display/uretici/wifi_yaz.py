#!/usr/bin/env python3
# Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

"""Ekran dosyalarini WiFi ile yazar (SD kartsiz).

Kullanim: python3 wifi_yaz.py <uretim_klasoru> [adres] [--zorla DOSYA]   adres varsayilan: sierra.local
          --zorla: o dosyanin hepsini gonder (ayni icerikle hatti denemek icin; ornek 13TouchFile.bin)

ESP32 guncelleme modunda olmali (AYARLAR > BAGLANTI > KABLOSUZ GUNCELLEME). Mac ya ESP32'nin agina
(SIERRA-nnnn, adres 192.168.4.1) ya da ESP32'nin baglandigi ev WiFi'si / hotspot'a bagli olmali.

<uretim>/DWIN_SET icindeki her dosya numarasindaki yere yazilir (N.ICL ve NNdosya.bin -> N x 256 KB).
Dosyalar 32 KB bloklara bolunur; ekranda son yazilan kopyayla (display/.yuklenen) ayni olan
bloklar gonderilmez. ESP32 her blogu once ekranin RAM'ine yazar (seri hat 460800; T5L 0x000C ile
gecici, ekran yeniden baslayinca 115200'e doner), geri okuyup karsilastirir, sonra 0x00AA ile flash'a
(~1,9 sn / blok olculdu: yazma 0,7, dogrulama 1,1). Sonunda ekran yeniden baslar. Yazi tipi / sistem bolgesi (13'ten once) yazilmaz.
kart_yaz.sh de SD'ye yazinca .yuklenen'i gunceller: ikisi ayni kopyayi bilir.
"""
import os
import re
import socket
import sys
import time
import urllib.request
import uuid

BLOK = 32768
YUKLENEN = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '.yuklenen')


def dosya_no(ad):
    m = re.match(r'^(\d+)', ad)
    return int(m.group(1)) if m else None


def blok_gonder(adres, no, veri, yuzde):
    sinir = uuid.uuid4().hex
    govde = (('--%s\r\nContent-Disposition: form-data; name="blok"; filename="b.bin"\r\n'
              'Content-Type: application/octet-stream\r\n\r\n') % sinir).encode() + veri + ('\r\n--%s--\r\n' % sinir).encode()
    istek = urllib.request.Request('http://%s/blok?no=%d&yuzde=%d' % (adres, no, yuzde), data=govde, method='POST',
                                   headers={'Content-Type': 'multipart/form-data; boundary=%s' % sinir})
    with urllib.request.urlopen(istek, timeout=30) as r:
        return r.read().decode() == 'ok'


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    argv = sys.argv[1:]
    zorla = set()
    while '--zorla' in argv:
        i = argv.index('--zorla')
        zorla.add(argv[i + 1])
        del argv[i:i + 2]
    kaynak = os.path.join(argv[0], 'DWIN_SET')
    adres = argv[1] if len(argv) > 1 else 'sierra.local'
    # Ad (sierra.local) bir kez cozulur: her istekte mDNS aramasi saniyeler suruyordu
    if not re.match(r'^\d+\.\d+\.\d+\.\d+$', adres):
        try:
            ip = socket.gethostbyname(adres)
        except OSError as e:
            print('adres bulunamadi (%s): ESP32 guncelleme modunda mi?' % e)
            sys.exit(3)
        print('%s -> %s' % (adres, ip))
        adres = ip
    os.makedirs(YUKLENEN, exist_ok=True)

    # Gonderilecek bloklar: (dosya, blok no, veri)
    is_listesi = []
    for ad in sorted(os.listdir(kaynak)):
        no = dosya_no(ad)
        if no is None or ad.startswith('.'):
            continue
        if not 13 <= no <= 63:
            print('atlandi (bolge disi):', ad)
            continue
        yeni = open(os.path.join(kaynak, ad), 'rb').read()
        eski_yol = os.path.join(YUKLENEN, ad)
        eski = open(eski_yol, 'rb').read() if os.path.exists(eski_yol) and ad not in zorla else None
        for i in range((len(yeni) + BLOK - 1) // BLOK):
            parca = yeni[i * BLOK:(i + 1) * BLOK]
            if eski is not None and eski[i * BLOK:(i + 1) * BLOK] == parca:
                continue
            is_listesi.append((ad, no * 8 + i, parca))
    dosyalar = sorted({a for a, _, _ in is_listesi})
    if not is_listesi:
        print('degisen blok yok, ekran guncel')
        return
    print('%d blok (%d KB), %s -> %s, tahmini %.0f sn' % (len(is_listesi), len(is_listesi) * 32, ', '.join(dosyalar),
                                                         adres, len(is_listesi) * 2.0))
    t0 = time.time()
    for k, (ad, no, veri) in enumerate(is_listesi):
        yuzde = (k + 1) * 100 // len(is_listesi)
        tb = time.time()
        for deneme in range(3):
            try:
                if blok_gonder(adres, no, veri, yuzde):
                    break
            except Exception as e:
                print('  blok %d: %s' % (no, e))
            time.sleep(1)
        else:
            print('HATA: blok %d (%s) yazilamadi; ekran yarim kaldi. Tekrar calistir ya da SD kartla yukle.' % (no, ad))
            sys.exit(2)
        print('\r  %3d%%  %s blok %d  (%.1f sn)   ' % (yuzde, ad, no, time.time() - tb), end='', flush=True)
    print('\r  bitti: %d blok, %.0f sn' % (len(is_listesi), time.time() - t0))
    for ad in dosyalar:
        with open(os.path.join(kaynak, ad), 'rb') as f, open(os.path.join(YUKLENEN, ad), 'wb') as g:
            g.write(f.read())
    try:
        urllib.request.urlopen(urllib.request.Request('http://%s/ekran_bitti' % adres, data=b'', method='POST'), timeout=30).read()
    except Exception as e:
        print('yeniden baslatma cevabi gelmedi (%s); ekran 60 sn icinde kendi baslar' % e)
    print('ekran yeniden basliyor')


if __name__ == '__main__':
    main()
