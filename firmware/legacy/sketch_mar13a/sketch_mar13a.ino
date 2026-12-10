// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * ╔══════════════════════════════════════════════════════════════╗
 * ║               BUBBLE POP PLAYGROUND                         ║
 * ║      ESP32-WROOM + ILI9341 (320x240) + XPT2046 Touch       ║
 * ║              Arduino IDE — Tek Dosya Demo                   ║
 * ╚══════════════════════════════════════════════════════════════╝
 *
 *  Konsept: Renkli baloncuklar ekranda yukarı yükselir.
 *  Dokunduğunda patlar → patlama halkası + yıldız efekti + skor.
 *
 *  Gerekli kütüphaneler:
 *    - SPI           (built-in)
 *    - Adafruit_GFX
 *    - Adafruit_ILI9341
 *    - XPT2046_Touchscreen
 */

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

// ══════════════════════════════════════════════════════════════
//  PIN BAĞLANTILARI
// ══════════════════════════════════════════════════════════════
#define TFT_CS    15
#define TFT_RST    4
#define TFT_DC     2
#define TFT_MOSI  23
#define TFT_MISO  19
#define TFT_SCK   18
#define TOUCH_CS  21

// ══════════════════════════════════════════════════════════════
//  EKRAN BOYUTLARI  (Rotation 3 → Landscape 320×240)
// ══════════════════════════════════════════════════════════════
#define SCR_W  320
#define SCR_H  240

// ══════════════════════════════════════════════════════════════
//  ARAYÜZ DÜZENİ
// ══════════════════════════════════════════════════════════════
#define TOPBAR_H   30
#define INFOBAR_H  32
#define INFOBAR_Y  (SCR_H - INFOBAR_H)   // = 208
#define PLAY_TOP   TOPBAR_H              // = 30
#define PLAY_BOT   INFOBAR_Y             // = 208
#define PLAY_H     (PLAY_BOT - PLAY_TOP) // = 178

// ══════════════════════════════════════════════════════════════
//  DOKUNMATIK KALİBRASYON
//  Değiştirmek istersen bu 4 sabiti ayarla.
// ══════════════════════════════════════════════════════════════
#define TS_X_MIN   200
#define TS_X_MAX  3800
#define TS_Y_MIN   200
#define TS_Y_MAX  3800
#define TS_Z_MIN   400   // minimum baskı eşiği

// ══════════════════════════════════════════════════════════════
//  ZAMANLAMA
// ══════════════════════════════════════════════════════════════
#define SPLASH_DURATION_MS  2800
#define DEBOUNCE_MS          150
#define BUBBLE_SPAWN_MS      680
#define FRAME_MS              12   // ~80 fps hedefi (SPI hızı belirler)

// ══════════════════════════════════════════════════════════════
//  BALON AYARLARI  (kolayca değiştirilebilir)
// ══════════════════════════════════════════════════════════════
#define MAX_BUBBLES   10
#define BUBBLE_R_MIN   7
#define BUBBLE_R_MAX  22

// ══════════════════════════════════════════════════════════════
//  RENK PALETİ
//  Renkleri değiştirmek için BUBBLE_PAL dizisini veya
//  C_* sabitlerini düzenle.
// ══════════════════════════════════════════════════════════════
#define C_BG       0x0010   // koyu lacivert arkaplan
#define C_WHITE    0xFFFF
#define C_YELLOW   0xFFE0
#define C_CYAN     0x07FF
#define C_MAGENTA  0xF81F
#define C_DIVIDER  0x2965   // ince bölücü çizgi

// 12 renk balon paleti
const uint16_t BUBBLE_PAL[] = {
  0xF800,  // kırmızı
  0xFD20,  // turuncu
  0xFFE0,  // sarı
  0x07E0,  // yeşil
  0x07FF,  // camgöbeği
  0x535F,  // lavanta
  0xF81F,  // magenta
  0xFC9F,  // somon
  0xAFE5,  // nane yeşili
  0xFDB0,  // şeftali
  0x867F,  // lila
  0x3FFF,  // gök mavisi
};
#define PAL_SIZE  12

