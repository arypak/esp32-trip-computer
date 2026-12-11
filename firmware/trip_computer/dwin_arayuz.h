// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// paketle.py tarafindan uretildi; elle degistirme.
#pragma once
#include <stdint.h>

#define DWIN_ICON_LIB  40
#define DWIN_ARC_N     61

#define VP_TEMA_SEKME             0x5000
#define VP_GPS                    0x5001
#define VP_AKU                    0x5002
#define VP_AKUBOX                 0x5003
#define VP_VITES_ISIGI            0x5004
#define VP_UYDU                   0x5009
#define VP_SAAT0                  0x500A
#define VP_SAAT1                  0x500B
#define VP_SAAT2                  0x500C
#define VP_SAAT3                  0x500D
#define VP_SAAT_IKI_NOKTA         0x500E
#define VP_RPM                    0x5011
#define VP_TPS                    0x5012
#define VP_HIZ                    0x5013
#define VP_KART0_KAPAK            0x5014
#define VP_KART0_DEGER            0x5015
#define VP_KART0_CUBUK            0x5016
#define VP_KART1_KAPAK            0x5017
#define VP_KART1_DEGER            0x5018
#define VP_KART1_CUBUK            0x5019
#define VP_KART2_KAPAK            0x501A
#define VP_KART2_DEGER            0x501B
#define VP_KART2_CUBUK            0x501C
#define VP_HIZ_TIRE               0x501D
#define VP_MOTOR_SKALA            0x501E
#define VP_GAZ_CUBUK              0x501F
#define VP_ADV                    0x5021
#define VP_HAR_RPM                0x5022
#define VP_HAR_KART0_DEGER        0x5024
#define VP_HAR_KART0_CUBUK        0x5025
#define VP_HAR_KART1_DEGER        0x5027
#define VP_HAR_KART1_CUBUK        0x5028
#define VP_HAR_KART2_KAPAK        0x5029
#define VP_HAR_KART2_DEGER        0x502A
#define VP_HAR_KART2_CUBUK        0x502B
#define VP_HAR_SKALA              0x502C
#define VP_YAK_DEGER              0x5031
#define VP_YAK_TIRE               0x5032
#define VP_YAK_ETIKET             0x5033
#define VP_YAK_KART0_DEGER        0x5035
#define VP_YAK_KART0_TIRE         0x5037
#define VP_YAK_KART1_DEGER        0x5039
#define VP_YAK_KART1_TIRE         0x503B
#define VP_YAK_KART2_DEGER        0x503D
#define VP_YAK_SKALA              0x503E
#define VP_YAK_BIRIM              0x503F
#define VP_DURUM_ISIK0            0x5040
#define VP_DURUM_ISIK1            0x5041
#define VP_DURUM_ISIK2            0x5042
#define VP_DURUM_ISIK3            0x5043
#define VP_DURUM_ISIK4            0x5044
#define VP_DURUM_ISIK5            0x5045
#define VP_DURUM_ISIK6            0x5046
#define VP_DURUM_ISIK7            0x5047
#define VP_DURUM_ISIK8            0x5048
#define VP_DURUM_TABLO0           0x5050
#define VP_DURUM_TABLO1           0x5051
#define VP_DURUM_TABLO2           0x5052
#define VP_DURUM_TABLO3           0x5053
#define VP_DURUM_TABLO4           0x5054
#define VP_DURUM_TABLO5           0x5055
#define VP_DURUM_TABLO6           0x5056
#define VP_DURUM_SAYAC0           0x5058
#define VP_DURUM_SAYAC1           0x505A
#define VP_DURUM_SAYAC2           0x505C
#define VP_DURUM_BAG              0x505E
#define VP_ACILIS_SOL             0x5060
#define VP_ACILIS_SAG             0x5061
#define VP_ACILIS_ROZET           0x5062
#define VP_ACILIS_CUBUK           0x5063
#define VP_ACILIS_YUZDE           0x5064
#define VP_DURUM_MESAJ            0x5065
#define VP_DEMO_IPUCU             0x5066
#define VP_RENK_KART0             0x5070
#define VP_RENK_KART1             0x5071
#define VP_RENK_KART2             0x5072
#define VP_RENK_KART3             0x5073
#define VP_RENK_KART4             0x5074
#define VP_RENK_KART5             0x5075
#define VP_RENK_KART6             0x5076
#define VP_RENK_KART7             0x5077
#define VP_RENK_KART8             0x5078
#define VP_OZEL_ORNEK_YAY         0x5079
#define VP_OZEL_ORNEK_CUBUK       0x507A
#define VP_OZEL_ORNEK_VURGU       0x507B
#define VP_LISTE_ANAHTAR0         0x5080
#define VP_LISTE_ANAHTAR1         0x5081
#define VP_LISTE_ANAHTAR2         0x5082
#define VP_LISTE_ANAHTAR3         0x5083
#define VP_LISTE_ANAHTAR4         0x5084
#define VP_LISTE_ANAHTAR5         0x5085
#define VP_LISTE_ANAHTAR6         0x5086
#define VP_LISTE_UST0             0x5088
#define VP_LISTE_UST1             0x5089
#define VP_LISTE_UST2             0x508A
#define VP_LISTE_UST3             0x508B
#define VP_LISTE_UST4             0x508C
#define VP_LISTE_UST5             0x508D
#define VP_LISTE_UST6             0x508E
#define VP_LISTE_ALT0             0x5090
#define VP_LISTE_ALT1             0x5091
#define VP_LISTE_ALT2             0x5092
#define VP_LISTE_ALT3             0x5093
#define VP_LISTE_ALT4             0x5094
#define VP_LISTE_ALT5             0x5095
#define VP_LISTE_ALT6             0x5096
#define VP_LISTE_UST_TIRE0        0x5098
#define VP_LISTE_UST_TIRE1        0x5099
#define VP_LISTE_UST_TIRE2        0x509A
#define VP_LISTE_UST_TIRE3        0x509B
#define VP_LISTE_UST_TIRE4        0x509C
#define VP_LISTE_UST_TIRE5        0x509D
#define VP_LISTE_UST_TIRE6        0x509E
#define VP_LISTE_ALT_TIRE0        0x50A0
#define VP_LISTE_ALT_TIRE1        0x50A1
#define VP_LISTE_ALT_TIRE2        0x50A2
#define VP_LISTE_ALT_TIRE3        0x50A3
#define VP_LISTE_ALT_TIRE4        0x50A4
#define VP_LISTE_ALT_TIRE5        0x50A5
#define VP_LISTE_ALT_TIRE6        0x50A6
#define VP_DUZ_AD                 0x50A8
#define VP_DUZ_CANLI              0x50A9
#define VP_DUZ_BIRIM              0x50AA
#define VP_DUZ_ANAHTAR            0x50AB
#define VP_DUZ_DEGER0             0x50AC
#define VP_DUZ_KAPALI0            0x50AD
#define VP_DUZ_IPUCU0             0x50AE
#define VP_DUZ_IPUCU_ETIKET0      0x50AF
#define VP_DUZ_DEGER1             0x50B0
#define VP_DUZ_KAPALI1            0x50B1
#define VP_DUZ_IPUCU1             0x50B2
#define VP_DUZ_IPUCU_ETIKET1      0x50B3
#define VP_DUZ_CANLI_TIRE         0x50B4
#define VP_GPS_MODUL              0x50B8
#define VP_GPS_COZUM              0x50B9
#define VP_GPS_UYDU               0x50BA
#define VP_GPS_KALITE             0x50BB
#define VP_GPS_DOGRULUK           0x50BC
#define VP_GPS_DOGRULUK_TIRE      0x50BD
#define VP_GPS_HIZ                0x50BE
#define VP_GPS_HIZ_TIRE           0x50BF
#define VP_GPS_ENLEM              0x50C0
#define VP_GPS_ENLEM_TIRE         0x50C2
#define VP_GPS_BOYLAM             0x50C4
#define VP_GPS_BOYLAM_TIRE        0x50C6
#define VP_GPS_SAAT0              0x50C8
#define VP_GPS_SAAT1              0x50C9
#define VP_GPS_SAAT2              0x50CA
#define VP_GPS_SAAT3              0x50CB
#define VP_GPS_SAAT4              0x50CC
#define VP_GPS_SAAT5              0x50CD
#define VP_GPS_SAAT_TIRE          0x50CE
#define VP_GPS_YAS                0x50D0
#define VP_GPS_YAS_TIRE           0x50D1
#define VP_OZEL_HALKA0            0x50E0
#define VP_OZEL_HALKA1            0x50E1
#define VP_OZEL_HALKA2            0x50E2
#define VP_OZEL_ON_YAY            0x50E3
#define VP_OZEL_ON_CUBUK          0x50E4
#define VP_OZEL_ON_VURGU          0x50E5
#define VP_AYAR_PARLAKLIK         0x50E8
#define VP_AYAR_PARLAKLIK_YUZDE   0x50E9
#define VP_AYAR_RPM_MAX           0x50EA
#define VP_AYAR_KIRMIZI           0x50EB
#define VP_AYAR_ISIK              0x50EC
#define VP_AYAR_BIRIM             0x50ED
#define VP_OZEL_AD0               0x50F0
#define VP_OZEL_AD1               0x50F1
#define VP_OZEL_AD2               0x50F2
#define VP_ETIKET_AVANS           0x50FE
#define VP_ETIKET_BTDC            0x50FE
#define VP_ETIKET_GAZ             0x50FE
#define VP_ETIKET_HAR_RPM         0x50FE
#define VP_ETIKET_RPM             0x50FE
#define VP_ETIKET_TUKETIM         0x50FE
#define VP_KARO0                  0x5100
#define VP_KARO1                  0x5101
#define VP_KARO2                  0x5102
#define VP_KARO3                  0x5103
#define VP_KARO4                  0x5104
#define VP_KARO5                  0x5105
#define VP_KARO6                  0x5106
#define VP_KARO7                  0x5107
#define VP_KARO8                  0x5108
#define VP_KARO9                  0x5109
#define VP_KARO10                 0x510A
#define VP_KARO11                 0x510B
#define VP_KARO12                 0x510C
#define VP_KARO13                 0x510D
#define VP_KARO14                 0x510E
#define VP_KARO15                 0x510F
#define VP_KARO16                 0x5110
#define VP_KARO17                 0x5111
#define VP_KARO18                 0x5112
#define VP_KARO19                 0x5113
#define VP_KARO20                 0x5114
#define VP_KART0_BIRIM            0x5180
#define VP_KART1_BIRIM            0x5181
#define VP_KART2_BIRIM            0x5182
#define VP_YAK_KART0_BIRIM        0x5188
#define VP_YAK_KART1_BIRIM        0x5189
#define VP_YAK_KART2_BIRIM        0x518A
#define VP_YOL_KART0_BIRIM        0x518C
#define VP_YOL_KART1_BIRIM        0x518D
#define VP_YOL_KART2_BIRIM        0x518E
#define VP_KART0_ETIKET           0x5190
#define VP_HIZ_BIRIM              0x5194
#define VP_GPS_BIRIM_M            0x5195
#define VP_GPS_BIRIM_HIZ          0x5196
#define VP_YOL_KART2_ETIKET       0x519E
#define VP_KART0_PIK              0x51A0
#define VP_KART1_PIK              0x51A1
#define VP_KART2_PIK              0x51A2
#define VP_HAR_KART0_PIK          0x51A4
#define VP_HAR_KART1_PIK          0x51A5
#define VP_HAR_KART2_PIK          0x51A6
#define VP_YAK_KART0_PIK          0x51A8
#define VP_YAK_KART2_PIK          0x51AA
#define VP_YOL_KART1_PIK          0x51AD
#define VP_LISTE_BIRIM1           0x51B1
#define VP_LISTE_BIRIM2           0x51B2
#define VP_LISTE_BIRIM3           0x51B3
#define VP_LISTE_BIRIM6           0x51B6
#define VP_SEKME_ALARM0           0x51C0
#define VP_SEKME_ALARM1           0x51C1
#define VP_SEKME_ALARM2           0x51C2
#define VP_SEKME_ALARM3           0x51C3
#define VP_SEKME_ALARM4           0x51C4
#define VP_SEKME_ALARM5           0x51C5
#define VP_YOL_KART0_DEGER        0x5201
#define VP_YOL_KART1_DEGER        0x5205
#define VP_YOL_KART1_TIRE         0x5207
#define VP_YOL_KART2_KAPAK        0x5208
#define VP_YOL_KART2_DEGER        0x5209
#define VP_YOL_KART2_TIRE         0x520B
#define VP_YON_HARF               0x5210
#define VP_YON_DERECE             0x5211
#define VP_YON_ISARET             0x5212
#define VP_EV_ISARET              0x5213
#define VP_YOL_SURE_SAAT          0x5214
#define VP_YOL_SURE_DK0           0x5215
#define VP_YOL_SURE_DK1           0x5216
#define VP_YOL_ORT                0x5217
#define VP_YOL_MAKS               0x5218
#define VP_YOL_HIZ_BIRIM          0x5219
#define VP_EV_MESAFE              0x521A
#define VP_EV_BIRIM               0x521B
#define VP_EV_IPUCU               0x521C
#define VP_HAVA_IKON              0x521D
#define VP_HAVA_KAYNAK            0x521E
#define VP_HAVA_YAGIS             0x521F
#define VP_HAVA_YAGIS_TIRE        0x5220
#define VP_BASINC                 0x5221
#define VP_BASINC_BIRIM           0x5222
#define VP_BASINC_EGILIM          0x5223
#define VP_BASINC_TIRE            0x5224
#define VP_GUNES_DOGUS0           0x5225
#define VP_GUNES_DOGUS1           0x5226
#define VP_GUNES_DOGUS2           0x5227
#define VP_GUNES_DOGUS3           0x5228
#define VP_GUNES_BATIS0           0x5229
#define VP_GUNES_BATIS1           0x522A
#define VP_GUNES_BATIS2           0x522B
#define VP_GUNES_BATIS3           0x522C
#define VP_GUNES_TIRE             0x522D
#define VP_HAVA_ALT               0x522E
#define VP_YON_KAPAK              0x522F
#define VP_G_NOKTA                0x5240
#define VP_G_MAX_IVME             0x5241
#define VP_G_MAX_FREN             0x5242
#define VP_G_MAX_SOL              0x5243
#define VP_G_MAX_SAG              0x5244
#define VP_G_ANLIK                0x5245
#define VP_DRAG_ETIKET0           0x5250
#define VP_DRAG_ETIKET1           0x5251
#define VP_DRAG_ETIKET2           0x5252
#define VP_DRAG_ETIKET3           0x5253
#define VP_DRAG_ETIKET4           0x5254
#define VP_DRAG_SON0              0x5258
#define VP_DRAG_SON1              0x5259
#define VP_DRAG_SON2              0x525A
#define VP_DRAG_SON3              0x525B
#define VP_DRAG_SON4              0x525C
#define VP_DRAG_SON_TIRE0         0x5260
#define VP_DRAG_SON_TIRE1         0x5261
#define VP_DRAG_SON_TIRE2         0x5262
#define VP_DRAG_SON_TIRE3         0x5263
#define VP_DRAG_SON_TIRE4         0x5264
#define VP_DRAG_ENIYI0            0x5268
#define VP_DRAG_ENIYI1            0x5269
#define VP_DRAG_ENIYI2            0x526A
#define VP_DRAG_ENIYI3            0x526B
#define VP_DRAG_ENIYI4            0x526C
#define VP_DRAG_ENIYI_TIRE0       0x5270
#define VP_DRAG_ENIYI_TIRE1       0x5271
#define VP_DRAG_ENIYI_TIRE2       0x5272
#define VP_DRAG_ENIYI_TIRE3       0x5273
#define VP_DRAG_ENIYI_TIRE4       0x5274
#define VP_DRAG_CIKIS2            0x527A
#define VP_DRAG_CIKIS3            0x527B
#define VP_DRAG_CIKIS_TIRE2       0x527E
#define VP_DRAG_CIKIS_TIRE3       0x527F
#define VP_DRAG_DURUM             0x5280
#define VP_PERF_HZ                0x5281
#define VP_DRAG_SURE              0x5282
#define VP_DRAG_HIZ               0x5283
#define VP_DRAG_HIZ_BIRIM         0x5284
#define VP_DRAG_ROLLOUT           0x5285
#define VP_TUR_DURUM              0x5290
#define VP_TUR_ANLIK_DK           0x5291
#define VP_TUR_ANLIK_ON           0x5292
#define VP_TUR_ANLIK_SN           0x5293
#define VP_TUR_SAYI               0x5294
#define VP_TUR_ZAMAN0_DK          0x5295
#define VP_TUR_ZAMAN0_ON          0x5296
#define VP_TUR_ZAMAN0_SN          0x5297
#define VP_TUR_ZAMAN0_TIRE        0x5298
#define VP_TUR_ZAMAN1_DK          0x5299
#define VP_TUR_ZAMAN1_ON          0x529A
#define VP_TUR_ZAMAN1_SN          0x529B
#define VP_TUR_ZAMAN1_TIRE        0x529C
#define VP_TUR_FARK               0x529D
#define VP_TUR_FARK_TIRE          0x529E
#define VP_BAG_GUNC               0x52C0
#define VP_BAG_AG_NO              0x52C1
#define VP_BAG_SIFRE              0x52C2
#define VP_BAG_DURUM              0x52C4
#define VP_BAG_YUZDE              0x52C5
#define VP_BAG_HOTSPOT            0x52C6
#define VP_BAG_HAVA               0x52C7
#define VP_BAG_HAVA_DK            0x52C8
#define VP_BAG_SENSOR             0x52C9
#define VP_BAG_KAPAK              0x52CC
#define VP_BAG_HAVA_KAPAK         0x52CD
#define VP_BAG_YUZDE_KAPAK        0x52CE
#define VP_SURUM_ANA              0x52D0
#define VP_SURUM_ALT              0x52D1
#define VP_SURUM_YAMA             0x52D2
#define VP_SURUM_NOKTA1           0x52D3
#define VP_SURUM_NOKTA2           0x52D3
#define VP_AYAR_GECE              0x52E0
#define VP_AYAR_GECE_PARLAKLIK    0x52E1
#define VP_AYAR_GECE_YUZDE        0x52E2
#define VP_SES_ANAHTAR            0x52E8
#define VP_KAYIT_ANAHTAR          0x52F0
#define VP_KAYIT_DURUM            0x52F1
#define VP_KAYIT_DK               0x52F2
#define VP_KAYIT_SN0              0x52F3
#define VP_KAYIT_SN1              0x52F4
#define VP_KAYIT_ADET             0x52F5
#define VP_KAYIT_DOLULUK          0x52F6
#define VP_KAYIT_BOS_SAAT         0x52F7
#define VP_SIS_YAZILIM            0x5300
#define VP_SIS_RESET              0x5301
#define VP_SIS_ECU                0x5302
#define VP_SIS_GPS                0x5303
#define VP_SIS_UYDU               0x5304
#define VP_SIS_WIFI               0x5305
#define VP_SIS_HAFIZA             0x5306
#define VP_SIS_HAFIZA_MB          0x5307
#define VP_SIS_DIS                0x5308
#define VP_SIS_DIS_C              0x5309
#define VP_SIS_GIRIS0             0x530A
#define VP_SIS_GIRIS1             0x530B
#define VP_SIS_GIRIS2             0x530C
#define VP_SIS_GIRIS3             0x530D
#define VP_SIS_BAKIM              0x530E
#define VP_SIS_BAKIM_DEGER        0x530F
#define VP_SIS_BAKIM_BIRIM        0x5310
#define VP_SIS_BAKIM_TIRE         0x5311
#define VP_DOLUM_SECIM0           0x5320
#define VP_DOLUM_SECIM1           0x5321
#define VP_DOLUM_LITRE            0x5322
#define VP_DOLUM_BIRIM            0x5324
#define VP_DOLUM_TUTAR            0x5326
#define VP_DOLUM_DURUM            0x5328
#define VP_DOLUM_KATSAYI          0x5329
#define VP_DOLUM_ADET             0x532A
#define VP_DOLUM_DEPO             0x532B
#define VP_DOLUM_DEPO_BIRIM       0x532C
#define VP_YAK_TUTAR_TIRE         0x5330
#define VP_YAK_MENZIL_TIRE        0x5331
#define VP_AYAR_DEMO              0x5332
#define VP_BAK_ODO                0x5340
#define VP_BAK_SONRAKI            0x5342
#define VP_BAK_BIRIM0             0x5344
#define VP_BAK_BIRIM1             0x5344
#define VP_BAK_BIRIM3             0x5344
#define VP_BAK_AY_ADI             0x5345
#define VP_BAK_AY_YIL             0x5346
#define VP_BAK_ARA_KM             0x5347
#define VP_BAK_ARA_AY             0x5348
#define VP_BAK_ARA_KM_KAPALI      0x5349
#define VP_BAK_ARA_AY_KAPALI      0x534A
#define VP_BAK_DURUM              0x534B
#define VP_BAK_KALAN              0x534C
#define VP_BAK_KALAN_BIRIM        0x534D
#define VP_BAK_KALAN_TIRE         0x534E
#define VP_BAK_SONRAKI_TIRE       0x534F
#define VP_BAK_AY_TIRE            0x5350
#define VP_SAYI_DEGER             0x5352
#define VP_SAYI_SIMDI             0x5354
#define VP_SAYI_BASLIK            0x5356
#define VP_SAYI_IPUCU             0x5356
#define VP_SAYI_BIRIM             0x5357
#define VP_SAYI_SIMDI_BIRIM       0x5357
#define VP_UYARI_DURUM            0x5358
#define VP_UYARI_DEGER            0x5359
#define VP_UYARI_BIRIM            0x535A
#define VP_UYARI_TIRE             0x535B

