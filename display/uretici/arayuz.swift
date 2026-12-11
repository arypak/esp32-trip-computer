// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ESP32 Trip Computer: DWIN DMG80480C043_01WTC arayuzu (800x480), tasarim v2.
//
// Resimleri cizer (arka planlar ve ikonlar) ve her sayfanin kontrollerini kontroller.json'a yazar.
// Paketleme paketle.py'de. Acilis animasyonu ayri (acilis.swift): once o calisir, sayfa 4 ciktisini kullanir.
//
// v2: DIN rakamlar, 60 parcali parlayan gosterge yayi, kartlarda parcali cubuk, simgeli sekmeler.
//  - Iki tema: 0 camgobegi, 1 beyaz-kirmizi. Arka planlar temadan bagimsiz; temaya gore degisen her sey
//    ikon takimi. ESP32 temayi SP ile ikon araligini degistirerek uygular.
//  - Yay kareleri uc gostergede ortak (devir, avans, tuketim); skala (centik, rakam, kirmizi bolge) yayin
//    ustunde seffaf ikon (siyah suzulur). Devirde ust sinir (7000/8000/9000) x kirmizi bolge (250'lik)
//    basina bir skala; ESP32 ayara gore secer.
//  - Ayarlar: sayfa 5 GORUNUM, 6 GOSTERGE, 7 ALARMLAR, 8 ALARM DUZENLE, 9 GPS.
//
// DWIN kisitlari: ikon en/boyu 8'in kati (JPEG MCU). Degisen rakamlarin arkasi duz renk (rakam ikonu opak).
// Kontroller dosya sirasiyla cizilir, sonraki ustte.
//
// Kullanim: arayuz <cikis_klasoru>
//   <cikis>/32/<sayfa>.png   arka planlar (32.ICL)
//   <cikis>/40/<id>.png      ikonlar (40.ICL)
//   <cikis>/kontroller.json  sayfa kontrolleri, VP/SP haritasi, rakam genislikleri, ikon tabanlari

import AppKit
import CoreImage

let OUT = CommandLine.arguments[1]
let W = 800, H = 480
let ICON_LIB = 40
typealias F = CGFloat

// ================================================================ renkler

let SRGB = CGColorSpace(name: CGColorSpace.sRGB)!
func rgb(_ h: UInt32) -> NSColor {
  NSColor(srgbRed: CGFloat((h >> 16) & 255) / 255, green: CGFloat((h >> 8) & 255) / 255, blue: CGFloat(h & 255) / 255, alpha: 1)
}
func rgb565(_ h: UInt32) -> Int {
  let r = Int((h >> 16) & 255), g = Int((h >> 8) & 255), b = Int(h & 255)
  return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
}
func col(_ h: UInt32, _ a: F = 1) -> CGColor {
  CGColor(colorSpace: SRGB, components: [F((h >> 16) & 255) / 255, F((h >> 8) & 255) / 255, F(h & 255) / 255, a])!
}
func mixc(_ a: UInt32, _ b: UInt32, _ t: F) -> UInt32 {
  var o: UInt32 = 0
  for sh: UInt32 in [16, 8, 0] {
    let x = F((a >> sh) & 255), y = F((b >> sh) & 255)
    o |= UInt32(max(0, min(255, (x + (y - x) * t).rounded()))) << sh
  }
  return o
}
func grad(_ s: [(F, UInt32, F)]) -> CGGradient {
  var l: [F] = s.map { $0.0 }
  return CGGradient(colorsSpace: SRGB, colors: s.map { col($0.1, $0.2) } as CFArray, locations: &l)!
}

// v2 paleti
let hBG: UInt32 = 0x000000, hCARD: UInt32 = 0x0D1013, hEDGE: UInt32 = 0x1E2329
let hTEXT: UInt32 = 0xF2F4F6, hTXT2: UInt32 = 0x8B929B, hTXT3: UInt32 = 0x4B5159, hTABOFF: UInt32 = 0x5A6169
let hWARN: UInt32 = 0xFFAE1F, hDANGER: UInt32 = 0xFF3B30, hOK: UInt32 = 0x34D17A, hBRAND: UInt32 = 0xE0262E
let hUNLIT: UInt32 = 0x15191D, hBLACK: UInt32 = 0x000000
// Renk paleti: gosterge, cubuk ve vurgu bu 7 renkten secilir (hazir kombinasyon ya da ozel). Her renk icin
// ikonlar ayri uretilir (renk basina ~0,4 MB); ekran rengi calisirken boyayamiyor. lo: yayin basindaki koyu ton.
// 2026-12-09: 10'dan 7'ye indi (yer icin): TURUNCU ve LIMON uyari rengi AMBER'e, MAVI CAMGOBEGI'ne cok yakindi.
// Sira degisirse ESP32'deki NVS tasima tablosu (backlightBegin, "pal") da degismeli.
struct Renk { let ad: String; let hi: UInt32; let lo: UInt32 }
let PALET: [Renk] = [
  Renk(ad: "CAMGÖBEĞİ", hi: 0x22C7F5, lo: 0x0B5C80), Renk(ad: "MOR", hi: 0xA866FF, lo: 0x40206E),
  Renk(ad: "PEMBE", hi: 0xFF4F9A, lo: 0x6A1238), Renk(ad: "KIRMIZI", hi: 0xFF3B30, lo: 0x6A0F0A),
  Renk(ad: "AMBER", hi: 0xFFAE1F, lo: 0x7A4A00), Renk(ad: "YEŞİL", hi: 0x34D17A, lo: 0x0E5A30),
  Renk(ad: "BEYAZ", hi: 0xE9EEF3, lo: 0x5F6873),
]
let PN = PALET.count
let P_KIRMIZI = 3, P_AMBER = 4, P_BEYAZ = 6      // uyari / alarm renkleri de paletten
// Hazir kombinasyonlar: ad, gosterge, cubuk, vurgu (palet sirasi)
// Gosterge ve cubukta KIRMIZI / AMBER yok: uyari ve alarm o renklerde.
let HAZIR: [(String, Int, Int, Int)] = [("BUZ", 0, 0, 0), ("KLASİK", 6, 6, 3), ("KAR", 6, 0, 0), ("ZÜMRÜT", 5, 5, 5),
                                       ("GECE", 1, 1, 0), ("NEON", 2, 0, 2), ("ORKİDE", 1, 2, 1), ("ŞİMŞEK", 0, 6, 4)]
let hPILL_WARN = mixc(hBG, hWARN, 0.16), hPILL_DANGER = mixc(hBG, hDANGER, 0.16)
// sayfa 4 (acilis) eski adlari kullaniyor
let BG = rgb(hBG), TEXT = rgb(hTEXT), DIM = rgb(hTXT2), MUTED = rgb(0x5A5C5A)

// ================================================================ cizim altyapisi

var C: CGContext!                 // image() icindeki baglam (y asagi)
var curW = 0, curH = 0

func image(_ w: Int, _ h: Int, _ bg: NSColor, _ draw: () -> Void) -> NSBitmapImageRep {
  let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: w, pixelsHigh: h, bitsPerSample: 8, samplesPerPixel: 4,
                             hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
  NSGraphicsContext.saveGraphicsState()
  let g = NSGraphicsContext(bitmapImageRep: rep)!
  let c = g.cgContext
  c.translateBy(x: 0, y: CGFloat(h)); c.scaleBy(x: 1, y: -1)
  NSGraphicsContext.current = NSGraphicsContext(cgContext: c, flipped: true)
  let oldC = C, oldW = curW, oldH = curH
  C = c; curW = w; curH = h
  bg.setFill(); NSRect(x: 0, y: 0, width: w, height: h).fill()
  draw()
  C = oldC; curW = oldW; curH = oldH
  NSGraphicsContext.restoreGraphicsState()
  return rep
}
func imageH(_ w: Int, _ h: Int, _ bg: UInt32, _ draw: () -> Void) -> NSBitmapImageRep { image(w, h, rgb(bg), draw) }

// PNG yazilir; JPEG'e paketle.py (Pillow/libjpeg) cevirir. Apple'in JPEG kodlayicisi restart
// isaretleri (DRI) ekliyor ve ekranin cozucusu bunlari tanimiyor.
func saveJPEG(_ rep: NSBitmapImageRep, _ path: String) {
  try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: path))
}

func font(_ s: CGFloat, _ w: NSFont.Weight = .bold, mono: Bool = false) -> NSFont {
  mono ? NSFont.monospacedDigitSystemFont(ofSize: s, weight: w) : NSFont.systemFont(ofSize: s, weight: w)
}
func din(_ s: F) -> NSFont { NSFont(name: "DINAlternate-Bold", size: s)! }
func sf(_ s: F, _ w: String = "Semibold") -> NSFont { NSFont(name: "SFProText-\(w)", size: s) ?? NSFont.systemFont(ofSize: s, weight: .semibold) }
func sfd(_ s: F, _ w: String = "Bold") -> NSFont { NSFont(name: "SFProDisplay-\(w)", size: s) ?? NSFont.systemFont(ofSize: s, weight: .bold) }
let DIN_BIG: F = 100, DIN_MID: F = 50, DIN_TOP: F = 100.0 / 3, DIN_SMALL: F = 50.0 / 3   // rakam genisligi 48/24/16/8 px

// Satir kutusuna gore ortalanmis yazi (eski; sayfa 4)
@discardableResult
func text(_ s: String, _ x: CGFloat, _ yMid: CGFloat, _ f: NSFont, _ c: NSColor, _ align: Int = 0) -> CGFloat {
  let a = NSAttributedString(string: s, attributes: [.font: f, .foregroundColor: c])
  let sz = a.size()
  let x0 = align == 0 ? x : align == 1 ? x - sz.width / 2 : x - sz.width
  a.draw(at: NSPoint(x: x0, y: yMid - sz.height / 2))
  return sz.width
}
// Buyuk harf yuksekligine gore ortalanmis yazi (v2)
@discardableResult
func ctext(_ s: String, _ x: F, _ yMid: F, _ f: NSFont, _ h: UInt32, align: Int = 0, kern: F = 0) -> F {
  let at = NSAttributedString(string: s, attributes: [.font: f, .foregroundColor: rgb(h), .kern: kern])
  let w = at.size().width - (kern > 0 ? kern : 0)
  let x0 = align == 0 ? x : (align == 1 ? x - w / 2 : x - w)
  at.draw(at: NSPoint(x: x0, y: yMid + f.capHeight / 2 - f.ascender))
  return w
}
func textW(_ s: String, _ f: NSFont, kern: F = 0) -> F {
  NSAttributedString(string: s, attributes: [.font: f, .kern: kern]).size().width - (kern > 0 ? kern : 0)
}

func rrect(_ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ h: CGFloat, _ r: CGFloat, _ c: NSColor) {
  c.setFill(); NSBezierPath(roundedRect: NSRect(x: x, y: y, width: w, height: h), xRadius: r, yRadius: r).fill()
}

// CG sekil yardimcilari
func rr(_ x: F, _ y: F, _ w: F, _ h: F, _ r: F) -> CGPath {
  let rad = min(r, w / 2 - 0.01, h / 2 - 0.01)
  return CGPath(roundedRect: CGRect(x: x, y: y, width: w, height: h), cornerWidth: rad, cornerHeight: rad, transform: nil)
}
func circ(_ x: F, _ y: F, _ r: F) -> CGPath { CGPath(ellipseIn: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r), transform: nil) }
func lineP(_ q: [(F, F)]) -> CGPath { let m = CGMutablePath(); m.addLines(between: q.map { CGPoint(x: $0.0, y: $0.1) }); return m }
func fill(_ c: CGContext, _ p: CGPath, _ h: UInt32, _ a: F = 1) { c.addPath(p); c.setFillColor(col(h, a)); c.fillPath() }
func stroke(_ c: CGContext, _ p: CGPath, _ h: UInt32, _ w: F, _ a: F = 1) {
  c.addPath(p); c.setStrokeColor(col(h, a)); c.setLineWidth(w); c.setLineCap(.round); c.setLineJoin(.round); c.strokePath()
}
func hairline(_ c: CGContext, _ y: F) {
  c.saveGState(); c.addRect(CGRect(x: 0, y: y, width: F(W), height: 1)); c.clip()
  c.drawLinearGradient(grad([(0, 0x2A3038, 0), (0.5, 0x2A3038, 1), (1, 0x2A3038, 0)]), start: .zero, end: CGPoint(x: F(W), y: 0), options: [])
  c.restoreGState()
}

// Parlama: icerik ayri katmana cizilir, bulaniklastirilir, toplamali bindirilir (gecerli resmin boyutunda)
let CIX = CIContext(options: [.workingColorSpace: SRGB, .outputColorSpace: SRGB])
func glow(sigma: F, alpha: F, _ body: (CGContext) -> Void) {
  let w = curW, h = curH
  let g = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: SRGB,
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  g.translateBy(x: 0, y: F(h)); g.scaleBy(x: 1, y: -1)
  body(g)
  let e = CGRect(x: 0, y: 0, width: w, height: h)
  let ci = CIImage(cgImage: g.makeImage()!).clampedToExtent().applyingGaussianBlur(sigma: Double(sigma)).cropped(to: e)
  let img = CIX.createCGImage(ci, from: e)!
  C.saveGState(); C.setBlendMode(.plusLighter); C.setAlpha(alpha)
  C.translateBy(x: 0, y: F(h)); C.scaleBy(x: 1, y: -1)
  C.draw(img, in: e)
  C.restoreGState()
}

// ================================================================ ikon kutuphanesi ve kontroller

// Ekranin JPEG cozucusu icin ikon boyutlari 8'in kati (4:4:4'te bir MCU 8x8)
func up8(_ v: Int) -> Int { (v + 7) / 8 * 8 }

// Ikon kutuphaneleri: 40 (ana), 16 (devir skalalari; 40.ICL flash sonuna dayaninca ayrildi)
let SKALA_LIB = 16
var nextIcon = 0
var libNext: [Int: Int] = [:]
func addIcon(_ rep: NSBitmapImageRep, lib: Int = ICON_LIB) -> Int {
  precondition(rep.pixelsWide % 8 == 0 && rep.pixelsHigh % 8 == 0, "ikon 8'in kati degil: \(rep.pixelsWide)x\(rep.pixelsHigh)")
  if lib == ICON_LIB {
    let id = nextIcon
    nextIcon += 1
    saveJPEG(rep, "\(OUT)/\(ICON_LIB)/\(id).png")
    return id
  }
  let id = libNext[lib, default: 0]
  libNext[lib] = id + 1
  if id == 0 { try! FileManager.default.createDirectory(atPath: "\(OUT)/\(lib)", withIntermediateDirectories: true) }
  saveJPEG(rep, "\(OUT)/\(lib)/\(id).png")
  return id
}

var pages: [Int: [[String: Any]]] = [:]
func ctl(_ page: Int, _ c: [String: Any]) { pages[page, default: []].append(c) }

var vpMap: [String: Int] = [:]
var spMap: [String: Int] = [:]
var nextSP = 0x7000
func sp(_ name: String, words: Int) -> Int {
  precondition(spMap[name] == nil, "SP adi iki kez: \(name)")
  let a = nextSP
  spMap[name] = a
  nextSP += (words + 15) / 16 * 16
  return a
}
func vp(_ name: String, _ v: Int) {
  if let old = vpMap[name] { precondition(old == v, "VP \(name) iki farkli adreste") }
  vpMap[name] = v
}

var digitSets: [String: [String: Any]] = [:]
var iconBases: [String: Int] = [:]   // ESP32'nin SP ile sectigi ikon takimlarinin ilk numarasi
var defines: [String: Int] = [:]     // basliga giden diger sabitler

// Rakam takimi: [0123456789-.] sirasinda 12 ikon (sanatsal degisken bu sirayi ister)
func digitSetFont(_ name: String, _ f: NSFont, size: CGFloat, fg: NSColor, bg: NSColor, dotW: Int? = nil, dashW: Int? = nil) -> Int {
  let h = up8(Int((f.capHeight + 2 * size * 0.10).rounded(.up)))
  let pad = ((CGFloat(h) - f.capHeight) / 2).rounded()
  var widths: [Int] = []
  var first = -1
  for ch in Array("0123456789-.") {
    let a = NSAttributedString(string: String(ch), attributes: [.font: f, .foregroundColor: fg])
    var w = up8(Int(a.size().width.rounded(.up)))
    if ch == "." { w = dotW ?? up8(Int((size * 0.30).rounded())) }
    if ch == "-" { w = dashW ?? up8(Int((size * 0.40).rounded())) }
    let rep = image(w, h, bg) {
      let x = (CGFloat(w) - a.size().width) / 2
      a.draw(at: NSPoint(x: x, y: pad + f.capHeight - f.ascender))
    }
    let id = addIcon(rep)
    if first < 0 { first = id }
    widths.append(w)
  }
  digitSets[name] = ["icon0": first, "h": h, "w": widths]
  return first
}
// Eski (sistem fontu) takim: sayfa 4'teki yuzde
func digitSet(_ name: String, size: CGFloat, fg: NSColor, bg: NSColor, weight: NSFont.Weight = .bold) -> Int {
  digitSetFont(name, font(size, weight, mono: true), size: size, fg: fg, bg: bg)
}
// DIN takimi: rakam 0,48 em (tam 8'in kati boylar secildi), nokta dar
func dinSet(_ name: String, _ size: F, fg: UInt32, bg: UInt32) -> Int {
  let f = din(size)
  let dot = up8(Int(textW(".", f).rounded(.up)))
  let dash = up8(Int(textW("-", f).rounded(.up)))
  return digitSetFont(name, f, size: size, fg: rgb(fg), bg: rgb(bg), dotW: dot, dashW: dash)
}
func digH(_ set: String) -> Int { digitSets[set]!["h"] as! Int }
func digW(_ set: String, _ s: String) -> Int {
  let w = digitSets[set]!["w"] as! [Int]
  return s.reduce(0) { $0 + ($1 == "-" ? w[10] : $1 == "." ? w[11] : w[Int(String($1))!]) }
}

// Sanatsal degisken (0x5A03). x,y: sol ust (sola hizali) ya da sag ust (saga hizali)
func artVar(_ page: Int, _ vpName: String, _ vpA: Int, x: Int, y: Int, set: String, digits: Int, decimals: Int = 0,
            signed: Bool = false, right: Bool = false, spName: String? = nil, vpmode: Int? = nil) {
  vp(vpName, vpA)
  var c: [String: Any] = ["type": "art", "vp": vpA, "x": x, "y": y, "icon0": digitSets[set]!["icon0"]!, "lib": ICON_LIB,
                          "mode": 1, "int": digits, "dec": decimals, "vpmode": vpmode ?? (signed ? 0 : 5), "align": right ? 1 : 0, "set": set]
  if let n = spName { c["sp"] = sp(n, words: 9) } else { c["sp"] = 0xFFFF }
  ctl(page, c)
}

// Degisken ikon (0x5A00): VP degeri vmin..vmax arasinda iconMin..iconMax gosterir, disinda hicbir sey.
// seffaf: siyah (filtre esiginin alti) cizilmez; alttaki kontrol gorunur.
func varIcon(_ page: Int, _ vpName: String, _ vpA: Int, x: Int, y: Int, vmin: Int, vmax: Int, iconMin: Int, iconMax: Int, spName: String? = nil,
             lib: Int = ICON_LIB, seffaf: Bool = false) {
  vp(vpName, vpA)
  var c: [String: Any] = ["type": "varicon", "vp": vpA, "x": x, "y": y, "vmin": vmin, "vmax": vmax,
                          "iconmin": iconMin, "iconmax": iconMax, "lib": lib, "mode": seffaf ? 0 : 1, "filter": seffaf ? 0x08 : 0]
  if let n = spName { c["sp"] = sp(n, words: 10) } else { c["sp"] = 0xFFFF }
  ctl(page, c)
}

// Ilerleme cubugu (0x5A23)
func bar(_ page: Int, _ vpName: String, _ vpA: Int, x: Int, y: Int, w: Int, h: Int, fg: UInt32, bg: UInt32, vmin: Int, vmax: Int, spName: String,
         border: Bool = false) {
  vp(vpName, vpA)
  ctl(page, ["type": "bar", "vp": vpA, "sp": sp(spName, words: 13), "xs": x, "ys": y, "xe": x + w - 1, "ye": y + h - 1,
             "border": rgb565(0x212421), "fg": rgb565(fg), "bg": rgb565(bg), "vmax": vmax, "vmin": vmin, "mode": border ? 0x00 : 0x01, "dir": 0x00])
}

// ================================================================ yerlesim

// Alt sekmeler (mantiksal sayfa sirasi) ve ekrandaki resim numaralari. PERFORMANS iki resim: 13 DRAG, 14 TUR.
let PAGES = ["MOTOR", "HARİTA", "YAKIT", "YOLCULUK", "PERFORMANS", "DURUM"]
let TAB_N = PAGES.count
func tabCX(_ i: Int) -> F { (F(i) + 0.5) * F(W) / F(TAB_N) }
func tabX(_ i: Int) -> Int { Int(tabCX(i).rounded()) - 64 }       // sekme ikonu 128 px
let TOP_SEP: F = 52, TAB_SEP: F = 412, TAB_Y = 416
let GCX: F = 226, GCY: F = 246, RIN: F = 136, ROUT: F = 158, SEG_N = 60
let ARC_N = SEG_N + 1
let ARC_X = 56, ARC_Y = 72, ARC_W = 344, ARC_H = 304          // yay ikonu (halka + parlama)
let SK_X = 24, SK_Y = 48, SK_W = 400, SK_H = 344              // skala ikonu (seffaf, yayin ustunde)
let CX: F = 430, CW: F = 350, CH: F = 108
let CYS: [F] = [66, 182, 298]
let BAR_SEG = 26
let BAR_X = Int(CX) + 16, BAR_W = 320, BAR_H = 16
let TPS_SEG = 16, TPS_X = Int(GCX) - 66, TPS_Y = 297, TPS_W = 136
let CLOCK_X0 = 364, CLOCK_Y = 11
let BAT_RIGHT = 712

// ================================================================ simgeler (cizgi)

typealias Glyph = (CGContext, F, F, UInt32) -> Void

