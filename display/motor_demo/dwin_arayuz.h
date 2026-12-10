// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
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
#define VP_SEKME_ALARM0           0x5005
#define VP_SEKME_ALARM1           0x5006
#define VP_SEKME_ALARM2           0x5007
#define VP_SEKME_ALARM3           0x5008
#define VP_UYDU                   0x5009
#define VP_SAAT0                  0x500A
#define VP_SAAT1                  0x500B
#define VP_SAAT2                  0x500C
#define VP_SAAT3                  0x500D
#define VP_SAAT_IKI_NOKTA         0x500E
#define VP_MOTOR_YAY              0x5010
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
#define VP_HAR_YAY                0x5020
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
#define VP_YAK_YAY                0x5030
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
#define VP_AYAR_TEMA              0x5070
#define VP_AYAR_PARLAKLIK         0x5071
#define VP_AYAR_PARLAKLIK_YUZDE   0x5072
#define VP_AYAR_RPM_MAX           0x5073
#define VP_AYAR_KIRMIZI           0x5074
#define VP_AYAR_ISIK              0x5075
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
#define VP_ETIKET_AVANS           0x50FE
#define VP_ETIKET_BTDC            0x50FE
#define VP_ETIKET_GAZ             0x50FE
#define VP_ETIKET_HAR_RPM         0x50FE
#define VP_ETIKET_KMH             0x50FE
#define VP_ETIKET_RPM             0x50FE
#define VP_ETIKET_TUKETIM         0x50FE

#define SP_MOTOR_YAY_P0           0x7000
#define SP_RPM_P0                 0x7010
#define SP_GAZ_CUBUK_P0           0x7020
#define SP_HIZ_P0                 0x7030
#define SP_KART0_DEGER_P0         0x7040
#define SP_KART0_CUBUK_P0         0x7050
#define SP_KART1_DEGER_P0         0x7060
#define SP_KART1_CUBUK_P0         0x7070
#define SP_KART2_DEGER_P0         0x7080
#define SP_KART2_CUBUK_P0         0x7090
#define SP_SAAT0_P0               0x70A0
#define SP_SAAT1_P0               0x70B0
#define SP_SAAT2_P0               0x70C0
#define SP_SAAT3_P0               0x70D0
#define SP_AKU_P0                 0x70E0
#define SP_HAR_YAY_P1             0x70F0
#define SP_ADV_P1                 0x7100
#define SP_HAR_RPM_P1             0x7110
#define SP_HAR_KART0_DEGER_P1     0x7120
#define SP_HAR_KART0_CUBUK_P1     0x7130
#define SP_HAR_KART1_DEGER_P1     0x7140
#define SP_HAR_KART1_CUBUK_P1     0x7150
#define SP_HAR_KART2_DEGER_P1     0x7160
#define SP_HAR_KART2_CUBUK_P1     0x7170
#define SP_SAAT0_P1               0x7180
#define SP_SAAT1_P1               0x7190
#define SP_SAAT2_P1               0x71A0
#define SP_SAAT3_P1               0x71B0
#define SP_AKU_P1                 0x71C0
#define SP_YAK_YAY_P2             0x71D0
#define SP_YAK_DEGER_P2           0x71E0
#define SP_YAK_KART0_DEGER_P2     0x71F0
#define SP_YAK_KART1_DEGER_P2     0x7200
#define SP_YAK_KART2_DEGER_P2     0x7210
#define SP_SAAT0_P2               0x7220
#define SP_SAAT1_P2               0x7230
#define SP_SAAT2_P2               0x7240
#define SP_SAAT3_P2               0x7250
#define SP_AKU_P2                 0x7260
#define SP_SAAT0_P3               0x7270
#define SP_SAAT1_P3               0x7280
#define SP_SAAT2_P3               0x7290
#define SP_SAAT3_P3               0x72A0
#define SP_AKU_P3                 0x72B0
#define SP_ACILIS_CUBUK_P4        0x72C0
#define SP_AYAR_KIRMIZI_P6        0x72D0
#define SP_DUZ_CANLI_P8           0x72E0
#define SP_DUZ_DEGER0_P8          0x72F0
#define SP_DUZ_IPUCU0_P8          0x7300
#define SP_DUZ_DEGER1_P8          0x7310
#define SP_DUZ_IPUCU1_P8          0x7320
#define ICON_CUBUK                693
#define ICON_GAZ                  801
#define ICON_SKALA_RPM            645
#define ICON_YAY                  401
#define ALARM_SATIR_ADIM          48
#define ALARM_SATIR_Y0            64
#define AYAR_SB_ADIM              56
#define AYAR_SB_Y0                68
#define CUBUK_N                   27
#define GAZ_N                     17
#define SKALA_RED_ADIM            250
#define SKALA_RED_MIN             4500
#define SKALA_RPM_OFS0            0
#define SKALA_RPM_OFS1            11
#define SKALA_RPM_OFS2            26

struct DwinDigits { uint16_t icon0; uint8_t h; uint8_t w[12]; };   // [0-9 - .]
static const DwinDigits DIG_BAT_DANGER = { 204, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BAT_OK = { 180, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BAT_ONDANGER = { 228, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BAT_ONWARN = { 216, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BAT_WARN = { 192, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_BIG_DANGER = { 24, 96, { 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 24 } };
static const DwinDigits DIG_BIG_WARN = { 12, 96, { 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 24 } };
static const DwinDigits DIG_BIG_WHITE = { 0, 96, { 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 48, 24 } };
static const DwinDigits DIG_CARD_DANGER = { 120, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_CARD_WARN = { 108, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_CARD_WHITE = { 96, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC0 = { 72, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_MID_ACC1 = { 84, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_SMALL_CARD = { 144, 16, { 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8 } };
static const DwinDigits DIG_SMALL_WHITE = { 132, 16, { 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8 } };
static const DwinDigits DIG_SPD_DANGER = { 60, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_SPD_WARN = { 48, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_SPD_WHITE = { 36, 48, { 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 16 } };
static const DwinDigits DIG_TBL_WHITE = { 240, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TBL_ZEBRA = { 252, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TOP_DIM = { 168, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_TOP_WHITE = { 156, 32, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };
static const DwinDigits DIG_YUZDE_DIM = { 264, 24, { 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 8 } };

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