// ══════════════════════════════════════════════════════════════
//  VERİ YAPILARI
// ══════════════════════════════════════════════════════════════
struct Bubble {
  float    x, y;     // mevcut merkez
  float    ox, oy;   // önceki merkez (silme için)
  uint8_t  r;        // yarıçap
  uint16_t color;    // renk
  float    spd;      // yükselme hızı (px/kare)
  bool     alive;
  bool     drawn;    // ilk kez çizildi mi?
};

struct PopAnim {
  int16_t  x, y;
  uint16_t color;
  uint8_t  frame;    // 0–6
  bool     active;
};

struct SparkAnim {
  int16_t  x, y;
  uint8_t  frame;    // 0–4
  bool     active;
};

// ══════════════════════════════════════════════════════════════
//  GLOBAL NESNELER
// ══════════════════════════════════════════════════════════════
Adafruit_ILI9341    tft(TFT_CS, TFT_DC, TFT_RST);
XPT2046_Touchscreen ts(TOUCH_CS);

enum AppState { SPLASH, MAIN };
AppState appState = SPLASH;

Bubble    bubs[MAX_BUBBLES];
PopAnim   popFX;
SparkAnim sparkFX;

uint16_t score       = 0;
uint32_t splashStart = 0;
uint32_t lastSpawn   = 0;
uint32_t lastTouch   = 0;
uint32_t lastFrame   = 0;
int16_t  touchX      = -1;
int16_t  touchY      = -1;
bool     infoUpdate  = false;

// ══════════════════════════════════════════════════════════════
//  FONKSİYON ÖN BİLDİRİMLERİ
// ══════════════════════════════════════════════════════════════
void     drawSplash();
void     drawMainLayout();
void     drawTopBar();
void     drawInfoBar(bool touched);
void     updateScoreBox();
void     spawnBubble();
void     tickBubbles();
void     drawOneBubble(int i);
void     eraseOneBubble(int i);
void     handleTouch(int16_t tx, int16_t ty);
bool     hitBubble(int i, int16_t tx, int16_t ty);
void     popBubble(int i);
void     tickPopAnim();
void     tickSparkAnim();
void     drawStar(int16_t cx, int16_t cy, uint8_t sz, uint16_t col);
int16_t  toScreenX(int raw);
int16_t  toScreenY(int raw);
uint16_t brighten(uint16_t c, int amount);

// ══════════════════════════════════════════════════════════════
//  SETUP
// ══════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  randomSeed(analogRead(0));

  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI);

  tft.begin(40000000);  // SPI 40 MHz – titreme azaltır
  tft.setRotation(3);   // Landscape: 320×240
  tft.fillScreen(C_BG);

  ts.begin();
  ts.setRotation(3);    // Dokunma eksen eşleşmesi
                        // (kütüphane sürümüne göre comment out edilebilir)

  for (int i = 0; i < MAX_BUBBLES; i++) {
    bubs[i].alive = false;
    bubs[i].drawn = false;
  }
  popFX.active   = false;
  sparkFX.active = false;

  splashStart = millis();
  drawSplash();
}

// ══════════════════════════════════════════════════════════════
//  LOOP
// ══════════════════════════════════════════════════════════════
void loop() {
  uint32_t now = millis();

  // ── Splash → Main geçişi ────────────────────────────────
  if (appState == SPLASH) {
    if (now - splashStart >= SPLASH_DURATION_MS) {
      tft.fillScreen(C_BG);
      appState = MAIN;
      drawMainLayout();
    }
    return;
  }

  // ── Kare hızı sınırlaması ───────────────────────────────
  if (now - lastFrame < FRAME_MS) return;
  lastFrame = now;

  // ── Dokunmatik okuma ────────────────────────────────────
  if (ts.touched()) {
    TS_Point p = ts.getPoint();
    if (p.z >= TS_Z_MIN && (now - lastTouch) >= DEBOUNCE_MS) {
      lastTouch = now;
      touchX    = toScreenX(p.x);
      touchY    = toScreenY(p.y);
      handleTouch(touchX, touchY);
      infoUpdate = true;
    }
  }

  // ── Balon üretimi ────────────────────────────────────────
  if (now - lastSpawn >= BUBBLE_SPAWN_MS) {
    lastSpawn = now;
    spawnBubble();
  }

  // ── Balonları güncelle ──────────────────────────────────
  tickBubbles();

  // ── Animasyonlar ────────────────────────────────────────
  if (popFX.active)   tickPopAnim();
  if (sparkFX.active) tickSparkAnim();

  // ── Bilgi çubuğu ────────────────────────────────────────
  if (infoUpdate) {
    drawInfoBar(true);
    infoUpdate = false;
  }
}