func gThermo(_ waves: Bool) -> Glyph {
  return { c, x, y, h in
    let p = CGMutablePath(); p.addRoundedRect(in: CGRect(x: x + 5, y: y, width: 6, height: 15), cornerWidth: 3, cornerHeight: 3)
    stroke(c, p, h, 1.6); stroke(c, circ(x + 8, y + 18, 4.2), h, 1.6)
    fill(c, circ(x + 8, y + 18, 2.2), h); fill(c, rr(x + 7.2, y + 6, 1.6, 11, 0.8), h)
    if waves {
      for k in 0..<2 {
        let yy = y + 8 + F(k) * 6, m = CGMutablePath()
        m.move(to: CGPoint(x: x + 15, y: yy)); m.addCurve(to: CGPoint(x: x + 23, y: yy), control1: CGPoint(x: x + 17.5, y: yy - 3), control2: CGPoint(x: x + 20.5, y: yy + 3))
        stroke(c, m, h, 1.5)
      }
    } else {
      for k in 0..<3 { stroke(c, lineP([(x + 15, y + 4 + F(k) * 5), (x + 23 - F(k % 2) * 3, y + 4 + F(k) * 5)]), h, 1.5) }
    }
  }
}
let gTurbo: Glyph = { c, x, y, h in
  stroke(c, circ(x + 11, y + 11, 10), h, 1.6)
  for k in 0..<5 {
    let a = F(k) * 2 * .pi / 5, m = CGMutablePath()
    m.move(to: CGPoint(x: x + 11 + cos(a) * 2.5, y: y + 11 + sin(a) * 2.5))
    m.addQuadCurve(to: CGPoint(x: x + 11 + cos(a + 0.9) * 8.5, y: y + 11 + sin(a + 0.9) * 8.5), control: CGPoint(x: x + 11 + cos(a + 0.2) * 7, y: y + 11 + sin(a + 0.2) * 7))
    stroke(c, m, h, 1.4)
  }
  fill(c, circ(x + 11, y + 11, 2), h)
}
// Arac akusu: kutu, iki kutup basi, arti/eksi
let gBattery: Glyph = { c, x, y, h in
  fill(c, rr(x + 3.5, y + 2, 5, 3.5, 1), h); fill(c, rr(x + 17.5, y + 2, 5, 3.5, 1), h)
  stroke(c, rr(x + 1, y + 5, 24, 15, 2.5), h, 1.7)
  stroke(c, lineP([(x + 4.5, y + 12.5), (x + 9.5, y + 12.5)]), h, 1.6)
  stroke(c, lineP([(x + 16.5, y + 12.5), (x + 21.5, y + 12.5)]), h, 1.6)
  stroke(c, lineP([(x + 19, y + 10), (x + 19, y + 15)]), h, 1.6)
}
let gGauge: Glyph = { c, x, y, h in
  let m = CGMutablePath(); m.addArc(center: CGPoint(x: x + 12, y: y + 14), radius: 10.5, startAngle: .pi * 0.8, endAngle: .pi * 2.2, clockwise: false)
  stroke(c, m, h, 1.8); stroke(c, lineP([(x + 12, y + 14), (x + 18, y + 8)]), h, 2); fill(c, circ(x + 12, y + 14, 2.2), h)
}
let gMap: Glyph = { c, x, y, h in
  for k in 0...3 {
    let t = F(k) / 3
    stroke(c, lineP([(x + 2 + 8 * t, y + 18 - 14 * t), (x + 16 + 8 * t, y + 18 - 14 * t)]), h, 1.3)
    stroke(c, lineP([(x + 2 + 14 * t, y + 18), (x + 10 + 14 * t, y + 4)]), h, 1.3)
  }
  let m = CGMutablePath(); m.move(to: CGPoint(x: x + 3, y: y + 15)); m.addCurve(to: CGPoint(x: x + 23, y: y + 3), control1: CGPoint(x: x + 9, y: y + 4), control2: CGPoint(x: x + 15, y: y + 12))
  stroke(c, m, h, 2)
}
let gFuel: Glyph = { c, x, y, h in
  stroke(c, rr(x + 2, y + 2, 12, 19, 2), h, 1.6); fill(c, rr(x + 4.5, y + 5, 7, 5, 1), h)
  let m = CGMutablePath(); m.move(to: CGPoint(x: x + 14, y: y + 8)); m.addLine(to: CGPoint(x: x + 18, y: y + 8))
  m.addLine(to: CGPoint(x: x + 19, y: y + 17)); m.addQuadCurve(to: CGPoint(x: x + 22, y: y + 16), control: CGPoint(x: x + 21, y: y + 19))
  m.addLine(to: CGPoint(x: x + 21, y: y + 5)); m.addLine(to: CGPoint(x: x + 18, y: y + 2))
  stroke(c, m, h, 1.5)
}
let gPulse: Glyph = { c, x, y, h in
  stroke(c, lineP([(x, y + 12), (x + 6, y + 12), (x + 9, y + 4), (x + 13, y + 20), (x + 17, y + 9), (x + 19, y + 12), (x + 24, y + 12)]), h, 1.8)
}
let gInj: Glyph = { c, x, y, h in
  stroke(c, rr(x + 6, y + 1, 10, 12, 2), h, 1.6)
  stroke(c, lineP([(x + 8, y + 13), (x + 9.5, y + 18), (x + 12.5, y + 18), (x + 14, y + 13)]), h, 1.5)
  for k in -1...1 { stroke(c, lineP([(x + 11 + F(k) * 1.5, y + 20), (x + 11 + F(k) * 4.5, y + 24)]), h, 1.3) }
}
let gVE: Glyph = { c, x, y, h in
  stroke(c, circ(x + 12, y + 12, 10), h, 1.6)
  let m = CGMutablePath(); m.move(to: CGPoint(x: x + 5, y: y + 15)); m.addCurve(to: CGPoint(x: x + 19, y: y + 8), control1: CGPoint(x: x + 9, y: y + 6), control2: CGPoint(x: x + 14, y: y + 16))
  stroke(c, m, h, 1.6)
}
let gRoad: Glyph = { c, x, y, h in
  stroke(c, lineP([(x + 6, y + 22), (x + 10, y + 2)]), h, 1.6); stroke(c, lineP([(x + 18, y + 22), (x + 14, y + 2)]), h, 1.6)
  for k in 0..<3 { stroke(c, lineP([(x + 12, y + 4 + F(k) * 7), (x + 12, y + 7 + F(k) * 7)]), h, 1.6) }
}
let gAvg: Glyph = { c, x, y, h in stroke(c, circ(x + 12, y + 12, 9), h, 1.6); stroke(c, lineP([(x + 4, y + 20), (x + 20, y + 4)]), h, 1.6) }
let gGear: Glyph = { c, x, y, h in
  let cx = x + 14, cy = y + 14, m = CGMutablePath()
  for k in 0..<16 {                                // 8 dis
    let a0 = F(k) * .pi / 8, r: F = k % 2 == 0 ? 12.5 : 9.6
    let a1 = a0 + .pi / 8
    let p0 = CGPoint(x: cx + cos(a0 + 0.06) * r, y: cy + sin(a0 + 0.06) * r), p1 = CGPoint(x: cx + cos(a1 - 0.06) * r, y: cy + sin(a1 - 0.06) * r)
    if k == 0 { m.move(to: p0) } else { m.addLine(to: p0) }
    m.addLine(to: p1)
  }
  m.closeSubpath()
  stroke(c, m, h, 1.8); stroke(c, circ(cx, cy, 4.2), h, 1.8)
}
let gBack: Glyph = { c, x, y, h in stroke(c, lineP([(x + 10, y + 2), (x + 2, y + 11), (x + 10, y + 20)]), h, 2.4) }
let gPalette: Glyph = { c, x, y, h in
  stroke(c, circ(x + 12, y + 12, 10), h, 1.6)
  let m = CGMutablePath(); m.move(to: CGPoint(x: x + 12, y: y + 2)); m.addArc(center: CGPoint(x: x + 12, y: y + 12), radius: 10, startAngle: -.pi / 2, endAngle: .pi / 2, clockwise: false)
  m.closeSubpath(); fill(c, m, h)
}
let gBell: Glyph = { c, x, y, h in
  let m = CGMutablePath()
  m.move(to: CGPoint(x: x + 4, y: y + 18)); m.addLine(to: CGPoint(x: x + 6, y: y + 15)); m.addLine(to: CGPoint(x: x + 6, y: y + 10))
  m.addCurve(to: CGPoint(x: x + 18, y: y + 10), control1: CGPoint(x: x + 6, y: y + 2), control2: CGPoint(x: x + 18, y: y + 2))
  m.addLine(to: CGPoint(x: x + 18, y: y + 15)); m.addLine(to: CGPoint(x: x + 20, y: y + 18)); m.closeSubpath()
  stroke(c, m, h, 1.6); stroke(c, lineP([(x + 10, y + 21), (x + 14, y + 21)]), h, 1.8)
}
let gPin: Glyph = { c, x, y, h in
  let m = CGMutablePath()
  m.move(to: CGPoint(x: x + 12, y: y + 22))
  m.addCurve(to: CGPoint(x: x + 4, y: y + 9), control1: CGPoint(x: x + 8, y: y + 17), control2: CGPoint(x: x + 4, y: y + 13))
  m.addArc(center: CGPoint(x: x + 12, y: y + 9), radius: 8, startAngle: .pi, endAngle: 0, clockwise: false)
  m.addCurve(to: CGPoint(x: x + 12, y: y + 22), control1: CGPoint(x: x + 20, y: y + 13), control2: CGPoint(x: x + 16, y: y + 17))
  stroke(c, m, h, 1.6); stroke(c, circ(x + 12, y + 9, 3), h, 1.6)
}
let gCompass: Glyph = { c, x, y, h in
  stroke(c, circ(x + 12, y + 12, 10), h, 1.6)
  let m = CGMutablePath()
  m.move(to: CGPoint(x: x + 12, y: y + 4)); m.addLine(to: CGPoint(x: x + 15.5, y: y + 12))
  m.addLine(to: CGPoint(x: x + 12, y: y + 20)); m.addLine(to: CGPoint(x: x + 8.5, y: y + 12)); m.closeSubpath()
  stroke(c, m, h, 1.3)
  let n = CGMutablePath()
  n.move(to: CGPoint(x: x + 12, y: y + 4)); n.addLine(to: CGPoint(x: x + 15.5, y: y + 12)); n.addLine(to: CGPoint(x: x + 8.5, y: y + 12)); n.closeSubpath()
  fill(c, n, h)
}
let gStopwatch: Glyph = { c, x, y, h in
  stroke(c, circ(x + 12, y + 14, 9), h, 1.6)
  stroke(c, lineP([(x + 9, y + 2.5), (x + 15, y + 2.5)]), h, 1.8)
  stroke(c, lineP([(x + 12, y + 3), (x + 12, y + 5)]), h, 1.6)
  stroke(c, lineP([(x + 12, y + 14), (x + 16, y + 9.5)]), h, 1.8)
  stroke(c, lineP([(x + 19.5, y + 6.5), (x + 21.5, y + 4.5)]), h, 1.6)
}
let gHouse: Glyph = { c, x, y, h in
  stroke(c, lineP([(x + 3, y + 12), (x + 12, y + 4), (x + 21, y + 12)]), h, 1.8)
  stroke(c, lineP([(x + 6, y + 10), (x + 6, y + 21), (x + 18, y + 21), (x + 18, y + 10)]), h, 1.6)
  stroke(c, rr(x + 10, y + 14, 4, 7, 0.5), h, 1.4)
}
let gWifi: Glyph = { c, x, y, h in
  for (k, r) in [F(4.5), 9.5, 14.5].enumerated() {
    let m = CGMutablePath()
    m.addArc(center: CGPoint(x: x + 12, y: y + 20), radius: r, startAngle: -.pi * 0.75, endAngle: -.pi * 0.25, clockwise: false)
    stroke(c, m, h, k == 0 ? 1.8 : 1.6)
  }
  fill(c, circ(x + 12, y + 20, 1.8), h)
}
let gSpeaker: Glyph = { c, x, y, h in
  let m = CGMutablePath()
  m.move(to: CGPoint(x: x + 3, y: y + 9)); m.addLine(to: CGPoint(x: x + 8, y: y + 9)); m.addLine(to: CGPoint(x: x + 13, y: y + 4))
  m.addLine(to: CGPoint(x: x + 13, y: y + 20)); m.addLine(to: CGPoint(x: x + 8, y: y + 15)); m.addLine(to: CGPoint(x: x + 3, y: y + 15)); m.closeSubpath()
  stroke(c, m, h, 1.6)
  for r in [F(5), 9] {
    let a = CGMutablePath(); a.addArc(center: CGPoint(x: x + 13, y: y + 12), radius: r, startAngle: -.pi / 4, endAngle: .pi / 4, clockwise: false)
    stroke(c, a, h, 1.6)
  }
}
let gMoon: Glyph = { c, x, y, h in
  let d = F.pi / 180, m = CGMutablePath()
  m.addArc(center: CGPoint(x: x + 12, y: y + 12), radius: 9, startAngle: 50 * d, endAngle: 310 * d, clockwise: false)
  m.addArc(center: CGPoint(x: x + 17, y: y + 12), radius: 6.94, startAngle: -83.5 * d, endAngle: 83.5 * d, clockwise: true)
  m.closeSubpath(); fill(c, m, h)
}
let gCloud: Glyph = { c, x, y, h in
  let d = F.pi / 180, m = CGMutablePath()
  m.addArc(center: CGPoint(x: x + 7, y: y + 14.5), radius: 4.8, startAngle: 90 * d, endAngle: 250 * d, clockwise: false)
  m.addArc(center: CGPoint(x: x + 12.5, y: y + 10.5), radius: 6, startAngle: 200 * d, endAngle: 335 * d, clockwise: false)
  m.addArc(center: CGPoint(x: x + 18, y: y + 14.5), radius: 4.8, startAngle: 280 * d, endAngle: 450 * d, clockwise: false)
  m.closeSubpath()
  stroke(c, m, h, 1.6)
}
let gMountain: Glyph = { c, x, y, h in
  stroke(c, lineP([(x + 2, y + 20), (x + 9, y + 7), (x + 13, y + 13), (x + 16, y + 9), (x + 22, y + 20), (x + 2, y + 20)]), h, 1.6)
}
let TAB_GLYPH: [Glyph] = [gGauge, gMap, gFuel, gCompass, gStopwatch, gPulse]

// ================================================================ gosterge

func segPath(_ cx: F, _ cy: F, _ i: Int) -> CGPath {
  let step = 270.0 / F(SEG_N), gap: F = 1.1
  let a0 = (135 + F(i) * step + gap / 2) * .pi / 180, a1 = (135 + F(i + 1) * step - gap / 2) * .pi / 180
  let m = CGMutablePath()
  m.addArc(center: CGPoint(x: cx, y: cy), radius: ROUT, startAngle: a0, endAngle: a1, clockwise: false)
  m.addArc(center: CGPoint(x: cx, y: cy), radius: RIN, startAngle: a1, endAngle: a0, clockwise: true)
  m.closeSubpath()
  return m
}
// Yay karesi k: ilk k parca yanik. Renk: koyu tondan parlak tona
func arcFrame(_ k: Int, lo: UInt32, hi: UInt32) -> NSBitmapImageRep {
  imageH(ARC_W, ARC_H, hBG) {
    let cx = GCX - F(ARC_X), cy = GCY - F(ARC_Y)
    func color(_ i: Int) -> UInt32 { mixc(lo, hi, min(1, ((F(i) + 0.5) / F(SEG_N)) / 0.35)) }
    if k > 0 { glow(sigma: 5, alpha: 0.85) { g in for i in 0..<k { fill(g, segPath(cx, cy, i), color(i)) } } }
    for i in 0..<SEG_N {
      if i < k { fill(C, segPath(cx, cy, i), i == k - 1 ? mixc(color(i), 0xFFFFFF, 0.55) : color(i)) }
      else { fill(C, segPath(cx, cy, i), hUNLIT) }
    }
    if k > 0 {
      let a = (135 + 270 * F(k) / F(SEG_N)) * .pi / 180, rm = (RIN + ROUT) / 2
      glow(sigma: 5, alpha: 0.55) { g in fill(g, circ(cx + cos(a) * rm, cy + sin(a) * rm, 7), 0xFFFFFF) }
    }
  }
}
// Skala: centikler, rakamlar, kirmizi bolge (redFrom 0..1, nil = yok). Seffaf ikon: arka siyah.
func scaleIcon(labels: [String], minorPerMajor: Int, redFrom: F?) -> NSBitmapImageRep {
  imageH(SK_W, SK_H, hBG) {
    let cx = GCX - F(SK_X), cy = GCY - F(SK_Y)
    let majors = labels.count - 1, total = majors * minorPerMajor
    if let r = redFrom, r < 0.999 {
      let m = CGMutablePath()
      m.addArc(center: CGPoint(x: cx, y: cy), radius: ROUT + 4, startAngle: (135 + 270 * r) * .pi / 180, endAngle: 405 * .pi / 180, clockwise: false)
      stroke(C, m, hDANGER, 2.6)
    }
    for k in 0...total {
      let t = F(k) / F(total), a = (135 + 270 * t) * .pi / 180
      let major = k % minorPerMajor == 0
      let red = redFrom != nil && t >= redFrom! - 0.0001 && redFrom! < 0.999
      let r0 = ROUT + 8, r1 = ROUT + (major ? 16 : 12)
      stroke(C, lineP([(cx + cos(a) * r0, cy + sin(a) * r0), (cx + cos(a) * r1, cy + sin(a) * r1)]),
             red ? hDANGER : (major ? 0xA9B0B8 : 0x4A5058), major ? 2.2 : 1.3)
      if major {
        let rl = ROUT + 29
        ctext(labels[k / minorPerMajor], cx + cos(a) * rl, cy + sin(a) * rl, din(16), red ? hDANGER : 0xA9B0B8, align: 1)
      }
    }
  }
}

// ================================================================ cubuk, kart

func segBarDraw(_ c: CGContext, x: F, y: F, w: F, h: F, n: Int, lit: Int, color: UInt32, gap: F = 3) {
  let sw = (w - gap * F(n - 1)) / F(n)
  if lit > 0 { glow(sigma: 3.5, alpha: 0.75) { g in for i in 0..<lit { fill(g, rr(x + F(i) * (sw + gap), y, sw, h, 1.5), color) } } }
  for i in 0..<n { fill(c, rr(x + F(i) * (sw + gap), y, sw, h, 1.5), i < lit ? color : hUNLIT) }
}

// Kart arka plani (normal). Sayfa arka planina cizilir.
// x, y: kartin sol ustu (sayfada CX, CYS[i]; kapak ikonunda 1, 2)
func cardBack(x: F, y yy: F, glyph: Glyph, label: String, unit: String, labelColor: UInt32 = hTXT2, edge: UInt32 = hEDGE, edgeW: F = 1,
              peak: Bool = false) {
  fill(C, rr(x, yy, CW, CH, 16), hCARD)
  if edge != hEDGE {
    C.saveGState(); C.addPath(rr(x, yy, CW, CH, 16)); C.clip()
    glow(sigma: 6, alpha: 0.9) { g in stroke(g, rr(x + 1, yy + 1, CW - 2, CH - 2, 15), edge, 4) }
    C.restoreGState()
  }
  stroke(C, rr(x + 0.5, yy + 0.5, CW - 1, CH - 1, 15.5), edge, edgeW)
  C.saveGState(); C.addPath(rr(x, yy, CW, CH, 16)); C.clip()
  C.drawLinearGradient(grad([(0, 0xFFFFFF, 0.07), (1, 0xFFFFFF, 0)]), start: CGPoint(x: 0, y: yy), end: CGPoint(x: 0, y: yy + 3), options: [])
  C.restoreGState()
  glyph(C, x + 18, yy + 14, labelColor)
  ctext(label, x + 50, yy + 26, sf(13.5), labelColor, kern: 1.8)
  if !unit.isEmpty { ctext(unit, x + CW - 18, yy + 70, sf(15), hTXT2, align: 2, kern: 0.5) }
  if peak { ctext("MAX", x + CW - 66, yy + 26, sf(10.5, "Bold"), hTXT3, align: 2, kern: 1.4) }
}
func unitW(_ unit: String) -> Int { Int(textW(unit, sf(15), kern: 0.5).rounded(.up)) }
// Deger rakamlarinin sag kenari (birimin solunda)
func valueRight(_ unit: String) -> Int { Int(CX + CW) - 26 - unitW(unit) }
func valueRightV(_ units: [String]) -> Int { Int(CX + CW) - 26 - units.map { unitW($0) }.max()! }

// ================================================================ ust bar ve sekmeler

func chromeStatic(_ page: Int, title: String, gear: Bool = true, tabs: Bool = true, battery: Bool = true) {
  fill(C, rr(24, 16, 4, 22, 2), hBRAND)
  ctext(title, 38, 27, sfd(22), hTEXT, kern: 1.8)
  if battery {
    gBattery(C, 622, 13, hTXT2)
    ctext("V", 716, 28, sf(14), hTXT2)
  }
  if gear { gGear(C, 750, 13, hTXT2) }
  hairline(C, TOP_SEP)
  if tabs {
    hairline(C, TAB_SEP)
    for i in 0..<TAB_N {
      let cx = tabCX(i)
      TAB_GLYPH[i](C, cx - 12, 422, hTABOFF)
      ctext(PAGES[i], cx, 458, sf(12, "Semibold"), hTABOFF, align: 1, kern: 1.2)
    }
  }
}

var gpsPill0 = 0, sat0 = 0, shift0 = 0, batCover0 = 0, tabAlarm0 = 0, colonIcon = 0
var tabActive0: [Int] = []   // [sayfa] -> ilk ikon (palet sirasiyla her renk)

func makeChromeIcons() {
  // Orta: 1 "GPS YOK", 2+n "UYDU ARANIYOR n" (saat yokken saatin yerine)
  func pill(_ s: String, _ c: UInt32, _ bg: UInt32) -> NSBitmapImageRep {
    imageH(208, 40, hBG) {
      fill(C, rr(4, 5, 200, 30, 15), bg); stroke(C, rr(4.5, 5.5, 199, 29, 14.5), c, 1, 0.7)
      ctext(s, 104, 20, sf(12.5, "Bold"), c, align: 1, kern: 1.2)
    }
  }
  gpsPill0 = addIcon(pill("GPS YOK", hTXT2, 0x15181C))
  for n in 0...30 { _ = addIcon(pill("UYDU ARANIYOR  \(n)", hWARN, hPILL_WARN)) }
  // Saatin yaninda uydu sayisi: 1..31 yesil (konum var), 32..62 sari (sadece saat)
  sat0 = nextIcon
  for c in [hOK, hWARN] {
    for n in 0...30 {
      _ = addIcon(imageH(48, 32, hBG) { fill(C, circ(6, 16, 3), c); ctext("\(n)", 14, 16, sf(13), hTXT2) })
    }
  }
  // Iki nokta
  colonIcon = addIcon(imageH(8, digH("top_white"), hBG) {
    let h = F(digH("top_white"))
    fill(C, circ(4, h * 0.36, 2.1), hTEXT); fill(C, circ(4, h * 0.66, 2.1), hTEXT)
  })
  // Vites isigi: 1 hepsi sonuk, 2..11 = 1..10 yanik, 12 hepsi kirmizi (sinirda yanip soner)
  func strip(_ lit: Int, allRed: Bool) -> NSBitmapImageRep {
    imageH(496, 48, hBG) {
      func dc(_ k: Int) -> UInt32 { allRed ? hDANGER : (k < 4 ? hOK : (k < 7 ? hWARN : hDANGER)) }
      let n = allRed ? 10 : lit
      if n > 0 { glow(sigma: 6, alpha: 0.9) { g in for k in 0..<n { fill(g, rr(16 + F(k) * 47, 14, 38, 16, 8), dc(k)) } } }
      for k in 0..<10 { fill(C, rr(16 + F(k) * 47, 14, 38, 16, 8), k < n ? dc(k) : 0x1E2329) }
    }
  }
  shift0 = addIcon(strip(0, allRed: false))
  for k in 1...10 { _ = addIcon(strip(k, allRed: false)) }
  _ = addIcon(strip(10, allRed: true))
  // Aku alarm kapagi: renkli hap icinde simge ve "V"; rakamlar ustune gelir
  for (c, bg) in [(hWARN, hPILL_WARN), (hDANGER, hPILL_DANGER)] {
    let id = addIcon(imageH(136, 40, hBG) {
      fill(C, rr(2, 3, 132, 34, 17), bg); stroke(C, rr(2.5, 3.5, 131, 33, 16.5), c, 1.2)
      gBattery(C, 22, 7, c)
      ctext("V", 116, 22, sf(14), c)
    })
    if batCover0 == 0 { batCover0 = id }
  }
  // Etkin sekme (sayfa x tema) ve sekme alarmi (sekme x sari/kirmizi)
  // Sekme ikonu 128 px; sekmenin ortasi ikonun ortasi (tabX)
  for p in 0..<TAB_N {
    var ids: [Int] = []
    for r in PALET {
      ids.append(addIcon(imageH(128, 64, hBG) {
        let cx: F = 64 + (tabCX(p) - 64 - F(tabX(p)))
        glow(sigma: 9, alpha: 0.55) { g in fill(g, rr(cx - 48, 54, 96, 4, 2), r.hi) }
        fill(C, rr(cx - 48, 54, 96, 4, 2), r.hi)
        TAB_GLYPH[p](C, cx - 12, 6, r.hi)
        ctext(PAGES[p], cx, 42, sf(12, "Bold"), hTEXT, align: 1, kern: 1.2)
      }))
    }
    tabActive0.append(ids[0])
  }
  tabAlarm0 = nextIcon
  for p in 0..<TAB_N {
    for c in [hWARN, hDANGER] {
      _ = addIcon(imageH(128, 64, hBG) {
        let cx: F = 64 + (tabCX(p) - 64 - F(tabX(p)))
        TAB_GLYPH[p](C, cx - 12, 6, c)
        ctext(PAGES[p], cx, 42, sf(12, "Bold"), c, align: 1, kern: 1.2)
        glow(sigma: 4, alpha: 0.8) { g in fill(g, circ(cx + 20, 9, 4), c) }
        fill(C, circ(cx + 20, 9, 4), c)
      })
    }
  }
}

// Her gosterge sayfasina eklenen ust bar / sekme kontrolleri (ayni VP'ler). tab: alt sekme sirasi.
// Sekme alarmi VP'leri 0x51C0 + sekme (eskiden 0x5005..08: 4 sekmeye yetiyordu).
func chromeControls(_ page: Int, tab: Int) {
  let tw = (digitSets["top_white"]!["w"] as! [Int])[0]
  let xs = [CLOCK_X0, CLOCK_X0 + tw, CLOCK_X0 + 2 * tw + 8, CLOCK_X0 + 3 * tw + 8]
  let t0 = digitSets["top_white"]!["icon0"] as! Int
  for (k, x) in xs.enumerated() {
    varIcon(page, "saat\(k)", 0x500A + k, x: x, y: CLOCK_Y, vmin: 0, vmax: 9, iconMin: t0, iconMax: t0 + 9, spName: "saat\(k)_p\(page)")
  }
  varIcon(page, "saat_iki_nokta", 0x500E, x: CLOCK_X0 + 2 * tw, y: CLOCK_Y, vmin: 1, vmax: 1, iconMin: colonIcon, iconMax: colonIcon)
  varIcon(page, "uydu", 0x5009, x: CLOCK_X0 + 4 * tw + 8 + 8, y: CLOCK_Y, vmin: 1, vmax: 62, iconMin: sat0, iconMax: sat0 + 61)
  varIcon(page, "gps", 0x5001, x: 296, y: 7, vmin: 1, vmax: 32, iconMin: gpsPill0, iconMax: gpsPill0 + 31)
  varIcon(page, "akubox", 0x5003, x: 600, y: 6, vmin: 1, vmax: 2, iconMin: batCover0, iconMax: batCover0 + 1)
  artVar(page, "aku", 0x5002, x: BAT_RIGHT, y: CLOCK_Y, set: "bat_ok", digits: 2, decimals: 1, right: true, spName: "aku_p\(page)")
  varIcon(page, "vites_isigi", 0x5004, x: 152, y: 4, vmin: 1, vmax: 12, iconMin: shift0, iconMax: shift0 + 11)
  varIcon(page, "tema_sekme", 0x5000, x: tabX(tab), y: TAB_Y, vmin: 0, vmax: PN - 1, iconMin: tabActive0[tab], iconMax: tabActive0[tab] + PN - 1)
  for i in 0..<TAB_N where i != tab {
    varIcon(page, "sekme_alarm\(i)", 0x51C0 + i, x: tabX(i), y: TAB_Y, vmin: 1, vmax: 2, iconMin: tabAlarm0 + i * 2, iconMax: tabAlarm0 + i * 2 + 1)
  }
}

