#!/usr/bin/env python3
"""v2 arayuz sayfalarini uretilmis parcalardan ekrandaki gibi birlestirir (ornek degerlerle).

Kullanim: python3 onizle2.py <uretim_klasoru> <cikis_klasoru>
Gosterge sayfalari birkac renk kombinasyonunda, ayarlar sayfalari bir kez.
Seffaf ikonlar (mod 0) siyahi suzer; ESP32'nin SP ile yaptigi ortalama / kaydirma burada hesaplanir.
"""
import json, os, sys
from PIL import Image

B, O = sys.argv[1], sys.argv[2]
os.makedirs(O, exist_ok=True)
k = json.load(open(B + '/kontroller.json'))
VP, IB, DG, DEF, TB = k['vp'], k['iconbases'], k['digits'], k['defines'], k['tablolar']
HAZIR = TB['RENK_HAZIR']
_cache = {}


def icon(lib, i):
    key = (lib, i)
    if key not in _cache:
        _cache[key] = Image.open('%s/%d/%d.png' % (B, lib, i)).convert('RGB')
    return _cache[key]


def art_text(v, c):
    neg = c['vpmode'] == 0 and v < 0
    s = str(abs(v))
    if c['dec'] > 0:
        s = s.rjust(c['dec'] + 1, '0')
        s = s[:-c['dec']] + '.' + s[-c['dec']:]
    return ('-' if neg else '') + s


def text_w(s, d):
    return sum(d['w'][10] if ch == '-' else d['w'][11] if ch == '.' else d['w'][int(ch)] for ch in s)


def render(page, vals, centered=(), sets=None, ranges=None, xover=None, hane=None):
    """hane: {vp: (tam, ondalik)} ESP32'nin SP+5 ile degistirdigi hane sayisi"""
    sets, ranges, xover, hane = sets or {}, ranges or {}, xover or {}, hane or {}
    img = Image.open('%s/32/%d.png' % (B, page)).convert('RGB')
    ctls = next(p['controls'] for p in k['pages'] if p['page'] == page)
    for c in ctls:
        v = vals.get(c['vp'], 0)
        if c['type'] == 'varicon':
            imin = ranges.get(c['vp'], c['iconmin'])
            if c['vmin'] <= v <= c['vmax']:
                ic = icon(c['lib'], imin + v - c['vmin'])
                pos = (xover.get(c['vp'], c['x']), c['y'])
                if c['mode'] == 0:   # seffaf: esigin ustu cizilir
                    m = ic.convert('L').point(lambda p: 255 if p > 10 else 0)
                    img.paste(ic, pos, m)
                else:
                    img.paste(ic, pos)
        elif c['type'] == 'art':
            if c['vp'] not in vals:
                continue
            d = DG[sets.get(c['vp'], c['set'])]
            if c['vp'] in hane:
                c = dict(c, int=hane[c['vp']][0], dec=hane[c['vp']][1])
            s = art_text(v, c)
            w = text_w(s, d)
            x = c['x'] - w // 2 if c['vp'] in centered else (c['x'] - w if c['align'] == 1 else c['x'])
            for ch in s:
                n = 10 if ch == '-' else 11 if ch == '.' else int(ch)
                img.paste(icon(40, d['icon0'] + n), (x, c['y']))
                x += d['w'][n]
    return img


def karolar(vals, kare, renk):
    for t, s in enumerate(TB['KARO_DURUM_N']):
        vals[VP['karo%d' % t]] = renk * s + TB['KARO_TABLO'][kare][t]


def chrome(vurgu):
    return {VP['tema_sekme']: vurgu, VP['saat0']: 1, VP['saat1']: 4, VP['saat2']: 3, VP['saat3']: 5, VP['saat_iki_nokta']: 1,
            VP['uydu']: 10, VP['aku']: 138}