// ══════════════════════════════════════════════════════════════
//  SPLASH EKRANI
// ══════════════════════════════════════════════════════════════
void drawSplash() {
  tft.fillScreen(0x000C);  // derin lacivert

  // Dışa yayılan halkalar (açılış animasyonu hissi)
  for (int r = 8; r <= 90; r += 8) {
    uint8_t b = (uint8_t)map(r, 8, 90, 200, 30);
    tft.drawCircle(160, 112, r, tft.color565(0, b / 9, b));
    delay(25);
  }

  // Dekoratif baloncuklar (arka plan süsü)
  const int16_t  dx[] = {  48, 272,  34, 286, 160,  88, 232 };
  const int16_t  dy[] = {  80,  73, 152, 145,  42, 152, 150 };
  const uint8_t  dr[] = {  16,  20,  11,  13,   9,   7,   8 };
  const uint16_t dc[] = { 0xF81F, 0x07FF, 0xFFE0, 0x07E0,
                           0xFD20, 0xF800, 0x535F };
  for (int j = 0; j < 7; j++) {
    tft.fillCircle(dx[j], dy[j], dr[j], dc[j]);
    tft.drawCircle(dx[j], dy[j], dr[j], C_WHITE);
    int8_t sh = dr[j] / 3;
    tft.fillCircle(dx[j] - sh, dy[j] - sh, max(2, (int)(dr[j] / 4)), C_WHITE);
  }

  // Ana başlık
  tft.setTextSize(3);
  tft.setTextColor(C_YELLOW);
  tft.setCursor(26, 78);
  tft.print("BUBBLE POP!");

  // Alt yazı
  tft.setTextSize(1);
  tft.setTextColor(C_CYAN);
  tft.setCursor(84, 118);
  tft.print("* tap to pop bubbles *");

  // Renkli nokta dizisi
  for (int i = 0; i < PAL_SIZE; i++) {
    tft.fillCircle(70 + i * 15, 146, 4, BUBBLE_PAL[i]);
  }

  // Alt bilgi
  tft.setTextColor(0x3186);
  tft.setCursor(98, 166);
  tft.print("ESP32 Touch Demo");
}

// ══════════════════════════════════════════════════════════════
//  ANA EKRAN DÜZENİ
// ══════════════════════════════════════════════════════════════
void drawMainLayout() {
  tft.fillScreen(C_BG);
  drawTopBar();
  // Oyun alanı sınır çizgileri
  tft.drawFastHLine(0, PLAY_TOP, SCR_W, C_DIVIDER);
  tft.drawFastHLine(0, PLAY_BOT, SCR_W, C_DIVIDER);
  drawInfoBar(false);
}

// ── Üst başlık çubuğu ─────────────────────────────────────
void drawTopBar() {
  // Degrade arkaplan (koyu teal → çok koyu)
  for (int y = 0; y < TOPBAR_H; y++) {
    uint8_t t = (uint8_t)map(y, 0, TOPBAR_H - 1, 8, 1);
    uint16_t c = tft.color565(0, (uint8_t)(t * 2), (uint8_t)(t * 14 + 8));
    tft.drawFastHLine(0, y, SCR_W, c);
  }

  // Başlık metni
  tft.setTextSize(2);
  tft.setTextColor(C_YELLOW);
  tft.setCursor(6, 8);
  tft.print("* BUBBLE POP *");

  // Skor etiketi
  tft.setTextSize(1);
  tft.setTextColor(0xAFE5);
  tft.setCursor(236, 5);
  tft.print("SCORE");

  // Skor değeri
  tft.setTextColor(C_YELLOW);
  tft.setCursor(236, 17);
  tft.print("0   ");
}