// ================================================================ uretim
defines["SEKME_N"] = TAB_N

try! FileManager.default.createDirectory(atPath: "\(OUT)/32", withIntermediateDirectories: true)
try! FileManager.default.createDirectory(atPath: "\(OUT)/\(ICON_LIB)", withIntermediateDirectories: true)

// Rakam takimlari (DIN): 100 -> 48 px, 50 -> 24, 33.3 -> 16, 16.7 -> 8
_ = dinSet("big_white", DIN_BIG, fg: hTEXT, bg: hBG)
_ = dinSet("big_warn", DIN_BIG, fg: hWARN, bg: hBG)
_ = dinSet("big_danger", DIN_BIG, fg: hDANGER, bg: hBG)
_ = dinSet("spd_white", DIN_MID, fg: hTEXT, bg: hBG)
_ = dinSet("spd_warn", DIN_MID, fg: hWARN, bg: hBG)
_ = dinSet("spd_danger", DIN_MID, fg: hDANGER, bg: hBG)
for (i, r) in PALET.enumerated() { _ = dinSet("mid_acc\(i)", DIN_MID, fg: r.hi, bg: hBG) }
_ = dinSet("card_white", DIN_MID, fg: hTEXT, bg: hCARD)
_ = dinSet("card_warn", DIN_MID, fg: hWARN, bg: hCARD)
_ = dinSet("card_danger", DIN_MID, fg: hDANGER, bg: hCARD)
_ = dinSet("small_white", DIN_SMALL, fg: hTEXT, bg: hBG)
_ = dinSet("small_card", DIN_SMALL, fg: hTXT2, bg: hCARD)
_ = dinSet("top_white", DIN_TOP, fg: hTEXT, bg: hBG)
_ = dinSet("top_dim", DIN_TOP, fg: hTXT3, bg: hBG)
_ = dinSet("bat_ok", DIN_TOP, fg: hOK, bg: hBG)
_ = dinSet("bat_warn", DIN_TOP, fg: hWARN, bg: hBG)
_ = dinSet("bat_danger", DIN_TOP, fg: hDANGER, bg: hBG)
_ = dinSet("bat_onwarn", DIN_TOP, fg: hWARN, bg: hPILL_WARN)
_ = dinSet("bat_ondanger", DIN_TOP, fg: hDANGER, bg: hPILL_DANGER)
_ = dinSet("tbl_white", DIN_TOP, fg: hTEXT, bg: hCARD)
_ = dinSet("tbl_zebra", DIN_TOP, fg: hTEXT, bg: 0x11151A)   // DURUM tablosunun golgeli satirlari
_ = dinSet("tbl_dim", DIN_TOP, fg: hTXT2, bg: hCARD)        // PERFORMANS en iyiler
_ = dinSet("tbl_ok", DIN_TOP, fg: hOK, bg: hCARD)           // tur farki: hizli
_ = dinSet("tbl_danger", DIN_TOP, fg: hDANGER, bg: hCARD)   // tur farki: yavas
_ = dinSet("small_bg", DIN_SMALL, fg: hTXT2, bg: hBG)       // G-metre en yuksekleri
_ = digitSet("yuzde_dim", size: 24, fg: DIM, bg: BG)

makeChromeIcons()

// Yay: 61 kare x her renk tam resim olarak sigmiyor (renk basina ~0,8 MB). Yay ikonu 64 px karolara bolunur;
// her karo kendi degisken ikonu, sadece kendi bolgesinde gorunen durumlar saklanir (renk basina ~0,2 MB).
// Durumlar renk 0'dan cikarilir (geometri her renkte ayni). Karo ikonlari: karo -> renk -> durum sirasi;
// ESP32 deger = renk * durum_sayisi + durum yazar (KARO_TABLO[kare][karo]). Uc gosterge ayni karolari kullanir.
let KARO = 64
struct Karo { var x: Int; var y: Int; var w: Int; var h: Int; var durum: [Int]; var ilkKare: [Int] }
func rectHash(_ r: NSBitmapImageRep, _ x: Int, _ y: Int, _ w: Int, _ h: Int) -> (UInt64, Bool) {
  let p = r.bitmapData!, bpr = r.bytesPerRow
  var hs: UInt64 = 0xcbf29ce484222325
  var dark = true
  for yy in y..<(y + h) {
    let row = p + yy * bpr
    for i in (x * 4)..<((x + w) * 4) {
      let v = row[i]
      hs = (hs ^ UInt64(v)) &* 0x100000001b3
      if dark && (i & 3) != 3 && v > 3 { dark = false }
    }
  }
  return (hs, dark)
}
func cropRep(_ r: NSBitmapImageRep, _ x: Int, _ y: Int, _ w: Int, _ h: Int) -> NSBitmapImageRep {
  let img = r.cgImage!
  return imageH(w, h, hBG) {
    C.saveGState(); C.interpolationQuality = .none
    C.translateBy(x: F(-x), y: F(-y + r.pixelsHigh)); C.scaleBy(x: 1, y: -1)
    C.draw(img, in: CGRect(x: 0, y: 0, width: r.pixelsWide, height: r.pixelsHigh))
    C.restoreGState()
  }
}
var karolar: [Karo] = []
do {
  let reps = (0..<ARC_N).map { arcFrame($0, lo: PALET[0].lo, hi: PALET[0].hi) }
  for gy in stride(from: 0, to: ARC_H, by: KARO) {
    for gx in stride(from: 0, to: ARC_W, by: KARO) {
      let w = min(KARO, ARC_W - gx), h = min(KARO, ARC_H - gy)
      var seen: [UInt64: Int] = [:], durum: [Int] = [], ilk: [Int] = []
      var siyah = true
      for (k, r) in reps.enumerated() {
        let (hs, dark) = rectHash(r, gx, gy, w, h)
        if !dark { siyah = false }
        if let s = seen[hs] { durum.append(s) } else { seen[hs] = ilk.count; durum.append(ilk.count); ilk.append(k) }
      }
      if siyah && ilk.count == 1 { continue }      // her karede bos: kontrol gerekmez
      karolar.append(Karo(x: gx, y: gy, w: w, h: h, durum: durum, ilkKare: ilk))
    }
  }
}
var kirp: [[[NSBitmapImageRep]]] = Array(repeating: [], count: karolar.count)   // [karo][renk][durum]
for r in PALET {
  let reps = (0..<ARC_N).map { arcFrame($0, lo: r.lo, hi: r.hi) }
  for (t, kr) in karolar.enumerated() { kirp[t].append(kr.ilkKare.map { cropRep(reps[$0], kr.x, kr.y, kr.w, kr.h) }) }
}
var karoIkon0: [Int] = []
for t in 0..<karolar.count {
  karoIkon0.append(nextIcon)
  for c in 0..<PN { for rep in kirp[t][c] { _ = addIcon(rep) } }
}
kirp = []
defines["DWIN_ARC_N"] = ARC_N
defines["KARO_N"] = karolar.count
defines["PALET_N"] = PN
defines["PALET_KIRMIZI"] = P_KIRMIZI
defines["PALET_AMBER"] = P_AMBER
defines["RENK_HAZIR_N"] = HAZIR.count
var tablolar: [String: Any] = [:]
tablolar["KARO_DURUM_N"] = karolar.map { $0.ilkKare.count }
tablolar["KARO_TABLO"] = (0..<ARC_N).map { k in karolar.map { $0.durum[k] } }
tablolar["RENK_HAZIR"] = HAZIR.map { [$0.1, $0.2, $0.3] }
print("yay karolari: \(karolar.count) karo, \(karolar.reduce(0) { $0 + $1.ilkKare.count }) durum x \(PN) renk")

// Devir skalalari: ust sinir 7000/8000/9000, kirmizi bolge 4500..ust sinir, 250 adim
let RPM_MAX = [7000, 8000, 9000], RED_MIN = 4500, RED_STEP = 250
var rpmScale0 = -1
var rpmScaleOfs: [Int] = []
for mx in RPM_MAX {
  rpmScaleOfs.append(rpmScale0 < 0 ? 0 : libNext[SKALA_LIB, default: 0] - rpmScale0)
  let labels = (0...(mx / 1000)).map { String($0) }
  for r in stride(from: RED_MIN, through: mx, by: RED_STEP) {
    let id = addIcon(scaleIcon(labels: labels, minorPerMajor: 4, redFrom: F(r) / F(mx)), lib: SKALA_LIB)
    if rpmScale0 < 0 { rpmScale0 = id }
  }
}
let rpmScaleN = libNext[SKALA_LIB, default: 0] - rpmScale0
iconBases["skala_rpm"] = rpmScale0
for (i, o) in rpmScaleOfs.enumerated() { defines["SKALA_RPM_OFS\(i)"] = o }
defines["SKALA_RED_MIN"] = RED_MIN; defines["SKALA_RED_ADIM"] = RED_STEP
let advScale = addIcon(scaleIcon(labels: ["0", "10", "20", "30", "40"], minorPerMajor: 5, redFrom: nil), lib: SKALA_LIB)
let fuelScale0 = addIcon(scaleIcon(labels: ["0", "10", "20", "30"], minorPerMajor: 5, redFrom: nil), lib: SKALA_LIB)
_ = addIcon(scaleIcon(labels: ["0", "5", "10", "15", "20"], minorPerMajor: 5, redFrom: nil), lib: SKALA_LIB)
_ = addIcon(scaleIcon(labels: ["0", "10", "20", "30", "40", "50"], minorPerMajor: 5, redFrom: nil), lib: SKALA_LIB)       // MPG
_ = addIcon(scaleIcon(labels: ["0", "1", "2", "3", "4", "5"], minorPerMajor: 5, redFrom: nil), lib: SKALA_LIB)            // gal/saat

// Kart cubuklari: 4 renk x 27 kare; gaz cubugu: 2 tema x 17 kare
var bar0 = -1
for r in PALET {
  for k in 0...BAR_SEG {
    let id = addIcon(imageH(BAR_W, BAR_H, hCARD) { segBarDraw(C, x: 2, y: 5, w: 314, h: 6, n: BAR_SEG, lit: k, color: r.hi) })
    if bar0 < 0 { bar0 = id }
  }
}
iconBases["cubuk"] = bar0
defines["CUBUK_N"] = BAR_SEG + 1
var tps0 = -1
for r in PALET {
  for k in 0...TPS_SEG {
    let id = addIcon(imageH(TPS_W, 16, hBG) { segBarDraw(C, x: 2, y: 5, w: 128, h: 6, n: TPS_SEG, lit: k, color: r.hi, gap: 2) })
    if tps0 < 0 { tps0 = id }
  }
}
iconBases["gaz"] = tps0
defines["GAZ_N"] = TPS_SEG + 1

// "--" ikonlari
let dashCard = addIcon(imageH(64, digH("card_white"), hCARD) { ctext("--", 64, F(digH("card_white")) / 2, din(DIN_MID), hTXT3, align: 2) })
let dashSpd = addIcon(imageH(64, digH("spd_white"), hBG) { ctext("--", 64, F(digH("spd_white")) / 2, din(DIN_MID), hTXT3, align: 2) })
let dashBig = addIcon(imageH(144, digH("big_white"), hBG) { ctext("--", 72, F(digH("big_white")) / 2, din(DIN_BIG), hTXT3, align: 1) })
let dashTbl = addIcon(imageH(48, digH("tbl_white"), hCARD) { ctext("--", 48, F(digH("tbl_white")) / 2, din(DIN_TOP), hTXT3, align: 2) })

// Kart alarm kapagi: kenari parlayan kart, simge ve etiket renkli (deger ve cubuk ustune cizilir)
func cardCover(_ glyph: Glyph, _ label: String, _ unit: String, peak: Bool) -> Int {
  var first = -1
  for c in [hWARN, hDANGER] {
    let id = addIcon(imageH(352, 112, hBG) {
      // ikon karti 1 px solundan, 2 px ustunden kapsar
      cardBack(x: 1, y: 2, glyph: glyph, label: label, unit: unit, labelColor: c, edge: c, edgeW: 1.6, peak: peak)
    })
    if first < 0 { first = id }
  }
  return first
}

// Kart kontrolleri: base+0 alarm kapagi (1 sari, 2 kirmizi), base+1 deger, base+2 cubuk, base+3 "--".
// units birden fazlaysa birim degisken ikon (0x5180 + 4*sayfa + kart: 0 metrik, 1 US, 2 vakum inHg); labels varsa
// etiket degisken ikon (0x5190 + ...); peak varsa sag ustte MAX degeri (0x51A0 + ..., kucuk rakam).
// Cizim sirasi: etiket, kapak, birim, deger, cubuk, MAX (kapak alarmda etiketin ustune gelir, birim ve MAX kapagin ustune;
// deger birimden sonra: birim ikonunun bos kenari rakami kesmesin).
func cardBackFor(_ i: Int, glyph: Glyph, label: String, units: [String], labels: [String]?, peak: Bool) {
  cardBack(x: CX, y: CYS[i], glyph: glyph, label: labels == nil ? label : "", unit: units.count == 1 ? units[0] : "", peak: peak)
}
func cardControls(_ page: Int, _ i: Int, base: Int, prefix: String, glyph: Glyph, label: String, units: [String], digits: Int, decimals: Int,
                  bar: Bool, alarm: Bool, dash: Bool = false, signed: Bool = false, labels: [String]? = nil, peak: (Int, Int)? = nil) {
  let y = Int(CYS[i])
  let n = "\(prefix)\(i)"
  let ps = page >= 12 ? page - 9 : page     // 0,1,2 gosterge; 12 -> 3 (0x5180 + 4*sayfa cakismasin)
  if let ls = labels {
    let lw = up8(Int(ls.map { textW($0, sf(13.5), kern: 1.8) }.max()!.rounded(.up)) + 8)
    var l0 = -1
    for l in ls { let id = addIcon(imageH(lw, 24, hCARD) { ctext(l, 4, 12, sf(13.5), hTXT2, kern: 1.8) }); if l0 < 0 { l0 = id } }
    varIcon(page, "\(n)_etiket", 0x5190 + 4 * ps + i, x: Int(CX) + 46, y: y + 14, vmin: 0, vmax: ls.count - 1, iconMin: l0, iconMax: l0 + ls.count - 1)
  }
  if alarm {
    let cv = cardCover(glyph, labels?[0] ?? label, units.count == 1 ? units[0] : "", peak: peak != nil)
    varIcon(page, "\(n)_kapak", base + 0, x: Int(CX) - 1, y: y - 2, vmin: 1, vmax: 2, iconMin: cv, iconMax: cv + 1)
  }
  let h = digH("card_white")
  let vr = valueRightV(units)
  // Birim degerden once: ikonun bos sol kenari son rakamin ustune binerse rakam ustte kalsin
  if units.count > 1 {
    let uw = up8(units.map { unitW($0) }.max()! + 6)
    var u0 = -1
    for u in units { let id = addIcon(imageH(uw, 24, hCARD) { ctext(u, F(uw) - 2, 12, sf(15), hTXT2, align: 2, kern: 0.5) }); if u0 < 0 { u0 = id } }
    varIcon(page, "\(n)_birim", 0x5180 + 4 * ps + i, x: Int(CX + CW) - 16 - uw, y: y + 58, vmin: 0, vmax: units.count - 1,
            iconMin: u0, iconMax: u0 + units.count - 1)
  }
  artVar(page, "\(n)_deger", base + 1, x: vr, y: y + 62 - h / 2, set: "card_white", digits: digits, decimals: decimals,
         signed: signed, right: true, spName: "\(n)_deger_p\(page)")
  if bar {
    varIcon(page, "\(n)_cubuk", base + 2, x: BAR_X, y: y + Int(CH) - 25, vmin: 0, vmax: BAR_SEG, iconMin: bar0, iconMax: bar0 + BAR_SEG,
            spName: "\(n)_cubuk_p\(page)")
  }
  if dash {
    varIcon(page, "\(n)_tire", base + 3, x: vr - 64, y: y + 62 - h / 2, vmin: 1, vmax: 1, iconMin: dashCard, iconMax: dashCard)
  }
  if let pk = peak {
    artVar(page, "\(n)_pik", 0x51A0 + 4 * ps + i, x: Int(CX + CW) - 18, y: y + 26 - digH("small_card") / 2, set: "small_card",
           digits: pk.0, decimals: pk.1, signed: signed, right: true, spName: "\(n)_pik_p\(page)")
  }
}

// Yayin ustunde kalan sabit yazilar: yay ikonu opak, arka plandaki yaziyi orter. Kucuk ikon olarak yaydan sonra
// cizilir; VP_ETIKET (0x50FE) hic yazilmaz, 0 kalir, ikon hep gorunur. align 0 sol, 1 orta.
func gaugeLabel(_ page: Int, _ name: String, _ s: String, x: F, cy: F, _ f: NSFont, _ color: UInt32, kern: F = 0, align: Int = 1) {
  let tw = Int(textW(s, f, kern: kern).rounded(.up))
  let w = up8(tw + 8), h = up8(Int(f.capHeight.rounded(.up)) + 10)
  let id = addIcon(imageH(w, h, hBG) { ctext(s, align == 1 ? F(w) / 2 : 4, F(h) / 2, f, color, align: align, kern: kern) })
  let x0 = align == 1 ? Int(x.rounded()) - w / 2 : Int(x.rounded()) - 4
  varIcon(page, "etiket_\(name)", 0x50FE, x: x0, y: Int(cy.rounded()) - h / 2, vmin: 0, vmax: 0, iconMin: id, iconMax: id)
}

// Gosterge ortak kontrolleri: yay (SP ile renk takimi), skala (seffaf)
func gaugeControls(_ page: Int, _ prefix: String, yayVP: Int, skalaVP: Int, skalaMin: Int, skalaN: Int) {
  for (t, kr) in karolar.enumerated() {
    let n = kr.ilkKare.count * PN
    varIcon(page, "karo\(t)", 0x5100 + t, x: ARC_X + kr.x, y: ARC_Y + kr.y, vmin: 0, vmax: n - 1, iconMin: karoIkon0[t], iconMax: karoIkon0[t] + n - 1)
  }
  varIcon(page, "\(prefix)_skala", skalaVP, x: SK_X, y: SK_Y, vmin: 0, vmax: skalaN - 1, iconMin: skalaMin, iconMax: skalaMin + skalaN - 1,
          lib: SKALA_LIB, seffaf: true)
}

// ===== SAYFA 0: MOTOR =====
let BIRIM_MAP = ["bar", "psi", "inHg"], BIRIM_SICAK = ["°C", "°F"]
saveJPEG(imageH(W, H, hBG) {
  chromeStatic(0, title: "MOTOR")
  cardBackFor(0, glyph: gTurbo, label: "", units: BIRIM_MAP, labels: ["BOOST"], peak: true)
  cardBackFor(1, glyph: gThermo(true), label: "CLT", units: BIRIM_SICAK, labels: nil, peak: true)
  cardBackFor(2, glyph: gThermo(false), label: "IAT", units: BIRIM_SICAK, labels: nil, peak: true)
  // MAP cubugunda atmosfer (100 kPa) isareti: cubugun ustunde ve altinda
  let mx = F(BAR_X) + 2 + 314 * 0.4
  fill(C, rr(mx - 1, CYS[0] + CH - 26, 2, 4, 1), 0x9AA1AA); fill(C, rr(mx - 1, CYS[0] + CH - 9, 2, 4, 1), 0x9AA1AA)
}, "\(OUT)/32/0.png")
do {
  let p = 0
  gaugeControls(p, "motor", yayVP: 0x5010, skalaVP: 0x501E, skalaMin: rpmScale0, skalaN: rpmScaleN)
  gaugeLabel(p, "rpm", "RPM", x: GCX, cy: 178, sf(14), hTXT2, kern: 3)
  gaugeLabel(p, "gaz", "GAZ", x: GCX - 64, cy: 290, sf(11.5), hTXT2, kern: 1.6, align: 0)
  let hizBirim0 = addIcon(imageH(48, 24, hBG) { ctext("km/h", 4, 12, sf(15), hTXT2) })
  _ = addIcon(imageH(48, 24, hBG) { ctext("mph", 4, 12, sf(15), hTXT2) })
  varIcon(p, "hiz_birim", 0x5194, x: Int(GCX) - 2, y: 368, vmin: 0, vmax: 1, iconMin: hizBirim0, iconMax: hizBirim0 + 1)
  artVar(p, "rpm", 0x5011, x: Int(GCX), y: 232 - digH("big_white") / 2, set: "big_white", digits: 4, spName: "rpm_p0")
  varIcon(p, "gaz_cubuk", 0x501F, x: TPS_X, y: TPS_Y, vmin: 0, vmax: TPS_SEG, iconMin: tps0, iconMax: tps0 + TPS_SEG, spName: "gaz_cubuk_p0")
  artVar(p, "tps", 0x5012, x: Int(GCX) + 64, y: 290 - digH("small_white") / 2, set: "small_white", digits: 3, right: true)
  artVar(p, "hiz", 0x5013, x: Int(GCX) - 6, y: 372 - digH("spd_white") / 2, set: "spd_white", digits: 3, right: true, spName: "hiz_p0")
  varIcon(p, "hiz_tire", 0x501D, x: Int(GCX) - 70, y: 372 - digH("spd_white") / 2, vmin: 1, vmax: 1, iconMin: dashSpd, iconMax: dashSpd)
  cardControls(p, 0, base: 0x5014, prefix: "kart", glyph: gTurbo, label: "BOOST", units: BIRIM_MAP, digits: 1, decimals: 2, bar: true, alarm: true,
               signed: true, labels: ["BOOST", "VAKUM"], peak: (1, 2))
  cardControls(p, 1, base: 0x5017, prefix: "kart", glyph: gThermo(true), label: "CLT", units: BIRIM_SICAK, digits: 3, decimals: 0, bar: true,
               alarm: true, signed: true, peak: (3, 0))
  cardControls(p, 2, base: 0x501A, prefix: "kart", glyph: gThermo(false), label: "IAT", units: BIRIM_SICAK, digits: 3, decimals: 0, bar: true,
               alarm: true, signed: true, peak: (3, 0))
  chromeControls(p, tab: 0)
}

// ===== SAYFA 1: HARITA =====
let haritaCards: [(Glyph, String, String)] = [(gVE, "VE", "%"), (gInj, "INJ PW", "ms"), (gInj, "INJ DUTY", "%")]
saveJPEG(imageH(W, H, hBG) {
  chromeStatic(1, title: "HARİTA")
  for (i, (g, l, u)) in haritaCards.enumerated() { cardBackFor(i, glyph: g, label: l, units: [u], labels: nil, peak: true) }
}, "\(OUT)/32/1.png")
do {
  let p = 1
  gaugeControls(p, "har", yayVP: 0x5020, skalaVP: 0x502C, skalaMin: advScale, skalaN: 1)
  gaugeLabel(p, "avans", "AVANS", x: GCX, cy: 178, sf(14), hTXT2, kern: 3)
  gaugeLabel(p, "btdc", "° BTDC", x: GCX, cy: 290, sf(12.5), hTXT3, kern: 2)
  gaugeLabel(p, "har_rpm", "rpm", x: GCX + 2, cy: 380, sf(15), hTXT2, align: 0)
  artVar(p, "adv", 0x5021, x: Int(GCX), y: 232 - digH("big_white") / 2, set: "big_white", digits: 2, decimals: 1, signed: true, spName: "adv_p1")
  artVar(p, "har_rpm", 0x5022, x: Int(GCX) - 6, y: 372 - digH("mid_acc0") / 2, set: "mid_acc0", digits: 4, right: true, spName: "har_rpm_p1")
  cardControls(p, 0, base: 0x5023, prefix: "har_kart", glyph: gVE, label: "VE", units: ["%"], digits: 3, decimals: 0, bar: true, alarm: false,
               peak: (3, 0))
  cardControls(p, 1, base: 0x5026, prefix: "har_kart", glyph: gInj, label: "INJ PW", units: ["ms"], digits: 2, decimals: 2, bar: true,
               alarm: false, peak: (2, 2))
  cardControls(p, 2, base: 0x5029, prefix: "har_kart", glyph: gInj, label: "INJ DUTY", units: ["%"], digits: 3, decimals: 0, bar: true,
               alarm: true, peak: (3, 0))
  chromeControls(p, tab: 1)
}

