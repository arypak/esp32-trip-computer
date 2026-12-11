#!/usr/bin/env python3
# ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
# Copyright (C) 2026 Arda
# SPDX-License-Identifier: GPL-3.0-or-later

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


def render(page, vals, centered=(), sets=None, ranges=None, xover=None, hane=None, konum=None):
    """hane: {vp: (tam, ondalik)} ESP32'nin SP+5 ile degistirdigi hane sayisi"""
    sets, ranges, xover, hane, konum = sets or {}, ranges or {}, xover or {}, hane or {}, konum or {}
    img = Image.open('%s/32/%d.png' % (B, page)).convert('RGB')
    ctls = next(p['controls'] for p in k['pages'] if p['page'] == page)
    for c in ctls:
        v = vals.get(c['vp'], 0)
        if c['type'] == 'varicon':
            imin = ranges.get(c['vp'], c['iconmin'])
            if c['vmin'] <= v <= c['vmax']:
                ic = icon(c['lib'], imin + v - c['vmin'])
                pos = konum.get(c['vp'], (xover.get(c['vp'], c['x']), c['y']))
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
for ri in (0, 1, 2, 5):      # BUZ, KLASIK, KOR, NEON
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
        v.update({VP['yak_kart0_pik']: 812, VP['yak_kart2_pik']: 486})
        out.append(('yakit', render(2, v, centered=(VP['yak_deger'],))))
        v.update({VP['yak_tutar_tire']: 1, VP['yak_menzil_tire']: 1})
        out.append(('yakit_bos', render(2, v, centered=(VP['yak_deger'],))))
        v = chrome(vg)
        v.update({VP['durum_isik0']: 1, VP['durum_isik7']: 1, VP['durum_bag']: 1, VP['durum_sayac0']: 15320, VP['durum_sayac1']: 2,
                  VP['durum_sayac2']: 0})
        for i, x in enumerate([38, 72, 100, 100, 185, 1000, 1042]):
            v[VP['durum_tablo%d' % i]] = x
        out.append(('durum', render(3, v)))
        s = chrome(vg)
        s.update({VP['sis_yazilim']: 1, VP['sis_reset']: 0, VP['sis_ecu']: 3, VP['sis_gps']: 3, VP['sis_uydu']: 11, VP['sis_wifi']: 0,
             VP['sis_hafiza']: 1, VP['sis_hafiza_mb']: 99, VP['sis_dis']: 1, VP['sis_dis_c']: 127, VP['sis_giris0']: 329,
             VP['sis_giris1']: 41, VP['sis_giris2']: 330, VP['sis_giris3']: 52,
             VP['sis_bakim']: 1, VP['sis_bakim_deger']: 4580, VP['sis_bakim_birim']: 0})
        out.append(('durum_sistem', render(17, s)))
        d = {VP['dolum_secim0']: 1, VP['dolum_litre']: 4327, VP['dolum_birim']: 0, VP['dolum_tutar']: 215440, VP['dolum_durum']: 2,
             VP['dolum_katsayi']: 1075, VP['dolum_adet']: 2, VP['dolum_depo']: 60, VP['dolum_depo_birim']: 0}
        out.append(('dolum', render(18, d)))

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
out.append(('ayar_gosterge', render(8, {VP['ayar_rpm_max']: 1, VP['ayar_kirmizi']: 6500, VP['ayar_isik']: 4500, VP['ayar_demo']: 1},
                                     centered=(VP['ayar_kirmizi'],))))
out.append(('ayar_bakim', render(19, {VP['bak_odo']: 187432, VP['bak_sonraki']: 195000, VP['bak_birim0']: 0, VP['bak_ay_adi']: 2,
                                      VP['bak_ay_yil']: 2027, VP['bak_ara_km']: 10000, VP['bak_ara_ay']: 12, VP['bak_durum']: 1,
                                      VP['bak_kalan']: 7568, VP['bak_kalan_birim']: 0})))
out.append(('ayar_bakim_bos', render(19, {VP['bak_odo']: 0, VP['bak_birim0']: 0, VP['bak_sonraki_tire']: 1, VP['bak_ay_tire']: 1,
                                          VP['bak_ara_km_kapali']: 1, VP['bak_ara_ay_kapali']: 1, VP['bak_durum']: 0,
                                          VP['bak_kalan_birim']: 7, VP['bak_kalan_tire']: 1})))
out.append(('sayi', render(20, {VP['sayi_baslik']: 0, VP['sayi_deger']: 187432, VP['sayi_birim']: 0, VP['sayi_simdi']: 186950})))
out.append(('bakim_uyari', render(21, {VP['uyari_durum']: 1, VP['uyari_deger']: 320, VP['uyari_birim']: 1})))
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

# ---- yeni sayfalar (2026-12-09) ----
import math
def ch(vg=0):
    return chrome(vg)
PC = (DEF['PUSULA_CX'], DEF['PUSULA_CY'], DEF['PUSULA_R'])
def halka(derece, r=None):
    r = r or PC[2]; a = math.radians(derece)
    return (int(round(PC[0] + r * math.sin(a))) - 16, int(round(PC[1] - r * math.cos(a))) - 16)