// ── Sadece skor alanını güncelle (full redraw yok) ─────────
void updateScoreBox() {
  tft.fillRect(234, 14, 84, 14, 0x0008);
  tft.setTextSize(1);
  tft.setTextColor(C_YELLOW);
  tft.setCursor(236, 17);
  tft.print(score);
}

// ── Alt bilgi çubuğu ──────────────────────────────────────
void drawInfoBar(bool touched) {
  tft.fillRect(0, INFOBAR_Y, SCR_W, INFOBAR_H, 0x0841);
  tft.drawFastHLine(0, INFOBAR_Y, SCR_W, C_DIVIDER);
  tft.setTextSize(1);

  if (touched && touchX >= 0) {
    // Dokunma koordinatları
    tft.setTextColor(C_CYAN);
    tft.setCursor(6, INFOBAR_Y + 5);
    tft.print("Touch: (");
    tft.print(touchX);
    tft.print(", ");
    tft.print(touchY);
    tft.print(")   ");
    // Skor
    tft.setTextColor(C_MAGENTA);
    tft.setCursor(6, INFOBAR_Y + 18);
    tft.print("Score: ");
    tft.setTextColor(C_YELLOW);
    tft.print(score);
    tft.print("   ");
  } else {
    // Boş ekran mesajı
    tft.setTextColor(0x528A);
    tft.setCursor(6, INFOBAR_Y + 5);
    tft.print("Tap the bubbles to pop them!");
    tft.setTextColor(0x3186);
    tft.setCursor(6, INFOBAR_Y + 18);
    tft.print("Score: ");
    tft.setTextColor(C_YELLOW);
    tft.print(score);
    tft.print("   ");
  }
}

// ══════════════════════════════════════════════════════════════
//  BALON YÖNETİMİ
// ══════════════════════════════════════════════════════════════
void spawnBubble() {
  for (int i = 0; i < MAX_BUBBLES; i++) {
    if (!bubs[i].alive) {
      uint8_t r = (uint8_t)random(BUBBLE_R_MIN, BUBBLE_R_MAX + 1);
      bubs[i].r     = r;
      bubs[i].x     = (float)random(r + 4, SCR_W - r - 4);
      bubs[i].y     = (float)(PLAY_BOT - r - 2);
      bubs[i].ox    = bubs[i].x;
      bubs[i].oy    = bubs[i].y;
      bubs[i].color = BUBBLE_PAL[random(PAL_SIZE)];
      bubs[i].spd   = (float)random(10, 32) / 10.0f;  // 1.0 – 3.1 px/kare
      bubs[i].alive = true;
      bubs[i].drawn = false;
      return;
    }
  }
  // Tüm slotlar doluysa yeni balon üretilmez
}