// ===== SAYFA 2: YAKIT =====
// Gosterge L/100 km (0..30) ya da L/saat (0..20): skala ve birim yazisi ESP32'nin secimi
let fuelUnit0 = addIcon(imageH(160, 24, hBG) { ctext("L/100 km", 80, 12, sf(15), hTXT2, align: 1) })
for u in ["L/saat", "MPG", "gal/saat"] { _ = addIcon(imageH(160, 24, hBG) { ctext(u, 80, 12, sf(15), hTXT2, align: 1) }) }
func tag(_ s: String) -> NSBitmapImageRep {
  imageH(160, 32, hBG) {
    let w = textW(s, sf(12, "Bold"), kern: 1.6) + 28
    fill(C, rr(80 - w / 2, 3, w, 26, 13), hPILL_WARN); stroke(C, rr(80 - w / 2 + 0.5, 3.5, w - 1, 25, 12.5), hWARN, 1, 0.7)
    ctext(s, 80, 16, sf(12, "Bold"), hWARN, align: 1, kern: 1.6)
  }
}
let fuelTag0 = addIcon(tag("AYAR GEREKLİ"))
_ = addIcon(tag("TAHMİNİ"))
let yakitCards: [(Glyph, String, [String])] = [(gFuel, "HARCANAN", ["L", "gal"]), (gAvg, "ORTALAMA", ["L/100", "MPG"]), (gRoad, "YOL", ["km", "mi"])]
saveJPEG(imageH(W, H, hBG) {
  chromeStatic(2, title: "YAKIT")
  for (i, (g, l, u)) in yakitCards.enumerated() { cardBackFor(i, glyph: g, label: l, units: u, labels: nil, peak: false) }
  // Sag ust koseler (MOTOR'daki MAX yeri): bu depoda harcanan para ve kalan menzil
  ctext("TL", CX + CW - 24 - F(digW("small_card", "88888")), CYS[0] + 26, sf(10.5, "Bold"), hTXT3, align: 2, kern: 1.4)
  ctext("MENZİL", CX + CW - 24 - F(digW("small_card", "8888")), CYS[2] + 26, sf(10.5, "Bold"), hTXT3, align: 2, kern: 1.4)
  ctext("Yakıt alınca göstergeye uzun bas", GCX, 398, sf(11.5), hTXT3, align: 1)
}, "\(OUT)/32/2.png")
do {
  let p = 2
  gaugeControls(p, "yak", yayVP: 0x5030, skalaVP: 0x503E, skalaMin: fuelScale0, skalaN: 4)
  gaugeLabel(p, "tuketim", "ANLIK TÜKETİM", x: GCX, cy: 178, sf(13), hTXT2, kern: 2.4)
  artVar(p, "yak_deger", 0x5031, x: Int(GCX), y: 232 - digH("big_white") / 2, set: "big_white", digits: 2, decimals: 1, spName: "yak_deger_p2")
  varIcon(p, "yak_tire", 0x5032, x: Int(GCX) - 72, y: 232 - digH("big_white") / 2, vmin: 1, vmax: 1, iconMin: dashBig, iconMax: dashBig)
  varIcon(p, "yak_etiket", 0x5033, x: Int(GCX) - 80, y: 356, vmin: 1, vmax: 2, iconMin: fuelTag0, iconMax: fuelTag0 + 1)
  varIcon(p, "yak_birim", 0x503F, x: Int(GCX) - 80, y: 278, vmin: 0, vmax: 3, iconMin: fuelUnit0, iconMax: fuelUnit0 + 3)
  cardControls(p, 0, base: 0x5034, prefix: "yak_kart", glyph: gFuel, label: "HARCANAN", units: ["L", "gal"], digits: 3, decimals: 2, bar: false,
               alarm: false, dash: true, peak: (5, 0))
  cardControls(p, 1, base: 0x5038, prefix: "yak_kart", glyph: gAvg, label: "ORTALAMA", units: ["L/100", "MPG"], digits: 2, decimals: 1, bar: false,
               alarm: false, dash: true)
  cardControls(p, 2, base: 0x503C, prefix: "yak_kart", glyph: gRoad, label: "YOL", units: ["km", "mi"], digits: 4, decimals: 1, bar: false, alarm: false,
               peak: (4, 0))
  // Fiyat ya da menzil bilinmezken koselerde "--": rakam alaninin ustune ortu. Sol kenari en genis degerle ayni
  // hizada (etikete degmez); genislik 8'in kati oldugu icin fazlasi saga tasar.
  let sh = digH("small_card")
  for (ad, vp, enGenis, kart) in [("yak_tutar_tire", 0x5330, "88888", 0), ("yak_menzil_tire", 0x5331, "8888", 2)] {
    let dw = digW("small_card", enGenis)
    let ik = addIcon(imageH(up8(dw), sh, hCARD) { ctext("--", F(dw), F(sh) / 2, sf(14, "Semibold"), hTXT3, align: 2) })
    varIcon(p, ad, vp, x: Int(CX + CW) - 18 - dw, y: Int(CYS[kart]) + 26 - sh / 2, vmin: 1, vmax: 1, iconMin: ik, iconMax: ik)
  }
  chromeControls(p, tab: 2)
}

// ===== SAYFA 3: DURUM =====
let lightNames = ["Çalışıyor", "Marş", "Marş sonrası", "Uyarı", "Hızlanma zeng.", "Yavaşlama", "WBO2 ısıtıcı", "Rölanti", "Kapalı çevrim"]
let lightColor: [UInt32] = [hOK, hWARN, hOK, hDANGER, hOK, hOK, hOK, hOK, hOK]
var chip0: [Int] = []
for (i, n) in lightNames.enumerated() {
  var ids: [Int] = []
  for on in [false, true] {
    ids.append(addIcon(imageH(120, 48, hBG) {
      let c = lightColor[i]
      fill(C, rr(2, 3, 116, 42, 12), on ? mixc(hCARD, c, 0.14) : hCARD)
      stroke(C, rr(2.5, 3.5, 115, 41, 11.5), on ? mixc(hEDGE, c, 0.55) : hEDGE, 1)
      if on { glow(sigma: 4, alpha: 0.9) { g in fill(g, circ(17, 24, 4.5), c) } }
      fill(C, circ(17, 24, 4.5), on ? c : 0x2A3038)
      ctext(n, 28, 24, sf(11.5, on ? "Semibold" : "Regular"), on ? hTEXT : hTXT2)
    }))
  }
  chip0.append(ids[0])
}
let linkDot0 = addIcon(imageH(16, 16, hCARD) { fill(C, circ(8, 8, 5), hDANGER) })
_ = addIcon(imageH(16, 16, hCARD) { glow(sigma: 3, alpha: 0.9) { g in fill(g, circ(8, 8, 5), hOK) }; fill(C, circ(8, 8, 5), hOK) })
let tblRows: [(String, String, Int, Int)] = [("TPS HAM", "", 0, 0x5050), ("VE", "%", 0, 0x5051), ("EGO", "%", 0, 0x5052), ("ISINMA", "%", 0, 0x5053),
                                           ("AVANS", "°", 1, 0x5054), ("BARO", "%", 1, 0x5055), ("GAMMA", "%", 1, 0x5056)]
func tblY(_ i: Int) -> F { 140 + F(i) * 38 }
// ECU | SISTEM secimi (resim 3 ve 17; PERFORMANS'taki DRAG | TUR gibi)
func durumSegment(_ ecu: Bool) {
  let x: F = 404, y: F = 64, w: F = 376, h: F = 44
  fill(C, rr(x, y, w, h, 12), hCARD); stroke(C, rr(x + 0.5, y + 0.5, w - 1, h - 1, 11.5), hEDGE, 1)
  let sx = ecu ? x + 3 : x + w / 2
  fill(C, rr(sx, y + 3, w / 2 - 3, h - 6, 9), hTEXT)
  ctext("ECU", x + w / 4 + 1, y + h / 2, sf(13, "Bold"), ecu ? 0x0A0C0E : hTXT2, align: 1, kern: 1.4)
  ctext("SİSTEM", x + 3 * w / 4 - 1, y + h / 2, sf(13, "Bold"), ecu ? hTXT2 : 0x0A0C0E, align: 1, kern: 1.4)
}
defines["DURUM_MOD_X0"] = 404; defines["DURUM_MOD_Y0"] = 64; defines["DURUM_MOD_W"] = 376; defines["DURUM_MOD_H"] = 44
saveJPEG(imageH(W, H, hBG) {
  chromeStatic(3, title: "DURUM")
  durumSegment(true)
  fill(C, rr(24, 232, 364, 164, 16), hCARD); stroke(C, rr(24.5, 232.5, 363, 163, 15.5), hEDGE, 1)
  ctext("ECU BAĞLANTISI", 44, 258, sf(13), hTXT2, kern: 1.8)
  for (k, l) in ["PAKET", "KAYIP", "ARTIK"].enumerated() { ctext(l, 44 + F(k) * 112, 350, sf(11.5), hTXT3, kern: 1.6) }
  ctext("ECU 10 paket/sn yollar", 44, 376, sf(12), hTXT3)
  fill(C, rr(404, 116, 376, 288, 16), hCARD); stroke(C, rr(404.5, 116.5, 375, 287, 15.5), hEDGE, 1)
  for (i, r) in tblRows.enumerated() {
    if i % 2 == 1 { fill(C, rr(412, tblY(i) - 18, 360, 36, 8), 0x11151A) }
    ctext(r.0, 430, tblY(i), sf(13.5), hTXT2, kern: 1.4)
    if !r.1.isEmpty { ctext(r.1, 742, tblY(i) + 1, sf(13), hTXT2) }
  }
}, "\(OUT)/32/3.png")
do {
  let p = 3
  for i in 0..<9 {
    let x = 24 + (i % 3) * 124, y = 66 + (i / 3) * 52
    varIcon(p, "durum_isik\(i)", 0x5040 + i, x: x - 2, y: y - 3, vmin: 0, vmax: 1, iconMin: chip0[i], iconMax: chip0[i] + 1)
  }
  varIcon(p, "durum_bag", 0x505E, x: 360, y: 250, vmin: 0, vmax: 1, iconMin: linkDot0, iconMax: linkDot0 + 1)
  let th = digH("tbl_white")
  for (k, a) in [0x5058, 0x505A, 0x505C].enumerated() {
    artVar(p, "durum_sayac\(k)", a, x: 44 + k * 112, y: 314 - th / 2, set: "tbl_white", digits: 6, vpmode: 6)
  }
  // Golgeli satirlarda rakam arka plani da golgeli (tbl_zebra)
  for (i, r) in tblRows.enumerated() {
    artVar(p, "durum_tablo\(i)", r.3, x: 736, y: Int(tblY(i)) - th / 2, set: i % 2 == 1 ? "tbl_zebra" : "tbl_white", digits: 4,
           decimals: r.2, signed: i == 4, right: true)
  }
  chromeControls(p, tab: 5)
}

// ===== SAYFA 4: ACILIS VE DURUM =====
// Animasyonun kendisi acilis.swift'te uretilir: sahnenin sol/sag yarilari 23/36.ICL'ye, SIERRA yazisi
// kareleri <cikis>/rozet'e. Burada rozet kareleri 40.ICL'ye eklenir; alt kisim (ince cubuk, yuzde,
// durum mesajlari) cizilir. Durum ikonu opak: gorunurken cubugu ve yaziyi orter. Sag ustte cark: ECU
// yokken de ayarlara girilebilsin.
let acilis = try! JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: "\(OUT)/acilis.json"))) as! [String: Any]
func aInt(_ k: String) -> Int { acilis[k] as! Int }
var rozet0 = -1
for k in 0..<aInt("n_rozet") {
  let rep = NSBitmapImageRep(data: try! Data(contentsOf: URL(fileURLWithPath: "\(OUT)/rozet/\(k).png")))!
  let id = addIcon(rep)
  if rozet0 < 0 { rozet0 = id }
}
let statusDefs: [(String, String, UInt32, UInt32)] = [
  ("CORE-8 BEKLENİYOR", "USB OFFLINE", hDANGER, hTEXT),
  ("CORE-8 BULUNDU", "VERİ BEKLENİYOR", 0x007BFF, hTEXT),
  ("ECU CEVAP VERMİYOR", "USB BAĞLI - VERİ YOK", hWARN, hBLACK),
  ("USB HOST HATASI", "YENİDEN BAŞLAT", hDANGER, hTEXT),
  ("YAZILIM GÜNCELLENİYOR", "KONTAĞI KAPATMA", hWARN, hBLACK),
  ("EKRAN GÜNCELLENİYOR", "KONTAĞI KAPATMA", hWARN, hBLACK),
]
var status0 = -1
for (t, pill, pbg, pfg) in statusDefs {
  let id = addIcon(image(W, 80, BG) {
    text(t, 400, 17, font(26, .bold), TEXT, 1)
    let f = font(17, .bold)
    let pw = NSAttributedString(string: pill, attributes: [.font: f]).size().width + 36
    rrect(400 - pw / 2, 42, pw, 32, 16, rgb(pbg))
    text(pill, 400, 58, f, rgb(pfg), 1)
  })
  if status0 < 0 { status0 = id }
}
let hint0 = addIcon(image(256, 24, BG) { text("demo: AYARLAR > GÖSTERGE", 256, 12, font(15, .regular), MUTED, 2) })
saveJPEG(image(W, H, BG) {
  text("SPARK CORE-8 R2", 400, 452, font(14, .semibold), MUTED, 1)
  text("%", 603, 415, font(17, .bold, mono: true), DIM)
  gGear(C, 750, 13, hTXT2)
}, "\(OUT)/32/4.png")
do {
  let p = 4
  let by = aInt("bant_y"), bx = aInt("bolme_x"), nSol = aInt("n_sol"), nSag = aInt("n_sag"), nRoz = aInt("n_rozet")
  varIcon(p, "acilis_sol", 0x5060, x: 0, y: by, vmin: 0, vmax: nSol - 1, iconMin: 0, iconMax: nSol - 1, lib: 23)
  varIcon(p, "acilis_sag", 0x5061, x: bx, y: by, vmin: 0, vmax: nSag - 1, iconMin: 0, iconMax: nSag - 1, lib: 36)
  varIcon(p, "acilis_rozet", 0x5062, x: aInt("rozet_x"), y: aInt("rozet_y"), vmin: 1, vmax: nRoz, iconMin: rozet0, iconMax: rozet0 + nRoz - 1)
  bar(p, "acilis_cubuk", 0x5063, x: 250, y: 412, w: 300, h: 6, fg: 0xC9CDD2, bg: 0x1E1F21, vmin: 0, vmax: 100, spName: "acilis_cubuk_p4")
  let th = digitSets["yuzde_dim"]!["h"] as! Int
  artVar(p, "acilis_yuzde", 0x5064, x: 600, y: 415 - th / 2, set: "yuzde_dim", digits: 3, right: true)
  varIcon(p, "durum_mesaj", 0x5065, x: 0, y: 396, vmin: 1, vmax: statusDefs.count, iconMin: status0, iconMax: status0 + statusDefs.count - 1)
  varIcon(p, "demo_ipucu", 0x5066, x: 536, y: 448, vmin: 1, vmax: 1, iconMin: hint0, iconMax: hint0)
}

// ===== AYARLAR: 5 GORUNUM, 6 OZEL RENK, 7 EKRAN, 8 GOSTERGE, 9 ALARMLAR, 10 ALARM DUZENLE, 11 GPS (15 BAGLANTI, 16 KAYIT, 19 BAKIM) =====
// Solda bolum listesi, sagda icerik. Dokunmayi ESP32 okur (0x0016); dugmeler arka planda cizili.
let gSun: Glyph = { c, x, y, h in
  stroke(c, circ(x + 12, y + 12, 5), h, 1.7)
  for k in 0..<8 {
    let a = F(k) * .pi / 4
    stroke(c, lineP([(x + 12 + cos(a) * 8.5, y + 12 + sin(a) * 8.5), (x + 12 + cos(a) * 11.5, y + 12 + sin(a) * 11.5)]), h, 1.7)
  }
}
let gRec: Glyph = { c, x, y, h in stroke(c, circ(x + 12, y + 12, 10), h, 1.6); fill(c, circ(x + 12, y + 12, 4.5), h) }
// Anahtar (bakim): agzi sag ustte acik bas, sol alta inen sap
let gWrench: Glyph = { c, x, y, h in
  let cx = x + 15.5, cy = y + 8.5, r: F = 5.2
  var pts: [(F, F)] = []
  for k in 0...26 {                                   // 5..265 derece (y asagi): bosluk sag ustte (315)
    let a = (5.0 + F(k) * 10.0) * .pi / 180
    pts.append((cx + r * cos(a), cy + r * sin(a)))
  }
  stroke(c, lineP(pts), h, 2.8)
  stroke(c, lineP([(cx - r * 0.72, cy + r * 0.72), (x + 4.2, y + 19.8)]), h, 3.6)
}
let SET_SECTIONS: [(String, Glyph)] = [("GÖRÜNÜM", gPalette), ("EKRAN", gSun), ("GÖSTERGE", gGauge), ("ALARMLAR", gBell), ("GPS", gPin),
                                       ("BAĞLANTI", gWifi), ("KAYIT", gRec), ("BAKIM", gWrench)]
let SB_X: F = 16, SB_W: F = 184, SB_Y0: F = 66, SB_H: F = 44, SB_STEP: F = 49   // 8 bolum; telif satiri (466) altta kalir
let SX0: F = 228, SX1: F = 780
defines["AYAR_SB_Y0"] = Int(SB_Y0); defines["AYAR_SB_ADIM"] = Int(SB_STEP); defines["AYAR_SB_N"] = SET_SECTIONS.count

func settingsStatic(_ active: Int, title: String = "AYARLAR") {
  gBack(C, 22, 16, hTEXT)
  ctext(title, 44, 27, sfd(22), hTEXT, kern: 1.8)
  hairline(C, TOP_SEP)
  for (i, (name, g)) in SET_SECTIONS.enumerated() {
    let y = SB_Y0 + F(i) * SB_STEP, act = i == active
    if act {
      fill(C, rr(SB_X, y, SB_W, SB_H, 12), 0x161A1F)
      fill(C, rr(SB_X, y + 12, 3, SB_H - 24, 1.5), hBRAND)
    }
    g(C, SB_X + 16, y + (SB_H - 24) / 2, act ? hTEXT : hTABOFF)
    ctext(name, SB_X + 52, y + SB_H / 2, sf(13.5, act ? "Bold" : "Semibold"), act ? hTEXT : hTXT2, kern: 1.4)
  }
  ctext("© 2026 Arda · GPL-3.0", SB_X + 16, 466, sf(11), hTXT3, kern: 0.6)   // telif ve lisans (README, LICENSE)
  C.saveGState(); C.addRect(CGRect(x: 212, y: 64, width: 1, height: 400)); C.clip()
  C.drawLinearGradient(grad([(0, 0x2A3038, 0), (0.2, 0x2A3038, 1), (0.8, 0x2A3038, 1), (1, 0x2A3038, 0)]),
                       start: CGPoint(x: 0, y: 64), end: CGPoint(x: 0, y: 464), options: [])
  C.restoreGState()
}
func sectionLabel(_ s: String, _ y: F) { ctext(s, SX0, y, sf(12.5), hTXT2, kern: 2) }
func panel(_ x: F, _ y: F, _ w: F, _ h: F) { fill(C, rr(x, y, w, h, 14), hCARD); stroke(C, rr(x + 0.5, y + 0.5, w - 1, h - 1, 13.5), hEDGE, 1) }
func button(_ x: F, _ y: F, _ w: F, _ h: F, _ s: String, small: Bool = false) {
  panel(x, y, w, h)
  C.saveGState(); C.addPath(rr(x, y, w, h, 14)); C.clip()
  C.drawLinearGradient(grad([(0, 0xFFFFFF, 0.06), (1, 0xFFFFFF, 0)]), start: CGPoint(x: 0, y: y), end: CGPoint(x: 0, y: y + h), options: [])
  C.restoreGState()
  ctext(s, x + w / 2, y + h / 2, small ? sf(13, "Bold") : sfd(30, "Medium"), hTEXT, align: 1, kern: small ? 1.4 : 0)
}
func checkBadge(_ x: F, _ y: F, _ c: UInt32) {
  fill(C, circ(x, y, 9), c)
  stroke(C, lineP([(x - 4.5, y), (x - 1, y + 3.5), (x + 5, y - 3.5)]), c == hPALET_BEYAZ ? 0x111111 : 0x0A0A0A, 2)
}
let hPALET_BEYAZ = PALET[P_BEYAZ].hi

// Anahtar (acik/kapali), kart zemininde
func anahtarCiz(_ acik: Bool) {
  if acik {
    fill(C, rr(4, 3, 56, 26, 13), mixc(hCARD, hOK, 0.75))
    glow(sigma: 3, alpha: 0.6) { g in fill(g, rr(4, 3, 56, 26, 13), hOK) }
    fill(C, circ(47, 16, 10), 0xFFFFFF)
  } else {
    fill(C, rr(4, 3, 56, 26, 13), 0x2A3038); fill(C, circ(17, 16, 10), 0x8B929B)
  }
}
let switch0 = addIcon(imageH(64, 32, hCARD) { anahtarCiz(false) })
_ = addIcon(imageH(64, 32, hCARD) { anahtarCiz(true) })

