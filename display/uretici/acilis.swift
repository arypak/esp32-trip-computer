// ESP32 Trip Computer - https://github.com/arypak/esp32-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// ESP32 Trip Computer: DWIN acilis animasyonu (sayfa 4); yazarin Ford Sierra Sapphire'i.
//
// Sapphire Cosworth (Radiant Red; tamponlar, kapi alti, spoiler siyah; krom egzoz; RPF1 jant)
// farlari acik soldan gelir, fren yapip durur (burun dalar, geri sallanir), yerinde lastik yakar:
// arka teker doner, duman yukselir, egzozdan alev patlar, stoplar yanar. Ustte SIERRA bagaj yazisi
// soldan saga belirir, sonra uzerinden isik gecer.
//
// Araba blueprint'in yan gorunumunden (631x414, araba x 7..627) olculup vektor olarak cizildi;
// koordinatlar blueprint pikseli. Ekranda 1 blueprint pikseli = S ekran pikseli.
//
// Ekran 20 ms'de bir tazeleniyor; surus 50 kare/sn, lastik yakma 25 kare/sn.
// Sahne bandi 800x288 iki ikona bolunur: sol 480 (23.ICL), sag 320 (36.ICL). Lastik yakarken
// sadece sol yari degisir; ayni kareler tek ikon olarak saklanir.
//
// Kullanim: acilis <cikis_klasoru> [--deneme]
//   <cikis>/23/<n>.png, <cikis>/36/<n>.png   sahne yarilari (23.ICL, 36.ICL)
//   <cikis>/rozet/<n>.png                    SIERRA yazisi kareleri (arayuz.swift 40.ICL'ye ekler)
//   <cikis>/acilis.json                      10 ms adimli zaman cizelgesi
//   --deneme: sadece <cikis>/deneme/ altina birkac tam kare

import Foundation
import CoreGraphics
import ImageIO

typealias F = CGFloat
let ARGS = CommandLine.arguments
let OUT = ARGS.count > 1 ? ARGS[1] : "."
let DENEME = ARGS.contains("--deneme")
let SRGB = CGColorSpace(name: CGColorSpace.sRGB)!
let GRAY = CGColorSpaceCreateDeviceGray()

// ================================================================ temel cizim

func col(_ h: UInt32, _ a: F = 1) -> CGColor {
  let r = F((h >> 16) & 255) / 255, g = F((h >> 8) & 255) / 255, b = F(h & 255) / 255
  return CGColor(colorSpace: SRGB, components: [r, g, b, a])!
}
func mixc(_ a: UInt32, _ b: UInt32, _ t: F) -> UInt32 {
  var o: UInt32 = 0
  for sh: UInt32 in [16, 8, 0] {
    let x = F((a >> sh) & 255), y = F((b >> sh) & 255)
    let v = max(0, min(255, (x + (y - x) * t).rounded()))
    o |= UInt32(v) << sh
  }
  return o
}
func grad(_ s: [(F, UInt32, F)]) -> CGGradient {
  var locs: [F] = s.map { $0.0 }
  let cols = s.map { col($0.1, $0.2) } as CFArray
  return CGGradient(colorsSpace: SRGB, colors: cols, locations: &locs)!
}
func smooth(_ e0: F, _ e1: F, _ x: F) -> F {
  let t = max(0, min(1, (x - e0) / (e1 - e0)))
  return t * t * (3 - 2 * t)
}
func newCtx(_ w: Int, _ h: Int, gray: Bool = false) -> CGContext {
  let c: CGContext
  if gray {
    c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w, space: GRAY,
                  bitmapInfo: CGImageAlphaInfo.none.rawValue)!
  } else {
    c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: SRGB,
                  bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  }
  c.translateBy(x: 0, y: F(h)); c.scaleBy(x: 1, y: -1)   // y asagi
  c.interpolationQuality = .high
  return c
}
// y-asagi baglamda resmi dik ciz
func drawImage(_ c: CGContext, _ img: CGImage, _ r: CGRect) {
  c.saveGState(); c.translateBy(x: r.minX, y: r.maxY); c.scaleBy(x: 1, y: -1)
  c.draw(img, in: CGRect(x: 0, y: 0, width: r.width, height: r.height)); c.restoreGState()
}
// gri maske ile kirp (y-asagi baglamda)
func clipMask(_ c: CGContext, _ m: CGImage, _ r: CGRect) {
  c.translateBy(x: r.minX, y: r.maxY); c.scaleBy(x: 1, y: -1)
  c.clip(to: CGRect(x: 0, y: 0, width: r.width, height: r.height), mask: m)
  c.scaleBy(x: 1, y: -1); c.translateBy(x: -r.minX, y: -r.maxY)
}
func savePNG(_ img: CGImage, _ path: String) {
  let d = CGImageDestinationCreateWithURL(URL(fileURLWithPath: path) as CFURL, "public.png" as CFString, 1, nil)!
  CGImageDestinationAddImage(d, img, nil)
  precondition(CGImageDestinationFinalize(d), "PNG yazilamadi: \(path)")
}
func mkdir(_ p: String) { try! FileManager.default.createDirectory(atPath: p, withIntermediateDirectories: true) }

struct P { var x: F; var y: F; var c: Bool }
func p(_ x: F, _ y: F, _ c: Bool = false) -> P { P(x: x, y: y, c: c) }

