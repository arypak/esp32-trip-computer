// Arduino cekirdegi (esp32-hal-misc.c) WiFi'den gelen yeni surumu acilista hemen onaylar. Bu tanim onun zayif
// verifyRollbackLater()'ini ezer: onayi 60 sn sorunsuz calistiktan sonra koruma.ino verir. .ino'da olamaz:
// Arduino .ino fonksiyonlarina C++ bildirimi uretir, C bagli tanimla cakisir.
extern "C" bool verifyRollbackLater() { return true; }