// --- tema onizlemesi: MOTOR sayfasinin kucuk resmi (uretilmis parcalardan, renk 0)
func motorPreview() -> NSImage {
  let rep = imageH(W, H, hBG) {
    func put(_ id: Int, _ x: Int, _ y: Int, lighten: Bool = false, bg: Bool = false, lib: Int = ICON_LIB) {
      let path = bg ? "\(OUT)/32/\(id).png" : "\(OUT)/\(lib)/\(id).png"
      let im = NSImage(contentsOfFile: path)!
      im.draw(in: NSRect(x: x, y: y, width: Int(im.size.width), height: Int(im.size.height)), from: .zero,
              operation: lighten ? .lighten : .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
    }
    func digits(_ set: String, _ s: String, right: Int, y: Int) {
      let i0 = digitSets[set]!["icon0"] as! Int, ws = digitSets[set]!["w"] as! [Int]
      var x = right - digW(set, s)
      for ch in s { let d = ch == "." ? 11 : Int(String(ch))!; put(i0 + d, x, y); x += ws[d] }
    }
    put(0, 0, 0, bg: true)
    let arc = NSImage(size: NSSize(width: ARC_W, height: ARC_H)); arc.addRepresentation(arcFrame(26, lo: PALET[0].lo, hi: PALET[0].hi))
    arc.draw(in: NSRect(x: ARC_X, y: ARC_Y, width: ARC_W, height: ARC_H), from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
    put(rpmScale0 + rpmScaleOfs[1] + (6500 - RED_MIN) / RED_STEP, SK_X, SK_Y, lighten: true, lib: SKALA_LIB)
    digits("big_white", "3450", right: Int(GCX) + digW("big_white", "3450") / 2, y: 232 - digH("big_white") / 2)
    put(tps0 + 4, TPS_X, TPS_Y)
    digits("spd_white", "78", right: Int(GCX) - 6, y: 372 - digH("spd_white") / 2)
    for (i, (v, u, f)) in [("142", "kPa", 0.57), ("88", "°C", 0.47), ("41", "°C", 0.51)].enumerated() {
      digits("card_white", v, right: valueRight(u), y: Int(CYS[i]) + 62 - digH("card_white") / 2)
      put(bar0 + Int((F(f) * F(BAR_SEG)).rounded()), BAR_X, Int(CYS[i]) + Int(CH) - 25)
    }
    digits("top_white", "14", right: CLOCK_X0 + 32, y: CLOCK_Y); put(colonIcon, CLOCK_X0 + 32, CLOCK_Y)
    digits("top_white", "35", right: CLOCK_X0 + 72, y: CLOCK_Y)
    digits("bat_ok", "13.8", right: BAT_RIGHT, y: CLOCK_Y)
    put(tabActive0[0], tabX(0), TAB_Y)
  }
  let im = NSImage(size: NSSize(width: W, height: H)); im.addRepresentation(rep); return im
}
let temaOnizleme = motorPreview()
do {
  let png = NSBitmapImageRep(data: temaOnizleme.tiffRepresentation!)!.representation(using: .png, properties: [:])!
  try! png.write(to: URL(fileURLWithPath: "\(OUT)/onizleme_tema.png"))
}

// Kucuk renk ornekleri: gosterge parcasi, cubuk parcasi (ayarlarda)
func miniArc(_ c: CGContext, _ cx: F, _ cy: F, _ r: Renk, rIn: F = 15, rOut: F = 21, n: Int = 9, lit: Int = 6) {
  let step: F = 220 / F(n)
  func seg(_ i: Int) -> CGPath {
    let a0 = (160 + F(i) * step + 2) * .pi / 180, a1 = (160 + F(i + 1) * step - 2) * .pi / 180
    let m = CGMutablePath()
    m.addArc(center: CGPoint(x: cx, y: cy), radius: rOut, startAngle: a0, endAngle: a1, clockwise: false)
    m.addArc(center: CGPoint(x: cx, y: cy), radius: rIn, startAngle: a1, endAngle: a0, clockwise: true)
    m.closeSubpath(); return m
  }
  glow(sigma: 3, alpha: 0.8) { g in for i in 0..<lit { fill(g, seg(i), r.hi) } }
  for i in 0..<n { fill(c, seg(i), i < lit ? mixc(r.lo, r.hi, min(1, F(i + 2) / 4)) : hUNLIT) }
}
func miniBar(_ c: CGContext, _ x: F, _ y: F, _ r: Renk, n: Int = 6, lit: Int = 4, sw: F = 9) {
  glow(sigma: 2.5, alpha: 0.7) { g in for i in 0..<lit { fill(g, rr(x + F(i) * (sw + 3), y, sw, 5, 1.5), r.hi) } }
  for i in 0..<n { fill(c, rr(x + F(i) * (sw + 3), y, sw, 5, 1.5), i < lit ? r.hi : hUNLIT) }
}

// ===== SAYFA 5: GORUNUM (tema, renk kombinasyonu)
// Tema: simdilik tek (MODERN), arka planda secili cizili. Renk: 8 hazir kombinasyon + OZEL; kart basina iki kare
// (normal / secili). OZEL kartin icindeki uc ornek (gosterge, cubuk, vurgu) secime gore degisir.
let RK_X0 = 226, RK_Y0 = 200, RK_DX = 186, RK_DY = 72
defines["RENK_KART_X0"] = RK_X0; defines["RENK_KART_Y0"] = RK_Y0; defines["RENK_KART_DX"] = RK_DX; defines["RENK_KART_DY"] = RK_DY
func renkKarti(_ ad: String, _ g: Int, _ c: Int, _ v: Int, secili: Bool, ozel: Bool = false) -> NSBitmapImageRep {
  imageH(184, 64, hBG) {
    let vr = PALET[v]
    if secili { glow(sigma: 5, alpha: 0.6) { gg in stroke(gg, rr(3, 1, 178, 62, 12), vr.hi, 3) } }
    fill(C, rr(2, 0, 180, 64, 12), hCARD)
    stroke(C, rr(2.5, 0.5, 179, 63, 11.5), secili ? vr.hi : hEDGE, secili ? 2 : 1)
    if ozel {
      ctext(ad, 70, 22, sf(13, "Bold"), hTEXT, kern: 1.4)
      ctext("›", 172, 42, sfd(20, "Medium"), hTXT2, align: 1)
    } else {
      miniArc(C, 34, 40, PALET[g])
      ctext(ad, 70, 22, sf(13, "Bold"), hTEXT, kern: 1.4)
      miniBar(C, 70, 40, PALET[c])
      fill(C, circ(160, 18, 5), vr.hi)
    }
    if secili { checkBadge(160, 44, vr.hi) }
  }
}
var renkKart0: [Int] = []
for (ad, g, c, v) in HAZIR {
  let id = addIcon(renkKarti(ad, g, c, v, secili: false)); _ = addIcon(renkKarti(ad, g, c, v, secili: true))
  renkKart0.append(id)
}
// OZEL: cerceve icin vurgu rengi gerekmez (secili kenar beyaz)
let ozelKart0 = addIcon(renkKarti("ÖZEL", 0, 0, P_BEYAZ, secili: false, ozel: true))
_ = addIcon(renkKarti("ÖZEL", 0, 0, P_BEYAZ, secili: true, ozel: true))
var ozelOrnekArc0 = -1, ozelOrnekBar0 = -1, ozelOrnekNokta0 = -1
for r in PALET { let id = addIcon(imageH(56, 48, hCARD) { miniArc(C, 32, 30, r) }); if ozelOrnekArc0 < 0 { ozelOrnekArc0 = id } }
for r in PALET { let id = addIcon(imageH(72, 16, hCARD) { miniBar(C, 2, 6, r) }); if ozelOrnekBar0 < 0 { ozelOrnekBar0 = id } }
for r in PALET { let id = addIcon(imageH(16, 16, hCARD) { fill(C, circ(8, 8, 5), r.hi) }); if ozelOrnekNokta0 < 0 { ozelOrnekNokta0 = id } }
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(0)
  sectionLabel("TEMA", 80)
  panel(228, 92, 552, 72)
  C.saveGState(); C.addPath(rr(238, 97, 104, 62, 6)); C.clip()
  temaOnizleme.draw(in: NSRect(x: 238, y: 97, width: 104, height: 62), from: .zero, operation: .sourceOver, fraction: 1,
                    respectFlipped: true, hints: [.interpolation: NSNumber(value: NSImageInterpolation.high.rawValue)])
  C.restoreGState()
  stroke(C, rr(238.5, 97.5, 103, 61, 6), hEDGE, 1)
  ctext("MODERN", 358, 116, sfd(19), hTEXT, kern: 1.4)
  ctext("Parlayan parçalı göstergeler, DIN rakamlar", 358, 142, sf(12), hTXT3)
  checkBadge(756, 128, hTEXT)
  sectionLabel("RENK", 188)
}, "\(OUT)/32/5.png")
do {
  let p = 5
  for k in 0..<9 {
    let x = RK_X0 + (k % 3) * RK_DX, y = RK_Y0 + (k / 3) * RK_DY
    let i0 = k < HAZIR.count ? renkKart0[k] : ozelKart0
    varIcon(p, "renk_kart\(k)", 0x5070 + k, x: x, y: y, vmin: 0, vmax: 1, iconMin: i0, iconMax: i0 + 1)
  }
  let ox = RK_X0 + 2 * RK_DX, oy = RK_Y0 + 2 * RK_DY
  varIcon(p, "ozel_ornek_yay", 0x5079, x: ox + 8, y: oy + 10, vmin: 0, vmax: PN - 1, iconMin: ozelOrnekArc0, iconMax: ozelOrnekArc0 + PN - 1)
  varIcon(p, "ozel_ornek_cubuk", 0x507A, x: ox + 68, y: oy + 32, vmin: 0, vmax: PN - 1, iconMin: ozelOrnekBar0, iconMax: ozelOrnekBar0 + PN - 1)
  varIcon(p, "ozel_ornek_vurgu", 0x507B, x: ox + 152, y: oy + 10, vmin: 0, vmax: PN - 1, iconMin: ozelOrnekNokta0, iconMax: ozelOrnekNokta0 + PN - 1)
}

// ===== SAYFA 6: OZEL RENK (gosterge, cubuk, vurgu paletten)
// Her satirda paletin renk noktalari (arka planda, 252..738 arasina yayilir); secili noktanin halkasi ESP32'nin
// SP ile kaydirdigi ikon.
let OZ_NX0 = 252, OZ_NDX = 486 / (PN - 1)
let OZ_ROWS: [(String, Int)] = [("GÖSTERGE", 84), ("ÇUBUKLAR", 176), ("VURGU (SEKME, İKİNCİ RAKAM)", 268)]
defines["OZEL_NOKTA_X0"] = OZ_NX0; defines["OZEL_NOKTA_DX"] = OZ_NDX
for (k, (_, ly)) in OZ_ROWS.enumerated() { defines["OZEL_SATIR\(k)_Y"] = ly + 38 }
var ozHalka0 = -1, ozAd0 = -1, ozOrnekYay0 = -1, ozOrnekCubuk0 = -1
for r in PALET {
  let id = addIcon(imageH(48, 48, hBG) {
    glow(sigma: 4, alpha: 0.7) { g in stroke(g, circ(24, 24, 21), r.hi, 2.5) }
    stroke(C, circ(24, 24, 21), r.hi, 2.5)
    fill(C, circ(24, 24, 15), r.hi)
  })
  if ozHalka0 < 0 { ozHalka0 = id }
}
for r in PALET { let id = addIcon(imageH(200, 24, hBG) { ctext(r.ad, 200, 12, sf(12.5, "Bold"), r.hi, align: 2, kern: 1.4) }); if ozAd0 < 0 { ozAd0 = id } }
for r in PALET {
  let id = addIcon(imageH(160, 112, hBG) {
    let cx: F = 80, cy: F = 70, s: F = 0.42
    C.saveGState(); C.translateBy(x: cx - GCX * s, y: cy - GCY * s); C.scaleBy(x: s, y: s)
    for i in 0..<SEG_N { fill(C, segPath(GCX, GCY, i), i < 26 ? mixc(r.lo, r.hi, min(1, ((F(i) + 0.5) / F(SEG_N)) / 0.35)) : hUNLIT) }
    C.restoreGState()
  })
  if ozOrnekYay0 < 0 { ozOrnekYay0 = id }
}
for r in PALET {
  let id = addIcon(imageH(176, 16, hBG) { segBarDraw(C, x: 2, y: 5, w: 172, h: 6, n: 14, lit: 9, color: r.hi) })
  if ozOrnekCubuk0 < 0 { ozOrnekCubuk0 = id }
}
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(0, title: "GÖRÜNÜM")
  for (l, ly) in OZ_ROWS {
    sectionLabel(l, F(ly))
    for (i, r) in PALET.enumerated() { fill(C, circ(F(OZ_NX0 + i * OZ_NDX), F(ly + 38), 15), r.hi) }
  }
  sectionLabel("ÖNİZLEME", 356)
}, "\(OUT)/32/6.png")
do {
  let p = 6
  for (k, (_, ly)) in OZ_ROWS.enumerated() {
    varIcon(p, "ozel_halka\(k)", 0x50E0 + k, x: OZ_NX0 - 24, y: ly + 38 - 24, vmin: 0, vmax: PN - 1, iconMin: ozHalka0, iconMax: ozHalka0 + PN - 1,
            spName: "ozel_halka\(k)_p6")
    varIcon(p, "ozel_ad\(k)", 0x50F0 + k, x: 580, y: ly - 12, vmin: 0, vmax: PN - 1, iconMin: ozAd0, iconMax: ozAd0 + PN - 1)
  }
  varIcon(p, "ozel_on_yay", 0x50E3, x: 236, y: 364, vmin: 0, vmax: PN - 1, iconMin: ozOrnekYay0, iconMax: ozOrnekYay0 + PN - 1)
  varIcon(p, "ozel_on_cubuk", 0x50E4, x: 420, y: 412, vmin: 0, vmax: PN - 1, iconMin: ozOrnekCubuk0, iconMax: ozOrnekCubuk0 + PN - 1)
  varIcon(p, "ozel_on_vurgu", 0x50E5, x: 588, y: 384, vmin: 0, vmax: PN - 1, iconMin: tabActive0[0], iconMax: tabActive0[0] + PN - 1)
}

// ===== SAYFA 7: EKRAN (parlaklik)
var blBar0 = -1
for k in 1...10 {
  let id = addIcon(imageH(408, 24, hBG) { segBarDraw(C, x: 2, y: 6, w: 404, h: 12, n: 10, lit: k, color: hTEXT, gap: 6) })
  if blBar0 < 0 { blBar0 = id }
}
var birimSeg0 = -1
for sel in 0..<2 {
  let id = addIcon(imageH(560, 72, hBG) {
    for k in 0..<2 {
      let x: F = 4 + F(k) * 278, on = k == sel
      if on {
        glow(sigma: 5, alpha: 0.35) { g in fill(g, rr(x, 4, 274, 64, 12), hTEXT) }
        fill(C, rr(x, 4, 274, 64, 12), hTEXT)
      } else {
        fill(C, rr(x, 4, 274, 64, 12), hCARD); stroke(C, rr(x + 0.5, 4.5, 273, 63, 11.5), hEDGE, 1)
      }
      ctext(k == 0 ? "METRİK" : "US", x + 137, 26, sf(15, "Bold"), on ? 0x0A0C0E : hTEXT, align: 1, kern: 1.6)
      ctext(k == 0 ? "bar · °C · km/h · L/100 km" : "psi · °F · mph · MPG", x + 137, 50, sf(12), on ? 0x3A3F46 : hTXT2, align: 1)
    }
  })
  if birimSeg0 < 0 { birimSeg0 = id }
}
// Gece modu: KAPALI / OTOMATIK (gunes batinca gece isigi)
var geceSeg0 = -1
for sel in 0..<2 {
  let id = addIcon(imageH(560, 56, hBG) {
    for k in 0..<2 {
      let x: F = 4 + F(k) * 278, on = k == sel
      if on {
        glow(sigma: 5, alpha: 0.35) { g in fill(g, rr(x, 2, 274, 52, 12), hTEXT) }
        fill(C, rr(x, 2, 274, 52, 12), hTEXT)
      } else {
        fill(C, rr(x, 2, 274, 52, 12), hCARD); stroke(C, rr(x + 0.5, 2.5, 273, 51, 11.5), hEDGE, 1)
      }
      ctext(k == 0 ? "KAPALI" : "OTOMATİK", x + 137, 19, sf(14, "Bold"), on ? 0x0A0C0E : hTEXT, align: 1, kern: 1.4)
      ctext(k == 0 ? "hep gündüz ışığı" : "güneş batınca gece ışığı (GPS)", x + 137, 38, sf(11.5), on ? 0x3A3F46 : hTXT2, align: 1)
    }
  })
  if geceSeg0 < 0 { geceSeg0 = id }
}
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(1)
  sectionLabel("PARLAKLIK (GÜNDÜZ)", 80)
  ctext("%", 760, 80, sf(14), hTXT2)
  button(228, 100, 56, 48, "−"); button(724, 100, 56, 48, "+")
  sectionLabel("GECE MODU", 180)
  sectionLabel("GECE PARLAKLIĞI", 272)
  ctext("%", 760, 272, sf(14), hTXT2)
  button(228, 290, 56, 48, "−"); button(724, 290, 56, 48, "+")
  sectionLabel("BİRİMLER", 366)
  gMoon(C, 386, 168, hTXT2)
}, "\(OUT)/32/7.png")
do {
  let p = 7
  varIcon(p, "ayar_birim", 0x50ED, x: 224, y: 376, vmin: 0, vmax: 1, iconMin: birimSeg0, iconMax: birimSeg0 + 1)
  varIcon(p, "ayar_parlaklik", 0x50E8, x: 300, y: 112, vmin: 1, vmax: 10, iconMin: blBar0, iconMax: blBar0 + 9)
  artVar(p, "ayar_parlaklik_yuzde", 0x50E9, x: 756, y: 80 - digH("top_white") / 2, set: "top_white", digits: 3, right: true)
  varIcon(p, "ayar_gece", 0x52E0, x: 224, y: 194, vmin: 0, vmax: 1, iconMin: geceSeg0, iconMax: geceSeg0 + 1)
  varIcon(p, "ayar_gece_parlaklik", 0x52E1, x: 300, y: 302, vmin: 1, vmax: 10, iconMin: blBar0, iconMax: blBar0 + 9)
  artVar(p, "ayar_gece_yuzde", 0x52E2, x: 756, y: 272 - digH("top_white") / 2, set: "top_white", digits: 3, right: true)
}

defines["EKRAN_BIRIM_Y0"] = 380; defines["EKRAN_BIRIM_X0"] = 228; defines["EKRAN_BIRIM_DX"] = 278
defines["EKRAN_GECE_Y0"] = 196; defines["EKRAN_GECE_H"] = 52
defines["EKRAN_GBL_Y0"] = 290                     // gece parlakligi +/- ve cubuk (gunduz: 100)
// ===== SAYFA 8: GOSTERGE (devir ust siniri, kirmizi bolge)
var rpmSeg0 = -1
for sel in 0..<3 {
  let id = addIcon(imageH(560, 64, hBG) {
    for k in 0..<3 {
      let x: F = 4 + F(k) * 186, on = k == sel
      if on {
        glow(sigma: 5, alpha: 0.35) { g in fill(g, rr(x, 4, 180, 56, 12), hTEXT) }
        fill(C, rr(x, 4, 180, 56, 12), hTEXT)
      } else {
        fill(C, rr(x, 4, 180, 56, 12), hCARD); stroke(C, rr(x + 0.5, 4.5, 179, 55, 11.5), hEDGE, 1)
      }
      ctext("\(RPM_MAX[k])", x + 90, 32, din(26), on ? 0x0A0C0E : hTXT2, align: 1)
    }
  })
  if rpmSeg0 < 0 { rpmSeg0 = id }
}
// Gosterge demosu (ECU yokken ornek verilerle): kapali, acik, ECU bagli (acilmaz). Ucu de 96 genis, saga yasli.
let demoAnahtar0 = addIcon(imageH(96, 32, hCARD) { C.saveGState(); C.translateBy(x: 32, y: 0); anahtarCiz(false); C.restoreGState() })
_ = addIcon(imageH(96, 32, hCARD) { C.saveGState(); C.translateBy(x: 32, y: 0); anahtarCiz(true); C.restoreGState() })
_ = addIcon(imageH(96, 32, hCARD) { ctext("ECU BAĞLI", 92, 16, sf(12, "Bold"), hTXT3, align: 2, kern: 1) })
defines["DEMO_SATIR_Y0"] = 414; defines["DEMO_SATIR_H"] = 46
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(2)
  sectionLabel("DEVİR GÖSTERGESİ ÜST SINIRI", 80)
  sectionLabel("KIRMIZI BÖLGE", 184)
  ctext("Gösterge bu devirden sonra kırmızıya döner. DEVİR alarmının üst sınırıyla aynıdır.", SX0, 206, sf(12), hTXT3)
  button(228, 224, 72, 64, "−"); button(708, 224, 72, 64, "+")
  ctext("rpm", 504, 288, sf(14), hTXT2, align: 1)
  panel(228, 316, 552, 56)
  ctext("VİTES IŞIĞI BAŞLANGICI", 244, 344, sf(13), hTXT2, kern: 1.4)
  ctext("rpm", 718, 345, sf(13), hTXT2)
  ctext("Vites ışığı kırmızı bölgeden 2000 rpm önce yanmaya başlar.", SX0, 394, sf(12), hTXT3)
  panel(228, 414, 552, 46)
  ctext("GÖSTERGE DEMOSU", 244, 437, sf(13), hTXT2, kern: 1.4)
  ctext("ECU yokken örnek verilerle", 420, 437, sf(12), hTXT3)
}, "\(OUT)/32/8.png")
do {
  let p = 8
  varIcon(p, "ayar_rpm_max", 0x50EA, x: 224, y: 92, vmin: 0, vmax: 2, iconMin: rpmSeg0, iconMax: rpmSeg0 + 2)
  artVar(p, "ayar_kirmizi", 0x50EB, x: 504, y: 252 - digH("spd_white") / 2, set: "spd_white", digits: 4, spName: "ayar_kirmizi_p8")
  artVar(p, "ayar_isik", 0x50EC, x: 712, y: 344 - digH("tbl_white") / 2, set: "tbl_white", digits: 4, right: true)
  varIcon(p, "ayar_demo", 0x5332, x: 672, y: 421, vmin: 0, vmax: 2, iconMin: demoAnahtar0, iconMax: demoAnahtar0 + 2)
}

// ===== SAYFA 9: ALARMLAR (liste)
let ALARM_AD = ["DEVİR / VİTES IŞIĞI", "SU SICAKLIĞI (CLT)", "EMME HAVASI (IAT)", "MAP (TURBO)", "INJ DUTY (DOLULUK)", "AKÜ (ŞARJ)", "HIZ (GPS)"]
let ALARM_BIRIM = ["rpm", "°C", "°C", "bar", "%", "V", "km/h"]
let ALARM_BIRIM_US = ["rpm", "°F", "°F", "psi", "%", "V", "mph"]
let ALARM_ONDALIK = [0, 0, 0, 0, 0, 1, 0]
defines["SES_SATIR_Y"] = 412
func alarmRowY(_ i: Int) -> F { 64 + F(i) * 48 }
defines["ALARM_SATIR_Y0"] = 64; defines["ALARM_SATIR_ADIM"] = 48
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(3)
  for i in 0..<ALARM_AD.count {
    let y = alarmRowY(i)
    panel(228, y, 552, 44)
    ctext(ALARM_AD[i], 244, y + 22, sf(13.5), hTEXT)
    ctext("ALT", 424, y + 22, sf(11), hTXT3, kern: 1.2)
    ctext("ÜST", 544, y + 22, sf(11), hTXT3, kern: 1.2)
    if ALARM_BIRIM[i] == ALARM_BIRIM_US[i] { ctext(ALARM_BIRIM[i], 646, y + 23, sf(12.5), hTXT2) }
  }
  panel(228, 412, 552, 44)
  gSpeaker(C, 242, 422, hTXT2)
  ctext("SESLİ UYARI", 276, 434, sf(13.5), hTEXT)
  ctext("kırmızı alarmda bip", 392, 434, sf(11.5), hTXT3)
  button(588, 414, 96, 40, "DENE", small: true)
}, "\(OUT)/32/9.png")
do {
  let p = 9
  let th = digH("tbl_white")
  for i in 0..<ALARM_AD.count {
    let y = Int(alarmRowY(i))
    let dg = ALARM_ONDALIK[i] == 1 ? 2 : 4
    varIcon(p, "liste_anahtar\(i)", 0x5080 + i, x: 712, y: y + 6, vmin: 0, vmax: 1, iconMin: switch0, iconMax: switch0 + 1)
    artVar(p, "liste_ust\(i)", 0x5088 + i, x: 640, y: y + 22 - th / 2, set: "tbl_white", digits: dg, decimals: ALARM_ONDALIK[i], signed: true,
           right: true, spName: "liste_ust\(i)_p9")
    artVar(p, "liste_alt\(i)", 0x5090 + i, x: 524, y: y + 22 - th / 2, set: "tbl_white", digits: dg, decimals: ALARM_ONDALIK[i], signed: true,
           right: true, spName: "liste_alt\(i)_p9")
    if ALARM_BIRIM[i] != ALARM_BIRIM_US[i] {
      let u0 = addIcon(imageH(48, 24, hCARD) { ctext(ALARM_BIRIM[i], 2, 12, sf(12.5), hTXT2) })
      _ = addIcon(imageH(48, 24, hCARD) { ctext(ALARM_BIRIM_US[i], 2, 12, sf(12.5), hTXT2) })
      varIcon(p, "liste_birim\(i)", 0x51B0 + i, x: 644, y: y + 11, vmin: 0, vmax: 1, iconMin: u0, iconMax: u0 + 1)
    }
    varIcon(p, "liste_ust_tire\(i)", 0x5098 + i, x: 640 - 48, y: y + 22 - th / 2, vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
    varIcon(p, "liste_alt_tire\(i)", 0x50A0 + i, x: 524 - 48, y: y + 22 - th / 2, vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
  }
}

do { varIcon(9, "ses_anahtar", 0x52E8, x: 712, y: 418, vmin: 0, vmax: 1, iconMin: switch0, iconMax: switch0 + 1) }

// ===== SAYFA 10: ALARM DUZENLE
var alarmName0 = -1, alarmUnit0 = -1
for (i, n) in ALARM_AD.enumerated() {
  let id = addIcon(imageH(552, 40, hBG) { ctext(n, 4, 20, sfd(24), hTEXT, kern: 0.6) })
  if i == 0 { alarmName0 = id }
}
for (i, u) in (ALARM_BIRIM + ALARM_BIRIM_US).enumerated() {
  let id = addIcon(imageH(72, 24, hCARD) { ctext(u, 2, 12, sf(15), hTXT2) })
  if i == 0 { alarmUnit0 = id }
}
let offCover = addIcon(imageH(128, 48, hCARD) { ctext("KAPALI", 64, 24, sf(15, "Bold"), hTXT3, align: 1, kern: 2) })
let hintLabel0 = addIcon(imageH(48, 16, hCARD) { ctext("SARI", 0, 8, sf(10.5, "Bold"), hWARN, kern: 1.2) })
_ = addIcon(imageH(48, 16, hCARD) { ctext("IŞIK", 0, 8, sf(10.5, "Bold"), hOK, kern: 1.2) })
let ED_ROWS: [(String, F)] = [("ALT SINIR", 244), ("ÜST SINIR", 328)]
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(3, title: "ALARMLAR")
  panel(228, 108, 552, 60)
  ctext("ŞU AN", 244, 138, sf(12.5), hTXT2, kern: 1.6)
  panel(228, 180, 552, 52)
  ctext("ALARM", 244, 206, sf(12.5), hTXT2, kern: 1.6)
  for (l, y) in ED_ROWS {
    panel(228, y, 552, 72)
    ctext(l, 244, y + 24, sf(12.5), hTXT2, kern: 1.6)
    button(420, y + 8, 64, 56, "−"); button(620, y + 8, 64, 56, "+")
  }
  button(228, 412, 168, 44, "VARSAYILAN", small: true)
}, "\(OUT)/32/10.png")
do {
  let p = 10
  varIcon(p, "duz_ad", 0x50A8, x: 224, y: 60, vmin: 0, vmax: ALARM_AD.count - 1, iconMin: alarmName0, iconMax: alarmName0 + ALARM_AD.count - 1)
  let ch = digH("card_white")
  artVar(p, "duz_canli", 0x50A9, x: 692, y: 138 - ch / 2, set: "card_white", digits: 4, decimals: 0, signed: true, right: true, spName: "duz_canli_p10")
  varIcon(p, "duz_canli_tire", 0x50B4, x: 692 - 64, y: 138 - ch / 2, vmin: 1, vmax: 1, iconMin: dashCard, iconMax: dashCard)
  varIcon(p, "duz_birim", 0x50AA, x: 700, y: 128, vmin: 0, vmax: 2 * ALARM_AD.count - 1, iconMin: alarmUnit0, iconMax: alarmUnit0 + 2 * ALARM_AD.count - 1)
  varIcon(p, "duz_anahtar", 0x50AB, x: 704, y: 190, vmin: 0, vmax: 1, iconMin: switch0, iconMax: switch0 + 1)
  for (k, (_, y)) in ED_ROWS.enumerated() {
    let b = 0x50AC + k * 4     // +0 deger, +1 KAPALI, +2 ipucu rakam, +3 ipucu etiket
    artVar(p, "duz_deger\(k)", b, x: 552, y: Int(y) + 36 - ch / 2, set: "card_white", digits: 4, decimals: 0, signed: true, spName: "duz_deger\(k)_p10")
    varIcon(p, "duz_kapali\(k)", b + 1, x: 488, y: Int(y) + 12, vmin: 1, vmax: 1, iconMin: offCover, iconMax: offCover)
    artVar(p, "duz_ipucu\(k)", b + 2, x: 296, y: Int(y) + 52 - digH("small_card") / 2, set: "small_card", digits: 4, decimals: 0, signed: true,
           spName: "duz_ipucu\(k)_p10")
    varIcon(p, "duz_ipucu_etiket\(k)", b + 3, x: 244, y: Int(y) + 44, vmin: 1, vmax: 2, iconMin: hintLabel0, iconMax: hintLabel0 + 1)
  }
}