NBAR, NGAZ = DEF['CUBUK_N'], DEF['GAZ_N']
out = []
for ri in (0, 1, 2, 5):      # BUZ, SIERRA, KOR, NEON
    g, cb, vg = HAZIR[ri]
    # MOTOR
    v = chrome(vg)
    karolar(v, 26, g)
    v.update({VP['motor_skala']: DEF['SKALA_RPM_OFS1'] + (6500 - 4500) // 250, VP['rpm']: 3450, VP['gaz_cubuk']: 4, VP['tps']: 23,
              VP['hiz']: 78, VP['kart0_deger']: 85, VP['kart0_cubuk']: 19, VP['kart1_deger']: 88, VP['kart1_cubuk']: 12,
              VP['kart2_deger']: 36, VP['kart2_cubuk']: 13, VP['kart0_pik']: 112, VP['kart1_pik']: 96, VP['kart2_pik']: 47})
    r = {VP['gaz_cubuk']: IB['gaz'] + cb * NGAZ}
    for n in ('kart0_cubuk', 'kart1_cubuk', 'kart2_cubuk'):
        r[VP[n]] = IB['cubuk'] + cb * NBAR
    out.append(('motor_renk%d' % ri, render(0, v, centered=(VP['rpm'],), ranges=r)))
    if ri == 0:
        # HARITA (INJ DUTY sari alarm), YAKIT, DURUM: ilk kombinasyonla
        v = chrome(vg)
        karolar(v, 28, g)
        v.update({VP['adv']: 185, VP['har_rpm']: 3450, VP['har_kart0_deger']: 72, VP['har_kart0_cubuk']: 19,
                  VP['har_kart1_deger']: 485, VP['har_kart1_cubuk']: 8, VP['har_kart2_kapak']: 1, VP['har_kart2_deger']: 84,
                  VP['har_kart2_cubuk']: 22, VP['har_kart0_pik']: 88, VP['har_kart1_pik']: 612, VP['har_kart2_pik']: 91})
        r = {VP['har_kart0_cubuk']: IB['cubuk'] + cb * NBAR, VP['har_kart1_cubuk']: IB['cubuk'] + cb * NBAR,
             VP['har_kart2_cubuk']: IB['cubuk'] + DEF['PALET_AMBER'] * NBAR}
        out.append(('harita', render(1, v, centered=(VP['adv'],), ranges=r,
                                     sets={VP['har_rpm']: 'mid_acc%d' % vg, VP['har_kart2_deger']: 'card_warn'})))
        v = chrome(vg)
        karolar(v, 17, g)
        v.update({VP['yak_deger']: 84, VP['yak_etiket']: 2, VP['yak_kart0_deger']: 1260, VP['yak_kart1_deger']: 91,
                  VP['yak_kart2_deger']: 1384, VP['sekme_alarm1']: 1})
        out.append(('yakit', render(2, v, centered=(VP['yak_deger'],))))
        v = chrome(vg)
        v.update({VP['durum_isik0']: 1, VP['durum_isik7']: 1, VP['durum_bag']: 1, VP['durum_sayac0']: 15320, VP['durum_sayac1']: 2,
                  VP['durum_sayac2']: 0})
        for i, x in enumerate([38, 72, 100, 100, 185, 1000, 1042]):
            v[VP['durum_tablo%d' % i]] = x
        out.append(('durum', render(3, v)))

        # US: MOTOR boost (psi) ve vakum (inHg), YAKIT MPG
        r = {VP['gaz_cubuk']: IB['gaz'] + cb * NGAZ}
        for n in ('kart0_cubuk', 'kart1_cubuk', 'kart2_cubuk'):
            r[VP[n]] = IB['cubuk'] + cb * NBAR
        for ad, etk, brm, deger, cubuk in (('us_boost', 0, 1, 123, 21), ('us_vakum', 1, 2, 185, 6)):
            v = chrome(vg)
            karolar(v, 26, g)
            v.update({VP['motor_skala']: DEF['SKALA_RPM_OFS1'] + (6500 - 4500) // 250, VP['rpm']: 3450, VP['gaz_cubuk']: 4, VP['tps']: 23,
                      VP['hiz']: 48, VP['hiz_birim']: 1, VP['kart0_etiket']: etk, VP['kart0_birim']: brm, VP['kart0_deger']: deger,
                      VP['kart0_cubuk']: cubuk, VP['kart0_pik']: 162, VP['kart1_birim']: 1, VP['kart1_deger']: 190, VP['kart1_cubuk']: 12,
                      VP['kart1_pik']: 205, VP['kart2_birim']: 1, VP['kart2_deger']: 106, VP['kart2_cubuk']: 13, VP['kart2_pik']: 117})
            out.append(('motor_' + ad, render(0, v, centered=(VP['rpm'],), ranges=r,
                                                hane={VP['kart0_deger']: (2, 1), VP['kart0_pik']: (2, 1)})))
        v = chrome(vg)
        karolar(v, 34, g)
        v.update({VP['yak_deger']: 284, VP['yak_skala']: 2, VP['yak_birim']: 2, VP['yak_etiket']: 2, VP['yak_kart0_deger']: 333,
                  VP['yak_kart0_birim']: 1, VP['yak_kart1_deger']: 259, VP['yak_kart1_birim']: 1, VP['yak_kart2_deger']: 860,
                  VP['yak_kart2_birim']: 1})
        out.append(('yakit_us', render(2, v, centered=(VP['yak_deger'],), hane={VP['yak_kart0_deger']: (1, 2)})))

