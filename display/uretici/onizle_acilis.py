#!/usr/bin/env python3
# Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

"""Acilis animasyonunu ekranda gorunecegi gibi videoya cevirir (50 kare/sn, 800x480).

Kullanim: python3 onizle_acilis.py <uretim_klasoru> <cikis.mp4>
Kareler ve zaman cizelgesi uret.sh ciktisindan okunur; cubuk ve yuzde sketch'teki formulle cizilir.
Animasyondan sonra 1,5 sn "CORE-8 BEKLENIYOR" durum ekrani gosterilir.
"""
import json, subprocess, sys
from PIL import Image, ImageDraw

B, CIKIS = sys.argv[1], sys.argv[2]
a = json.load(open(B + '/acilis.json'))
k = json.load(open(B + '/kontroller.json'))
ctl = {c['vp']: c for s in k['pages'] if s['page'] == 4 for c in s['controls']}
vp = k['vp']
dig = k['digits']['yuzde_dim']
bar = ctl[vp['acilis_cubuk']]
yuzde = ctl[vp['acilis_yuzde']]
durum = ctl[vp['durum_mesaj']]
ipucu = ctl[vp['demo_ipucu']]
rozet = ctl[vp['acilis_rozet']]

_onbellek = {}
def resim(yol):
    if yol not in _onbellek:
        _onbellek[yol] = Image.open(yol).convert('RGB')
    return _onbellek[yol]

def hex565(v):
    r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
    return (r * 255 // 31, g * 255 // 63, b * 255 // 31)

arka = resim(B + '/32/4.png')
sure = a['sure_ms']
ff = subprocess.Popen(['/opt/homebrew/bin/ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '800x480',
                       '-r', '50', '-i', '-', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-crf', '16', '-movflags', '+faststart', CIKIS],
                      stdin=subprocess.PIPE)
for t in range(0, sure + 1500, 20):
    i = min(t // 10, len(a['sol']) - 1)
    fr = arka.copy()
    d = ImageDraw.Draw(fr)
    if t < sure:
        # cubuk ve yuzde: sketch'teki gibi
        p = min(1.0, t / (sure - 100))
        p = p * p * (3 - 2 * p)
        pct = round(p * 100)
        d.rectangle([bar['xs'], bar['ys'], bar['xe'], bar['ye']], fill=hex565(bar['bg']))
        w = (bar['xe'] - bar['xs'] + 1) * pct // 100
        if w > 0:
            d.rectangle([bar['xs'], bar['ys'], bar['xs'] + w - 1, bar['ye']], fill=hex565(bar['fg']))
        s = str(pct)
        x = yuzde['x'] - sum(dig['w'][int(ch)] for ch in s)
        for ch in s:
            fr.paste(resim('%s/40/%d.png' % (B, dig['icon0'] + int(ch))), (x, yuzde['y']))
            x += dig['w'][int(ch)]
    fr.paste(resim('%s/23/%d.png' % (B, a['sol'][i])), (0, a['bant_y']))
    fr.paste(resim('%s/36/%d.png' % (B, a['sag'][i])), (a['bolme_x'], a['bant_y']))
    r = a['rozet'][i] if t < sure else a['rozet_son']
    if r > 0:
        fr.paste(resim('%s/40/%d.png' % (B, rozet['iconmin'] + r - 1)), (rozet['x'], rozet['y']))
    if t >= sure:
        fr.paste(resim('%s/40/%d.png' % (B, durum['iconmin'])), (durum['x'], durum['y']))
        fr.paste(resim('%s/40/%d.png' % (B, ipucu['iconmin'])), (ipucu['x'], ipucu['y']))
    ff.stdin.write(fr.tobytes())
ff.stdin.close()
ff.wait()
print('video:', CIKIS)