// ===== SAYFA 11: GPS
let GPS_ROWS = ["MODÜL", "ÇÖZÜM", "UYDU", "DOĞRULUK", "HIZ", "ENLEM", "BOYLAM", "SAAT (UTC+3)", "SON VERİ"]
func gpsRowY(_ i: Int) -> F { 62 + F(i) * 38 }
func stateIcon(_ s: String, _ c: UInt32, w: Int = 240) -> Int {
  addIcon(imageH(w, 32, hCARD) {
    if s != "--" { glow(sigma: 3, alpha: 0.8) { g in fill(g, circ(8, 16, 4), c) }; fill(C, circ(8, 16, 4), c) }
    ctext(s, s == "--" ? 0 : 20, 16, sf(13.5, "Bold"), s == "--" ? hTXT3 : c, kern: 1)
  })
}
let gpsMod0 = stateIcon("SESSİZ", hDANGER); _ = stateIcon("CEVAP VERİYOR", hOK)
let gpsFix0 = stateIcon("--", hTXT3)
for (s, c) in [("YOK", hDANGER), ("2D", hWARN), ("3D", hOK), ("3D (ZAYIF)", hWARN), ("3D + DR", hOK), ("SADECE SAAT", hWARN)] { _ = stateIcon(s, c) }
let gpsQ0 = stateIcon("İYİ", hOK, w: 120); _ = stateIcon("ORTA", hWARN, w: 120); _ = stateIcon("ZAYIF", hDANGER, w: 120)
let timeDash = addIcon(imageH(160, 32, hCARD) { ctext("--", 0, 16, din(DIN_TOP), hTXT3) })
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(4)
  for (i, l) in GPS_ROWS.enumerated() {
    let y = gpsRowY(i)
    panel(228, y, 552, 34)
    ctext(l, 244, y + 17, sf(12.5), hTXT2, kern: 1.4)
  }
  ctext("sn", 506, gpsRowY(8) + 18, sf(13), hTXT2)
  for k in 0..<2 {   // saat: hh:mm:ss iki noktalar
    let x: F = 420 + 32 + F(k) * 40
    fill(C, circ(x + 4, gpsRowY(7) + 12, 1.8), hTEXT); fill(C, circ(x + 4, gpsRowY(7) + 22, 1.8), hTEXT)
  }
}, "\(OUT)/32/11.png")
do {
  let p = 11
  let th = digH("tbl_white")
  func ry(_ i: Int) -> Int { Int(gpsRowY(i)) + 17 - th / 2 }
  varIcon(p, "gps_modul", 0x50B8, x: 420, y: Int(gpsRowY(0)) + 1, vmin: 0, vmax: 1, iconMin: gpsMod0, iconMax: gpsMod0 + 1)
  varIcon(p, "gps_cozum", 0x50B9, x: 420, y: Int(gpsRowY(1)) + 1, vmin: 0, vmax: 6, iconMin: gpsFix0, iconMax: gpsFix0 + 6)
  artVar(p, "gps_uydu", 0x50BA, x: 452, y: ry(2), set: "tbl_white", digits: 2, right: true)
  varIcon(p, "gps_kalite", 0x50BB, x: 464, y: Int(gpsRowY(2)) + 1, vmin: 1, vmax: 3, iconMin: gpsQ0, iconMax: gpsQ0 + 2)
  artVar(p, "gps_dogruluk", 0x50BC, x: 500, y: ry(3), set: "tbl_white", digits: 3, decimals: 1, right: true)
  let gb0 = addIcon(imageH(48, 24, hCARD) { ctext("m", 2, 12, sf(13), hTXT2) })
  _ = addIcon(imageH(48, 24, hCARD) { ctext("ft", 2, 12, sf(13), hTXT2) })
  let gh0 = addIcon(imageH(48, 24, hCARD) { ctext("km/h", 2, 12, sf(13), hTXT2) })
  _ = addIcon(imageH(48, 24, hCARD) { ctext("mph", 2, 12, sf(13), hTXT2) })
  varIcon(p, "gps_birim_m", 0x5195, x: 504, y: Int(gpsRowY(3)) + 6, vmin: 0, vmax: 1, iconMin: gb0, iconMax: gb0 + 1)
  varIcon(p, "gps_birim_hiz", 0x5196, x: 504, y: Int(gpsRowY(4)) + 6, vmin: 0, vmax: 1, iconMin: gh0, iconMax: gh0 + 1)
  varIcon(p, "gps_dogruluk_tire", 0x50BD, x: 500 - 48, y: ry(3), vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
  artVar(p, "gps_hiz", 0x50BE, x: 500, y: ry(4), set: "tbl_white", digits: 3, right: true)
  varIcon(p, "gps_hiz_tire", 0x50BF, x: 500 - 48, y: ry(4), vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
  artVar(p, "gps_enlem", 0x50C0, x: 560, y: ry(5), set: "tbl_white", digits: 2, decimals: 6, right: true, vpmode: 6)
  varIcon(p, "gps_enlem_tire", 0x50C2, x: 560 - 48, y: ry(5), vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
  artVar(p, "gps_boylam", 0x50C4, x: 560, y: ry(6), set: "tbl_white", digits: 2, decimals: 6, right: true, vpmode: 6)
  varIcon(p, "gps_boylam_tire", 0x50C6, x: 560 - 48, y: ry(6), vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
  let t0 = digitSets["tbl_white"]!["icon0"] as! Int
  for k in 0..<6 {
    let x = 420 + (k / 2) * 40 + (k % 2) * 16
    varIcon(p, "gps_saat\(k)", 0x50C8 + k, x: x, y: ry(7), vmin: 0, vmax: 9, iconMin: t0, iconMax: t0 + 9)
  }
  varIcon(p, "gps_saat_tire", 0x50CE, x: 420, y: ry(7), vmin: 1, vmax: 1, iconMin: timeDash, iconMax: timeDash)
  artVar(p, "gps_yas", 0x50D0, x: 500, y: ry(8), set: "tbl_white", digits: 3, decimals: 1, right: true)
  varIcon(p, "gps_yas_tire", 0x50D1, x: 500 - 48, y: ry(8), vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
}


// ================================================================ YENI SAYFALAR (2026-12-09)

// Kucuk birim ve isaret ikonlari (kart zemini)
func kucukYazi(_ s: String, w: Int, _ c: UInt32 = hTXT2, bg: UInt32 = hCARD, f: NSFont = sf(10.5, "Semibold")) -> Int {
  addIcon(imageH(w, 16, bg) { ctext(s, 1, 8, f, c, kern: 0.3) })
}
let kDash = addIcon(imageH(32, 16, hCARD) { ctext("--", 1, 8, din(DIN_SMALL), hTXT3) })
func ikiNokta(_ x: F, _ y: F, _ r: F, _ c: UInt32) { fill(C, circ(x, y - r * 1.9, r), c); fill(C, circ(x, y + r * 1.9, r), c) }

// ===== SAYFA 12: YOLCULUK (pusula, yolculuk, rakim, eve uzaklik, hava) =====
let PUS_CX: F = 215, PUS_CY: F = 234, PUS_R: F = 136
defines["PUSULA_CX"] = Int(PUS_CX); defines["PUSULA_CY"] = Int(PUS_CY); defines["PUSULA_R"] = Int(PUS_R)
// Hareket yonu isareti: halkanin uzerinde, 36 kare (10 derece), ucu disa; siyah zemin seffaf.
// ESP32 SP+1/SP+2 ile konumlar (isaretin merkezi - 16).
var yonIsaret0 = -1
for k in 0..<36 {
  let id = addIcon(imageH(32, 32, hBG) {
    let a = F(k) * 10 * .pi / 180
    let ux = sin(a), uy = -cos(a), px = -uy, py = ux
    let m = CGMutablePath()
    m.move(to: CGPoint(x: 16 + ux * 12, y: 16 + uy * 12))
    m.addLine(to: CGPoint(x: 16 - ux * 7 + px * 8, y: 16 - uy * 7 + py * 8))
    m.addLine(to: CGPoint(x: 16 - ux * 3, y: 16 - uy * 3))
    m.addLine(to: CGPoint(x: 16 - ux * 7 - px * 8, y: 16 - uy * 7 - py * 8))
    m.closeSubpath()
    glow(sigma: 3, alpha: 0.8) { g in fill(g, m, hTEXT) }
    fill(C, m, hTEXT)
  })
  if yonIsaret0 < 0 { yonIsaret0 = id }
}
let evIsaret = addIcon(imageH(32, 32, hBG) {
  glow(sigma: 3, alpha: 0.9) { g in gHouse(g, 4, 4, hOK) }
  gHouse(C, 4, 4, hOK)
})
let YON_AD = ["K", "KD", "D", "GD", "G", "GB", "B", "KB", "--"]
var yonHarf0 = -1
for s in YON_AD {
  let id = addIcon(imageH(144, 56, hBG) { ctext(s, 72, 28, sfd(40, "Bold"), s == "--" ? hTXT3 : hTEXT, align: 1, kern: 1) })
  if yonHarf0 < 0 { yonHarf0 = id }
}
// Hava ikonlari (40 px, kart zemini): 1 acik, 2 parcali, 3 kapali, 4 sis, 5 yagmur, 6 kar, 7 saganak, 8 firtina,
// 9 acik gece, 10 parcali gece
func bulutCiz(_ x: F, _ y: F, _ s: F, _ c: UInt32) {
  fill(C, circ(x + 12 * s, y + 24 * s, 7 * s), c); fill(C, circ(x + 20 * s, y + 17 * s, 9.5 * s), c)
  fill(C, circ(x + 28.5 * s, y + 23 * s, 7.5 * s), c); fill(C, rr(x + 5 * s, y + 23 * s, 31 * s, 8 * s, 4 * s), c)
}
func gunesCiz(_ cx: F, _ cy: F, _ r: F) {
  fill(C, circ(cx, cy, r), hWARN)
  for k in 0..<8 {
    let a = F(k) * .pi / 4
    stroke(C, lineP([(cx + cos(a) * (r + 2.5), cy + sin(a) * (r + 2.5)), (cx + cos(a) * (r + 6), cy + sin(a) * (r + 6))]), hWARN, 2)
  }
}
func ayCiz(_ x: F, _ y: F, _ s: F) { C.saveGState(); C.translateBy(x: x, y: y); C.scaleBy(x: s, y: s); gMoon(C, 0, 0, 0xC8D2E0); C.restoreGState() }
let hBULUT: UInt32 = 0x9AA1AA, hYAGMUR: UInt32 = 0x4A9EFF
var havaIkon0 = -1
for k in 1...10 {
  let id = addIcon(imageH(40, 40, hCARD) {
    switch k {
    case 1: gunesCiz(20, 20, 8)
    case 2: gunesCiz(14, 13, 6); bulutCiz(4, 8, 0.9, hBULUT)
    case 3: bulutCiz(0, 3, 1, hBULUT)
    case 4: for (j, w) in [F(26), 30, 22].enumerated() { stroke(C, lineP([(20 - w / 2, 12 + F(j) * 8), (20 + w / 2, 12 + F(j) * 8)]), hBULUT, 2.6) }
    case 5: bulutCiz(0, -3, 1, hBULUT); for j in 0..<3 { stroke(C, lineP([(12 + F(j) * 8, 31), (10 + F(j) * 8, 37)]), hYAGMUR, 2) }
    case 6: bulutCiz(0, -3, 1, hBULUT); for j in 0..<3 { fill(C, circ(12 + F(j) * 8, 34, 2.2), hTEXT) }
    case 7: bulutCiz(0, -3, 1, 0x7A818A); for j in 0..<4 { stroke(C, lineP([(9 + F(j) * 7, 30), (6 + F(j) * 7, 38)]), hYAGMUR, 2.6) }
    case 8:
      bulutCiz(0, -3, 1, 0x6B727B)
      let m = CGMutablePath(); m.move(to: CGPoint(x: 22, y: 26)); m.addLine(to: CGPoint(x: 16, y: 33)); m.addLine(to: CGPoint(x: 20, y: 33))
      m.addLine(to: CGPoint(x: 17, y: 39)); m.addLine(to: CGPoint(x: 25, y: 31)); m.addLine(to: CGPoint(x: 21, y: 31)); m.closeSubpath(); fill(C, m, hWARN)
    case 9: ayCiz(6, 6, 1.2)
    default: ayCiz(4, 3, 0.9); bulutCiz(4, 8, 0.9, hBULUT)
    }
  })
  if havaIkon0 < 0 { havaIkon0 = id }
}
var egilim0 = -1   // 1 yukseliyor, 2 sabit, 3 dusuyor
for k in 1...3 {
  let id = addIcon(imageH(16, 16, hCARD) {
    let c: UInt32 = k == 2 ? hTXT2 : (k == 1 ? hOK : hWARN)
    if k == 2 { stroke(C, lineP([(2, 8), (13, 8)]), c, 1.8); stroke(C, lineP([(9, 4), (13, 8), (9, 12)]), c, 1.8) }
    else {
      let up = k == 1
      stroke(C, lineP([(8, up ? 14 : 2), (8, up ? 3 : 13)]), c, 1.8)
      stroke(C, lineP([(4, up ? 7 : 9), (8, up ? 3 : 13), (12, up ? 7 : 9)]), c, 1.8)
    }
  })
  if egilim0 < 0 { egilim0 = id }
}
let hizBirimK0 = kucukYazi("km/h", w: 40); _ = kucukYazi("mph", w: 40)
let yolBirimK0 = kucukYazi("km", w: 24); _ = kucukYazi("mi", w: 24)
let basincBirim0 = kucukYazi("hPa", w: 32); _ = kucukYazi("inHg", w: 32)
let kaynak0 = kucukYazi("SENSÖR", w: 64, hTXT3); _ = kucukYazi("İNTERNET", w: 64, hTXT3)
let evIpucu = kucukYazi("uzun bas: evi buraya kaydet", w: 240, hTXT3)
func kucukEtiket(_ s: String, _ x: F, _ y: F) { ctext(s, x, y, sf(10.5, "Bold"), hTXT3, kern: 1) }
func okIsareti(_ x: F, _ y: F, yukari: Bool) {
  let m = CGMutablePath()
  if yukari { m.move(to: CGPoint(x: x, y: y + 4)); m.addLine(to: CGPoint(x: x + 4, y: y - 3)); m.addLine(to: CGPoint(x: x + 8, y: y + 4)) }
  else { m.move(to: CGPoint(x: x, y: y - 4)); m.addLine(to: CGPoint(x: x + 4, y: y + 3)); m.addLine(to: CGPoint(x: x + 8, y: y - 4)) }
  m.closeSubpath(); fill(C, m, hWARN)
}
let YOL_ALT: F = 96          // kartta alt satirin yuksekligi (kart ustunden); buyuk rakam hucresi y+38..86
// HAVA kartinin alt satirindaki sabit yazilar ikon: buzlanma kapagi (opak) arka plani orter, bu ikon kapaktan sonra cizilir
let havaAlt = addIcon(imageH(320, 16, hCARD) {
  kucukEtiket("YAĞIŞ", 0, 8); ctext("%", 42, 8, sf(11, "Semibold"), hTXT2)
  okIsareti(214, 8, yukari: true); ikiNokta(240, 8, 1.1, hTXT2)
  okIsareti(266, 8, yukari: false); ikiNokta(292, 8, 1.1, hTXT2)
})
let gunesTire = addIcon(imageH(104, 16, hCARD) {
  okIsareti(0, 8, yukari: true); ctext("--", 12, 8, din(DIN_SMALL), hTXT3)
  okIsareti(52, 8, yukari: false); ctext("--", 64, 8, din(DIN_SMALL), hTXT3)
})
let yonKapak = addIcon(imageH(72, 32, hBG) {})
saveJPEG(imageH(W, H, hBG) {
  chromeStatic(12, title: "YOLCULUK")
  stroke(C, circ(PUS_CX, PUS_CY, PUS_R), 0x2A3038, 2)
  stroke(C, circ(PUS_CX, PUS_CY, PUS_R - 46), 0x15191D, 1)
  for k in 0..<72 {
    let a = F(k) * 5 * .pi / 180, s = sin(a), co = -cos(a)
    let major = k % 18 == 0, mid = k % 6 == 0
    let r0 = PUS_R - (major ? 16 : mid ? 11 : 6), r1 = PUS_R - 3
    stroke(C, lineP([(PUS_CX + s * r0, PUS_CY + co * r0), (PUS_CX + s * r1, PUS_CY + co * r1)]), major || mid ? hTXT2 : hTXT3, major ? 2.2 : 1.2)
  }
  for (i, l) in ["K", "D", "G", "B"].enumerated() {
    let a = F(i) * .pi / 2, r = PUS_R - 30
    ctext(l, PUS_CX + sin(a) * r, PUS_CY - cos(a) * r, sf(16, "Bold"), i == 0 ? hBRAND : hTXT2, align: 1)
  }
  ctext("°", PUS_CX + 26, PUS_CY + 22, sf(16), hTXT2)
  cardBackFor(0, glyph: gRoad, label: "YOLCULUK", units: ["km", "mi"], labels: nil, peak: false)
  cardBackFor(1, glyph: gMountain, label: "RAKIM", units: ["m", "ft"], labels: nil, peak: true)
  cardBackFor(2, glyph: gCloud, label: "", units: ["°C", "°F"], labels: ["BUZLANMA", "HAVA"], peak: false)
  let r0 = CYS[0] + YOL_ALT, r1 = CYS[1] + YOL_ALT
  kucukEtiket("SÜRE", 446, r0); ikiNokta(512, r0, 1.2, hTXT2)
  kucukEtiket("ORT", 566, r0); kucukEtiket("MAKS", 650, r0)
  kucukEtiket("EVE", 446, r1)
}, "\(OUT)/32/12.png")
do {
  let p = 12
  cardControls(p, 0, base: 0x5200, prefix: "yol_kart", glyph: gRoad, label: "YOLCULUK", units: ["km", "mi"], digits: 4, decimals: 1,
               bar: false, alarm: false)
  cardControls(p, 1, base: 0x5204, prefix: "yol_kart", glyph: gMountain, label: "RAKIM", units: ["m", "ft"], digits: 4, decimals: 0,
               bar: false, alarm: false, dash: true, signed: true, peak: (4, 0))
  cardControls(p, 2, base: 0x5208, prefix: "yol_kart", glyph: gCloud, label: "HAVA", units: ["°C", "°F"], digits: 2, decimals: 0,
               bar: false, alarm: true, dash: true, signed: true, labels: ["BUZLANMA", "HAVA"])
  varIcon(p, "hava_alt", 0x522E, x: 446, y: Int(CYS[2] + YOL_ALT) - 8, vmin: 0, vmax: 0, iconMin: havaAlt, iconMax: havaAlt)
  // pusula
  varIcon(p, "yon_harf", 0x5210, x: Int(PUS_CX) - 72, y: Int(PUS_CY) - 46, vmin: 1, vmax: 9, iconMin: yonHarf0, iconMax: yonHarf0 + 8)
  artVar(p, "yon_derece", 0x5211, x: Int(PUS_CX) + 24, y: Int(PUS_CY) + 22 - digH("top_white") / 2, set: "top_white", digits: 3, right: true)
  varIcon(p, "yon_kapak", 0x522F, x: Int(PUS_CX) - 28, y: Int(PUS_CY) + 6, vmin: 1, vmax: 1, iconMin: yonKapak, iconMax: yonKapak)
  varIcon(p, "ev_isaret", 0x5213, x: Int(PUS_CX) - 16, y: Int(PUS_CY - PUS_R) - 16, vmin: 1, vmax: 1, iconMin: evIsaret, iconMax: evIsaret,
          spName: "ev_isaret_p12", seffaf: true)
  varIcon(p, "yon_isaret", 0x5212, x: Int(PUS_CX) - 16, y: Int(PUS_CY - PUS_R) - 16, vmin: 0, vmax: 35, iconMin: yonIsaret0, iconMax: yonIsaret0 + 35,
          spName: "yon_isaret_p12", seffaf: true)
  // kart 0 alt satir: sure h:mm, ortalama ve en yuksek hiz
  let sh = digH("small_card"), sc0 = digitSets["small_card"]!["icon0"] as! Int
  let r0 = Int(CYS[0] + YOL_ALT) - sh / 2, r1 = Int(CYS[1] + YOL_ALT) - sh / 2, r2 = Int(CYS[2] + YOL_ALT) - sh / 2
  artVar(p, "yol_sure_saat", 0x5214, x: 509, y: r0, set: "small_card", digits: 2, right: true)
  varIcon(p, "yol_sure_dk0", 0x5215, x: 516, y: r0, vmin: 0, vmax: 9, iconMin: sc0, iconMax: sc0 + 9)
  varIcon(p, "yol_sure_dk1", 0x5216, x: 524, y: r0, vmin: 0, vmax: 9, iconMin: sc0, iconMax: sc0 + 9)
  artVar(p, "yol_ort", 0x5217, x: 626, y: r0, set: "small_card", digits: 3, right: true)
  artVar(p, "yol_maks", 0x5218, x: 710, y: r0, set: "small_card", digits: 3, right: true)
  varIcon(p, "yol_hiz_birim", 0x5219, x: 716, y: Int(CYS[0] + YOL_ALT) - 8, vmin: 0, vmax: 1, iconMin: hizBirimK0, iconMax: hizBirimK0 + 1)
  // kart 1 alt satir: eve uzaklik (ev kayitli degilse ipucu)
  artVar(p, "ev_mesafe", 0x521A, x: 530, y: r1, set: "small_card", digits: 4, decimals: 1, right: true)
  varIcon(p, "ev_birim", 0x521B, x: 534, y: Int(CYS[1] + YOL_ALT) - 8, vmin: 0, vmax: 1, iconMin: yolBirimK0, iconMax: yolBirimK0 + 1)
  varIcon(p, "ev_ipucu", 0x521C, x: 474, y: Int(CYS[1] + YOL_ALT) - 8, vmin: 1, vmax: 1, iconMin: evIpucu, iconMax: evIpucu)
  // kart 2: hava ikonu, kaynak, yagis, basinc, gunes saatleri
  varIcon(p, "hava_ikon", 0x521D, x: 628, y: Int(CYS[2]) + 36, vmin: 1, vmax: 10, iconMin: havaIkon0, iconMax: havaIkon0 + 9)
  varIcon(p, "hava_kaynak", 0x521E, x: 690, y: Int(CYS[2]) + 18, vmin: 1, vmax: 2, iconMin: kaynak0, iconMax: kaynak0 + 1)
  artVar(p, "hava_yagis", 0x521F, x: 498, y: r2, set: "small_card", digits: 3)
  varIcon(p, "hava_yagis_tire", 0x5220, x: 496, y: Int(CYS[2] + YOL_ALT) - 8, vmin: 1, vmax: 1, iconMin: kDash, iconMax: kDash)
  artVar(p, "basinc", 0x5221, x: 602, y: r2, set: "small_card", digits: 4, right: true, spName: "basinc_p12")
  varIcon(p, "basinc_birim", 0x5222, x: 605, y: Int(CYS[2] + YOL_ALT) - 8, vmin: 0, vmax: 1, iconMin: basincBirim0, iconMax: basincBirim0 + 1)
  varIcon(p, "basinc_egilim", 0x5223, x: 638, y: Int(CYS[2] + YOL_ALT) - 8, vmin: 1, vmax: 3, iconMin: egilim0, iconMax: egilim0 + 2)
  varIcon(p, "basinc_tire", 0x5224, x: 570, y: Int(CYS[2] + YOL_ALT) - 8, vmin: 1, vmax: 1, iconMin: kDash, iconMax: kDash)
  for (k, x) in [670, 678, 690, 698].enumerated() {
    varIcon(p, "gunes_dogus\(k)", 0x5225 + k, x: x, y: r2, vmin: 0, vmax: 9, iconMin: sc0, iconMax: sc0 + 9)
  }
  for (k, x) in [722, 730, 742, 750].enumerated() {
    varIcon(p, "gunes_batis\(k)", 0x5229 + k, x: x, y: r2, vmin: 0, vmax: 9, iconMin: sc0, iconMax: sc0 + 9)
  }
  varIcon(p, "gunes_tire", 0x522D, x: 660, y: Int(CYS[2] + YOL_ALT) - 8, vmin: 1, vmax: 1, iconMin: gunesTire, iconMax: gunesTire)
  chromeControls(p, tab: 3)
}

// ===== SAYFA 13 / 14: PERFORMANS (13 DRAG, 14 TUR), solda G-metre =====
let G_CX: F = 215, G_CY: F = 238, G_R: F = 136, G_MAX: F = 1.2
defines["GMETRE_CX"] = Int(G_CX); defines["GMETRE_CY"] = Int(G_CY); defines["GMETRE_R"] = Int(G_R); defines["GMETRE_MAX_G100"] = Int(G_MAX * 100)
var gNokta0 = -1
for r in PALET {
  let id = addIcon(imageH(32, 32, hBG) {
    glow(sigma: 4, alpha: 0.9) { g in fill(g, circ(16, 16, 8), r.hi) }
    fill(C, circ(16, 16, 8), r.hi); fill(C, circ(16, 16, 3.2), hTEXT)
  })
  if gNokta0 < 0 { gNokta0 = id }
}
func gmetreArka() {
  for (g, c, w) in [(F(1.2), UInt32(0x2A3038), F(2)), (1.0, 0x1E2329, 1.4), (0.5, 0x1E2329, 1.2)] {
    stroke(C, circ(G_CX, G_CY, G_R * g / G_MAX), c, w)
  }
  stroke(C, lineP([(G_CX - G_R, G_CY), (G_CX + G_R, G_CY)]), 0x161A1F, 1)
  stroke(C, lineP([(G_CX, G_CY - G_R), (G_CX, G_CY + G_R)]), 0x161A1F, 1)
  for g in [F(0.5), 1.0] {
    let r = G_R * g / G_MAX
    ctext(g == 0.5 ? "0.5" : "1.0", G_CX + r * 0.707 + 4, G_CY - r * 0.707 - 6, sf(10, "Semibold"), hTXT3)
  }
  ctext("İVME", G_CX - 6, 82, sf(11, "Bold"), hTXT3, align: 2, kern: 1.2)
  ctext("FREN", G_CX - 6, 394, sf(11, "Bold"), hTXT3, align: 2, kern: 1.2)
  ctext("SOL", 44, 222, sf(11, "Bold"), hTXT3, align: 1, kern: 1.2)
  ctext("SAĞ", 388, 222, sf(11, "Bold"), hTXT3, align: 1, kern: 1.2)
  ctext("g", G_CX + 26, G_CY + 96, sf(14), hTXT2)
}
func gmetreKontrol(_ p: Int) {
  let sh = digH("small_bg")
  artVar(p, "g_max_ivme", 0x5241, x: Int(G_CX) + 2, y: 82 - sh / 2, set: "small_bg", digits: 1, decimals: 2)
  artVar(p, "g_max_fren", 0x5242, x: Int(G_CX) + 2, y: 394 - sh / 2, set: "small_bg", digits: 1, decimals: 2)
  artVar(p, "g_max_sol", 0x5243, x: 28, y: 244 - sh / 2, set: "small_bg", digits: 1, decimals: 2)
  artVar(p, "g_max_sag", 0x5244, x: 372, y: 244 - sh / 2, set: "small_bg", digits: 1, decimals: 2)
  artVar(p, "g_anlik", 0x5245, x: Int(G_CX) + 22, y: Int(G_CY) + 96 - digH("top_white") / 2, set: "top_white", digits: 1, decimals: 2, right: true)
  varIcon(p, "g_nokta", 0x5240, x: Int(G_CX) - 16, y: Int(G_CY) - 16, vmin: 0, vmax: PN - 1, iconMin: gNokta0, iconMax: gNokta0 + PN - 1,
          spName: "g_nokta_p\(p)", seffaf: true)
}
func durumHap(_ s: String, _ c: UInt32) -> NSBitmapImageRep {
  imageH(280, 40, hBG) {
    fill(C, rr(2, 4, 276, 32, 16), mixc(hBG, c, 0.14)); stroke(C, rr(2.5, 4.5, 275, 31, 15.5), c, 1, 0.7)
    glow(sigma: 3, alpha: 0.8) { g in fill(g, circ(22, 20, 4.5), c) }
    fill(C, circ(22, 20, 4.5), c)
    ctext(s, 36, 20, sf(12.5, "Bold"), c == hTXT2 ? hTEXT : c, kern: 1)
  }
}
var dragDurum0 = -1
for (s, c) in [("GPS YOK", hDANGER), ("GPS HAZIRLANIYOR (10 Hz)", hWARN), ("DUR VE BEKLE", hTXT2), ("HAZIR · GAZA BAS", hOK),
               ("ÖLÇÜLÜYOR", hTEXT), ("BİTTİ", hTEXT)] {
  let id = addIcon(durumHap(s, c)); if dragDurum0 < 0 { dragDurum0 = id }
}
var turDurum0 = -1
for (s, c) in [("GPS YOK", hDANGER), ("GPS HAZIRLANIYOR (10 Hz)", hWARN), ("ÇİZGİ YOK · ÇİZGİ KOY", hTXT2), ("HAZIR · ÇİZGİYİ GEÇ", hOK),
               ("TURDA", hTEXT)] {
  let id = addIcon(durumHap(s, c)); if turDurum0 < 0 { turDurum0 = id }
}
func modSegment(_ drag: Bool) {
  let x: F = 430, y: F = 64, w: F = 180, h: F = 44
  fill(C, rr(x, y, w, h, 12), hCARD); stroke(C, rr(x + 0.5, y + 0.5, w - 1, h - 1, 11.5), hEDGE, 1)
  let sx = drag ? x + 3 : x + w / 2
  fill(C, rr(sx, y + 3, w / 2 - 3, h - 6, 9), hTEXT)
  ctext("DRAG", x + w / 4 + 1, y + h / 2, sf(13, "Bold"), drag ? 0x0A0C0E : hTXT2, align: 1, kern: 1.4)
  ctext("TUR", x + 3 * w / 4 - 1, y + h / 2, sf(13, "Bold"), drag ? hTXT2 : 0x0A0C0E, align: 1, kern: 1.4)
}
defines["PERF_MOD_X0"] = 430; defines["PERF_MOD_Y0"] = 64; defines["PERF_MOD_W"] = 180; defines["PERF_MOD_H"] = 44
defines["PERF_SAG_X0"] = 620; defines["PERF_TABLO_Y0"] = 230; defines["PERF_TABLO_Y1"] = 404
let DRAG_SATIR = [("0–100 km/h", "0–60 mph"), ("100–200 km/h", "60–130 mph"), ("201 m", "1/8 mil"), ("402 m", "1/4 mil"),
                  ("FREN 100–0 m", "FREN 60–0 ft")]
let DR_Y0: F = 270, DR_DY: F = 27
var dragEtiket0: [Int] = []
for (m, u) in DRAG_SATIR {
  let id = addIcon(imageH(104, 24, hCARD) { ctext(m, 2, 12, sf(12, "Semibold"), hTEXT, kern: 0.2) })
  _ = addIcon(imageH(104, 24, hCARD) { ctext(u, 2, 12, sf(12, "Semibold"), hTEXT, kern: 0.2) })
  dragEtiket0.append(id)
}
let hizBirimB0 = addIcon(imageH(48, 24, hBG) { ctext("km/h", 2, 12, sf(14), hTXT2) }); _ = addIcon(imageH(48, 24, hBG) { ctext("mph", 2, 12, sf(14), hTXT2) })
saveJPEG(imageH(W, H, hBG) {
  chromeStatic(13, title: "PERFORMANS")
  gmetreArka()
  modSegment(true)
  panel(620, 64, 160, 44); ctext("ROLLOUT", 632, 86, sf(11.5, "Bold"), hTXT2, kern: 1.2)
  ctext("Hz", 750, 138, sf(11.5, "Semibold"), hTXT3)
  ctext("sn", 604, 198, sf(15), hTXT2)
  panel(430, 230, 350, 174)
  for (s, x) in [("SON", F(626)), ("ÇIKIŞ", 690), ("EN İYİ", 766)] { ctext(s, x, 248, sf(10.5, "Bold"), hTXT3, align: 2, kern: 1.2) }
  for i in 1..<DRAG_SATIR.count { fill(C, rr(440, DR_Y0 + F(i) * DR_DY - DR_DY / 2, 330, 1, 0.5), 0x181C21) }
}, "\(OUT)/32/13.png")
do {
  let p = 13
  gmetreKontrol(p)
  varIcon(p, "drag_durum", 0x5280, x: 428, y: 118, vmin: 1, vmax: 6, iconMin: dragDurum0, iconMax: dragDurum0 + 5)
  artVar(p, "perf_hz", 0x5281, x: 746, y: 138 - digH("top_white") / 2, set: "top_white", digits: 2, right: true)
  artVar(p, "drag_sure", 0x5282, x: 598, y: 196 - digH("spd_white") / 2, set: "spd_white", digits: 2, decimals: 2, right: true)
  artVar(p, "drag_hiz", 0x5283, x: 722, y: 196 - digH("spd_white") / 2, set: "spd_white", digits: 3, right: true)
  varIcon(p, "drag_hiz_birim", 0x5284, x: 728, y: 186, vmin: 0, vmax: 1, iconMin: hizBirimB0, iconMax: hizBirimB0 + 1)
  varIcon(p, "drag_rollout", 0x5285, x: 708, y: 70, vmin: 0, vmax: 1, iconMin: switch0, iconMax: switch0 + 1)
  let th = digH("tbl_white")
  for i in 0..<DRAG_SATIR.count {
    let y = Int(DR_Y0 + F(i) * DR_DY)
    varIcon(p, "drag_etiket\(i)", 0x5250 + i, x: 444, y: y - 12, vmin: 0, vmax: 1, iconMin: dragEtiket0[i], iconMax: dragEtiket0[i] + 1)
    artVar(p, "drag_son\(i)", 0x5258 + i, x: 626, y: y - th / 2, set: "tbl_white", digits: 2, decimals: 2, right: true, spName: "drag_son\(i)_p13")
    varIcon(p, "drag_son_tire\(i)", 0x5260 + i, x: 626 - 48, y: y - th / 2, vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
    artVar(p, "drag_eniyi\(i)", 0x5268 + i, x: 766, y: y - th / 2, set: "tbl_dim", digits: 2, decimals: 2, right: true, spName: "drag_eniyi\(i)_p13")
    varIcon(p, "drag_eniyi_tire\(i)", 0x5270 + i, x: 766 - 48, y: y - th / 2, vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
    if i == 2 || i == 3 {
      artVar(p, "drag_cikis\(i)", 0x5278 + i, x: 690, y: y - th / 2, set: "tbl_dim", digits: 3, right: true)
      varIcon(p, "drag_cikis_tire\(i)", 0x527C + i, x: 690 - 48, y: y - th / 2, vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
    }
  }
  chromeControls(p, tab: 4)
}
saveJPEG(imageH(W, H, hBG) {
  chromeStatic(14, title: "PERFORMANS")
  gmetreArka()
  modSegment(false)
  button(620, 64, 160, 44, "ÇİZGİ KOY", small: true)
  ctext("Hz", 750, 138, sf(11.5, "Semibold"), hTXT3)
  ikiNokta(567, 196, 2.6, hTEXT)
  ctext("TUR", 764, 172, sf(10.5, "Bold"), hTXT3, align: 2, kern: 1.2)
  panel(430, 230, 350, 174)
  for (k, s) in ["SON TUR", "EN İYİ TUR", "FARK"].enumerated() {
    let y = 264 + F(k) * 40
    ctext(s, 446, y, sf(12.5, "Semibold"), hTXT2, kern: 1)
    if k < 2 { ikiNokta(654, y, 1.6, hTEXT) }
    if k > 0 { fill(C, rr(440, y - 20, 330, 1, 0.5), 0x181C21) }
  }
  ctext("sn", 736, 344, sf(13), hTXT2)
  ctext("uzun bas: turları ve çizgiyi sil", 446, 386, sf(11), hTXT3)
}, "\(OUT)/32/14.png")
do {
  let p = 14
  gmetreKontrol(p)
  varIcon(p, "tur_durum", 0x5290, x: 428, y: 118, vmin: 1, vmax: 5, iconMin: turDurum0, iconMax: turDurum0 + 4)
  artVar(p, "perf_hz", 0x5281, x: 746, y: 138 - digH("top_white") / 2, set: "top_white", digits: 2, right: true)
  let sy = 196 - digH("spd_white") / 2, s0 = digitSets["spd_white"]!["icon0"] as! Int
  artVar(p, "tur_anlik_dk", 0x5291, x: 562, y: sy, set: "spd_white", digits: 2, right: true)
  varIcon(p, "tur_anlik_on", 0x5292, x: 572, y: sy, vmin: 0, vmax: 9, iconMin: s0, iconMax: s0 + 9)
  artVar(p, "tur_anlik_sn", 0x5293, x: 596, y: sy, set: "spd_white", digits: 1, decimals: 2)
  artVar(p, "tur_sayi", 0x5294, x: 764, y: 204 - digH("spd_white") / 2, set: "spd_white", digits: 3, right: true)
  let th = digH("tbl_white"), t0 = digitSets["tbl_white"]!["icon0"] as! Int
  for (k, b) in [0x5295, 0x5299].enumerated() {
    let y = 264 + k * 40 - th / 2
    artVar(p, "tur_zaman\(k)_dk", b, x: 650, y: y, set: "tbl_white", digits: 2, right: true)
    varIcon(p, "tur_zaman\(k)_on", b + 1, x: 658, y: y, vmin: 0, vmax: 9, iconMin: t0, iconMax: t0 + 9)
    artVar(p, "tur_zaman\(k)_sn", b + 2, x: 674, y: y, set: "tbl_white", digits: 1, decimals: 2)
    varIcon(p, "tur_zaman\(k)_tire", b + 3, x: 682, y: y, vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
  }
  artVar(p, "tur_fark", 0x529D, x: 730, y: 344 - th / 2, set: "tbl_white", digits: 2, decimals: 2, signed: true, right: true, spName: "tur_fark_p14")
  varIcon(p, "tur_fark_tire", 0x529E, x: 730 - 48, y: 344 - th / 2, vmin: 1, vmax: 1, iconMin: dashTbl, iconMax: dashTbl)
  chromeControls(p, tab: 4)
}

// ===== SAYFA 15: BAGLANTI (WiFi guncelleme, hotspot, hava durumu, dis sensor, surum) =====
let bagDurum0 = stateIcon("KAPALI", hTXT3, w: 200); _ = stateIcon("BAĞLANTI BEKLİYOR", hWARN, w: 200); _ = stateIcon("YÜKLENİYOR", hOK, w: 200)
let hotDurum0 = stateIcon("AYARLANMADI", hTXT3, w: 240); _ = stateIcon("KAPALI", hTXT3, w: 240); _ = stateIcon("BAĞLANIYOR", hWARN, w: 240)
_ = stateIcon("BAĞLI", hOK, w: 240); _ = stateIcon("BULUNAMADI", hDANGER, w: 240)
let sensorDurum0 = stateIcon("YOK", hTXT3, w: 160); _ = stateIcon("VAR", hOK, w: 160)
let bagKapak1 = addIcon(imageH(256, 64, hCARD) {})          // ag adi ve sifre gizli (guncelleme kapaliyken)
let bagKapak2 = addIcon(imageH(96, 32, hCARD) {})           // yuzde / dakika gizli
let BAG_SATIR: [(String, F, F)] = [("KABLOSUZ GÜNCELLEME", 64, 44), ("HOTSPOT (İNTERNET)", 248, 44), ("HAVA DURUMU (İNTERNETTEN)", 320, 44),
                                   ("DIŞ SENSÖR (BME280)", 372, 44), ("YAZILIM SÜRÜMÜ", 424, 44)]
defines["BAG_GUNC_Y"] = 64; defines["BAG_HAVA_Y"] = 320; defines["BAG_SATIR_H"] = 44
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(5)
  for (s, y, h) in BAG_SATIR {
    panel(228, y, 552, h)
    ctext(s, 244, y + h / 2, sf(13.5), hTEXT)
  }
  panel(228, 116, 552, 124)
  for (k, s) in ["AĞ ADI", "ŞİFRE", "ADRES", "DURUM"].enumerated() { ctext(s, 244, 134 + F(k) * 28, sf(11.5, "Bold"), hTXT3, kern: 1.2) }
  ctext("TRIP-", 360, 134, sf(14, "Semibold"), hTEXT)
  ctext("192.168.4.1", 360, 190, sf(14, "Semibold"), hTEXT)
  ctext("%", 628, 218, sf(13), hTXT2)
  ctext("dk önce", 600, 342, sf(12), hTXT2)
  ctext("Hotspot adı ve şifresi: güncellemeyi aç, telefonla TRIP ağına bağlan, 192.168.4.1 adresini aç.", 232, 304, sf(11), hTXT3)
}, "\(OUT)/32/15.png")
do {
  let p = 15
  let th = digH("tbl_white")
  varIcon(p, "bag_gunc", 0x52C0, x: 712, y: 70, vmin: 0, vmax: 1, iconMin: switch0, iconMax: switch0 + 1)
  artVar(p, "bag_ag_no", 0x52C1, x: 360 + Int(textW("TRIP-", sf(14, "Semibold")).rounded(.up)) + 2, y: 134 - th / 2, set: "tbl_white", digits: 4)
  artVar(p, "bag_sifre", 0x52C2, x: 360, y: 162 - th / 2, set: "tbl_white", digits: 8, vpmode: 6)
  varIcon(p, "bag_kapak", 0x52CC, x: 352, y: 118, vmin: 1, vmax: 1, iconMin: bagKapak1, iconMax: bagKapak1)
  varIcon(p, "bag_durum", 0x52C4, x: 356, y: 202, vmin: 1, vmax: 3, iconMin: bagDurum0, iconMax: bagDurum0 + 2)
  artVar(p, "bag_yuzde", 0x52C5, x: 624, y: 218 - th / 2, set: "tbl_white", digits: 3, right: true)
  varIcon(p, "bag_yuzde_kapak", 0x52CE, x: 560, y: 202, vmin: 1, vmax: 1, iconMin: bagKapak2, iconMax: bagKapak2)
  varIcon(p, "bag_hotspot", 0x52C6, x: 520, y: 254, vmin: 1, vmax: 5, iconMin: hotDurum0, iconMax: hotDurum0 + 4)
  varIcon(p, "bag_hava", 0x52C7, x: 712, y: 326, vmin: 0, vmax: 1, iconMin: switch0, iconMax: switch0 + 1)
  artVar(p, "bag_hava_dk", 0x52C8, x: 594, y: 342 - th / 2, set: "tbl_white", digits: 3, right: true)
  varIcon(p, "bag_hava_kapak", 0x52CD, x: 520, y: 326, vmin: 1, vmax: 1, iconMin: bagKapak2, iconMax: bagKapak2)
  varIcon(p, "bag_sensor", 0x52C9, x: 520, y: 378, vmin: 1, vmax: 2, iconMin: sensorDurum0, iconMax: sensorDurum0 + 1)
  // Surum a.b.c: uc sayi ve iki nokta; hane sayisi degisebildigi icin ESP32 parcalari SP+1 ile yan yana dizer
  let nokta = (digitSets["tbl_white"]!["icon0"] as! Int) + 11
  for (k, ad) in ["ana", "alt", "yama"].enumerated() {
    artVar(p, "surum_\(ad)", 0x52D0 + k, x: 520 + k * 40, y: 446 - th / 2, set: "tbl_white", digits: 3, spName: "surum_\(ad)_p15")
  }
  for k in 1...2 {
    varIcon(p, "surum_nokta\(k)", 0x52D3, x: 520 + k * 40 - 10, y: 446 - th / 2, vmin: 1, vmax: 1, iconMin: nokta, iconMax: nokta,
            spName: "surum_nokta\(k)_p15")
  }
}


// ===== SAYFA 16: KAYIT (surus kaydi) =====
let kayitDurum0 = stateIcon("KAPALI", hTXT3, w: 240); _ = stateIcon("ECU VERİSİ BEKLENİYOR", hWARN, w: 240)
_ = stateIcon("KAYDEDİYOR", hDANGER, w: 240); _ = stateIcon("HAFIZA HAZIRLANIYOR", hWARN, w: 240); _ = stateIcon("HAFIZA YOK", hDANGER, w: 240)
defines["KAYIT_ANAHTAR_Y"] = 64
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(6)
  panel(228, 64, 552, 44)
  ctext("SÜRÜŞ KAYDI (OTOMATİK)", 244, 86, sf(13.5), hTEXT)
  panel(228, 116, 552, 124)
  for (k, s) in ["DURUM", "BU KAYIT", "KAYITLAR", "HAFIZA"].enumerated() { ctext(s, 244, 134 + F(k) * 28, sf(11.5, "Bold"), hTXT3, kern: 1.2) }
  ikiNokta(400, 162, 1.6, hTEXT)
  ctext("adet", 410, 190, sf(12), hTXT2)
  ctext("% dolu", 404, 218, sf(12), hTXT2)
  ctext("yaklaşık", 486, 218, sf(12), hTXT2)
  ctext("saat boş", 610, 218, sf(12), hTXT2)
  let ip = ["Saniyede 10 satır: devir, MAP, sıcaklıklar, gaz, akü, VE, enjektör, avans, düzeltmeler, yakıt ve GPS.",
            "Her sürüş ayrı dosya; ECU verisi gelince başlar, 5 sn kesilince biter. Hafıza dolunca en eski silinir.",
            "İndirmek için: BAĞLANTI'dan kablosuz güncellemeyi aç, bilgisayar ya da telefonla",
            "http://trip.local/kayit adresini aç (Excel ya da MegaLogViewer biçimi)."]
  for (k, s) in ip.enumerated() { ctext(s, 232, 266 + F(k) * 24, sf(11.5), k == 3 ? hTXT2 : hTXT3) }
}, "\(OUT)/32/16.png")
do {
  let p = 16
  let th = digH("tbl_white"), t0 = digitSets["tbl_white"]!["icon0"] as! Int
  varIcon(p, "kayit_anahtar", 0x52F0, x: 712, y: 70, vmin: 0, vmax: 1, iconMin: switch0, iconMax: switch0 + 1)
  varIcon(p, "kayit_durum", 0x52F1, x: 356, y: 118, vmin: 1, vmax: 5, iconMin: kayitDurum0, iconMax: kayitDurum0 + 4)
  artVar(p, "kayit_dk", 0x52F2, x: 396, y: 162 - th / 2, set: "tbl_white", digits: 3, right: true)
  varIcon(p, "kayit_sn0", 0x52F3, x: 405, y: 162 - th / 2, vmin: 0, vmax: 9, iconMin: t0, iconMax: t0 + 9)
  varIcon(p, "kayit_sn1", 0x52F4, x: 421, y: 162 - th / 2, vmin: 0, vmax: 9, iconMin: t0, iconMax: t0 + 9)
  artVar(p, "kayit_adet", 0x52F5, x: 402, y: 190 - th / 2, set: "tbl_white", digits: 4, right: true)
  artVar(p, "kayit_doluluk", 0x52F6, x: 398, y: 218 - th / 2, set: "tbl_white", digits: 3, right: true)
  artVar(p, "kayit_bos_saat", 0x52F7, x: 602, y: 218 - th / 2, set: "tbl_white", digits: 3, decimals: 1, right: true)
}

// ===== BAKIM ortak ikonlari (SISTEM 17, BAKIM 19, uyari 21; bakim.ino) =====
let bakimDurum0 = stateIcon("AYARLANMADI", hTXT2, w: 168)
for (s, c) in [("VAKİT VAR", hOK), ("YAKLAŞIYOR", hWARN), ("ZAMANI GELDİ", hDANGER)] { _ = stateIcon(s, c, w: 168) }
// Ozet birimi (SparkHesap bakimOzet: 0 km kaldi, 1 km gecti, 2 ay kaldi, 3 ay gecti, 4 bu ay; US'de km yerine mi)
let BAKIM_BIRIM = ["km kaldı", "km geçti", "mi kaldı", "mi geçti", "ay kaldı", "ay geçti", "BU AY"]
var bakimBirim0 = -1
for s in BAKIM_BIRIM {
  let id = addIcon(imageH(80, 32, hCARD) { ctext(s, 0, 16, s == "BU AY" ? sf(12.5, "Bold") : sf(12), hTXT2) })
  if bakimBirim0 < 0 { bakimBirim0 = id }
}
let bakimTire5 = addIcon(imageH(up8(digW("tbl_white", "88888")), digH("tbl_white"), hCARD) {})   // gosterilecek sayi yokken

// ===== SAYFA 17: DURUM > SISTEM (kart ilk calistirilirken ve arizada: neyin calistigi tek bakista) =====
let sisYazilim0 = stateIcon("ÇALIŞIYOR", hOK, w: 328); _ = stateIcon("YENİ SÜRÜM DENENİYOR", hWARN, w: 328)
_ = stateIcon("SON GÜNCELLEME GERİ ALINDI", hDANGER, w: 328)
let sisReset0 = stateIcon("GÜÇ VERİLDİ", hOK, w: 328)
for (s, c) in [("YENİDEN BAŞLATILDI", hOK), ("ÇÖKME", hDANGER), ("DONMA (BEKÇİ)", hDANGER), ("VOLTAJ DÜŞTÜ", hDANGER), ("DİĞER", hTXT2)] {
  _ = stateIcon(s, c, w: 328)
}
let sisEcu0 = stateIcon("USB HOST AÇILAMADI", hDANGER, w: 328)
for (s, c) in [("CORE-8 BEKLENİYOR", hWARN), ("BAĞLI · VERİ YOK", hWARN), ("BAĞLI · VERİ GELİYOR", hOK), ("DEMO", hTXT2),
               ("MASA SÜRÜMÜ (ECU YOK)", hTXT2)] { _ = stateIcon(s, c, w: 328) }
let sisGps0 = stateIcon("MODÜL CEVAP VERMİYOR", hDANGER, w: 248)
for (s, c) in [("UYDU ARANIYOR", hWARN), ("SADECE SAAT", hWARN), ("KONUM VAR", hOK)] { _ = stateIcon(s, c, w: 248) }
let sisWifi0 = stateIcon("KAPALI", hTXT2, w: 328); _ = stateIcon("GÜNCELLEME MODU AÇIK", hWARN, w: 328); _ = stateIcon("AĞA BAĞLI", hOK, w: 328)
let sisHafiza0 = stateIcon("HAZIRLANIYOR", hWARN, w: 192); _ = stateIcon("HAZIR", hOK, w: 192); _ = stateIcon("YOK", hDANGER, w: 192)
let sisDis0 = stateIcon("YOK", hTXT2, w: 192); _ = stateIcon("BME280", hOK, w: 192); _ = stateIcon("BMP280", hOK, w: 192)
let SIS_Y0: F = 72, SIS_ADIM: F = 55
func sisY(_ i: Int) -> F { SIS_Y0 + F(i) * SIS_ADIM }          // satirin ustu; etiket +10, durum +20..+52
defines["SIS_DENE_Y0"] = 344; defines["SIS_DENE_Y1"] = 388
defines["SIS_LED_X0"] = 420; defines["SIS_LED_X1"] = 590; defines["SIS_SES_X0"] = 600; defines["SIS_SES_X1"] = 764
saveJPEG(imageH(W, H, hBG) {
  chromeStatic(17, title: "DURUM")
  durumSegment(false)
  panel(24, 64, 364, 340)
  for (i, s) in ["YAZILIM", "SON AÇILIŞ", "ECU BAĞLANTISI (USB)", "GPS", "WiFi", "BAKIM"].enumerated() {
    if i > 0 { fill(C, rr(36, sisY(i) - 2, 340, 1, 0.5), 0x181C21) }
    ctext(s, 40, sisY(i) + 10, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  }
  ctext("uydu", 342, sisY(3) + 36, sf(12), hTXT2)
  panel(404, 116, 376, 288)
  ctext("KAYIT HAFIZASI", 420, 136, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  ctext("MB", 744, 164, sf(12), hTXT2)
  fill(C, rr(416, 184, 352, 1, 0.5), 0x181C21)
  ctext("DIŞ SENSÖR", 420, 198, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  ctext("°C", 744, 226, sf(12), hTXT2)
  fill(C, rr(416, 246, 352, 1, 0.5), 0x181C21)
  ctext("SENSÖR GİRİŞLERİ (VOLT)", 420, 260, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  for (k, s) in ["TEMP1", "TEMP2", "PRESS1", "PRESS2"].enumerated() { ctext(s, 420 + F(k) * 88, 284, sf(10.5, "Semibold"), hTXT3, kern: 1) }
  button(420, 344, 170, 44, "LED DENE", small: true)
  button(600, 344, 164, 44, "SES DENE", small: true)
}, "\(OUT)/32/17.png")
do {
  let p = 17
  let th = digH("tbl_white")
  func sy(_ i: Int) -> Int { Int(sisY(i)) + 20 }
  varIcon(p, "sis_yazilim", 0x5300, x: 40, y: sy(0), vmin: 0, vmax: 2, iconMin: sisYazilim0, iconMax: sisYazilim0 + 2)
  varIcon(p, "sis_reset", 0x5301, x: 40, y: sy(1), vmin: 0, vmax: 5, iconMin: sisReset0, iconMax: sisReset0 + 5)
  varIcon(p, "sis_ecu", 0x5302, x: 40, y: sy(2), vmin: 0, vmax: 5, iconMin: sisEcu0, iconMax: sisEcu0 + 5)
  varIcon(p, "sis_gps", 0x5303, x: 40, y: sy(3), vmin: 0, vmax: 3, iconMin: sisGps0, iconMax: sisGps0 + 3)
  artVar(p, "sis_uydu", 0x5304, x: 336, y: sy(3) + 16 - th / 2, set: "tbl_white", digits: 2, right: true)
  varIcon(p, "sis_wifi", 0x5305, x: 40, y: sy(4), vmin: 0, vmax: 2, iconMin: sisWifi0, iconMax: sisWifi0 + 2)
  varIcon(p, "sis_bakim", 0x530E, x: 40, y: sy(5), vmin: 0, vmax: 3, iconMin: bakimDurum0, iconMax: bakimDurum0 + 3)
  artVar(p, "sis_bakim_deger", 0x530F, x: 296, y: sy(5) + 16 - th / 2, set: "tbl_white", digits: 5, right: true)
  varIcon(p, "sis_bakim_birim", 0x5310, x: 302, y: sy(5), vmin: 0, vmax: 6, iconMin: bakimBirim0, iconMax: bakimBirim0 + 6)
  varIcon(p, "sis_bakim_tire", 0x5311, x: 296 - digW("tbl_white", "88888"), y: sy(5) + 16 - th / 2, vmin: 1, vmax: 1,
          iconMin: bakimTire5, iconMax: bakimTire5)
  varIcon(p, "sis_hafiza", 0x5306, x: 420, y: 148, vmin: 0, vmax: 2, iconMin: sisHafiza0, iconMax: sisHafiza0 + 2)
  artVar(p, "sis_hafiza_mb", 0x5307, x: 738, y: 164 - th / 2, set: "tbl_white", digits: 2, decimals: 1, right: true)
  varIcon(p, "sis_dis", 0x5308, x: 420, y: 210, vmin: 0, vmax: 2, iconMin: sisDis0, iconMax: sisDis0 + 2)
  artVar(p, "sis_dis_c", 0x5309, x: 738, y: 226 - th / 2, set: "tbl_white", digits: 2, decimals: 1, signed: true, right: true)
  for k in 0..<4 { artVar(p, "sis_giris\(k)", 0x530A + k, x: 420 + k * 88, y: 310 - th / 2, set: "tbl_white", digits: 1, decimals: 2) }
  chromeControls(p, tab: 5)
}

// Tus takimi 3 x 4 (YAKIT ALIMI 18, SAYI GIRISI 20); ESP32 DOLUM_TUS_* ile okur
func tusTakimi(_ tuslar: [String]) {
  for (k, s) in tuslar.enumerated() { button(404 + F(k % 3) * 128, 64 + F(k / 3) * 72, 120, 64, s, small: s.count > 1) }
}

// ===== SAYFA 18: YAKIT ALIMI (tam/kismi dolum, yakit kalibrasyonu; YAKIT'ta ortaya uzun basinca, ayarlar.ino + yakit_dolum.ino) =====
let dolumDurum0 = stateIcon("İLK TAM DOLUM: ÖLÇÜM BAŞLAR", hWARN, w: 328)
for (s, c) in [("KALİBRASYONA HAZIR", hOK), ("BU DEPODA ÖLÇÜM AZ (5 L ALTI)", hWARN), ("KATSAYI GÜNCELLENDİ", hOK), ("ÖLÇÜM BAŞLADI", hOK),
               ("ÖLÇÜM AZDI: YENİDEN BAŞLADI", hWARN), ("TUTARSIZ: KAYDEDİLMEDİ", hDANGER), ("KALİBRASYON SIFIRLANDI", hWARN),
               ("KISMİ DOLUM EKLENDİ", hOK), ("KISMİ SAYILMADI: ÖLÇÜM YOK", hWARN)] {
  _ = stateIcon(s, c, w: 328)
}
let dolumSecim = addIcon(imageH(8, 72, hCARD) { fill(C, rr(0, 0, 4, 72, 2), hBRAND) })          // secili alanin sol cizgisi
let dolumBirim0 = addIcon(imageH(48, 32, hCARD) { ctext("L", 0, 16, sf(18), hTXT2) })
_ = addIcon(imageH(48, 32, hCARD) { ctext("gal", 0, 16, sf(18), hTXT2) })
let dolumBirimK0 = addIcon(imageH(32, 32, hCARD) { ctext("L", 0, 16, sf(13), hTXT2) })
_ = addIcon(imageH(32, 32, hCARD) { ctext("gal", 0, 16, sf(13), hTXT2) })
defines["DOLUM_ALAN0_Y0"] = 64; defines["DOLUM_ALAN1_Y0"] = 168; defines["DOLUM_ALAN_H"] = 92; defines["DOLUM_ALAN_X1"] = 388
defines["DOLUM_TUS_X0"] = 404; defines["DOLUM_TUS_Y0"] = 64; defines["DOLUM_TUS_W"] = 120; defines["DOLUM_TUS_H"] = 64; defines["DOLUM_TUS_ARA"] = 8
defines["DOLUM_BTN_Y0"] = 356; defines["DOLUM_BTN_H"] = 48; defines["DOLUM_IPTAL_X1"] = 524; defines["DOLUM_KISMI_X0"] = 532; defines["DOLUM_KISMI_X1"] = 652
defines["DOLUM_KAYDET_X0"] = 660
defines["DOLUM_KATSAYI_Y0"] = 318; defines["DOLUM_KATSAYI_Y1"] = 358
defines["DOLUM_DEPO_Y0"] = 362; defines["DOLUM_DEPO_Y1"] = 400; defines["DOLUM_EKSI_X0"] = 276; defines["DOLUM_ARTI_X0"] = 332; defines["DOLUM_PM_W"] = 48
saveJPEG(imageH(W, H, hBG) {
  gBack(C, 22, 16, hTEXT)
  ctext("YAKIT ALIMI", 44, 27, sfd(22), hTEXT, kern: 1.8)
  ctext("Depo dolduysa TAM DOLUM, dolmadıysa KISMİ", 788, 27, sf(12), hTXT3, align: 2)
  hairline(C, TOP_SEP)
  panel(24, 64, 364, 92)
  ctext("POMPADAKİ MİKTAR", 44, 84, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  panel(24, 168, 364, 92)
  ctext("ÖDENEN TUTAR (İSTEĞE BAĞLI)", 44, 188, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  ctext("TL", 372, 228, sf(18), hTXT2, align: 2)
  panel(24, 272, 364, 132)
  fill(C, rr(36, 316, 340, 1, 0.5), 0x181C21)
  ctext("KATSAYI", 44, 337, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  ctext("tam dolum", 256, 337, sf(12), hTXT2)
  ctext("DEPO HACMİ", 44, 381, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  button(276, 362, 48, 38, "−", small: true)
  button(332, 362, 48, 38, "+", small: true)
  tusTakimi(["1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "SİL"])
  button(404, 356, 120, 48, "İPTAL", small: true)
  button(532, 356, 120, 48, "KISMİ", small: true)
  panel(660, 356, 120, 48)
  stroke(C, rr(660.5, 356.5, 119, 47, 13.5), hOK, 1.5)
  ctext("TAM DOLUM", 720, 380, sf(13, "Bold"), hOK, align: 1, kern: 1.2)
}, "\(OUT)/32/18.png")
do {
  let p = 18
  let ch = digH("card_white"), th = digH("tbl_white")
  varIcon(p, "dolum_secim0", 0x5320, x: 24, y: 74, vmin: 1, vmax: 1, iconMin: dolumSecim, iconMax: dolumSecim)
  varIcon(p, "dolum_secim1", 0x5321, x: 24, y: 178, vmin: 1, vmax: 1, iconMin: dolumSecim, iconMax: dolumSecim)
  artVar(p, "dolum_litre", 0x5322, x: 332, y: 122 - ch / 2, set: "card_white", digits: 3, decimals: 2, right: true, vpmode: 6)
  varIcon(p, "dolum_birim", 0x5324, x: 338, y: 106, vmin: 0, vmax: 1, iconMin: dolumBirim0, iconMax: dolumBirim0 + 1)
  artVar(p, "dolum_tutar", 0x5326, x: 344, y: 226 - ch / 2, set: "card_white", digits: 5, decimals: 2, right: true, vpmode: 6)
  varIcon(p, "dolum_durum", 0x5328, x: 40, y: 280, vmin: 0, vmax: 9, iconMin: dolumDurum0, iconMax: dolumDurum0 + 9)
  artVar(p, "dolum_katsayi", 0x5329, x: 210, y: 337 - th / 2, set: "tbl_white", digits: 1, decimals: 3, right: true)
  artVar(p, "dolum_adet", 0x532A, x: 250, y: 337 - th / 2, set: "tbl_white", digits: 3, right: true)
  artVar(p, "dolum_depo", 0x532B, x: 232, y: 381 - th / 2, set: "tbl_white", digits: 3, right: true)
  varIcon(p, "dolum_depo_birim", 0x532C, x: 236, y: 365, vmin: 0, vmax: 1, iconMin: dolumBirimK0, iconMax: dolumBirimK0 + 1)
}

// ===== SAYFA 19: AYARLAR > BAKIM (bakim hatirlatici; bakim.ino) =====
// Satirlar 48 yuksek, 56 aralikla: 0 ARAC KM (dokun: sayi girisi), 1 SONRAKI BAKIM KM (dokun), 2 SONRAKI BAKIM AYI (-/+),
// 3 KM ARALIGI (-/+), 4 AY ARALIGI (-/+), 5 durum ve ozet; altta BAKIM YAPILDI (basili tut)
let AY_ADI = ["OCAK", "ŞUBAT", "MART", "NİSAN", "MAYIS", "HAZİRAN", "TEMMUZ", "AĞUSTOS", "EYLÜL", "EKİM", "KASIM", "ARALIK"]
var ayAdi0 = -1
for s in AY_ADI {
  let id = addIcon(imageH(112, 32, hCARD) { ctext(s, 112, 16, sf(15, "Bold"), hTEXT, align: 2, kern: 0.8) })
  if ayAdi0 < 0 { ayAdi0 = id }
}
let bakKm0 = addIcon(imageH(40, 32, hCARD) { ctext("km", 0, 16, sf(13), hTXT2) })
_ = addIcon(imageH(40, 32, hCARD) { ctext("mi", 0, 16, sf(13), hTXT2) })
let bakDw6 = digW("tbl_white", "888888"), bakTh = digH("tbl_white")
let bakTire6 = addIcon(imageH(up8(bakDw6), bakTh, hCARD) { ctext("--", F(bakDw6), F(bakTh) / 2, sf(15, "Semibold"), hTXT3, align: 2) })
let bakAyTire = addIcon(imageH(184, 32, hCARD) { ctext("--", 92, 16, sf(15, "Semibold"), hTXT3, align: 1) })
let bakKapali = addIcon(imageH(176, 32, hCARD) { ctext("KAPALI", 88, 16, sf(13, "Bold"), hTXT3, align: 1, kern: 1.4) })
func bakY(_ i: Int) -> F { 64 + F(i) * 56 }
defines["BAKIM_SATIR_Y0"] = 64; defines["BAKIM_SATIR_ADIM"] = 56; defines["BAKIM_SATIR_H"] = 48
defines["BAKIM_EKSI_X0"] = 476; defines["BAKIM_ARTI_X0"] = 732; defines["BAKIM_PM_W"] = 48
defines["BAKIM_YAPILDI_Y0"] = 400; defines["BAKIM_YAPILDI_H"] = 48
saveJPEG(imageH(W, H, hBG) {
  settingsStatic(7)
  for (i, s) in ["ARAÇ KİLOMETRESİ", "SONRAKİ BAKIM", "SONRAKİ BAKIM AYI", "KM ARALIĞI", "AY ARALIĞI", ""].enumerated() {
    panel(228, bakY(i), 552, 48)
    if !s.isEmpty { ctext(s, 244, bakY(i) + 24, sf(13), hTXT2, kern: 1.4) }
  }
  for i in 0..<2 { ctext("›", 768, bakY(i) + 23, sf(22), hTXT3, align: 2) }
  for i in 2..<5 {
    button(476, bakY(i) + 4, 48, 40, "−", small: true)
    button(732, bakY(i) + 4, 48, 40, "+", small: true)
  }
  ctext("ay", 646, bakY(4) + 24, sf(13), hTXT2)
  panel(228, 400, 552, 48)
  stroke(C, rr(228.5, 400.5, 551, 47, 13.5), hOK, 1.5)
  ctext("BAKIM YAPILDI  ·  BASILI TUT", 504, 424, sf(13, "Bold"), hOK, align: 1, kern: 1.2)
}, "\(OUT)/32/19.png")
do {
  let p = 19
  func cy(_ i: Int) -> Int { Int(bakY(i)) + 24 }
  artVar(p, "bak_odo", 0x5340, x: 700, y: cy(0) - bakTh / 2, set: "tbl_white", digits: 6, right: true, vpmode: 6)
  varIcon(p, "bak_birim0", 0x5344, x: 706, y: cy(0) - 16, vmin: 0, vmax: 1, iconMin: bakKm0, iconMax: bakKm0 + 1)
  artVar(p, "bak_sonraki", 0x5342, x: 700, y: cy(1) - bakTh / 2, set: "tbl_white", digits: 6, right: true, vpmode: 6)
  varIcon(p, "bak_birim1", 0x5344, x: 706, y: cy(1) - 16, vmin: 0, vmax: 1, iconMin: bakKm0, iconMax: bakKm0 + 1)
  varIcon(p, "bak_sonraki_tire", 0x534F, x: 700 - bakDw6, y: cy(1) - bakTh / 2, vmin: 1, vmax: 1, iconMin: bakTire6, iconMax: bakTire6)
  varIcon(p, "bak_ay_adi", 0x5345, x: 532, y: cy(2) - 16, vmin: 0, vmax: 11, iconMin: ayAdi0, iconMax: ayAdi0 + 11)
  artVar(p, "bak_ay_yil", 0x5346, x: 652, y: cy(2) - bakTh / 2, set: "tbl_white", digits: 4)
  varIcon(p, "bak_ay_tire", 0x5350, x: 532, y: cy(2) - 16, vmin: 1, vmax: 1, iconMin: bakAyTire, iconMax: bakAyTire)
  artVar(p, "bak_ara_km", 0x5347, x: 660, y: cy(3) - bakTh / 2, set: "tbl_white", digits: 5, right: true)
  varIcon(p, "bak_birim3", 0x5344, x: 666, y: cy(3) - 16, vmin: 0, vmax: 1, iconMin: bakKm0, iconMax: bakKm0 + 1)
  varIcon(p, "bak_ara_km_kapali", 0x5349, x: 532, y: cy(3) - 16, vmin: 1, vmax: 1, iconMin: bakKapali, iconMax: bakKapali)
  artVar(p, "bak_ara_ay", 0x5348, x: 640, y: cy(4) - bakTh / 2, set: "tbl_white", digits: 2, right: true)
  varIcon(p, "bak_ara_ay_kapali", 0x534A, x: 532, y: cy(4) - 16, vmin: 1, vmax: 1, iconMin: bakKapali, iconMax: bakKapali)
  varIcon(p, "bak_durum", 0x534B, x: 244, y: cy(5) - 16, vmin: 0, vmax: 3, iconMin: bakimDurum0, iconMax: bakimDurum0 + 3)
  artVar(p, "bak_kalan", 0x534C, x: 640, y: cy(5) - bakTh / 2, set: "tbl_white", digits: 5, right: true)
  varIcon(p, "bak_kalan_birim", 0x534D, x: 646, y: cy(5) - 16, vmin: 0, vmax: 6, iconMin: bakimBirim0, iconMax: bakimBirim0 + 6)
  varIcon(p, "bak_kalan_tire", 0x534E, x: 640 - digW("tbl_white", "88888"), y: cy(5) - bakTh / 2, vmin: 1, vmax: 1,
          iconMin: bakimTire5, iconMax: bakimTire5)
}

// ===== SAYFA 20: SAYI GIRISI (BAKIM'dan: aracin km'si, sonraki bakim km'si; bakim.ino) =====
let SAYI_BASLIK = ["ARAÇ KİLOMETRESİ", "SONRAKİ BAKIM"]
let SAYI_IPUCU = ["Aracın göstergesindeki kilometreyi gir", "Bakım etiketindeki kilometreyi gir"]
var sayiBaslik0 = -1, sayiIpucu0 = -1
for s in SAYI_BASLIK {
  let id = addIcon(imageH(400, 40, hBG) { ctext(s, 0, 20, sfd(22), hTEXT, kern: 1.8) })
  if sayiBaslik0 < 0 { sayiBaslik0 = id }
}
for s in SAYI_IPUCU {
  let id = addIcon(imageH(352, 32, hBG) { ctext(s, 352, 16, sf(12), hTXT3, align: 2) })
  if sayiIpucu0 < 0 { sayiIpucu0 = id }
}
let sayiBirim0 = addIcon(imageH(48, 32, hCARD) { ctext("km", 0, 16, sf(18), hTXT2) })
_ = addIcon(imageH(48, 32, hCARD) { ctext("mi", 0, 16, sf(18), hTXT2) })
defines["SAYI_IPTAL_X1"] = 588; defines["SAYI_KAYDET_X0"] = 596
saveJPEG(imageH(W, H, hBG) {
  gBack(C, 22, 16, hTEXT)
  hairline(C, TOP_SEP)
  panel(24, 64, 364, 92)
  ctext("YENİ DEĞER", 44, 84, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  panel(24, 168, 364, 60)
  ctext("ŞU AN", 44, 198, sf(11.5, "Bold"), hTXT3, kern: 1.2)
  tusTakimi(["1", "2", "3", "4", "5", "6", "7", "8", "9", "C", "0", "SİL"])
  button(404, 356, 184, 48, "İPTAL", small: true)
  panel(596, 356, 184, 48)
  stroke(C, rr(596.5, 356.5, 183, 47, 13.5), hOK, 1.5)
  ctext("KAYDET", 688, 380, sf(15, "Bold"), hOK, align: 1, kern: 1.4)
}, "\(OUT)/32/20.png")
do {
  let p = 20
  let ch = digH("card_white")
  varIcon(p, "sayi_baslik", 0x5356, x: 44, y: 7, vmin: 0, vmax: 1, iconMin: sayiBaslik0, iconMax: sayiBaslik0 + 1)
  varIcon(p, "sayi_ipucu", 0x5356, x: 436, y: 11, vmin: 0, vmax: 1, iconMin: sayiIpucu0, iconMax: sayiIpucu0 + 1)
  artVar(p, "sayi_deger", 0x5352, x: 332, y: 122 - ch / 2, set: "card_white", digits: 6, right: true, vpmode: 6)
  varIcon(p, "sayi_birim", 0x5357, x: 338, y: 106, vmin: 0, vmax: 1, iconMin: sayiBirim0, iconMax: sayiBirim0 + 1)
  artVar(p, "sayi_simdi", 0x5354, x: 332, y: 198 - bakTh / 2, set: "tbl_white", digits: 6, right: true, vpmode: 6)
  varIcon(p, "sayi_simdi_birim", 0x5357, x: 338, y: 182, vmin: 0, vmax: 1, iconMin: bakKm0, iconMax: bakKm0 + 1)
}

// ===== SAYFA 21: BAKIM UYARISI (acilista, bakim yaklasinca ya da gelince birkac saniye; dokununca kapanir) =====
let uyariBaslik0 = addIcon(imageH(640, 48, hBG) { ctext("BAKIM YAKLAŞIYOR", 320, 24, sfd(30), hWARN, align: 1, kern: 2) })
_ = addIcon(imageH(640, 48, hBG) { ctext("BAKIM ZAMANI GELDİ", 320, 24, sfd(30), hDANGER, align: 1, kern: 2) })
var uyariBirim0 = -1
for s in BAKIM_BIRIM {
  let id = addIcon(imageH(160, 40, hBG) { ctext(s, 0, 20, s == "BU AY" ? sf(20, "Bold") : sf(20), hTXT2) })
  if uyariBirim0 < 0 { uyariBirim0 = id }
}
let uyariDw = digW("spd_white", "88888"), uyariSh = digH("spd_white")
let uyariTire = addIcon(imageH(up8(uyariDw), uyariSh, hBG) {})
saveJPEG(imageH(W, H, hBG) {
  C.saveGState(); C.translateBy(x: 352, y: 70); C.scaleBy(x: 4, y: 4); gWrench(C, 0, 0, hTXT2); C.restoreGState()
  ctext("Bakım yapılınca: AYARLAR > BAKIM > BAKIM YAPILDI", 400, 372, sf(14), hTXT2, align: 1)
  ctext("Kapatmak için dokun", 400, 412, sf(12), hTXT3, align: 1)
}, "\(OUT)/32/21.png")
do {
  let p = 21
  varIcon(p, "uyari_durum", 0x5358, x: 80, y: 196, vmin: 0, vmax: 1, iconMin: uyariBaslik0, iconMax: uyariBaslik0 + 1)
  artVar(p, "uyari_deger", 0x5359, x: 420, y: 290 - uyariSh / 2, set: "spd_white", digits: 5, right: true)
  varIcon(p, "uyari_birim", 0x535A, x: 432, y: 270, vmin: 0, vmax: 6, iconMin: uyariBirim0, iconMax: uyariBirim0 + 6)
  varIcon(p, "uyari_tire", 0x535B, x: 420 - uyariDw, y: 290 - uyariSh / 2, vmin: 1, vmax: 1, iconMin: uyariTire, iconMax: uyariTire)
}

// ---------------- kontroller.json ----------------

var out: [String: Any] = [:]
out["pages"] = pages.map { ["page": $0.key, "controls": $0.value] }
out["vp"] = vpMap
out["sp"] = spMap
out["digits"] = digitSets
out["icons"] = nextIcon
out["arc_n"] = ARC_N
out["iconbases"] = iconBases
out["defines"] = defines
out["tablolar"] = tablolar
out["acilis"] = acilis
let data = try! JSONSerialization.data(withJSONObject: out, options: [.prettyPrinted, .sortedKeys])
try! data.write(to: URL(fileURLWithPath: "\(OUT)/kontroller.json"))
print("ikon: \(nextIcon), sayfa: \(pages.keys.sorted()), kontrol: \(pages.keys.sorted().map { pages[$0]!.count })")
