// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// Yeni arayuz taslagi (v2): 800x480 sayfa maketleri, ornek degerlerle.
// Kullanim: swift tasarim2.swift <cikis_klasoru>
// DWIN kisiti gozetildi: degisen rakamlarin arkasi duz renk; yaylar ve cubuklar kare kare ikon olabilir.
import AppKit
import CoreImage

typealias F = CGFloat
let OUT = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "."
let SRGB = CGColorSpace(name: CGColorSpace.sRGB)!
let W = 800, H = 480

func col(_ h: UInt32, _ a: F = 1) -> CGColor {
  CGColor(colorSpace: SRGB, components: [F((h >> 16) & 255) / 255, F((h >> 8) & 255) / 255, F(h & 255) / 255, a])!
}
func nsc(_ h: UInt32, _ a: F = 1) -> NSColor { NSColor(cgColor: col(h, a))! }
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
func newCtx(_ w: Int, _ h: Int) -> CGContext {
  let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: SRGB,
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  c.translateBy(x: 0, y: F(h)); c.scaleBy(x: 1, y: -1)
  return c
}
func drawImage(_ c: CGContext, _ img: CGImage, _ r: CGRect) {
  c.saveGState(); c.translateBy(x: r.minX, y: r.maxY); c.scaleBy(x: 1, y: -1)
  c.draw(img, in: CGRect(x: 0, y: 0, width: r.width, height: r.height)); c.restoreGState()
}
let CI = CIContext(options: [.workingColorSpace: SRGB, .outputColorSpace: SRGB])
func blur(_ img: CGImage, _ sigma: F) -> CGImage {
  let e = CGRect(x: 0, y: 0, width: img.width, height: img.height)
  let ci = CIImage(cgImage: img).clampedToExtent().applyingGaussianBlur(sigma: Double(sigma)).cropped(to: e)
  return CI.createCGImage(ci, from: e)!
}
// Parlama: icerigi ayri katmana ciz, bulaniklastir, toplamali bindir
func glowLayer(_ c: CGContext, sigma: F, alpha: F, _ body: (CGContext) -> Void) {
  let g = newCtx(W, H); body(g)
  let img = blur(g.makeImage()!, sigma)
  c.saveGState(); c.setBlendMode(.plusLighter); c.setAlpha(alpha)
  drawImage(c, img, CGRect(x: 0, y: 0, width: W, height: H)); c.restoreGState()
}
func fill(_ c: CGContext, _ p: CGPath, _ h: UInt32, _ a: F = 1) { c.addPath(p); c.setFillColor(col(h, a)); c.fillPath() }
func stroke(_ c: CGContext, _ p: CGPath, _ h: UInt32, _ w: F, _ a: F = 1) {
  c.addPath(p); c.setStrokeColor(col(h, a)); c.setLineWidth(w); c.setLineCap(.round); c.setLineJoin(.round); c.strokePath()
}
func rr(_ x: F, _ y: F, _ w: F, _ h: F, _ r: F) -> CGPath { CGPath(roundedRect: CGRect(x: x, y: y, width: w, height: h), cornerWidth: r, cornerHeight: r, transform: nil) }
func circ(_ x: F, _ y: F, _ r: F) -> CGPath { CGPath(ellipseIn: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r), transform: nil) }
func lineP(_ q: [(F, F)]) -> CGPath { let m = CGMutablePath(); m.addLines(between: q.map { CGPoint(x: $0.0, y: $0.1) }); return m }

// ---------------- yazi

func din(_ s: F) -> NSFont { NSFont(name: "DINAlternate-Bold", size: s)! }
func sf(_ s: F, _ w: String = "Semibold") -> NSFont { NSFont(name: "SFProText-\(w)", size: s) ?? NSFont.systemFont(ofSize: s, weight: .semibold) }
func sfd(_ s: F, _ w: String = "Bold") -> NSFont { NSFont(name: "SFProDisplay-\(w)", size: s) ?? NSFont.systemFont(ofSize: s, weight: .bold) }

