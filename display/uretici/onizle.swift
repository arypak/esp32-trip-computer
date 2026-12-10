// Sierra Trip Computer - https://github.com/arypak/sierra-trip-computer
// Copyright (C) 2026 Arda
// SPDX-License-Identifier: GPL-3.0-or-later

// DWIN sayfasini Mac'te taklit eder: arka plan + kontroller (14ShowFile sirasiyla) + ornek VP degerleri.
// Kullanim: swift onizle.swift <build_klasoru> <sayfa> <cikis.png> [VP=deger ...]  (VP onaltilik, deger ondalik)
// Sanatsal degisken: bastaki sifirlar gosterilmez varsayildi (donanimda dogrulanacak).
import AppKit

let a = CommandLine.arguments
let build = a[1], page = Int(a[2])!, out = a[3]
var vals: [Int: Int] = [:]
for kv in a.dropFirst(4) { let p = kv.split(separator: "="); vals[Int(p[0], radix: 16)!] = Int(p[1])! }

let j = try! JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: "\(build)/kontroller.json"))) as! [String: Any]
let pages = j["pages"] as! [[String: Any]]
let ctls = (pages.first { ($0["page"] as! Int) == page }?["controls"] as? [[String: Any]]) ?? []
let digits = j["digits"] as! [String: [String: Any]]

func img(_ path: String) -> NSImage { NSImage(contentsOfFile: path)! }
let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: 800, pixelsHigh: 480, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
NSGraphicsContext.saveGraphicsState()
let g = NSGraphicsContext(bitmapImageRep: rep)!
NSGraphicsContext.current = g
func drawAt(_ im: NSImage, _ x: Int, _ y: Int) {
  im.draw(in: NSRect(x: CGFloat(x), y: CGFloat(480 - y) - im.size.height, width: im.size.width, height: im.size.height))
}
drawAt(img("\(build)/32/\(page).png"), 0, 0)
func c565(_ v: Int) -> NSColor { NSColor(srgbRed: CGFloat((v >> 11) & 31) / 31, green: CGFloat((v >> 5) & 63) / 63, blue: CGFloat(v & 31) / 31, alpha: 1) }

for c in ctls {
  let t = c["type"] as! String
  let vp = c["vp"] as! Int
  let v = vals[vp] ?? 0
  switch t {
  case "varicon":
    let vmin = c["vmin"] as! Int, vmax = c["vmax"] as! Int
    if v >= vmin && v <= vmax {
      let i0 = c["iconmin"] as! Int, i1 = c["iconmax"] as! Int
      let id = i0 + Int((Double(v - vmin) / Double(max(1, vmax - vmin)) * Double(i1 - i0)).rounded())
      drawAt(img("\(build)/40/\(id).png"), c["x"] as! Int, c["y"] as! Int)
    }
  case "art":
    let set = digits[c["set"] as! String]!
    let w = set["w"] as! [Int], icon0 = set["icon0"] as! Int
    let dec = c["dec"] as! Int
    var s = String(abs(v))
    if dec > 0 { while s.count <= dec { s = "0" + s }; s.insert(".", at: s.index(s.endIndex, offsetBy: -dec)) }
    if v < 0 { s = "-" + s }
    let idx = s.map { ch -> Int in ch == "-" ? 10 : ch == "." ? 11 : Int(String(ch))! }
    let total = idx.reduce(0) { $0 + w[$1] }
    var x = (c["align"] as! Int) == 1 ? (c["x"] as! Int) - total : (c["x"] as! Int)
    for i in idx { drawAt(img("\(build)/40/\(icon0 + i).png"), x, c["y"] as! Int); x += w[i] }
  case "bar":
    let xs = c["xs"] as! Int, ys = c["ys"] as! Int, xe = c["xe"] as! Int, ye = c["ye"] as! Int
    let vmin = c["vmin"] as! Int, vmax = c["vmax"] as! Int
    c565(c["bg"] as! Int).setFill(); NSRect(x: xs, y: 480 - ye - 1, width: xe - xs + 1, height: ye - ys + 1).fill()
    let f = max(0, min(1, Double(v - vmin) / Double(vmax - vmin)))
    c565(c["fg"] as! Int).setFill(); NSRect(x: Double(xs), y: Double(480 - ye - 1), width: Double(xe - xs + 1) * f, height: Double(ye - ys + 1)).fill()
  default: break
  }
}
NSGraphicsContext.restoreGraphicsState()
try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: out))