void tickBubbles() {
  // Anti-flicker tekniği: ÖNCE yeni konumda çiz, SONRA altta
  // kalan "kuyruk" piksellerini sil. Balon hiçbir zaman
  // ekrandan kaybolmadığı için siyah yanıp-sönme olmaz.
  for (int i = 0; i < MAX_BUBBLES; i++) {
    if (!bubs[i].alive) continue;

    int16_t oldY = (int16_t)bubs[i].y;
    int16_t oldX = (int16_t)bubs[i].x;
    uint8_t  r   = bubs[i].r;

    // Hareketi uygula
    bubs[i].y -= bubs[i].spd;
    int16_t newY = (int16_t)bubs[i].y;

    // Üst sınır kontrolü
    if (newY - r < PLAY_TOP + 1) {
      // Balonu tamamen sil ve öldür
      int16_t ex1 = max((int16_t)(oldX - r - 1), (int16_t)0);
      int16_t ey1 = max((int16_t)(oldY - r - 1), (int16_t)(PLAY_TOP + 1));
      int16_t ew  = min((int16_t)(oldX + r + 2), (int16_t)(SCR_W - 1)) - ex1;
      int16_t eh  = min((int16_t)(oldY + r + 2), (int16_t)(PLAY_BOT - 1)) - ey1;
      if (ew > 0 && eh > 0) tft.fillRect(ex1, ey1, ew, eh, C_BG);
      bubs[i].alive = false;
      continue;
    }

    // ── 1) Önce yeni konumda çiz (ekran hiç siyah kalmaz) ──
    drawOneBubble(i);
    bubs[i].drawn = true;

    // ── 2) Sonra sadece altta kalan kuyruk şeridini sil ──
    // Eski dairenin altı (newY+r+1 .. oldY+r+1) artık boş
    if (oldY != newY) {
      int16_t tailTop = max((int16_t)(newY + r + 1), (int16_t)(PLAY_TOP + 1));
      int16_t tailBot = min((int16_t)(oldY + r + 2), (int16_t)(PLAY_BOT - 1));
      if (tailBot > tailTop) {
        int16_t tx1 = max((int16_t)(oldX - r - 1), (int16_t)0);
        int16_t tx2 = min((int16_t)(oldX + r + 2), (int16_t)(SCR_W - 1));
        tft.fillRect(tx1, tailTop, tx2 - tx1, tailBot - tailTop, C_BG);
      }
    }
  }
}

// ── Tek balonu çiz ────────────────────────────────────────
void drawOneBubble(int i) {
  int16_t bx = (int16_t)bubs[i].x;
  int16_t by = (int16_t)bubs[i].y;
  uint8_t  r = bubs[i].r;
  uint16_t c = bubs[i].color;

  // Ana dolu daire
  tft.fillCircle(bx, by, r, c);

  // Sol-üst parlama (cam efekti)
  tft.fillCircle(bx - r / 3, by - r / 3, max(2, (int)(r / 4)), brighten(c, 70));

  // Beyaz dış çizgi
  tft.drawCircle(bx, by, r, C_WHITE);
}

// ── Tek balonu sil (bounding box ile hızlı silme) ─────────
void eraseOneBubble(int i) {
  uint8_t  r  = bubs[i].r + 2;
  int16_t  bx = (int16_t)bubs[i].ox;
  int16_t  by = (int16_t)bubs[i].oy;
  int16_t  x1 = max((int16_t)(bx - r), (int16_t)0);
  int16_t  y1 = max((int16_t)(by - r), (int16_t)(PLAY_TOP + 1));
  int16_t  x2 = min((int16_t)(bx + r), (int16_t)(SCR_W - 1));
  int16_t  y2 = min((int16_t)(by + r), (int16_t)(PLAY_BOT - 1));
  if (x2 > x1 && y2 > y1) {
    tft.fillRect(x1, y1, (int16_t)(x2 - x1), (int16_t)(y2 - y1), C_BG);
  }
}

// ══════════════════════════════════════════════════════════════
//  DOKUNMA OLAYLARI
// ══════════════════════════════════════════════════════════════
void handleTouch(int16_t tx, int16_t ty) {
  // Sadece oyun alanında işle
  if (ty < PLAY_TOP || ty >= PLAY_BOT) return;

  bool hit = false;
  for (int i = 0; i < MAX_BUBBLES; i++) {
    if (bubs[i].alive && hitBubble(i, tx, ty)) {
      popBubble(i);
      hit = true;
      break;
    }
  }

  // Her dokunuşta yıldız efekti
  sparkFX.x      = tx;
  sparkFX.y      = ty;
  sparkFX.frame  = 0;
  sparkFX.active = true;

  if (!hit) {
    // Iskaladı – küçük X işareti
    tft.drawLine(tx - 6, ty - 6, tx + 6, ty + 6, 0x4208);
    tft.drawLine(tx - 6, ty + 6, tx + 6, ty - 6, 0x4208);
  }
}