@discardableResult
func text(_ c: CGContext, _ s: String, _ x: F, _ yMid: F, _ f: NSFont, _ h: UInt32, align: Int = 0, kern: F = 0, a: F = 1) -> F {
  let at = NSAttributedString(string: s, attributes: [.font: f, .foregroundColor: nsc(h, a), .kern: kern])
  let w = at.size().width - (kern > 0 ? kern : 0)
  let x0 = align == 0 ? x : (align == 1 ? x - w / 2 : x - w)
  NSGraphicsContext.saveGraphicsState()
  NSGraphicsContext.current = NSGraphicsContext(cgContext: c, flipped: true)
  at.draw(at: NSPoint(x: x0, y: yMid + f.capHeight / 2 - f.ascender))
  NSGraphicsContext.restoreGraphicsState()
  return w
}

// ---------------- palet

let BG: UInt32 = 0x000000
let CARD: UInt32 = 0x0D1013, CARD_EDGE: UInt32 = 0x1E2329
let TXT: UInt32 = 0xF2F4F6, TXT2: UInt32 = 0x8B929B, TXT3: UInt32 = 0x4B5159
let BEYAZ = CommandLine.arguments.contains("--beyaz")      // beyaz-kirmizi tema denemesi
let ACC: UInt32 = BEYAZ ? 0xE9EEF3 : 0x22C7F5, ACC_D: UInt32 = BEYAZ ? 0x5F6873 : 0x0B5C80
let WARN: UInt32 = 0xFFAE1F, DANGER: UInt32 = 0xFF3B30, OK: UInt32 = 0x34D17A
let BRAND: UInt32 = 0xE0262E
let UNLIT: UInt32 = 0x15191D

// ---------------- simgeler (cizgi)