#define SP_RPM_P0                 0x7000
#define SP_GAZ_CUBUK_P0           0x7010
#define SP_HIZ_P0                 0x7020
#define SP_KART0_DEGER_P0         0x7030
#define SP_KART0_CUBUK_P0         0x7040
#define SP_KART0_PIK_P0           0x7050
#define SP_KART1_DEGER_P0         0x7060
#define SP_KART1_CUBUK_P0         0x7070
#define SP_KART1_PIK_P0           0x7080
#define SP_KART2_DEGER_P0         0x7090
#define SP_KART2_CUBUK_P0         0x70A0
#define SP_KART2_PIK_P0           0x70B0
#define SP_SAAT0_P0               0x70C0
#define SP_SAAT1_P0               0x70D0
#define SP_SAAT2_P0               0x70E0
#define SP_SAAT3_P0               0x70F0
#define SP_AKU_P0                 0x7100
#define SP_ADV_P1                 0x7110
#define SP_HAR_RPM_P1             0x7120
#define SP_HAR_KART0_DEGER_P1     0x7130
#define SP_HAR_KART0_CUBUK_P1     0x7140
#define SP_HAR_KART0_PIK_P1       0x7150
#define SP_HAR_KART1_DEGER_P1     0x7160
#define SP_HAR_KART1_CUBUK_P1     0x7170
#define SP_HAR_KART1_PIK_P1       0x7180
#define SP_HAR_KART2_DEGER_P1     0x7190
#define SP_HAR_KART2_CUBUK_P1     0x71A0
#define SP_HAR_KART2_PIK_P1       0x71B0
#define SP_SAAT0_P1               0x71C0
#define SP_SAAT1_P1               0x71D0
#define SP_SAAT2_P1               0x71E0
#define SP_SAAT3_P1               0x71F0
#define SP_AKU_P1                 0x7200
#define SP_YAK_DEGER_P2           0x7210
#define SP_YAK_KART0_DEGER_P2     0x7220
#define SP_YAK_KART0_PIK_P2       0x7230
#define SP_YAK_KART1_DEGER_P2     0x7240
#define SP_YAK_KART2_DEGER_P2     0x7250
#define SP_YAK_KART2_PIK_P2       0x7260
#define SP_SAAT0_P2               0x7270
#define SP_SAAT1_P2               0x7280
#define SP_SAAT2_P2               0x7290
#define SP_SAAT3_P2               0x72A0
#define SP_AKU_P2                 0x72B0
#define SP_SAAT0_P3               0x72C0
#define SP_SAAT1_P3               0x72D0
#define SP_SAAT2_P3               0x72E0
#define SP_SAAT3_P3               0x72F0
#define SP_AKU_P3                 0x7300
#define SP_ACILIS_CUBUK_P4        0x7310
#define SP_OZEL_HALKA0_P6         0x7320
#define SP_OZEL_HALKA1_P6         0x7330
#define SP_OZEL_HALKA2_P6         0x7340
#define SP_AYAR_KIRMIZI_P8        0x7350
#define SP_LISTE_UST0_P9          0x7360
#define SP_LISTE_ALT0_P9          0x7370
#define SP_LISTE_UST1_P9          0x7380
#define SP_LISTE_ALT1_P9          0x7390
#define SP_LISTE_UST2_P9          0x73A0
#define SP_LISTE_ALT2_P9          0x73B0
#define SP_LISTE_UST3_P9          0x73C0
#define SP_LISTE_ALT3_P9          0x73D0
#define SP_LISTE_UST4_P9          0x73E0
#define SP_LISTE_ALT4_P9          0x73F0
#define SP_LISTE_UST5_P9          0x7400
#define SP_LISTE_ALT5_P9          0x7410
#define SP_LISTE_UST6_P9          0x7420
#define SP_LISTE_ALT6_P9          0x7430
#define SP_DUZ_CANLI_P10          0x7440
#define SP_DUZ_DEGER0_P10         0x7450
#define SP_DUZ_IPUCU0_P10         0x7460
#define SP_DUZ_DEGER1_P10         0x7470
#define SP_DUZ_IPUCU1_P10         0x7480
#define SP_YOL_KART0_DEGER_P12    0x7490
#define SP_YOL_KART1_DEGER_P12    0x74A0
#define SP_YOL_KART1_PIK_P12      0x74B0
#define SP_YOL_KART2_DEGER_P12    0x74C0
#define SP_EV_ISARET_P12          0x74D0
#define SP_YON_ISARET_P12         0x74E0
#define SP_BASINC_P12             0x74F0
#define SP_SAAT0_P12              0x7500
#define SP_SAAT1_P12              0x7510
#define SP_SAAT2_P12              0x7520
#define SP_SAAT3_P12              0x7530
#define SP_AKU_P12                0x7540
#define SP_G_NOKTA_P13            0x7550
#define SP_DRAG_SON0_P13          0x7560
#define SP_DRAG_ENIYI0_P13        0x7570
#define SP_DRAG_SON1_P13          0x7580
#define SP_DRAG_ENIYI1_P13        0x7590
#define SP_DRAG_SON2_P13          0x75A0
#define SP_DRAG_ENIYI2_P13        0x75B0
#define SP_DRAG_SON3_P13          0x75C0
#define SP_DRAG_ENIYI3_P13        0x75D0
#define SP_DRAG_SON4_P13          0x75E0
#define SP_DRAG_ENIYI4_P13        0x75F0
#define SP_SAAT0_P13              0x7600
#define SP_SAAT1_P13              0x7610
#define SP_SAAT2_P13              0x7620
#define SP_SAAT3_P13              0x7630
#define SP_AKU_P13                0x7640
#define SP_G_NOKTA_P14            0x7650
#define SP_TUR_FARK_P14           0x7660
#define SP_SAAT0_P14              0x7670
#define SP_SAAT1_P14              0x7680
#define SP_SAAT2_P14              0x7690
#define SP_SAAT3_P14              0x76A0
#define SP_AKU_P14                0x76B0
#define SP_SURUM_ANA_P15          0x76C0
#define SP_SURUM_ALT_P15          0x76D0
#define SP_SURUM_YAMA_P15         0x76E0
#define SP_SURUM_NOKTA1_P15       0x76F0
#define SP_SURUM_NOKTA2_P15       0x7700
#define SP_SAAT0_P17              0x7710
#define SP_SAAT1_P17              0x7720
#define SP_SAAT2_P17              0x7730
#define SP_SAAT3_P17              0x7740
#define SP_AKU_P17                0x7750
#define ICON_CUBUK                1828
#define ICON_GAZ                  2017
#define ICON_SKALA_RPM            0
#define ALARM_SATIR_ADIM          48
#define ALARM_SATIR_Y0            64
#define AYAR_SB_ADIM              49
#define AYAR_SB_N                 8
#define AYAR_SB_Y0                66
#define BAG_GUNC_Y                64
#define BAG_HAVA_Y                320
#define BAG_SATIR_H               44
#define BAKIM_ARTI_X0             732
#define BAKIM_EKSI_X0             476
#define BAKIM_PM_W                48
#define BAKIM_SATIR_ADIM          56
#define BAKIM_SATIR_H             48
#define BAKIM_SATIR_Y0            64
#define BAKIM_YAPILDI_H           48
#define BAKIM_YAPILDI_Y0          400
#define CUBUK_N                   27
#define DEMO_SATIR_H              46
#define DEMO_SATIR_Y0             414
#define DOLUM_ALAN0_Y0            64
#define DOLUM_ALAN1_Y0            168
#define DOLUM_ALAN_H              92
#define DOLUM_ALAN_X1             388
#define DOLUM_ARTI_X0             332
#define DOLUM_BTN_H               48
#define DOLUM_BTN_Y0              356
#define DOLUM_DEPO_Y0             362
#define DOLUM_DEPO_Y1             400
#define DOLUM_EKSI_X0             276
#define DOLUM_IPTAL_X1            524
#define DOLUM_KATSAYI_Y0          318
#define DOLUM_KATSAYI_Y1          358
#define DOLUM_KAYDET_X0           660
#define DOLUM_KISMI_X0            532
#define DOLUM_KISMI_X1            652
#define DOLUM_PM_W                48
#define DOLUM_TUS_ARA             8
#define DOLUM_TUS_H               64
#define DOLUM_TUS_W               120
#define DOLUM_TUS_X0              404
#define DOLUM_TUS_Y0              64
#define DURUM_MOD_H               44
#define DURUM_MOD_W               376
#define DURUM_MOD_X0              404
#define DURUM_MOD_Y0              64
#define EKRAN_BIRIM_DX            278
#define EKRAN_BIRIM_X0            228
#define EKRAN_BIRIM_Y0            380
#define EKRAN_GBL_Y0              290
#define EKRAN_GECE_H              52
#define EKRAN_GECE_Y0             196
#define GAZ_N                     17
#define GMETRE_CX                 215
#define GMETRE_CY                 238
#define GMETRE_MAX_G100           120
#define GMETRE_R                  136
#define KARO_N                    21
#define KAYIT_ANAHTAR_Y           64
#define OZEL_NOKTA_DX             81
#define OZEL_NOKTA_X0             252
#define OZEL_SATIR0_Y             122
#define OZEL_SATIR1_Y             214
#define OZEL_SATIR2_Y             306
#define PALET_AMBER               4
#define PALET_KIRMIZI             3
#define PALET_N                   7
#define PERF_MOD_H                44
#define PERF_MOD_W                180
#define PERF_MOD_X0               430
#define PERF_MOD_Y0               64
#define PERF_SAG_X0               620
#define PERF_TABLO_Y0             230
#define PERF_TABLO_Y1             404
#define PUSULA_CX                 215
#define PUSULA_CY                 234
#define PUSULA_R                  136
#define RENK_HAZIR_N              8
#define RENK_KART_DX              186
#define RENK_KART_DY              72
#define RENK_KART_X0              226
#define RENK_KART_Y0              200
#define SAYI_IPTAL_X1             588
#define SAYI_KAYDET_X0            596
#define SEKME_N                   6
#define SES_SATIR_Y               412
#define SIS_DENE_Y0               344
#define SIS_DENE_Y1               388
#define SIS_LED_X0                420
#define SIS_LED_X1                590
#define SIS_SES_X0                600
#define SIS_SES_X1                764
#define SKALA_RED_ADIM            250
#define SKALA_RED_MIN             4500
#define SKALA_RPM_OFS0            0
#define SKALA_RPM_OFS1            11
#define SKALA_RPM_OFS2            26