v = ch()
v.update({VP['yon_harf']: 2, VP['yon_derece']: 45, VP['yon_isaret']: 4, VP['ev_isaret']: 1,
          VP['yol_kart0_deger']: 1234, VP['yol_sure_saat']: 1, VP['yol_sure_dk0']: 2, VP['yol_sure_dk1']: 3, VP['yol_ort']: 64, VP['yol_maks']: 142,
          VP['yol_kart1_deger']: 850, VP['yol_kart1_pik']: 1450, VP['ev_mesafe']: 124,
          VP['yol_kart2_etiket']: 1, VP['yol_kart2_deger']: 7, VP['hava_ikon']: 2, VP['hava_kaynak']: 2, VP['hava_yagis']: 40, VP['basinc']: 1013,
          VP['basinc_egilim']: 3})
for j, d in enumerate([0, 7, 1, 2]): v[VP['gunes_dogus%d' % j]] = d
for j, d in enumerate([1, 6, 4, 1]): v[VP['gunes_batis%d' % j]] = d
out.append(('yolculuk', render(12, v, konum={VP['yon_isaret']: halka(45), VP['ev_isaret']: halka(200)})))
v = ch(); v[VP['yol_kart2_etiket']] = 0; v[VP['yol_kart2_kapak']] = 1; v[VP['yol_kart2_deger']] = 2; v[VP['hava_ikon']] = 9
v[VP['ev_ipucu']] = 1; v[VP['yon_harf']] = 9; v[VP['yon_isaret']] = 99; v[VP['yol_kart1_tire']] = 1; v[VP['hava_yagis_tire']] = 1; v[VP['basinc_tire']] = 1; v[VP['yon_kapak']] = 1; v[VP['gunes_tire']] = 1
out.append(('yolculuk_buz', render(12, v)))
GC = (DEF['GMETRE_CX'], DEF['GMETRE_CY'], DEF['GMETRE_R'], DEF['GMETRE_MAX_G100'] / 100)
def gnokta(ileri, yanal):
    s = GC[2] / GC[3]
    return (int(round(GC[0] + yanal * s)) - 16, int(round(GC[1] - ileri * s)) - 16)
v = ch()
v.update({VP['g_max_ivme']: 42, VP['g_max_fren']: 95, VP['g_max_sol']: 81, VP['g_max_sag']: 78, VP['g_anlik']: 35, VP['g_nokta']: 0,
          VP['drag_durum']: 5, VP['perf_hz']: 10, VP['drag_sure']: 486, VP['drag_hiz']: 112, VP['drag_rollout']: 1})
son = [486, 912, 856, 1452, 386]; eniyi = [471, None, 842, None, 372]
for i in range(5):
    v[VP['drag_son%d' % i]] = son[i]
    if eniyi[i] is None: v[VP['drag_eniyi_tire%d' % i]] = 1
    else: v[VP['drag_eniyi%d' % i]] = eniyi[i]
v[VP['drag_cikis2']] = 121; v[VP['drag_cikis3']] = 168
out.append(('performans_drag', render(13, v, konum={VP['g_nokta']: gnokta(0.32, 0.18)},
                                      hane={VP['drag_son4']: (3, 1), VP['drag_eniyi4']: (3, 1)})))
v = ch()
v.update({VP['g_max_ivme']: 38, VP['g_max_fren']: 102, VP['g_max_sol']: 94, VP['g_max_sag']: 91, VP['g_anlik']: 88, VP['g_nokta']: 0,
          VP['tur_durum']: 5, VP['perf_hz']: 10, VP['tur_anlik_dk']: 1, VP['tur_anlik_on']: 2, VP['tur_anlik_sn']: 345, VP['tur_sayi']: 3,
          VP['tur_zaman0_dk']: 1, VP['tur_zaman0_on']: 2, VP['tur_zaman0_sn']: 412, VP['tur_zaman1_dk']: 1, VP['tur_zaman1_on']: 2,
          VP['tur_zaman1_sn']: 388, VP['tur_fark']: 24})
out.append(('performans_tur', render(14, v, konum={VP['g_nokta']: gnokta(-0.2, -0.85)})))
v = {VP['bag_gunc']: 1, VP['bag_ag_no']: 4821, VP['bag_sifre']: 73920451, VP['bag_durum']: 2, VP['bag_yuzde_kapak']: 1, VP['bag_hotspot']: 4,
     VP['bag_hava']: 1, VP['bag_hava_dk']: 12, VP['bag_sensor']: 1,
     VP['surum_ana']: 1, VP['surum_alt']: 2, VP['surum_yama']: 2}
out.append(('ayar_baglanti', render(15, v)))
out.append(('ayar_ekran2', render(7, {VP['ayar_parlaklik']: 8, VP['ayar_parlaklik_yuzde']: 80, VP['ayar_gece']: 1, VP['ayar_gece_parlaklik']: 3,
                                      VP['ayar_gece_yuzde']: 30, VP['ayar_birim']: 0})))

for n, im in out:
    im.save('%s/%s.png' % (O, n))
print('onizleme:', O, len(out), 'sayfa')