// ── Balon isabet testi (biraz affedici yarıçap) ────────────
bool hitBubble(int i, int16_t tx, int16_t ty) {
  float dx = tx - bubs[i].x;
  float dy = ty - bubs[i].y;
  float r  = bubs[i].r + 7;  // hafif geniş hedef kutusu
  return (dx * dx + dy * dy) <= (r * r);
}

// ── Balonu patlat ─────────────────────────────────────────
void popBubble(int i) {
  score++;
  updateScoreBox();  // sadece skor kutucuğunu yeniden çiz

  // Patlama animasyonunu başlat
  popFX.x      = (int16_t)bubs[i].x;
  popFX.y      = (int16_t)bubs[i].y;
  popFX.color  = bubs[i].color;
  popFX.frame  = 0;
  popFX.active = true;

  // Balonu hemen sil
  if (bubs[i].drawn) {
    bubs[i].ox = bubs[i].x;
    bubs[i].oy = bubs[i].y;
    eraseOneBubble(i);
  }
  bubs[i].alive = false;
}

// ══════════════════════════════════════════════════════════════
//  PATLAMA ANİMASYONU  (genişleyen + sönen halka)
// ══════════════════════════════════════════════════════════════
void tickPopAnim() {
  if (popFX.frame >= 7) {
    popFX.active = false;
    return;
  }

  uint8_t ringR = 8 + popFX.frame * 7;
  uint8_t fac   = 7 - popFX.frame;  // 7..1 → koyudan açığa sönme

  // Orijinal rengi çerçevede söndür
  uint8_t pr = (uint8_t)(((popFX.color >> 11) & 0x1F) << 3);
  uint8_t pg = (uint8_t)(((popFX.color >> 5)  & 0x3F) << 2);
  uint8_t pb = (uint8_t)( (popFX.color & 0x1F)        << 3);

  uint16_t col = tft.color565(
    (uint8_t)((pr * fac) / 7),
    (uint8_t)((pg * fac) / 7),
    (uint8_t)((pb * fac) / 7)
  );

  // Çift halka → daha görünür efekt
  tft.drawCircle(popFX.x, popFX.y, ringR,     col);
  tft.drawCircle(popFX.x, popFX.y, ringR + 1, col);
  popFX.frame++;
}

// ══════════════════════════════════════════════════════════════
//  YILDIZ EFEKT ANİMASYONU  (dokunma noktasında küçülen yıldız)
// ══════════════════════════════════════════════════════════════
void tickSparkAnim() {
  if (sparkFX.frame >= 5) {
    sparkFX.active = false;
    return;
  }

  const uint16_t sparkCols[] = {
    C_WHITE, C_YELLOW, C_CYAN, 0xFD20, C_BG
  };

  uint8_t sz = (uint8_t)(5 - sparkFX.frame);  // küçülen yıldız

  // Önceki kareyi sil (arka plan rengiyle üzeri kapat)
  if (sparkFX.frame > 0) {
    drawStar(sparkFX.x, sparkFX.y, sz + 1, C_BG);
  }

  drawStar(sparkFX.x, sparkFX.y, sz, sparkCols[sparkFX.frame]);
  sparkFX.frame++;
}

// ── 8 kollu yıldız çiz ────────────────────────────────────
void drawStar(int16_t cx, int16_t cy, uint8_t sz, uint16_t col) {
  if (sz == 0) return;
  tft.drawFastHLine(cx - sz, cy,      (uint16_t)(sz * 2 + 1), col);
  tft.drawFastVLine(cx,      cy - sz, (uint16_t)(sz * 2 + 1), col);
  tft.drawLine(cx - sz, cy - sz, cx + sz, cy + sz, col);
  tft.drawLine(cx - sz, cy + sz, cx + sz, cy - sz, col);
}