# AYARLAR
v = {VP['renk_kart1']: 1, VP['ozel_ornek_yay']: 1, VP['ozel_ornek_cubuk']: 0, VP['ozel_ornek_vurgu']: 2}
out.append(('ayar_gorunum', render(5, v)))
oz = [1, 0, 2]
v, xo = {}, {}
for kk, c in enumerate(oz):
    v[VP['ozel_halka%d' % kk]] = c
    v[VP['ozel_ad%d' % kk]] = c
    xo[VP['ozel_halka%d' % kk]] = DEF['OZEL_NOKTA_X0'] + c * DEF['OZEL_NOKTA_DX'] - 24
v.update({VP['ozel_on_yay']: oz[0], VP['ozel_on_cubuk']: oz[1], VP['ozel_on_vurgu']: oz[2]})
out.append(('ayar_ozel', render(6, v, xover=xo)))
out.append(('ayar_ekran', render(7, {VP['ayar_parlaklik']: 7, VP['ayar_parlaklik_yuzde']: 70, VP['ayar_birim']: 1})))
out.append(('ayar_gosterge', render(8, {VP['ayar_rpm_max']: 1, VP['ayar_kirmizi']: 6500, VP['ayar_isik']: 4500}, centered=(VP['ayar_kirmizi'],))))
for ad, us, satirlar in (('ayar_alarmlar', 0, [(1, 6500, None), (1, 105, None), (1, 60, None), (0, 119, -45), (1, 85, None), (1, 150, 128), (0, 120, None)]),
                         ('ayar_alarmlar_us', 1, [(1, 6500, None), (1, 221, None), (1, 140, None), (0, 175, -65), (1, 85, None), (1, 150, 128), (0, 75, None)])):
    v = {}
    for i, (on, hi, lo) in enumerate(satirlar):
        v[VP['liste_anahtar%d' % i]] = on
        v[VP['liste_ust%d' % i]] = hi
        if lo is None:
            v[VP['liste_alt_tire%d' % i]] = 1
        else:
            v[VP['liste_alt%d' % i]] = lo
    for i in (1, 2, 3, 6):
        v[VP['liste_birim%d' % i]] = us
    h = (2, 1) if us else (1, 2)
    out.append((ad, render(9, v, hane={VP['liste_ust3']: h, VP['liste_alt3']: h})))
out.append(('ayar_duzenle', render(10, {VP['duz_ad']: 1, VP['duz_canli']: 88, VP['duz_birim']: 1, VP['duz_anahtar']: 1, VP['duz_kapali0']: 1,
                                         VP['duz_deger1']: 105, VP['duz_ipucu1']: 100, VP['duz_ipucu_etiket1']: 1},
                                        centered=(VP['duz_deger0'], VP['duz_deger1']))))
# MAP sinirlari BOOST olarak (metrik bar): vakum alt siniri eksi
out.append(('ayar_duzenle_map', render(10, {VP['duz_ad']: 3, VP['duz_canli']: -58, VP['duz_birim']: 3, VP['duz_anahtar']: 1,
                                             VP['duz_deger0']: -45, VP['duz_ipucu0']: -25, VP['duz_ipucu_etiket0']: 1,
                                             VP['duz_deger1']: 120, VP['duz_ipucu1']: 100, VP['duz_ipucu_etiket1']: 1},
                                            centered=(VP['duz_deger0'], VP['duz_deger1']),
                                            hane={VP['duz_canli']: (1, 2), VP['duz_deger0']: (1, 2), VP['duz_deger1']: (1, 2),
                                                  VP['duz_ipucu0']: (1, 2), VP['duz_ipucu1']: (1, 2)})))
v = {VP['gps_modul']: 1, VP['gps_cozum']: 3, VP['gps_uydu']: 9, VP['gps_kalite']: 1, VP['gps_dogruluk']: 24, VP['gps_hiz']: 78,
     VP['gps_enlem']: 41012345, VP['gps_boylam']: 28978359, VP['gps_yas']: 2}
for i, d in enumerate([1, 4, 3, 5, 2, 7]):
    v[VP['gps_saat%d' % i]] = d
out.append(('ayar_gps', render(11, v)))
v.update({VP['gps_birim_m']: 1, VP['gps_birim_hiz']: 1, VP['gps_dogruluk']: 79, VP['gps_hiz']: 48})
out.append(('ayar_gps_us', render(11, v)))

for n, im in out:
    im.save('%s/%s.png' % (O, n))
print('onizleme:', O, len(out), 'sayfa')