func iconThermo(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32, waves: Bool) {
  let p = CGMutablePath()
  p.addRoundedRect(in: CGRect(x: x + 5, y: y, width: 6, height: 15), cornerWidth: 3, cornerHeight: 3)
  stroke(c, p, h, 1.6); stroke(c, circ(x + 8, y + 18, 4.2), h, 1.6)
  fill(c, circ(x + 8, y + 18, 2.2), h)
  fill(c, rr(x + 7.2, y + 6, 1.6, 11, 0.8), h)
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
func iconTurbo(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  stroke(c, circ(x + 11, y + 11, 10), h, 1.6)
  for k in 0..<5 {
    let a = F(k) * 2 * .pi / 5, m = CGMutablePath()
    m.move(to: CGPoint(x: x + 11 + cos(a) * 2.5, y: y + 11 + sin(a) * 2.5))
    m.addQuadCurve(to: CGPoint(x: x + 11 + cos(a + 0.9) * 8.5, y: y + 11 + sin(a + 0.9) * 8.5),
                   control: CGPoint(x: x + 11 + cos(a + 0.2) * 7, y: y + 11 + sin(a + 0.2) * 7))
    stroke(c, m, h, 1.4)
  }
  fill(c, circ(x + 11, y + 11, 2), h)
}
func iconBattery(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  stroke(c, rr(x, y + 2, 22, 13, 3), h, 1.6)
  fill(c, rr(x + 22.5, y + 6, 2.5, 5, 1), h)
  fill(c, rr(x + 3, y + 5, 14, 7, 1.5), h)
}
func iconGauge(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  let m = CGMutablePath(); m.addArc(center: CGPoint(x: x + 12, y: y + 14), radius: 10.5, startAngle: .pi * 0.8, endAngle: .pi * 2.2, clockwise: false)
  stroke(c, m, h, 1.8)
  stroke(c, lineP([(x + 12, y + 14), (x + 18, y + 8)]), h, 2)
  fill(c, circ(x + 12, y + 14, 2.2), h)
}
func iconMap(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  // atesleme haritasi: egik izgara
  for k in 0...3 {
    let t = F(k) / 3
    stroke(c, lineP([(x + 2 + 8 * t, y + 18 - 14 * t), (x + 16 + 8 * t, y + 18 - 14 * t)]), h, 1.3)
    stroke(c, lineP([(x + 2 + 14 * t, y + 18), (x + 10 + 14 * t, y + 4)]), h, 1.3)
  }
  let m = CGMutablePath(); m.move(to: CGPoint(x: x + 3, y: y + 15)); m.addCurve(to: CGPoint(x: x + 23, y: y + 3), control1: CGPoint(x: x + 9, y: y + 4), control2: CGPoint(x: x + 15, y: y + 12))
  stroke(c, m, h, 2)
}
func iconFuel(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  stroke(c, rr(x + 2, y + 2, 12, 19, 2), h, 1.6)
  fill(c, rr(x + 4.5, y + 5, 7, 5, 1), h)
  let m = CGMutablePath(); m.move(to: CGPoint(x: x + 14, y: y + 8)); m.addLine(to: CGPoint(x: x + 18, y: y + 8))
  m.addLine(to: CGPoint(x: x + 19, y: y + 17)); m.addQuadCurve(to: CGPoint(x: x + 22, y: y + 16), control: CGPoint(x: x + 21, y: y + 19))
  m.addLine(to: CGPoint(x: x + 21, y: y + 5)); m.addLine(to: CGPoint(x: x + 18, y: y + 2))
  stroke(c, m, h, 1.5)
}
func iconPulse(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  stroke(c, lineP([(x, y + 12), (x + 6, y + 12), (x + 9, y + 4), (x + 13, y + 20), (x + 17, y + 9), (x + 19, y + 12), (x + 24, y + 12)]), h, 1.8)
}
func iconInj(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  stroke(c, rr(x + 6, y + 1, 10, 12, 2), h, 1.6)
  stroke(c, lineP([(x + 8, y + 13), (x + 9.5, y + 18), (x + 12.5, y + 18), (x + 14, y + 13)]), h, 1.5)
  for k in -1...1 { stroke(c, lineP([(x + 11 + F(k) * 1.5, y + 20), (x + 11 + F(k) * 4.5, y + 24)]), h, 1.3) }
}
func iconVE(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  stroke(c, circ(x + 12, y + 12, 10), h, 1.6)
  let m = CGMutablePath(); m.move(to: CGPoint(x: x + 5, y: y + 15)); m.addCurve(to: CGPoint(x: x + 19, y: y + 8), control1: CGPoint(x: x + 9, y: y + 6), control2: CGPoint(x: x + 14, y: y + 16))
  stroke(c, m, h, 1.6)
}
func iconRoad(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  stroke(c, lineP([(x + 6, y + 22), (x + 10, y + 2)]), h, 1.6)
  stroke(c, lineP([(x + 18, y + 22), (x + 14, y + 2)]), h, 1.6)
  for k in 0..<3 { stroke(c, lineP([(x + 12, y + 4 + F(k) * 7), (x + 12, y + 7 + F(k) * 7)]), h, 1.6) }
}
func iconAvg(_ c: CGContext, _ x: F, _ y: F, _ h: UInt32) {
  stroke(c, circ(x + 12, y + 12, 9), h, 1.6)
  stroke(c, lineP([(x + 4, y + 20), (x + 20, y + 4)]), h, 1.6)
}

// ---------------- parcalar

func background(_ c: CGContext) {
  c.setFillColor(col(BG)); c.fill(CGRect(x: 0, y: 0, width: W, height: H))
}

func topBar(_ c: CGContext, _ title: String, gps: String, batt: String) {
  fill(c, rr(24, 16, 4, 22, 2), BRAND)
  text(c, title, 38, 27, sfd(22, "Bold"), TXT, kern: 1.8)
  // saat + uydu
  text(c, gps, 400, 27, din(28), TXT, align: 1)
  fill(c, circ(448, 27, 3), OK)
  text(c, "9", 456, 27, sf(13), TXT2)
  // aku
  iconBattery(c, 682, 18, OK)
  text(c, batt, 760, 27, din(26), OK, align: 2)
  text(c, "V", 764, 28, sf(14), TXT2)
  // ince ayirici
  c.saveGState(); c.addRect(CGRect(x: 0, y: 52, width: W, height: 1)); c.clip()
  c.drawLinearGradient(grad([(0, 0x2A3038, 0), (0.5, 0x2A3038, 1), (1, 0x2A3038, 0)]), start: CGPoint(x: 0, y: 0), end: CGPoint(x: F(W), y: 0), options: [])
  c.restoreGState()
}

func tabs(_ c: CGContext, active: Int, alarm: Int = -1) {
  c.saveGState(); c.addRect(CGRect(x: 0, y: 412, width: W, height: 1)); c.clip()
  c.drawLinearGradient(grad([(0, 0x2A3038, 0), (0.5, 0x2A3038, 1), (1, 0x2A3038, 0)]), start: CGPoint(x: 0, y: 0), end: CGPoint(x: F(W), y: 0), options: [])
  c.restoreGState()
  let names = ["MOTOR", "HARİTA", "YAKIT", "DURUM"]
  let icons: [(CGContext, F, F, UInt32) -> Void] = [iconGauge, iconMap, iconFuel, iconPulse]
  for i in 0..<4 {
    let cx = F(i * 200 + 100), act = i == active
    if act {
      let tc: UInt32 = BEYAZ ? BRAND : ACC
      glowLayer(c, sigma: 9, alpha: 0.55) { g in fill(g, rr(cx - 52, 470, 104, 4, 2), tc) }
      fill(c, rr(cx - 52, 470, 104, 4, 2), tc)
    }
    let h: UInt32 = act ? TXT : (i == alarm ? WARN : 0x5A6169)
    icons[i](c, cx - 12, 422, act ? (BEYAZ ? BRAND : ACC) : h)
    text(c, names[i], cx, 458, sf(12.5, act ? "Bold" : "Semibold"), h, align: 1, kern: 1.6)
    if i == alarm { fill(c, circ(cx + 18, 425, 4), WARN) }
  }
}

// 270 derecelik bolutlu yay: 135 (sol alt) -> 405 (sag alt), saat yonunde
struct Gauge { var cx: F; var cy: F; var rIn: F; var rOut: F; var n: Int }
func segPath(_ g: Gauge, _ i: Int) -> CGPath {
  let step = 270.0 / F(g.n), gap: F = 1.1
  let a0 = (135 + F(i) * step + gap / 2) * .pi / 180, a1 = (135 + F(i + 1) * step - gap / 2) * .pi / 180
  let m = CGMutablePath()
  m.addArc(center: CGPoint(x: g.cx, y: g.cy), radius: g.rOut, startAngle: a0, endAngle: a1, clockwise: false)
  m.addArc(center: CGPoint(x: g.cx, y: g.cy), radius: g.rIn, startAngle: a1, endAngle: a0, clockwise: true)
  m.closeSubpath()
  return m
}
func gaugeTicks(_ c: CGContext, _ g: Gauge, labels: [String], minorPerMajor: Int, redFrom: F?) {
  let majors = labels.count - 1
  let total = majors * minorPerMajor
  for k in 0...total {
    let t = F(k) / F(total), a = (135 + 270 * t) * .pi / 180
    let major = k % minorPerMajor == 0
    let r0 = g.rOut + 7, r1 = g.rOut + (major ? 15 : 11)
    let red = redFrom != nil && t >= redFrom! - 0.001
    stroke(c, lineP([(g.cx + cos(a) * r0, g.cy + sin(a) * r0), (g.cx + cos(a) * r1, g.cy + sin(a) * r1)]),
           red ? DANGER : (major ? 0x9AA1AA : 0x3C424A), major ? 2 : 1.2)
    if major {
      let rl = g.rOut + 28
      text(c, labels[k / minorPerMajor], g.cx + cos(a) * rl, g.cy + sin(a) * rl, din(15), red ? DANGER : TXT2, align: 1)
    }
  }
}
func gaugeArc(_ c: CGContext, _ g: Gauge, frac: F, color: (F) -> UInt32, redFrom: F?) {
  let lit = Int((frac * F(g.n)).rounded())
  glowLayer(c, sigma: 7, alpha: 0.85) { gc in
    for i in 0..<lit { fill(gc, segPath(g, i), color((F(i) + 0.5) / F(g.n))) }
  }
  for i in 0..<g.n {
    let t = (F(i) + 0.5) / F(g.n)
    if i < lit {
      let base = color(t)
      fill(c, segPath(g, i), i == lit - 1 ? mixc(base, 0xFFFFFF, 0.55) : base)
    } else {
      fill(c, segPath(g, i), (redFrom != nil && t >= redFrom!) ? 0x2A0E0E : UNLIT)
    }
  }
  if lit > 0 {
    let a = (135 + 270 * F(lit) / F(g.n)) * .pi / 180, rm = (g.rIn + g.rOut) / 2
    glowLayer(c, sigma: 10, alpha: 0.9) { gc in fill(gc, circ(g.cx + cos(a) * rm, g.cy + sin(a) * rm, 12), 0xFFFFFF) }
  }
}
func rpmColor(_ t: F) -> UInt32 { t >= 0.8125 ? DANGER : (t >= 0.625 ? WARN : mixc(ACC_D, ACC, min(1, t / 0.35))) }
func accColor(_ t: F) -> UInt32 { mixc(ACC_D, ACC, min(1, t / 0.35)) }

func segBar(_ c: CGContext, x: F, y: F, w: F, h: F, n: Int, frac: F, color: UInt32, marker: F? = nil) {
  let gap: F = 3, sw = (w - gap * F(n - 1)) / F(n)
  let lit = Int((frac * F(n)).rounded())
  glowLayer(c, sigma: 4, alpha: 0.7) { g in for i in 0..<lit { fill(g, rr(x + F(i) * (sw + gap), y, sw, h, 1.5), color) } }
  for i in 0..<n { fill(c, rr(x + F(i) * (sw + gap), y, sw, h, 1.5), i < lit ? color : UNLIT) }
  if let m = marker { fill(c, rr(x + w * m - 1, y - 4, 2, h + 8, 1), 0x9AA1AA) }
}

enum St { case normal, warn, danger }
func card(_ c: CGContext, x: F, y: F, w: F, h: F, icon: (CGContext, F, F, UInt32) -> Void, label: String, value: String, unit: String,
          frac: F?, st: St = .normal, barColor: UInt32 = ACC, marker: F? = nil, note: String? = nil) {
  let edge: UInt32 = st == .warn ? WARN : (st == .danger ? DANGER : CARD_EDGE)
  if st != .normal {
    glowLayer(c, sigma: 10, alpha: 0.6) { g in stroke(g, rr(x, y, w, h, 16), edge, 3) }
  }
  fill(c, rr(x, y, w, h, 16), CARD)
  stroke(c, rr(x + 0.5, y + 0.5, w - 1, h - 1, 15.5), edge, st == .normal ? 1 : 1.6)
  c.saveGState(); c.addPath(rr(x, y, w, h, 16)); c.clip()
  c.drawLinearGradient(grad([(0, 0xFFFFFF, 0.07), (1, 0xFFFFFF, 0)]), start: CGPoint(x: 0, y: y), end: CGPoint(x: 0, y: y + 3), options: [])
  c.restoreGState()
  let lc: UInt32 = st == .normal ? TXT2 : edge
  icon(c, x + 18, y + 14, lc)
  text(c, label, x + 50, y + 26, sf(13.5), lc, kern: 1.8)
  if let n = note { text(c, n, x + w - 18, y + 26, sf(11.5), WARN, align: 2, kern: 1.2) }
  let vc: UInt32 = st == .normal ? TXT : edge
  let uw = NSAttributedString(string: unit, attributes: [.font: sf(15), .kern: 0.5]).size().width
  text(c, value, x + w - 26 - uw, y + 62, din(50), vc, align: 2)
  text(c, unit, x + w - 18 - uw, y + 70, sf(15), TXT2, kern: 0.5)
  if let f = frac {
    segBar(c, x: x + 18, y: y + h - 20, w: w - 36, h: 6, n: 26, frac: f, color: st == .normal ? barColor : edge, marker: marker)
  }
}

func save(_ c: CGContext, _ name: String) {
  let img = c.makeImage()!
  let d = CGImageDestinationCreateWithURL(URL(fileURLWithPath: "\(OUT)/\(name).png") as CFURL, "public.png" as CFString, 1, nil)!
  CGImageDestinationAddImage(d, img, nil); CGImageDestinationFinalize(d)
}

// ================================================================ sayfalar

let G = Gauge(cx: 226, cy: 246, rIn: 136, rOut: 158, n: 60)
let CX: F = 430, CW: F = 350, CH: F = 108
let CYS: [F] = [66, 182, 298]

// MOTOR
do {
  let c = newCtx(W, H); background(c)
  topBar(c, "MOTOR", gps: "14:35", batt: "13.8")
  gaugeTicks(c, G, labels: ["0", "1", "2", "3", "4", "5", "6", "7", "8"], minorPerMajor: 4, redFrom: 0.8125)
  gaugeArc(c, G, frac: 3450 / 8000, color: rpmColor, redFrom: 0.8125)
  text(c, "RPM", G.cx, 178, sf(14), TXT2, align: 1, kern: 3)
  text(c, "3450", G.cx, 232, din(92), TXT, align: 1)
  // gaz
  text(c, "GAZ", G.cx - 64, 290, sf(11.5), TXT2, kern: 1.6)
  segBar(c, x: G.cx - 64, y: 302, w: 128, h: 6, n: 16, frac: 0.23, color: ACC)
  text(c, "23", G.cx + 64, 290, din(17), TXT, align: 2)
  // hiz yayin altinda
  text(c, "78", G.cx - 6, 372, din(46), TXT, align: 2)
  text(c, "km/h", G.cx + 2, 380, sf(15), TXT2)
  card(c, x: CX, y: CYS[0], w: CW, h: CH, icon: iconTurbo, label: "MAP", value: "142", unit: "kPa", frac: 142 / 250.0, marker: 0.4)
  card(c, x: CX, y: CYS[1], w: CW, h: CH, icon: { c, x, y, h in iconThermo(c, x, y, h, waves: true) }, label: "CLT", value: "88", unit: "°C", frac: 28 / 60.0)
  card(c, x: CX, y: CYS[2], w: CW, h: CH, icon: { c, x, y, h in iconThermo(c, x, y, h, waves: false) }, label: "IAT", value: "41", unit: "°C", frac: 41 / 80.0)
  tabs(c, active: 0)
  save(c, BEYAZ ? "v2_1_motor_beyaz" : "v2_1_motor")
}

// HARITA
do {
  let c = newCtx(W, H); background(c)
  topBar(c, "HARİTA", gps: "14:35", batt: "13.8")
  gaugeTicks(c, G, labels: ["0", "10", "20", "30", "40"], minorPerMajor: 5, redFrom: nil)
  gaugeArc(c, G, frac: 18.5 / 40, color: accColor, redFrom: nil)
  text(c, "AVANS", G.cx, 178, sf(14), TXT2, align: 1, kern: 3)
  let w = text(c, "18.5", G.cx - 8, 232, din(92), TXT, align: 1)
  text(c, "°", G.cx - 8 + w / 2 + 2, 206, din(40), TXT2)
  text(c, "BTDC", G.cx, 290, sf(12), TXT3, align: 1, kern: 2)
  text(c, "3450", G.cx - 6, 372, din(46), ACC, align: 2)
  text(c, "rpm", G.cx + 2, 380, sf(15), TXT2)
  card(c, x: CX, y: CYS[0], w: CW, h: CH, icon: iconVE, label: "VE", value: "72", unit: "%", frac: 0.72)
  card(c, x: CX, y: CYS[1], w: CW, h: CH, icon: iconInj, label: "INJ PW", value: "4.85", unit: "ms", frac: 4.85 / 15)
  card(c, x: CX, y: CYS[2], w: CW, h: CH, icon: iconInj, label: "INJ DUTY", value: "84", unit: "%", frac: 0.84, st: .warn)
  tabs(c, active: 1, alarm: -1)
  save(c, "v2_2_harita")
}

// YAKIT
do {
  let c = newCtx(W, H); background(c)
  topBar(c, "YAKIT", gps: "14:35", batt: "13.8")
  gaugeTicks(c, G, labels: ["0", "10", "20", "30"], minorPerMajor: 5, redFrom: nil)
  gaugeArc(c, G, frac: 8.4 / 30, color: accColor, redFrom: nil)
  text(c, "ANLIK TÜKETİM", G.cx, 178, sf(13), TXT2, align: 1, kern: 2.4)
  text(c, "8.4", G.cx, 232, din(92), TXT, align: 1)
  text(c, "L/100 km", G.cx, 290, sf(15), TXT2, align: 1)
  fill(c, rr(G.cx - 44, 358, 88, 26, 13), WARN, 0.16)
  stroke(c, rr(G.cx - 44, 358, 88, 26, 13), WARN, 1, 0.7)
  text(c, "TAHMİNİ", G.cx, 371, sf(12, "Bold"), WARN, align: 1, kern: 1.6)
  card(c, x: CX, y: CYS[0], w: CW, h: CH, icon: iconFuel, label: "HARCANAN", value: "12.60", unit: "L", frac: nil)
  card(c, x: CX, y: CYS[1], w: CW, h: CH, icon: iconAvg, label: "ORTALAMA", value: "9.1", unit: "L/100", frac: nil)
  card(c, x: CX, y: CYS[2], w: CW, h: CH, icon: iconRoad, label: "YOL", value: "138.4", unit: "km", frac: nil)
  tabs(c, active: 2, alarm: 1)
  save(c, "v2_3_yakit")
}

// DURUM
do {
  let c = newCtx(W, H); background(c)
  topBar(c, "DURUM", gps: "14:35", batt: "13.8")
  let lights = ["Çalışıyor", "Marş", "Marş sonrası", "Uyarı", "Hızlanma zeng.", "Yavaşlama", "WBO2 ısıtıcı", "Rölanti", "Kapalı çevrim"]
  let on: Set<Int> = [0, 7]
  for (i, s) in lights.enumerated() {
    let col0 = i % 3, row = i / 3
    let x = 24 + F(col0) * 124, y = 70 + F(row) * 52
    let isOn = on.contains(i)
    fill(c, rr(x, y, 116, 42, 12), isOn ? 0x0E2A1C : CARD)
    stroke(c, rr(x + 0.5, y + 0.5, 115, 41, 11.5), isOn ? 0x1F6B43 : CARD_EDGE, 1)
    if isOn { glowLayer(c, sigma: 4, alpha: 0.9) { g in fill(g, circ(x + 16, y + 21, 4.5), OK) } }
    fill(c, circ(x + 16, y + 21, 4.5), isOn ? OK : 0x2A3038)
    text(c, s, x + 28, y + 21, sf(12, isOn ? "Semibold" : "Regular"), isOn ? TXT : TXT2)
  }
  // canli bag kalitesi
  fill(c, rr(24, 236, 364, 160, 16), CARD); stroke(c, rr(24.5, 236.5, 363, 159, 15.5), CARD_EDGE, 1)
  text(c, "ECU BAĞLANTISI", 44, 262, sf(13), TXT2, kern: 1.8)
  fill(c, circ(364, 262, 5), OK)
  for (k, (l, v)) in [("PAKET", "15320"), ("KAYIP", "2"), ("ARTIK", "0")].enumerated() {
    let x = 44 + F(k) * 112
    text(c, v, x, 318, din(34), TXT)
    text(c, l, x, 350, sf(11.5), TXT3, kern: 1.6)
  }
  text(c, "10 paket/sn", 44, 378, sf(12), TXT3)
  // tablo
  fill(c, rr(404, 66, 376, 330, 16), CARD); stroke(c, rr(404.5, 66.5, 375, 329, 15.5), CARD_EDGE, 1)
  let rows = [("TPS HAM", "38", ""), ("VE", "72", "%"), ("EGO", "100", "%"), ("ISINMA", "100", "%"), ("AVANS", "18.5", "°"),
              ("BARO", "100.0", "%"), ("GAMMA", "104.2", "%")]
  for (i, r) in rows.enumerated() {
    let y = 86 + F(i) * 44
    if i % 2 == 1 { fill(c, rr(412, y - 2, 360, 40, 8), 0x11151A) }
    text(c, r.0, 430, y + 18, sf(13.5), TXT2, kern: 1.4)
    text(c, r.1, 732, y + 18, din(24), TXT, align: 2)
    text(c, r.2, 738, y + 19, sf(13), TXT2)
  }
  tabs(c, active: 3)
  save(c, "v2_4_durum")
}
print("maketler: \(OUT)")