// ══════════════════════════════════════════════════════════════
//  KOORDİNAT DÖNÜŞÜMÜ  (ham dokunma → ekran pikseli)
//  Kalibrasyon değerlerini değiştirmek için TS_X/Y_MIN/MAX'i düzenle.
// ══════════════════════════════════════════════════════════════
int16_t toScreenX(int raw) {
  int x = map(raw, TS_X_MIN, TS_X_MAX, 0, SCR_W);
  x = SCR_W - x;
  return (int16_t)constrain(x, 0, SCR_W - 1);
}

int16_t toScreenY(int raw) {
  int y = map(raw, TS_Y_MIN, TS_Y_MAX, 0, SCR_H);
  y = SCR_H - y;
  return (int16_t)constrain(y, 0, SCR_H - 1);
}

// ══════════════════════════════════════════════════════════════
//  YARDIMCI: 565 renk açma
// ══════════════════════════════════════════════════════════════
uint16_t brighten(uint16_t c, int amount) {
  int r = min(255, (int)(((c >> 11) & 0x1F) * 8  + amount));
  int g = min(255, (int)(((c >> 5)  & 0x3F) * 4  + amount));
  int b = min(255, (int)( (c & 0x1F)        * 8  + amount));
  return tft.color565((uint8_t)r, (uint8_t)g, (uint8_t)b);
}

/*
 * ══════════════════════════════════════════════════════════════
 *  AÇIKLAMA & ÖZELLEŞTİRME REHBERİ
 * ══════════════════════════════════════════════════════════════
 *
 *  Bu demo ne yapar?
 *  -----------------
 *  Açılış ekranında 2.8 saniyelik splash gösterilir.
 *  Ana ekranda renkli baloncuklar alttan yukarı yükselir.
 *  Balonlara dokunulduğunda:
 *    - Patlama halkası animasyonu (7 kare, sönen renk)
 *    - Yıldız efekti (5 kare, küçülen)
 *    - Skor üst çubukta güncellenir
 *    - Alt çubukta dokunma koordinatı gösterilir
 *
 *  Flicker önleme:
 *    Balonlar 3 fazlı güncelleme ile çizilir:
 *    1) Tüm balonların eski konumları kaydedilir + hareket
 *    2) Tüm balonlar eski konumda silinir (fillRect)
 *    3) Tüm balonlar yeni konumda çizilir
 *    Böylece tam ekran redraw yapılmaz.
 *
 *  Kolay değiştirilebilir kısımlar:
 *  ----------------------------------
 *  RENKLER:
 *    - BUBBLE_PAL[] dizisi → balon renklerini değiştir (RGB565)
 *    - C_BG, C_YELLOW, C_CYAN → genel arayüz renkleri
 *
 *  BALONLAR:
 *    - BUBBLE_R_MIN / BUBBLE_R_MAX → balon boyutu aralığı
 *    - MAX_BUBBLES               → maksimum eş zamanlı balon
 *    - BUBBLE_SPAWN_MS           → yeni balon üretim aralığı
 *    - spd = random(10,32)/10.0  → hız aralığı (satır: spawnBubble)
 *
 *  ANİMASYON:
 *    - tickPopAnim() içinde ringR formülü → halka büyüme hızı
 *    - popFX.frame >= 7           → toplam patlama kare sayısı
 *    - tickSparkAnim() içinde sparkCols[] → yıldız renk geçişi
 *
 *  KALİBRASYON:
 *    - TS_X_MIN / TS_X_MAX / TS_Y_MIN / TS_Y_MAX
 *    - Dokunma hassas değilse bu değerleri seri monitörden ölçüp güncelle
 *    - toScreenX/Y fonksiyonlarındaki çevirme mantığını değiştirme
 *      (rotation 3 için x = SCR_W - x, y = SCR_H - y gerekli)
 *
 *  ZAMANLAMA:
 *    - FRAME_MS     → 18ms = ~55fps, düşürürsen daha hızlı ama daha fazla
 *                     SPI trafiği
 *    - DEBOUNCE_MS  → 150ms dokunma tekrar engeli
 * ══════════════════════════════════════════════════════════════
 */
