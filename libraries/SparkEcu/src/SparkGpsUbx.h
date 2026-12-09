// ════════════════════════════════════════════════════════════════
//  SparkGpsUbx · u-blox UBX cercevesi: kur, coz, NAV-PVT oku
//
//  Arduino'ya bagimli degil; bilgisayarda derlenip test edilebilir.
//  Cerceve: B5 62 | class | id | uzunluk (LE16) | payload | ckA ckB
//  Checksum: class'tan payload sonuna Fletcher-8.
// ════════════════════════════════════════════════════════════════

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

static const uint8_t UBX_SYNC1 = 0xB5;
static const uint8_t UBX_SYNC2 = 0x62;


inline void ubxChecksum(const uint8_t *data, size_t len, uint8_t &a, uint8_t &b) {
  a = 0;
  b = 0;
  for (size_t i = 0; i < len; i++) {
    a += data[i];
    b += a;
  }
}


// Tam cerceveyi out'a yazar (en az len + 8 byte), uzunlugu dondurur
inline size_t ubxBuild(uint8_t cls, uint8_t id, const uint8_t *payload, uint16_t len, uint8_t *out) {
  out[0] = UBX_SYNC1;
  out[1] = UBX_SYNC2;
  out[2] = cls;
  out[3] = id;
  out[4] = len & 0xFF;
  out[5] = len >> 8;
  if (len) memcpy(out + 6, payload, len);
  ubxChecksum(out + 2, len + 4, out[6 + len], out[7 + len]);
  return len + 8;
}


// CFG-PRT: UART1, 8N1, baud; giris UBX+NMEA+RTCM, cikis outProto
// (0x01 sadece UBX, 0x03 UBX+NMEA)
inline size_t ubxCfgPrt(uint32_t baud, uint8_t outProto, uint8_t *out) {
  uint8_t p[20] = { 0 };
  p[0]  = 1;                                  // portID: UART1
  p[4]  = 0xD0;  p[5] = 0x08;                 // mode: 8 bit, parity yok, 1 stop
  p[8]  = baud & 0xFF;
  p[9]  = (baud >> 8) & 0xFF;
  p[10] = (baud >> 16) & 0xFF;
  p[11] = (baud >> 24) & 0xFF;
  p[12] = 0x07;                               // inProtoMask
  p[14] = outProto;                           // outProtoMask
  return ubxBuild(0x06, 0x00, p, 20, out);
}


// CFG-RATE: olcum araligi (ms), her olcumde cozum, GPS zamani
inline size_t ubxCfgRate(uint16_t ms, uint8_t *out) {
  uint8_t p[6] = { (uint8_t)(ms & 0xFF), (uint8_t)(ms >> 8), 1, 0, 1, 0 };
  return ubxBuild(0x06, 0x08, p, 6, out);
}


// CFG-NAV5: sadece dinamik model (4 = automotive)
inline size_t ubxCfgNav5(uint8_t dynModel, uint8_t *out) {
  uint8_t p[36] = { 0 };
  p[0] = 0x01;                                // mask: dyn
  p[2] = dynModel;
  return ubxBuild(0x06, 0x24, p, 36, out);
}


// CFG-MSG: bu porttan cls/id mesajini her 'rate' cozumde bir gonder
inline size_t ubxCfgMsg(uint8_t cls, uint8_t id, uint8_t rate, uint8_t *out) {
  uint8_t p[3] = { cls, id, rate };
  return ubxBuild(0x06, 0x01, p, 3, out);
}


// Bayt bayt beslenir; checksum'i dogru bir cerceve tamamlaninca true.
// MAX_PAYLOAD'dan buyuk mesajlar atlanir (bizi ilgilendirmiyor).
struct UbxParser {

  static const uint16_t MAX_PAYLOAD = 100;

  uint8_t  cls = 0;
  uint8_t  id  = 0;
  uint16_t len = 0;
  uint8_t  payload[MAX_PAYLOAD];
  uint32_t badChecksum = 0;

  bool feed(uint8_t c) {

    switch (state) {

      case 0:
        if (c == UBX_SYNC1) state = 1;
        return false;

      case 1:
        state = (c == UBX_SYNC2) ? 2 : (c == UBX_SYNC1 ? 1 : 0);
        return false;

      case 2:
        cls = c;  ckA = c;  ckB = c;
        state = 3;
        return false;

      case 3:
        id = c;  add(c);
        state = 4;
        return false;

      case 4:
        len = c;  add(c);
        state = 5;
        return false;

      case 5:
        len |= (uint16_t)c << 8;  add(c);
        pos = 0;
        if (len > MAX_PAYLOAD) { state = 0; return false; }
        state = len ? 6 : 7;
        return false;

      case 6:
        payload[pos++] = c;  add(c);
        if (pos >= len) state = 7;
        return false;

      case 7:
        if (c == ckA) { state = 8; return false; }
        badChecksum++;
        state = 0;
        return false;

      case 8:
        state = 0;
        if (c == ckB) return true;
        badChecksum++;
        return false;
    }

    state = 0;
    return false;
  }

private:

  uint8_t  state = 0;
  uint8_t  ckA = 0;
  uint8_t  ckB = 0;
  uint16_t pos = 0;

  void add(uint8_t c) { ckA += c; ckB += ckA; }
};


// NAV-PVT (class 0x01, id 0x07, 92 byte) — bize gereken alanlar
struct UbxPvt {
  uint32_t iTOW;       // GPS hafta ici zaman, ms
  uint16_t year;
  uint8_t  month, day, hour, minute, second;
  bool     dateValid;
  bool     timeValid;
  uint8_t  fixType;    // 0 yok, 2 2D, 3 3D, 4 GNSS+DR, 5 sadece zaman
  bool     fixOk;      // gnssFixOK bayragi
  uint8_t  numSV;      // cozumde kullanilan uydu
  int32_t  lon, lat;   // 1e-7 derece
  uint32_t hAcc;       // yatay konum dogrulugu, mm
  int32_t  gSpeed;     // yer hizi, mm/s
  int32_t  headMot;    // hareket yonu, 1e-5 derece
  uint32_t sAcc;       // hiz dogrulugu, mm/s
};


inline uint16_t ubxU2(const uint8_t *p) { return p[0] | (uint16_t)p[1] << 8; }
inline uint32_t ubxU4(const uint8_t *p) {
  return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}


inline bool ubxDecodePvt(const uint8_t *p, uint16_t len, UbxPvt &o) {

  if (len < 92) return false;

  o.iTOW      = ubxU4(p + 0);
  o.year      = ubxU2(p + 4);
  o.month     = p[6];
  o.day       = p[7];
  o.hour      = p[8];
  o.minute    = p[9];
  o.second    = p[10];
  o.dateValid = p[11] & 0x01;
  o.timeValid = p[11] & 0x02;
  o.fixType   = p[20];
  o.fixOk     = p[21] & 0x01;
  o.numSV     = p[23];
  o.lon       = (int32_t)ubxU4(p + 24);
  o.lat       = (int32_t)ubxU4(p + 28);
  o.hAcc      = ubxU4(p + 40);
  o.gSpeed    = (int32_t)ubxU4(p + 60);
  o.headMot   = (int32_t)ubxU4(p + 64);
  o.sAcc      = ubxU4(p + 68);

  return true;
}