struct DwinDigits { uint16_t icon0; uint8_t h; uint8_t w[12]; };   // [0-9 - .]
static const DwinDigits DIG_BAT_DANGER = { 264, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BAT_OK = { 240, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BAT_ONDANGER = { 288, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BAT_ONWARN = { 276, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BAT_WARN = { 252, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BIG_DANGER = { 24, 96, { 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 24 } };
static const DwinDigits DIG_BIG_WARN = { 12, 96, { 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 24 } };
static const DwinDigits DIG_BIG_WHITE = { 0, 96, { 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 24 } };
static const DwinDigits DIG_CARD_DANGER = { 180, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_CARD_WARN = { 168, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_CARD_WHITE = { 156, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC0 = { 72, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC1 = { 84, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC2 = { 96, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC3 = { 108, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC4 = { 120, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC5 = { 132, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC6 = { 144, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_SMALL_BG = { 360, 16, { 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8 } };
static const DwinDigits DIG_SMALL_CARD = { 204, 16, { 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8 } };
static const DwinDigits DIG_SMALL_WHITE = { 192, 16, { 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8 } };
static const DwinDigits DIG_SPD_DANGER = { 60, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_SPD_WARN = { 48, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_SPD_WHITE = { 36, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_TBL_DANGER = { 348, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TBL_DIM = { 324, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TBL_OK = { 336, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TBL_WHITE = { 300, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TBL_ZEBRA = { 312, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TOP_DIM = { 228, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TOP_WHITE = { 216, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_YUZDE_DIM = { 372, 24, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };

// Tablolar (arayuz.swift): yay karolari, hazir renk kombinasyonlari
static const uint8_t KARO_DURUM_N[21] = { 5, 12, 11, 12, 8, 11, 10, 6, 13, 6, 11, 11, 11, 12, 5, 12, 9, 6, 4, 2, 6 };
static const uint8_t KARO_TABLO[61][21] = {
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 0, 0, 2, 2, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 3, 0, 0, 3, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 0, 0, 4, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 7, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 8, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 9, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 10, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 7, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 8, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 9, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 5, 1, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 0, 0, 0, 0, 0, 6, 2, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 1, 1, 0, 0, 0, 7, 3, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 2, 2, 0, 0, 0, 8, 4, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 3, 3, 0, 0, 0, 9, 5, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 4, 0, 0, 0, 10, 6, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 5, 0, 0, 0, 10, 7, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 6, 0, 0, 0, 10, 8, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 7, 1, 0, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 8, 2, 0, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 9, 3, 0, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 10, 4, 0, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 5, 0, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 6, 0, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 7, 1, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 8, 2, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 9, 3, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 4, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 5, 0, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 6, 1, 10, 9, 0, 0, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 7, 2, 10, 9, 1, 1, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 8, 3, 10, 9, 2, 2, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 9, 4, 10, 9, 3, 3, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 10, 5, 10, 9, 4, 4, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 6, 10, 9, 5, 5, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 6, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 7, 0, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 8, 1, 10, 0, 0, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 9, 2, 10, 1, 1, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 10, 3, 10, 2, 2, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 11, 4, 10, 3, 3, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 4, 4, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 5, 5, 11, 4, 0, 0, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 6, 6, 11, 4, 1, 1, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 7, 7, 11, 4, 2, 2, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 8, 8, 11, 4, 3, 3, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 9, 9, 11, 4, 4, 4, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 10, 10, 11, 4, 5, 5, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 10, 10, 11, 4, 6, 6, 5, 3, 0, 0 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 10, 10, 11, 4, 7, 7, 5, 3, 0, 1 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 10, 10, 11, 4, 8, 8, 5, 3, 0, 2 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 10, 10, 11, 4, 9, 8, 5, 3, 0, 3 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 10, 10, 11, 4, 10, 8, 5, 3, 0, 4 },
  { 4, 11, 10, 11, 7, 10, 9, 5, 12, 5, 10, 10, 10, 11, 4, 11, 8, 5, 3, 1, 5 }
};
static const uint8_t RENK_HAZIR[8][3] = {
  { 0, 0, 0 },
  { 6, 6, 3 },
  { 6, 0, 0 },
  { 5, 5, 5 },
  { 1, 1, 0 },
  { 2, 0, 2 },
  { 1, 2, 1 },
  { 0, 6, 4 }
};

// Acilis animasyonu: 10 ms adimli kare tablolari (acilis.swift)
#define ACILIS_SURE_MS   4400
#define ACILIS_ADIM_N    440
#define ACILIS_SOL_SON   141
#define ACILIS_SAG_SON   64
#define ACILIS_ROZET_SON 12
static const uint8_t ACILIS_SOL[440] = {
  0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11,
  12, 12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 23,
  24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31, 32, 32, 33, 33, 34, 34, 35, 35,
  36, 36, 37, 37, 38, 38, 39, 39, 40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46, 47, 47,
  48, 48, 49, 49, 50, 50, 51, 51, 52, 52, 53, 53, 54, 54, 55, 55, 56, 56, 57, 57, 58, 58, 59, 59,
  60, 60, 61, 61, 62, 62, 63, 63, 64, 64, 65, 65, 66, 66, 67, 67, 68, 68, 69, 69, 70, 70, 71, 71,
  72, 72, 73, 73, 74, 74, 75, 75, 76, 76, 77, 77, 78, 78, 79, 79, 80, 80, 81, 81, 77, 77, 77, 77,
  77, 77, 77, 77, 77, 77, 77, 77, 77, 77, 82, 82, 82, 82, 82, 82, 82, 82, 83, 83, 83, 83, 84, 84,
  84, 84, 85, 85, 85, 85, 86, 86, 86, 86, 87, 87, 87, 87, 88, 88, 88, 88, 89, 89, 89, 89, 90, 90,
  90, 90, 91, 91, 91, 91, 92, 92, 92, 92, 93, 93, 93, 93, 94, 94, 94, 94, 95, 95, 95, 95, 96, 96,
  96, 96, 97, 97, 97, 97, 98, 98, 98, 98, 99, 99, 99, 99, 100, 100, 100, 100, 101, 101, 101, 101, 102, 102,
  102, 102, 103, 103, 103, 103, 104, 104, 104, 104, 105, 105, 105, 105, 106, 106, 106, 106, 107, 107, 107, 107, 108, 108,
  108, 108, 109, 109, 109, 109, 110, 110, 110, 110, 111, 111, 111, 111, 112, 112, 112, 112, 113, 113, 113, 113, 114, 114,
  114, 114, 115, 115, 115, 115, 116, 116, 116, 116, 117, 117, 117, 117, 118, 118, 118, 118, 119, 119, 119, 119, 120, 120,
  120, 120, 121, 121, 121, 121, 122, 122, 122, 122, 123, 123, 123, 123, 124, 124, 124, 124, 125, 125, 125, 125, 126, 126,
  126, 126, 127, 127, 127, 127, 128, 128, 128, 128, 129, 129, 129, 129, 130, 130, 130, 130, 131, 131, 131, 131, 132, 132,
  132, 132, 133, 133, 133, 133, 134, 134, 134, 134, 135, 135, 135, 135, 136, 136, 136, 136, 137, 137, 137, 137, 138, 138,
  138, 138, 139, 139, 139, 139, 140, 140, 140, 140, 141, 141, 141, 141, 141, 141, 141, 141, 141, 141, 141, 141, 141, 141,
  141, 141, 141, 141, 141, 141, 141, 141
};
static const uint8_t ACILIS_SAG[440] = {
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10,
  11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22,
  23, 23, 24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31, 32, 32, 33, 33, 34, 34,
  35, 35, 36, 36, 37, 37, 38, 38, 39, 39, 40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46,
  47, 47, 48, 48, 49, 49, 50, 50, 51, 51, 52, 52, 53, 53, 54, 54, 55, 55, 56, 56, 57, 57, 58, 58,
  59, 59, 60, 60, 61, 61, 62, 62, 63, 63, 64, 64, 65, 65, 66, 66, 67, 67, 68, 68, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
  64, 64, 64, 64, 64, 64, 64, 64
};
static const uint8_t ACILIS_ROZET[440] = {
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6, 7,
  7, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10, 11, 11, 11, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 13, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 16, 16,
  16, 16, 17, 17, 17, 17, 18, 18, 18, 18, 19, 19, 19, 19, 20, 20, 20, 20, 21, 21, 21, 21, 22, 22,
  22, 22, 23, 23, 23, 23, 24, 24, 24, 24, 25, 25, 25, 25, 26, 26, 26, 26, 27, 27, 27, 27, 28, 28,
  28, 28, 29, 29, 29, 29, 30, 30, 30, 30, 31, 31, 31, 31, 32, 32, 32, 32, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
  12, 12, 12, 12, 12, 12, 12, 12
};