// Noktalardan gecen yumusak egri. c=true noktalar kose. Teget boyu komsu aralik kadar: tasma yapmaz.
func spline(_ pts: [P], closed: Bool = true) -> CGPath {
  let n = pts.count
  func at(_ i: Int) -> P { closed ? pts[((i % n) + n) % n] : pts[max(0, min(n - 1, i))] }
  func corner(_ i: Int) -> Bool { (!closed && (i <= 0 || i >= n - 1)) || at(i).c }
  func dir(_ i: Int) -> (F, F) {
    let a = at(i - 1), b = at(i + 1)
    let dx = b.x - a.x, dy = b.y - a.y
    let l = max(1e-6, (dx * dx + dy * dy).squareRoot())
    return (dx / l, dy / l)
  }
  let path = CGMutablePath()
  path.move(to: CGPoint(x: at(0).x, y: at(0).y))
  for i in 0..<(closed ? n : n - 1) {
    let a = at(i), b = at(i + 1)
    let dx = b.x - a.x, dy = b.y - a.y
    let len = (dx * dx + dy * dy).squareRoot()
    var c1 = CGPoint(x: a.x + dx / 3, y: a.y + dy / 3)
    var c2 = CGPoint(x: b.x - dx / 3, y: b.y - dy / 3)
    if !corner(i) { let d = dir(i); c1 = CGPoint(x: a.x + d.0 * len / 3, y: a.y + d.1 * len / 3) }
    if !corner(i + 1) { let d = dir(i + 1); c2 = CGPoint(x: b.x - d.0 * len / 3, y: b.y - d.1 * len / 3) }
    path.addCurve(to: CGPoint(x: b.x, y: b.y), control1: c1, control2: c2)
  }
  if closed { path.closeSubpath() }
  return path
}
func circ(_ x: F, _ y: F, _ r: F) -> CGPath { CGPath(ellipseIn: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r), transform: nil) }
func ell(_ x: F, _ y: F, _ rx: F, _ ry: F) -> CGPath { CGPath(ellipseIn: CGRect(x: x - rx, y: y - ry, width: 2 * rx, height: 2 * ry), transform: nil) }
func rr(_ x0: F, _ y0: F, _ x1: F, _ y1: F, _ r: F) -> CGPath {
  let w = x1 - x0, h = y1 - y0, rad = min(r, w / 2 - 0.01, h / 2 - 0.01)
  return CGPath(roundedRect: CGRect(x: x0, y: y0, width: w, height: h), cornerWidth: rad, cornerHeight: rad, transform: nil)
}
func box(_ x0: F, _ y0: F, _ x1: F, _ y1: F) -> CGPath { CGPath(rect: CGRect(x: x0, y: y0, width: x1 - x0, height: y1 - y0), transform: nil) }
func poly(_ q: [(F, F)], closed: Bool = true) -> CGPath {
  let m = CGMutablePath(); m.addLines(between: q.map { CGPoint(x: $0.0, y: $0.1) }); if closed { m.closeSubpath() }; return m
}
func fill(_ c: CGContext, _ path: CGPath, _ h: UInt32, _ a: F = 1) { c.addPath(path); c.setFillColor(col(h, a)); c.fillPath() }
func line(_ c: CGContext, _ path: CGPath, _ h: UInt32, _ w: F, _ a: F = 1) {
  c.addPath(path); c.setStrokeColor(col(h, a)); c.setLineWidth(w); c.setLineCap(.round); c.setLineJoin(.round); c.strokePath()
}
func linGrad(_ c: CGContext, _ path: CGPath, _ g: CGGradient, _ p0: CGPoint, _ p1: CGPoint) {
  c.saveGState(); c.addPath(path); c.clip()
  c.drawLinearGradient(g, start: p0, end: p1, options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
  c.restoreGState()
}
func vGrad(_ c: CGContext, _ path: CGPath, _ g: CGGradient, _ y0: F, _ y1: F) {
  linGrad(c, path, g, CGPoint(x: 0, y: y0), CGPoint(x: 0, y: y1))
}
// Toplamali (plusLighter) yumusak isik
func glow(_ c: CGContext, _ x: F, _ y: F, _ r: F, _ h: UInt32, _ a: F, sx: F = 1, sy: F = 1) {
  guard a > 0.002, r > 0.5 else { return }
  c.saveGState(); c.setBlendMode(.plusLighter)
  c.translateBy(x: x, y: y); c.scaleBy(x: sx, y: sy)
  let g = grad([(0, h, a), (0.25, h, a * 0.55), (0.55, h, a * 0.18), (1, h, 0)])
  c.drawRadialGradient(g, startCenter: .zero, startRadius: 0, endCenter: .zero, endRadius: r, options: [])
  c.restoreGState()
}
// Normal karisimli yumusak golge
func shade(_ c: CGContext, _ x: F, _ y: F, _ rx: F, _ ry: F, _ a: F) {
  c.saveGState(); c.translateBy(x: x, y: y); c.scaleBy(x: 1, y: ry / rx)
  let g = grad([(0, 0x000000, a), (0.6, 0x000000, a * 0.6), (1, 0x000000, 0)])
  c.drawRadialGradient(g, startCenter: .zero, startRadius: 0, endCenter: .zero, endRadius: rx, options: [])
  c.restoreGState()
}

struct Rng {
  var s: UInt64
  init(_ seed: UInt64) { s = seed &* 0x9E3779B97F4A7C15 | 1 }
  mutating func next() -> F { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return F(s % 1_000_003) / 1_000_003 }
  mutating func r(_ a: F, _ b: F) -> F { a + (b - a) * next() }
}

// ================================================================ araba (blueprint koordinati)

let WR: F = 146.7, WF: F = 513.0, WY: F = 150.0, TR: F = 43.4
let GB: F = WY + TR                      // lastik alti (zemin)

func archPts(_ cx: F, extra: F = 0, from: Int = -100, to: Int = 100) -> [P] {
  stride(from: from, through: to, by: 10).map { d in
    let t = F(d) * .pi / 180, rad = 47 + 4 * pow(F(d) / 100, 2) + extra
    return p(cx + sin(t) * rad, WY - cos(t) * rad)
  }
}

let BODY: CGPath = spline(
  [p(11, 126.6, true), p(8.8, 129.6), p(8.4, 140), p(8.6, 150), p(10.4, 155.4), p(15.6, 158.6), p(25.5, 161), p(35.4, 163.2, true),
   p(36.4, 169.8, true), p(66, 170.6), p(96.2, 170.6, true)]
  + archPts(WR) +
  [p(197.8, 168.6, true), p(330, 168.2), p(462.4, 168.2, true)]
  + archPts(WF) +
  [p(563.6, 169.5, true), p(611, 169.5, true), p(611.4, 157.2, true), p(616.6, 152.6), p(623.4, 149.8), p(626.6, 145),
   p(627.1, 136), p(626.5, 128.6), p(623.6, 125.3), p(619, 124.2, true),
   p(615.6, 121), p(614.6, 114.5), p(612.8, 108), p(609.2, 102.6), p(603.6, 98.2), p(595, 93.6), p(583, 89.2), p(568, 84.8),
   p(550, 80), p(532, 76), p(512, 72), p(492, 68.7), p(472, 66), p(458, 64), p(452, 63, true),
   p(440, 58.2), p(425, 50.4), p(410, 41), p(395, 30.7), p(380, 20.6), p(370, 14.6), p(362, 10.8),
   p(350, 8.2), p(330, 6.4), p(300, 5.4), p(260, 5.4), p(230, 6), p(205, 7.1), p(188, 8.6), p(177, 10.6), p(170, 13),
   p(164.5, 15.8), p(155, 21.4), p(145, 28.2), p(135, 35.1), p(125, 42.1), p(115, 49.4), p(107, 55.6), p(101.5, 60.6, true),
   p(95, 62.2), p(80, 63), p(62, 64), p(46, 65.2), p(32, 66.2), p(24.5, 67), p(20, 68.6), p(17.4, 71.6), p(16.4, 76),
   p(16.1, 85), p(16.1, 100), p(16.4, 112), p(17, 120), p(17.2, 124.4, true), p(15, 126.1)])

func well(_ cx: F) -> CGPath { spline([p(cx - 50.6, 171.5, true)] + archPts(cx, extra: -0.5) + [p(cx + 50.6, 171.5, true)]) }
let WELL_R = well(WR), WELL_F = well(WF)

let SPOILER = spline([p(17, 50.8, true), p(28, 52.4), p(40, 54.4, true), p(42.6, 58), p(45.4, 65.6, true), p(29.6, 66.4, true),
                      p(26.6, 62.4), p(21.6, 56.6), p(17.6, 52.8, true)])
let SPOILER_TOP = spline([p(17.4, 51.2), p(28, 52.8), p(39.6, 54.8)], closed: false)

let G_REAR = spline([p(101.5, 60.6, true), p(107, 55.6), p(115, 49.4), p(125, 42.1), p(135, 35.1), p(145, 28.2), p(155, 21.4),
                     p(164.5, 15.8), p(170, 13, true), p(174.4, 15.4, true), p(171.6, 21.6), p(160, 30.2), p(140, 44.6),
                     p(121, 58.4), p(112, 65.4, true), p(105, 64, true)])
let G_QUARTER = spline([p(173.4, 70.6, true), p(188.4, 47.8, true), p(188.6, 70.6, true)])
let G_RDOOR = spline([p(191, 70.6, true), p(191, 43.6, true), p(204.5, 26.4), p(210.5, 22.2), p(216, 21.2, true), p(275, 21.2),
                      p(278.2, 24.2, true), p(278.2, 70.6, true)])
let G_FDOOR = spline([p(296.6, 70.6, true), p(296.6, 24.6), p(299.4, 21.2, true), p(336, 21.2), p(346, 23.6), p(357, 30.6),
                      p(368, 39.4), p(379.4, 48.8), p(388.4, 56.2, true), p(388.4, 70.6, true)])
let A_PILLAR = spline([p(362, 10.8, true), p(370, 14.6), p(380, 20.6), p(395, 30.7), p(410, 41), p(425, 50.4), p(440, 58.2),
                       p(452, 63, true), p(446.4, 63.4, true), p(436, 61), p(424, 54.8), p(409, 45.2), p(394, 35), p(381, 26),
                       p(371, 19.6), p(364.4, 16), p(359.6, 13.6, true)])
let A_EDGE = spline([p(363, 11.6), p(380, 21.4), p(410, 41.8), p(440, 59), p(450.6, 63.4)], closed: false)
let SAIL = poly([(383.2, 51.6), (394.2, 59), (394.2, 72.8), (388.4, 72.8), (388.4, 56.2)])
let MIRROR = rr(390.4, 56.4, 418, 73, 4.6)
let BPILLAR = rr(278.2, 19.6, 296.6, 73.2, 0.8)
let BELT = box(170.4, 70.6, 394.2, 73.6)
let DRIP = spline([p(172.6, 14.2), p(180, 12.4), p(200, 11.1), p(240, 10.5), p(300, 10.5), p(335, 11.3), p(352, 13.2), p(362.6, 16.8)], closed: false)

let ROOF_HL = spline([p(173, 15.6), p(180, 13.4), p(205, 9.8), p(260, 8.2), p(300, 8.2), p(330, 9.2), p(350, 11), p(360, 13.4)], closed: false)
let TRUNK_HL = spline([p(24, 69.4), p(32, 68.4), p(46, 67.4), p(62, 66.2), p(80, 65.2), p(97, 64.5)], closed: false)
let HOOD_HL = spline([p(456, 65.8), p(472, 68.2), p(492, 70.9), p(512, 74.2), p(532, 78.2), p(550, 82.2), p(568, 87),
                      p(583, 91.4), p(595, 95.9), p(603, 100.4)], closed: false)
let CHAR_HI = poly([(34, 89.6), (582, 89.6)], closed: false)
let CHAR_LO = poly([(34, 91.0), (582, 91.0)], closed: false)
let LIP_R_HI = spline(archPts(WR, extra: 3.0, from: -90, to: 90), closed: false)
let LIP_R_SH = spline(archPts(WR, extra: 0.9, from: -90, to: 90), closed: false)
let LIP_F_HI = spline(archPts(WF, extra: 3.0, from: -90, to: 90), closed: false)
let LIP_F_SH = spline(archPts(WF, extra: 0.9, from: -90, to: 90), closed: false)

let SEAM_RD = spline([p(163.4, 73.6), p(161.7, 80), p(161.5, 92), p(162.6, 103), p(165.6, 111.2), p(171, 117.4), p(178.6, 122),
                      p(185.4, 127.4)], closed: false)
let SEAM_B = poly([(287.4, 73.6), (287.4, 127.8)], closed: false)
let SEAM_F = spline([p(433.2, 64.4), p(434, 80), p(433.6, 100), p(432.9, 118), p(432.6, 127.8)], closed: false)
let SEAM_B2 = poly([(287.4, 132), (287.4, 151)], closed: false)
let SEAM_F2 = poly([(432.6, 132), (432.4, 151)], closed: false)
let FUEL = circ(89.3, 106, 10.6)
let HANDLE_R = rr(180, 80.4, 199.4, 87.6, 2.4), HANDLE_F = rr(303, 80.4, 323, 87.6, 2.4)
let HEADLIGHT = spline([p(584.2, 101.6), p(590, 99.9), p(601, 99.7), p(607.6, 102), p(611.4, 106.6), p(612.9, 112.6),
                        p(612.5, 118.6, true), p(610, 121.1, true), p(586.2, 121.2, true), p(583.4, 119, true), p(583, 104.2)])
let TAIL = rr(15.4, 93.2, 33.2, 115.4, 2.6)
let EXHAUST = rr(4.6, 158.2, 26, 166.8, 3.2)
let HEAD_C = CGPoint(x: 598, y: 111), TAIL_C = CGPoint(x: 22, y: 104), PIPE_C = CGPoint(x: 5.0, y: 162.5)

let PAINT = grad([(0.00, 0xD33A41, 1), (0.07, 0xB81A21, 1), (0.34, 0xC0232A, 1), (0.405, 0xAE141C, 1), (0.425, 0xE4585E, 1),
                  (0.455, 0xC21D25, 1), (0.51, 0xB2141C, 1), (0.52, 0x99101A, 1), (0.62, 0xA3121A, 1), (0.73, 0x850D13, 1),
                  (1.00, 0x58070C, 1)])
let GLASS = grad([(0, 0x3C4752, 1), (0.45, 0x1A2128, 1), (1, 0x0B0F13, 1)])
let TRIM = grad([(0, 0x2A2C30, 1), (0.25, 0x17181B, 1), (1, 0x0C0C0D, 1)])

struct Lights { var head: F; var tail: F }

// Siyah tampon ve kapi alti: govde icine kirpilmis bolge
func trimZone(_ c: CGContext, _ x0: F, _ y0: F, _ x1: F, groove: F?) {
  vGrad(c, box(x0, y0, x1, 180), TRIM, y0, 172)
  line(c, poly([(x0, y0 + 0.45), (x1, y0 + 0.45)], closed: false), 0x6A6E75, 0.8, 0.9)
  if let g = groove {
    line(c, poly([(x0, g), (x1, g)], closed: false), 0x050505, 0.9)
    line(c, poly([(x0, g + 0.9), (x1, g + 0.9)], closed: false), 0x3C3F44, 0.6, 0.8)
  }
}

// Camurluk ici ve egzoz: tekerlerden once
func drawCarUnder(_ c: CGContext) {
  fill(c, WELL_R, 0x0A0A0B); fill(c, WELL_F, 0x0A0A0B)
  vGrad(c, EXHAUST, grad([(0, 0xFAFAFA, 1), (0.32, 0xC2C2C2, 1), (0.55, 0x5A5A5A, 1), (0.8, 0x9C9C9C, 1), (1, 0xDADADA, 1)]), 158.2, 166.8)
  fill(c, ell(6.4, 162.5, 1.8, 3.2), 0x0A0A0A)
  line(c, ell(6.4, 162.5, 2.3, 3.8), 0xF4F4F4, 0.55, 0.85)
}

func drawCarBody(_ c: CGContext, _ L: Lights) {
  vGrad(c, BODY, PAINT, 0, 176)
  c.saveGState(); c.addPath(BODY); c.clip()
  line(c, ROOF_HL, 0xFF9CA1, 2.2, 0.30)
  line(c, TRUNK_HL, 0xFF9CA1, 2.0, 0.24)
  line(c, HOOD_HL, 0xFF9CA1, 2.4, 0.30)
  line(c, CHAR_HI, 0xEE6A70, 0.9, 0.55)
  line(c, CHAR_LO, 0x4A0509, 0.9, 0.40)
  for (hi, sh) in [(LIP_R_HI, LIP_R_SH), (LIP_F_HI, LIP_F_SH)] {
    line(c, hi, 0xF27A80, 1.7, 0.38)
    line(c, sh, 0x330306, 1.2, 0.75)
  }
  for s in [SEAM_RD, SEAM_B, SEAM_F] {
    line(c, s, 0x360306, 0.85, 0.95)
    c.saveGState(); c.translateBy(x: 0.9, y: 0); line(c, s, 0xF2858A, 0.5, 0.30); c.restoreGState()
  }
  line(c, FUEL, 0x420509, 0.8, 0.9)
  c.saveGState(); c.translateBy(x: 0.5, y: 0.7); line(c, FUEL, 0xF07C82, 0.5, 0.30); c.restoreGState()
  trimZone(c, 0, 126.8, 108, groove: 141)
  trimZone(c, 561, 123.8, 640, groove: 143.6)
  trimZone(c, 186, 127.8, 472, groove: nil)
  fill(c, box(186, 128.3, 472, 131.6), 0x2A2C31, 0.9)                     // yan bant
  line(c, poly([(186, 128.4), (472, 128.4)], closed: false), 0x7A7E85, 0.7, 0.9)
  line(c, poly([(198, 151.2), (464, 151.2)], closed: false), 0x3A3D42, 0.8, 0.9)   // marspiyel ustu
  for s in [SEAM_B2, SEAM_F2] { line(c, s, 0x2E3034, 0.8) }
  c.restoreGState()
  // siyah bolgelerin dis kenarinda kirmizi kenar yumusatmasi kalmasin
  c.saveGState()
  c.addRect(CGRect(x: -5, y: 128.4, width: 115, height: 60)); c.addRect(CGRect(x: 563, y: 125.4, width: 80, height: 60))
  c.addRect(CGRect(x: 186, y: 129.4, width: 286, height: 60)); c.clip()
  line(c, BODY, 0x0C0C0D, 1.1)
  c.restoreGState()

  // spoiler
  vGrad(c, SPOILER, grad([(0, 0x34363B, 1), (0.4, 0x1A1B1E, 1), (1, 0x0D0D0E, 1)]), 51, 66)
  line(c, SPOILER_TOP, 0x777B82, 0.8, 0.9)

  // camlar
  linGrad(c, G_REAR, grad([(0, 0x4A5663, 1), (0.5, 0x1E262E, 1), (1, 0x0C1014, 1)]), CGPoint(x: 128, y: 37), CGPoint(x: 134, y: 45.5))
  for (g, y0, y1) in [(G_QUARTER, F(46), F(71)), (G_RDOOR, F(20), F(71)), (G_FDOOR, F(20), F(71))] {
    vGrad(c, g, GLASS, y0, y1)
    c.saveGState(); c.addPath(g); c.clip()
    fill(c, poly([(200, 71), (236, 20), (250, 20), (214, 71)]), 0xFFFFFF, 0.06)   // yansima seritleri
    fill(c, poly([(306, 71), (342, 20), (350, 20), (314, 71)]), 0xFFFFFF, 0.05)
    c.restoreGState()
    line(c, g, 0x08090A, 1.3)
  }
  fill(c, A_PILLAR, 0x111418)
  line(c, A_EDGE, 0x56616C, 0.7, 0.8)
  vGrad(c, BPILLAR, grad([(0, 0x1C1E21, 1), (1, 0x0E0F10, 1)]), 19.6, 73.2)
  line(c, poly([(279.6, 21), (279.6, 72)], closed: false), 0x3A3D42, 0.6, 0.8)
  fill(c, BELT, 0x0F1011)
  line(c, poly([(170.6, 71.0), (394, 71.0)], closed: false), 0x53575D, 0.6, 0.85)
  line(c, DRIP, 0x2A0306, 1.0, 0.9)
  c.saveGState(); c.translateBy(x: 0, y: 0.9); line(c, DRIP, 0xF07A80, 0.55, 0.30); c.restoreGState()
  fill(c, SAIL, 0x0F1011)

  // ayna, kollar, sinyaller
  vGrad(c, MIRROR, grad([(0, 0xE4464D, 1), (0.35, 0xB8161E, 1), (1, 0x5E070C, 1)]), 56.4, 73)
  line(c, MIRROR, 0x2E0306, 0.7)
  for h in [HANDLE_R, HANDLE_F] {
    fill(c, h, 0x101113)
    line(c, poly([(h.boundingBox.minX + 2, h.boundingBox.minY + 0.5), (h.boundingBox.maxX - 2, h.boundingBox.minY + 0.5)], closed: false), 0x5A5E64, 0.6)
  }
  fill(c, circ(302.4, 96.6, 1.4), 0x1C1D1F)
  fill(c, rr(444.8, 113.2, 448.8, 117.6, 0.8), 0xE8A030)
  fill(c, rr(617.4, 131.6, 622.6, 145.4, 1.2), 0xE9A23B)
  line(c, rr(617.4, 131.6, 622.6, 145.4, 1.2), 0x3A2A10, 0.5)

  // far
  vGrad(c, HEADLIGHT, grad([(0, 0xEDF1F5, 1), (0.5, 0xA9AFB7, 1), (1, 0x6A717A, 1)]), 99.6, 121.2)
  fill(c, ell(597.5, 111, 8.6, 7.2), 0x858C95)
  fill(c, ell(597.5, 111, 5.4, 4.6), 0xD5DAE0)
  if L.head > 0 {
    fill(c, HEADLIGHT, 0xFFF4D8, 0.72 * L.head)
    fill(c, ell(597.5, 111, 6.4, 5.4), 0xFFFFFF, L.head)
  }
  line(c, HEADLIGHT, 0x24272B, 0.8)

  // stop
  let tb = mixc(0x5A060B, 0xFF2C2C, L.tail)
  vGrad(c, TAIL, grad([(0, mixc(tb, 0xFFFFFF, 0.18), 1), (0.5, tb, 1), (1, mixc(tb, 0x000000, 0.35), 1)]), 93.2, 115.4)
  for y: F in [99, 104.5, 110] { line(c, poly([(16.6, y), (32.2, y)], closed: false), 0x000000, 0.6, 0.22) }
  line(c, TAIL, 0x1A0204, 0.8)
}

// ================================================================ RPF1 jant (ekran koordinati)

// RPF1: 6 cift kol; bir ciftin kollari neredeyse paralel, ciftler arasi genis bosluk
func drawSpokes(_ c: CGContext, _ cx: F, _ cy: F, _ rr0: F, _ ang: F, alpha: F) {
  for k in 0..<6 {
    let phi = ang + F(k) * .pi / 3
    let ca = cos(phi), sa = sin(phi)
    let lit = 0.5 + 0.5 * cos(phi + .pi / 2 + 0.6)          // ustten gelen isik
    for s: F in [-1, 1] {
      let ri = rr0 * 0.27, ro = rr0 * 0.935
      let di = s * rr0 * 0.078, dO = s * rr0 * 0.108, wi = rr0 * 0.088, wo = rr0 * 0.074
      func q(_ r: F, _ d: F) -> (F, F) { (cx + ca * r - sa * d, cy + sa * r + ca * d) }
      let spoke = poly([q(ri, di - wi / 2), q(ro, dO - wo / 2), q(ro, dO + wo / 2), q(ri, di + wi / 2)])
      fill(c, spoke, mixc(0x9A9EA4, 0xE2E5E9, lit), alpha)
      line(c, poly([q(ri, di + s * wi / 2), q(ro, dO + s * wo / 2)], closed: false), 0x5E6268, 0.45, 0.9 * alpha)
    }
  }
}

func drawWheel(_ c: CGContext, _ cx: F, _ cy: F, _ R: F, _ ang: F, spin: Bool) {
  fill(c, circ(cx, cy, R), 0x0F0F0F)
  c.saveGState(); c.addPath(circ(cx, cy, R)); c.clip()
  c.drawRadialGradient(grad([(0.70, 0x191919, 1), (0.84, 0x242424, 1), (0.95, 0x141414, 1), (1, 0x070707, 1)]),
                       startCenter: CGPoint(x: cx, y: cy), startRadius: 0, endCenter: CGPoint(x: cx, y: cy), endRadius: R, options: [])
  c.restoreGState()
  // yanakta ust isik
  c.saveGState(); c.addPath(circ(cx, cy, R * 0.97)); c.addPath(circ(cx, cy, R * 0.79)); c.clip(using: .evenOdd)
  c.drawLinearGradient(grad([(0, 0xFFFFFF, 0.10), (0.5, 0xFFFFFF, 0.0)]), start: CGPoint(x: cx, y: cy - R), end: CGPoint(x: cx, y: cy + R), options: [])
  c.restoreGState()

  let rr0 = R * 0.75
  fill(c, circ(cx, cy, rr0), 0xE6E9EC)                         // dudak
  fill(c, circ(cx, cy, rr0 * 0.955), 0x8D9197)
  fill(c, circ(cx, cy, rr0 * 0.93), 0x1C1E21)                  // namlu
  fill(c, circ(cx, cy, rr0 * 0.80), 0x323438)                  // fren diski
  fill(c, circ(cx, cy, rr0 * 0.46), 0x222326)
  if spin {
    // hizla donen jant: kollar gri bir diske karisir, ustunde soluk kol hayaletleri
    c.saveGState(); c.addPath(circ(cx, cy, rr0 * 0.925)); c.addPath(circ(cx, cy, rr0 * 0.25)); c.clip(using: .evenOdd)
    c.drawRadialGradient(grad([(0.25, 0x6E7177, 1), (0.6, 0x5A5D62, 1), (0.92, 0x45484D, 1)]),
                         startCenter: CGPoint(x: cx, y: cy), startRadius: 0, endCenter: CGPoint(x: cx, y: cy), endRadius: rr0, options: [])
    for g in 0..<3 { drawSpokes(c, cx, cy, rr0, ang + F(g) * 0.16, alpha: 0.16) }
    for k in 0..<3 {
      let a0 = ang + F(k) * 2.1
      let arc = CGMutablePath(); arc.addArc(center: CGPoint(x: cx, y: cy), radius: rr0 * (0.45 + 0.17 * F(k)), startAngle: a0, endAngle: a0 + 1.4, clockwise: false)
      line(c, arc, 0xD8DBE0, rr0 * 0.05, 0.22)
    }
    c.restoreGState()
    fill(c, circ(cx, cy, rr0 * 0.30), 0xA9ACB1)
    line(c, circ(cx, cy, rr0 * 0.175), 0x55585D, rr0 * 0.07, 0.8)
  } else {
    drawSpokes(c, cx, cy, rr0, ang, alpha: 1)
    fill(c, circ(cx, cy, rr0 * 0.30), 0xCBCED3)
    line(c, circ(cx, cy, rr0 * 0.30), 0x777B81, 0.5)
    for k in 0..<4 {
      let a = ang + .pi / 4 + F(k) * .pi / 2
      let lx = cx + cos(a) * rr0 * 0.175, ly = cy + sin(a) * rr0 * 0.175
      fill(c, circ(lx, ly, rr0 * 0.055), 0x3A3C40)
      fill(c, circ(lx - 0.3, ly - 0.3, rr0 * 0.022), 0x9A9DA2)
    }
  }
  fill(c, circ(cx, cy, rr0 * 0.085), 0x111214)
  line(c, circ(cx, cy, rr0), 0xFFFFFF, 0.5, 0.35)
}

// ================================================================ sahne

let BW = 800, BH = 288, SPLIT = 480
let S: F = 1.032                         // blueprint -> ekran
let GY: F = 248                          // zemin (bant koordinati); bant ekranda y = 104
let TRS = TR * S                         // ekranda lastik yaricapi
let FRONT0: F = -40, FRONT1: F = 752     // on tamponun ekran x'i: baslangic ve durus

struct CarState { var front: F; var pitch: F; var wheel: F; var spin: Bool; var lights: Lights }

func carX(_ front: F) -> F { front - 627 * S }
func carT(_ st: CarState) -> CGAffineTransform {
  CGAffineTransform(translationX: carX(st.front), y: GY - GB * S).scaledBy(x: S, y: S)
    .translatedBy(x: 330, y: 150).rotated(by: st.pitch).translatedBy(x: -330, y: -150)
}

let BG_IMG: CGImage = {
  let c = newCtx(BW, BH)
  c.setFillColor(col(0x000000)); c.fill(CGRect(x: 0, y: 0, width: BW, height: BH))
  c.saveGState(); c.translateBy(x: 436, y: GY + 3); c.scaleBy(x: 1, y: 0.088)
  c.drawRadialGradient(grad([(0, 0x343434, 1), (0.5, 0x1A1A1A, 1), (0.8, 0x080808, 1), (1, 0x000000, 1)]),
                       startCenter: .zero, startRadius: 0, endCenter: .zero, endRadius: 430, options: [])
  c.restoreGState()
  return c.makeImage()!
}()

// ---------------- duman

struct Puff { var x, y, vx, vy, r, gr, age, life, a, shade, seed: F; var far: Bool }

let PUFF_G: [CGGradient] = (0..<8).map { i in
  let h = mixc(0x7E8083, 0xD6D8DA, F(i) / 7)
  return grad([(0, h, 1), (0.35, h, 0.72), (0.65, h, 0.30), (0.85, h, 0.08), (1, h, 0)])
}
let PUFF_HI = grad([(0, 0xF2F2F2, 1), (0.5, 0xF2F2F2, 0.35), (1, 0xF2F2F2, 0)])

func drawPuffs(_ c: CGContext, _ ps: [Puff], far: Bool, gfade: F) {
  for q in ps where q.far == far {
    var a = q.a * smooth(0, 0.12, q.age) * (1 - smooth(q.life * 0.5, q.life, q.age)) * gfade
    a *= 1 - smooth(392, 450, q.x + q.r)          // sag yariya (x >= 480) hic tasmasin
    a *= smooth(-10, 40, q.y - q.r * 0.6)         // bandin ust kenarinda yumusak bitsin
    if far { a *= 0.9 }
    guard a > 0.003 else { continue }
    // taze duman beyaz, yaslandikca griye doner
    let sh = max(0, min(1, q.shade * 0.35 + 0.75 - 0.55 * q.age / q.life))
    let gi = max(0, min(7, Int(sh * 7.99)))
    c.saveGState(); c.setAlpha(a)
    c.drawRadialGradient(PUFF_G[gi], startCenter: CGPoint(x: q.x, y: q.y), startRadius: 0,
                         endCenter: CGPoint(x: q.x, y: q.y), endRadius: q.r, options: [])
    c.setAlpha(a * 0.30)
    c.drawRadialGradient(PUFF_HI, startCenter: CGPoint(x: q.x, y: q.y - q.r * 0.28), startRadius: 0,
                         endCenter: CGPoint(x: q.x, y: q.y - q.r * 0.28), endRadius: q.r * 0.62, options: [])
    c.restoreGState()
  }
}

// ---------------- alev

let POPS: [(F, F, F)] = [(0.30, 0.18, 1.0), (0.62, 0.10, 0.7), (0.98, 0.22, 1.0), (1.36, 0.12, 0.8), (1.70, 0.16, 0.95)]   // baslangic, sure, guc
func flameAmount(_ tau: F) -> F {
  var f: F = 0
  for (s, d, g) in POPS {
    let u = (tau - s) / d
    if u >= 0 && u <= 1 { f = max(f, g * (u < 0.15 ? 0.6 + 0.4 * u / 0.15 : 1 - 0.65 * (u - 0.15) / 0.85)) }
  }
  return f
}
let FLAME_G: [CGGradient] = [
  grad([(0, 0xFF8A2A, 0.85), (0.35, 0xFF5A14, 0.7), (0.75, 0xC8280A, 0.30), (1, 0x801005, 0)]),
  grad([(0, 0xFFD27A, 1), (0.4, 0xFF9A30, 0.8), (1, 0xFF5010, 0)]),
  grad([(0, 0xFFFFFF, 1), (0.15, 0xC4E2FF, 0.95), (0.4, 0xFFE89A, 0.75), (1, 0xFFB040, 0)]),
]
func drawFlame(_ c: CGContext, _ tip: CGPoint, _ f: F, _ seed: UInt64) {
  guard f > 0.02 else { return }
  var r = Rng(seed)
  glow(c, tip.x - 12, tip.y, 34 + 50 * f, 0xFF7A1A, 0.50 * f)
  glow(c, tip.x - 20, GY - 1, 60 + 60 * f, 0xFF6A10, 0.32 * f, sy: 0.12)
  c.saveGState(); c.setBlendMode(.plusLighter)
  for layer in 0..<3 {
    let k = 1 - F(layer) * 0.24
    let L = (34 + 64 * f) * k * r.r(0.85, 1.15)
    let hh = (7 + 8 * f) * (1 - F(layer) * 0.28)
    let wob = r.r(-3.5, 3.5), lift = r.r(-1.5, 1.0)
    let path = CGMutablePath()
    path.move(to: CGPoint(x: tip.x + 1, y: tip.y - hh * 0.5))
    path.addCurve(to: CGPoint(x: tip.x - L, y: tip.y + wob + lift * 2),
                  control1: CGPoint(x: tip.x - L * 0.30, y: tip.y - hh * 1.15),
                  control2: CGPoint(x: tip.x - L * 0.78, y: tip.y - hh * 0.35 + wob))
    path.addCurve(to: CGPoint(x: tip.x + 1, y: tip.y + hh * 0.5),
                  control1: CGPoint(x: tip.x - L * 0.78, y: tip.y + hh * 0.35 + wob),
                  control2: CGPoint(x: tip.x - L * 0.30, y: tip.y + hh * 0.95))
    path.closeSubpath()
    c.saveGState(); c.addPath(path); c.clip()
    c.drawLinearGradient(FLAME_G[layer], start: CGPoint(x: tip.x + 1, y: 0), end: CGPoint(x: tip.x - L, y: 0), options: [])
    c.restoreGState()
  }
  // kivilcimlar
  for _ in 0..<Int(4 + 8 * f) {
    let d = r.r(10, 60 + 50 * f), y = tip.y + r.r(-8, 6) * (d / 60)
    fill(c, circ(tip.x - d, y, r.r(0.6, 1.3)), 0xFFE2A0, r.r(0.4, 0.9) * f)
  }
  c.restoreGState()
  glow(c, tip.x - 2, tip.y, 12 + 10 * f, 0xFFF0C0, 0.65 * f)
}

// ---------------- tek alt kare

func renderScene(_ c: CGContext, _ st: CarState, smoke: [Puff], smokeFade: F, flame: F, seed: UInt64) {
  drawImage(c, BG_IMG, CGRect(x: 0, y: 0, width: BW, height: BH))
  let T = carT(st)
  let x0 = carX(st.front)
  // far isigi zeminde
  glow(c, st.front + 120, GY + 1, 175, 0xFFE3A6, 0.20 * st.lights.head, sy: 0.085)
  glow(c, st.front + 40, GY - 2, 70, 0xFFE3A6, 0.10 * st.lights.head, sy: 0.25)
  // arkadaki duman
  drawPuffs(c, smoke, far: true, gfade: smokeFade)
  // golge
  shade(c, x0 + 330 * S, GY + 1, 330 * S, 7, 0.95)
  for wx in [WR, WF] { shade(c, x0 + wx * S, GY, 34, 3.6, 0.9) }
  // camurluk ici, egzoz
  c.saveGState(); c.concatenate(T); drawCarUnder(c); c.restoreGState()
  // tekerler
  drawWheel(c, x0 + WR * S, GY - TRS, TRS, st.wheel, spin: st.spin)
  drawWheel(c, x0 + WF * S, GY - TRS, TRS, st.wheel, spin: false)
  // govde
  c.saveGState(); c.concatenate(T); drawCarBody(c, st.lights); c.restoreGState()
  // isiklar
  let hc = HEAD_C.applying(T), tc = TAIL_C.applying(T)
  glow(c, hc.x + 2, hc.y, 30, 0xFFF3D0, 0.55 * st.lights.head)
  glow(c, hc.x + 4, hc.y, 90, 0xFFE6B0, 0.10 * st.lights.head, sy: 0.18)
  let tl = st.lights.tail
  glow(c, tc.x - 2, tc.y, 14 + 16 * tl, 0xFF2418, 0.18 + 0.42 * tl)
  glow(c, tc.x - 10, GY, 40 + 30 * tl, 0xFF2010, 0.10 + 0.16 * tl, sy: 0.14)
  // ondeki duman, alev
  drawPuffs(c, smoke, far: false, gfade: smokeFade)
  if flame > 0 {
    let tip = PIPE_C.applying(T)
    drawFlame(c, tip, flame, seed)
    glow(c, tip.x - 30, tip.y - 20, 95 * flame + 20, 0xFF7020, 0.14 * flame)   // dumana yansiyan alev
  }
}

// ================================================================ zaman cizelgesi ve kinematik

let T1: F = 0.45, T_STOP: F = 1.30                 // fren baslangici, durus
let V0 = (FRONT1 - FRONT0) / (T1 + (T_STOP - T1) / 2)
let DEC = V0 / (T_STOP - T1)
func frontAt(_ t: F) -> F {
  if t < T1 { return FRONT0 + V0 * t }
  if t < T_STOP { let u = t - T1; return FRONT0 + V0 * T1 + V0 * u - 0.5 * DEC * u * u }
  return FRONT1
}
func speedAt(_ t: F) -> F { t < T1 ? V0 : (t < T_STOP ? V0 - DEC * (t - T1) : 0) }

let T_SETTLE: F = 1.70                              // lastik yakma baslangici
// Burun dalmasi: yay-sonumleyici, girdi fren yavaslamasi
let PITCH: [F] = {
  let w: F = 2 * .pi * 1.5, z: F = 0.40, k: F = 0.0150 * w * w / DEC
  var th: F = 0, om: F = 0, out: [F] = []
  let dt: F = 0.0005
  var t: F = 0
  while t <= 2.0 {
    out.append(th)
    let dec: F = (t >= T1 && t < T_STOP) ? DEC : 0
    om += (-w * w * th - 2 * z * w * om + k * dec) * dt
    th += om * dt
    t += dt
  }
  return out
}()
func pitchAt(_ t: F) -> F {
  let i = max(0, min(PITCH.count - 1, Int((t / 0.0005).rounded())))
  let th = PITCH[i] * (1 - smooth(1.48, T_SETTLE - 0.02, t))
  return abs(th) < 0.0004 ? 0 : th
}
func wheelAt(_ t: F) -> F { (frontAt(t) - FRONT0) / TRS }
func tailAt(_ t: F) -> F { t < T1 ? 0.35 : 1.0 }

// Lastik yakma (tau: lastik yakma baslangicindan beri sn)
let B_FPS: F = 25, B_N = 65, B_DT: F = 1 / 25
func burnTail(_ tau: F) -> F { tau < 2.0 ? 1.0 : 1.0 - 0.65 * smooth(2.0, 2.12, tau) }
func burnSpin(_ tau: F) -> Bool { tau > 0.04 && tau < 2.04 }

func simulateSmoke(xw: F) -> [[Puff]] {
  var rng = Rng(7)
  var ps: [Puff] = []
  var out: [[Puff]] = []
  var acc: F = 0
  let sub = 10, h = B_DT / F(sub)
  for k in 0..<B_N {
    out.append(ps)
    for j in 0..<sub {
      let tau = F(k) * B_DT + F(j) * h
      let rate = 190 * smooth(0.04, 0.40, tau) * (1 - smooth(1.78, 1.94, tau))
      acc += rate * h
      while acc >= 1 {
        acc -= 1
        var q = Puff(x: 0, y: 0, vx: 0, vy: 0, r: 0, gr: 0, age: 0, life: rng.r(1.3, 2.2), a: rng.r(0.14, 0.26),
                     shade: rng.next(), seed: rng.r(0, 6.28), far: false)
        let kind = rng.next()
        if kind < 0.55 {                       // temas yeri: geriye ve yere yayilir
          q.x = xw - TRS * 0.45 + rng.r(-10, 6); q.y = GY - rng.r(2, 10)
          q.vx = -rng.r(120, 320); q.vy = -rng.r(10, 60); q.r = rng.r(9, 15); q.gr = rng.r(50, 90)
          q.far = rng.next() < 0.3
        } else if kind < 0.75 {                // camurluk ve teker ustu: yukari kabarir
          q.x = xw + rng.r(-TRS * 0.9, TRS * 0.2); q.y = GY - TRS * rng.r(1.0, 1.6)
          q.vx = -rng.r(30, 110); q.vy = -rng.r(50, 110); q.r = rng.r(10, 18); q.gr = rng.r(35, 60)
          q.far = rng.next() < 0.6
        } else {                               // arabanin arkasinda (karsi teker) yukselen sutun
          q.x = xw - TRS * 0.3 + rng.r(-24, 24); q.y = GY - rng.r(10, 34)
          q.vx = -rng.r(20, 90); q.vy = -rng.r(70, 150); q.r = rng.r(8, 14); q.gr = rng.r(30, 55)
          q.a *= 0.8; q.far = true
        }
        ps.append(q)
      }
      for i in ps.indices {
        ps[i].vx *= exp(-1.4 * h)
        ps[i].vy = ps[i].vy * exp(-0.7 * h) - 55 * h
        ps[i].x += ps[i].vx * h + sin(ps[i].age * 1.7 + ps[i].seed) * 22 * h
        ps[i].y += ps[i].vy * h + cos(ps[i].age * 1.3 + ps[i].seed) * 10 * h
        ps[i].y = min(ps[i].y, GY - ps[i].r * 0.35)
        ps[i].r += ps[i].gr * h / (1 + 0.6 * ps[i].age)
        ps[i].age += h
      }
      ps.removeAll { $0.age > $0.life }
    }
  }
  return out
}

// ================================================================ cikti

final class Accum {
  var buf = [Float](repeating: 0, count: BW * BH * 4)
  var n = 0
  func clear() { buf.withUnsafeMutableBufferPointer { b in for i in 0..<b.count { b[i] = 0 } }; n = 0 }
  func add(_ c: CGContext) {
    let p = c.data!.assumingMemoryBound(to: UInt8.self)
    buf.withUnsafeMutableBufferPointer { b in for i in 0..<b.count { b[i] += Float(p[i]) } }
    n += 1
  }
  func resolve(into c: CGContext) -> CGImage {
    let p = c.data!.assumingMemoryBound(to: UInt8.self)
    let k = 1 / Float(n)
    buf.withUnsafeMutableBufferPointer { b in for i in 0..<b.count { p[i] = UInt8(max(0, min(255, (b[i] * k).rounded()))) } }
    return c.makeImage()!
  }
}

let work = newCtx(BW, BH), outCtx = newCtx(BW, BH)
let acc = Accum()

func renderFrame(at t: F, shutter: F, smoke: [Puff] = [], smokeFade: F = 1, flame: F = 0, seed: UInt64 = 1,
                 burn: (tau: F, spin: Bool, tail: F)? = nil) -> CGImage {
  acc.clear()
  var K = 1
  if burn == nil { K = max(1, min(18, Int((speedAt(t) * shutter / 1.0).rounded(.up)))) }
  for j in 0..<K {
    let ts = burn == nil ? t - shutter + shutter * (F(j) + 0.5) / F(K) : t
    var st = CarState(front: frontAt(ts), pitch: pitchAt(ts), wheel: wheelAt(ts), spin: false,
                      lights: Lights(head: 1, tail: tailAt(ts)))
    if let b = burn { st = CarState(front: FRONT1, pitch: 0, wheel: wheelAt(T_STOP), spin: b.spin, lights: Lights(head: 1, tail: b.tail)) }
    if burn == nil && K == 1 { st.front = frontAt(t); st.pitch = pitchAt(t); st.wheel = wheelAt(t); st.lights.tail = tailAt(t) }
    renderScene(work, st, smoke: smoke, smokeFade: smokeFade, flame: flame, seed: seed)
    acc.add(work)
  }
  return acc.resolve(into: outCtx)
}

// ---------------- SIERRA bagaj yazisi

let RZ_W = 416, RZ_H = 80
// Harf iskeletleri (yukseklik 100 birim), kalem kalinligi 21
let RZ_T: F = 21
func letterPaths() -> [(CGPath, F)] {          // (iskelet, genislik)
  let h = RZ_T / 2
  var out: [(CGPath, F)] = []
  // S
  do {
    let W: F = 116, m = CGMutablePath()
    m.move(to: CGPoint(x: W, y: h))
    m.addArc(tangent1End: CGPoint(x: h, y: h), tangent2End: CGPoint(x: h, y: 50), radius: 15)
    m.addArc(tangent1End: CGPoint(x: h, y: 50), tangent2End: CGPoint(x: W - h, y: 50), radius: 5)
    m.addArc(tangent1End: CGPoint(x: W - h, y: 50), tangent2End: CGPoint(x: W - h, y: 100 - h), radius: 5)
    m.addArc(tangent1End: CGPoint(x: W - h, y: 100 - h), tangent2End: CGPoint(x: 0, y: 100 - h), radius: 15)
    m.addLine(to: CGPoint(x: 0, y: 100 - h))
    out.append((m, W))
  }
  // I
  do { let m = CGMutablePath(); m.move(to: CGPoint(x: h, y: -5)); m.addLine(to: CGPoint(x: h, y: 105)); out.append((m, RZ_T)) }
  // E
  do {
    let W: F = 96, m = CGMutablePath()
    m.move(to: CGPoint(x: W, y: h))
    m.addArc(tangent1End: CGPoint(x: h, y: h), tangent2End: CGPoint(x: h, y: 100 - h), radius: 3)
    m.addArc(tangent1End: CGPoint(x: h, y: 100 - h), tangent2End: CGPoint(x: W, y: 100 - h), radius: 3)
    m.addLine(to: CGPoint(x: W, y: 100 - h))
    m.move(to: CGPoint(x: h, y: 50)); m.addLine(to: CGPoint(x: W - 6, y: 50))
    out.append((m, W))
  }
  // R (iki kez)
  for _ in 0..<2 {
    let W: F = 104, m = CGMutablePath()
    m.move(to: CGPoint(x: h, y: 105))
    m.addArc(tangent1End: CGPoint(x: h, y: h), tangent2End: CGPoint(x: W - h, y: h), radius: 3)
    m.addArc(tangent1End: CGPoint(x: W - h, y: h), tangent2End: CGPoint(x: W - h, y: 56), radius: 15)
    m.addArc(tangent1End: CGPoint(x: W - h, y: 56), tangent2End: CGPoint(x: h, y: 56), radius: 12)
    m.addLine(to: CGPoint(x: h, y: 56))
    m.move(to: CGPoint(x: W * 0.42, y: 52)); m.addLine(to: CGPoint(x: W - h + 4, y: 108))
    out.append((m, W))
  }
  // A
  do {
    let W: F = 132, m = CGMutablePath()
    m.move(to: CGPoint(x: h * 0.6, y: 112))
    m.addLine(to: CGPoint(x: W / 2 - 9, y: h)); m.addLine(to: CGPoint(x: W / 2 + 9, y: h))
    m.addLine(to: CGPoint(x: W - h * 0.6, y: 112))
    m.move(to: CGPoint(x: W * 0.27, y: 67)); m.addLine(to: CGPoint(x: W * 0.73, y: 67))
    out.append((m, W))
  }
  return out
}
// Rozet maskeleri: on yuz ve kalin (dis cizgi) yuz
func badgeMasks() -> (face: CGImage, outline: CGImage, faceRect: CGRect) {
  let letters = letterPaths()
  let gap: F = 9
  let totalW = letters.reduce(0) { $0 + $1.1 } + gap * F(letters.count - 1)
  let sc: F = 340 / totalW
  let capH = 100 * sc
  let ox = (F(RZ_W) - totalW * sc) / 2 - 2, oy = (F(RZ_H) - capH) / 2 - 2
  func mask(_ extra: F) -> CGImage {
    let m = newCtx(RZ_W, RZ_H, gray: true)
    m.setFillColor(gray: 0, alpha: 1); m.fill(CGRect(x: 0, y: 0, width: RZ_W, height: RZ_H))
    var x: F = 0
    for (path, w) in letters {
      m.saveGState()
      m.translateBy(x: ox + x * sc, y: oy); m.scaleBy(x: sc, y: sc)
      // taban ve tavan duz: harfi 0..100 bandina kirp (dis cizgi icin biraz genis)
      let e = extra / sc
      m.addRect(CGRect(x: -40, y: -e, width: w + 80, height: 100 + 2 * e)); m.clip()
      let outline = path.copy(strokingWithWidth: RZ_T, lineCap: .butt, lineJoin: .miter, miterLimit: 4)
      m.addPath(outline); m.setFillColor(gray: 1, alpha: 1); m.fillPath()
      if extra > 0 {
        m.addPath(outline); m.setStrokeColor(gray: 1, alpha: 1); m.setLineWidth(2 * e); m.setLineJoin(.round); m.strokePath()
      }
      m.restoreGState()
      x += w + gap
    }
    return m.makeImage()!
  }
  return (mask(0), mask(1.6), CGRect(x: ox, y: oy, width: totalW * sc, height: capH))
}

// reveal: 0..1 soldan saga belirme; glint: isik seridinin x'i (nil: yok)
func badgeFrame(reveal: F, glint: F?) -> CGImage {
  let (face, outline, fr) = BADGE_MASKS
  let c = newCtx(RZ_W, RZ_H)
  c.setFillColor(col(0x000000)); c.fill(CGRect(x: 0, y: 0, width: RZ_W, height: RZ_H))
  let full = CGRect(x: 0, y: 0, width: RZ_W, height: RZ_H)
  // kabartma (sag-alt yonde derinlik)
  for k in stride(from: 5, through: 1, by: -1) {
    c.saveGState(); c.translateBy(x: F(k) * 0.7, y: F(k) * 0.8); clipMask(c, outline, full)
    c.setFillColor(col(mixc(0x45494F, 0x1E2024, F(k) / 5))); c.fill(full); c.restoreGState()
  }
  // siyah kenar
  c.saveGState(); clipMask(c, outline, full); c.setFillColor(col(0x050505)); c.fill(full); c.restoreGState()
  // gumus yuz
  c.saveGState(); clipMask(c, face, full)
  c.drawLinearGradient(grad([(0, 0xF6F7F9, 1), (0.42, 0xCBCFD4, 1), (0.52, 0xA9AEB5, 1), (0.75, 0xC9CDD2, 1), (1, 0xE8EAED, 1)]),
                       start: CGPoint(x: 0, y: fr.minY), end: CGPoint(x: 0, y: fr.maxY), options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
  if let gx = glint {
    c.setBlendMode(.plusLighter)
    c.saveGState(); c.translateBy(x: gx, y: F(RZ_H) / 2); c.concatenate(CGAffineTransform(a: 1, b: 0, c: -0.45, d: 1, tx: 0, ty: 0))
    c.drawLinearGradient(grad([(0, 0xFFFFFF, 0), (0.5, 0xFFFFFF, 0.85), (1, 0xFFFFFF, 0)]),
                         start: CGPoint(x: -16, y: 0), end: CGPoint(x: 16, y: 0), options: [])
    c.restoreGState()
  }
  c.restoreGState()
  // soldan saga belirme
  if reveal < 1 {
    let edge = -40 + (F(RZ_W) + 80) * reveal
    c.drawLinearGradient(grad([(0, 0x000000, 0), (1, 0x000000, 1)]), start: CGPoint(x: edge - 40, y: 0), end: CGPoint(x: edge, y: 0),
                         options: [.drawsAfterEndLocation])
  }
  return c.makeImage()!
}
let BADGE_MASKS = badgeMasks()

// ================================================================ uretim

// Son cozulen kare outCtx'te: bolgenin ozeti oradan (kirpilmis CGImage'in verisi tum resmi gosterebilir)
func cropHash(_ img: CGImage, _ x0: Int, _ x1: Int) -> (CGImage, UInt64) {
  let part = img.cropping(to: CGRect(x: x0, y: 0, width: x1 - x0, height: BH))!
  let b = outCtx.data!.assumingMemoryBound(to: UInt8.self)
  var hsh: UInt64 = 0xcbf29ce484222325
  for y in 0..<BH {
    let o = y * BW * 4
    for i in (x0 * 4)..<(x1 * 4) { hsh = (hsh ^ UInt64(b[o + i])) &* 0x100000001b3 }
  }
  return (part, hsh)
}

let XW_REST = carX(FRONT1) + WR * S
let SMOKE = simulateSmoke(xw: XW_REST)

if DENEME {
  mkdir("\(OUT)/deneme")
  let tests: [(String, CGImage)] = [
    ("1_durus", renderFrame(at: T_SETTLE, shutter: 0.02)),
    ("2_gelis", renderFrame(at: 0.62, shutter: 0.02)),
    ("3_fren", renderFrame(at: 1.10, shutter: 0.02)),
    ("4_yakma", renderFrame(at: 0, shutter: 0, smoke: SMOKE[30], smokeFade: 1, flame: flameAmount(1.20), seed: 30, burn: (1.20, true, 1))),
    ("5_yakma2", renderFrame(at: 0, shutter: 0, smoke: SMOKE[48], smokeFade: 1, flame: 0, seed: 48, burn: (1.92, true, 1))),
  ]
  for (n, img) in tests { savePNG(img, "\(OUT)/deneme/\(n).png") }
  savePNG(badgeFrame(reveal: 1, glint: nil), "\(OUT)/deneme/6_rozet.png")
  savePNG(badgeFrame(reveal: 1, glint: 200), "\(OUT)/deneme/7_rozet_isik.png")
  print("deneme kareleri: \(OUT)/deneme")
  exit(0)
}

mkdir("\(OUT)/23"); mkdir("\(OUT)/36"); mkdir("\(OUT)/rozet")
var leftIds: [UInt64: Int] = [:], rightIds: [UInt64: Int] = [:]
func store(_ img: CGImage) -> (Int, Int) {
  let (l, lh) = cropHash(img, 0, SPLIT), (r, rh) = cropHash(img, SPLIT, BW)
  var li = leftIds[lh], ri = rightIds[rh]
  if li == nil { li = leftIds.count; leftIds[lh] = li; savePNG(l, "\(OUT)/23/\(li!).png") }
  if ri == nil { ri = rightIds.count; rightIds[rh] = ri; savePNG(r, "\(OUT)/36/\(ri!).png") }
  return (li!, ri!)
}

// Sahne zaman cizelgesi: (baslangic ms, sol, sag)
var keys: [(Int, Int, Int)] = []
let driveN = Int((T_SETTLE / 0.02).rounded())                  // 0..1.68 sn, 50 kare/sn
for k in 0..<driveN {
  let (l, r) = store(renderFrame(at: F(k) * 0.02, shutter: 0.02))
  keys.append((k * 20, l, r))
}
for k in 0..<B_N {                                             // lastik yakma, 25 kare/sn
  let tau = F(k) * B_DT
  let fade = 1 - smooth(1.95, 2.50, tau)
  let img = renderFrame(at: 0, shutter: 0, smoke: SMOKE[k], smokeFade: fade, flame: flameAmount(tau), seed: UInt64(k + 1),
                        burn: (tau, burnSpin(tau), burnTail(tau)))
  let (l, r) = store(img)
  keys.append((Int((T_SETTLE * 1000).rounded()) + k * 40, l, r))
}
let endMs = Int((T_SETTLE * 1000).rounded()) + B_N * 40
let finalImg = renderFrame(at: 0, shutter: 0, smoke: [], smokeFade: 0, flame: 0, seed: 0, burn: (3, false, burnTail(3)))
let (finL, finR) = store(finalImg)
keys.append((endMs, finL, finR))
let TOTAL_MS = endMs + 100

// Rozet: 1..12 belirme (30 ms), 13..32 isik gecisi (40 ms), son = 12
var badgeKeys: [(Int, Int)] = [(0, 0)]
let REVEAL_N = 12, GLINT_N = 20
for k in 1...REVEAL_N { savePNG(badgeFrame(reveal: F(k) / F(REVEAL_N), glint: nil), "\(OUT)/rozet/\(k - 1).png") }
for k in 1...GLINT_N {
  let gx = -40 + (F(RZ_W) + 80) * F(k - 1) / F(GLINT_N - 1)
  savePNG(badgeFrame(reveal: 1, glint: gx), "\(OUT)/rozet/\(REVEAL_N + k - 1).png")
}
let BADGE_T0 = 1250, GLINT_T0 = 2500
for k in 1...REVEAL_N { badgeKeys.append((BADGE_T0 + (k - 1) * 30, k)) }
for k in 1...GLINT_N { badgeKeys.append((GLINT_T0 + (k - 1) * 40, REVEAL_N + k)) }
badgeKeys.append((GLINT_T0 + GLINT_N * 40, REVEAL_N))

func table(_ ks: [(Int, Int)]) -> [Int] {
  (0..<(TOTAL_MS / 10)).map { i in
    let t = i * 10
    var v = ks[0].1
    for (s, x) in ks where s <= t { v = x }
    return v
  }
}
let json: [String: Any] = [
  "sure_ms": TOTAL_MS,
  "sol": table(keys.map { ($0.0, $0.1) }), "sag": table(keys.map { ($0.0, $0.2) }), "rozet": table(badgeKeys),
  "n_sol": leftIds.count, "n_sag": rightIds.count, "n_rozet": REVEAL_N + GLINT_N,
  "sol_son": finL, "sag_son": finR, "rozet_son": REVEAL_N,
  "bant_y": 104, "bolme_x": SPLIT, "rozet_x": (800 - RZ_W) / 2, "rozet_y": 16, "rozet_w": RZ_W, "rozet_h": RZ_H,
]
let jd = try! JSONSerialization.data(withJSONObject: json, options: [.sortedKeys])
try! jd.write(to: URL(fileURLWithPath: "\(OUT)/acilis.json"))
print("acilis: sol \(leftIds.count) kare, sag \(rightIds.count) kare, rozet \(REVEAL_N + GLINT_N), sure \(TOTAL_MS) ms")
