# Carrier board v2-S3 (R2)

Brings the ESP32-S3 dev board, the DWIN display, the GPS module and the ECU's USB cable together. Two layers,
94.61 × 99.19 mm, all through-hole parts (hand assembly). M3 holes in the corners, 87.6 × 92.2 mm centre to centre.

![Board](images/s3-kart.png)

## Files

| File | Contents |
|---|---|
| [`gerber/esp32-trip-computer_v2_s3_r2_gerber.zip`](gerber) | Manufacturing files. Upload as they are: 2 layers, 1.6 mm, 1 oz copper, HASL |
| [`easyeda/esp32-trip-computer_v2_s3_r2.epro`](easyeda) | EasyEDA Pro project (schematic and PCB) |
| [`dizgi-rehberi.md`](dizgi-rehberi.md) | Assembly guide (Turkish): ordering, soldering order, first power-up, every connection |
| [`parca-listesi.csv`](parca-listesi.csv) | Bill of materials (Turkish, opens in Excel) |
| [`alisveris-listesi.md`](alisveris-listesi.md) | Where to buy the parts in Turkey (November 2026 prices) |
| [`kagit-deneme-1e1.pdf`](kagit-deneme-1e1.pdf) | 1:1 pad print for a paper fit test |
| [`images/`](images) | Board render, drawing of the display connector |

## Connections

| Connector | Connects to | ESP32 pin |
|---|---|---|
| POWER (JST-XH 2-pin) | +12 V switched supply; 1 A slow-blow fuse in the cable | Fixed 5 V module (3 A) after 1N5819 and P6KE18A protection |
| USB1 (USB-A) | The ECU's FT232R USB cable | GPIO19/20 (USB host) |
| HMI (JST-XH 4-pin, right angle) | DWIN display: 5V, GND, RX, TX | 41 → display RX, 42 ← display TX (R15 = 1 kΩ) |
| GPS (1×4 female) | NEO-M8N module; supply 3.3 V or 5 V via JP1 | 18 ← module TX, 17 → module RX |
| OLED (1×4) | I2C: GND, VCC (3.3 V), SCL, SDA. Sensors such as a BME280 | 9 (SCL), 8 (SDA) |
| TEMP1, TEMP2, PRESS1, PRESS2 (JST-XH 2-pin) | Sensors; every channel has clamp diodes and a filter | 4, 5, 6, 7 |
| EXT (1×8) | 5V, GND, 2, 1, 38, 39, 40, 3V3. Warning LED on pin 2 | |
| J1 (1×14) | Legacy 2.8" SPI TFT; not needed with the DWIN display | 10–15, 21, 47 |

Notes:

- **The OLED connector starts with GND, VCC.** Most sensor modules start with VCC, GND. Don't plug a module straight in:
  wire it by the labels, or solder the wires into the holes (the assembly guide explains how).
- The resistor values on the sensor inputs depend on the sensor type; the options are in the assembly guide.
- The buzzer circuit (BZ1, Q1, R17, R18, D12) is left unpopulated: sound comes from the display's own buzzer.
- The display's serial line is 3.3 V: R15 = 1 kΩ, R16 unpopulated.

## Status

R2 has been manufactured but not yet assembled or tested. The design rule check (DRC) is clean, and the PCB netlist matches
the schematic (56 parts, 39 nets).
