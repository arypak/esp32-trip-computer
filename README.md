# ESP32 Trip Computer

![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue) ![ESP32-S3](https://img.shields.io/badge/ESP32--S3-Arduino-e7352c) ![Display: DWIN 4.3"](https://img.shields.io/badge/display-DWIN%204.3%22-orange)

A trip computer for cars with a Spark Core-8 (VEMS) engine ECU. It reads live engine data over USB and shows it on a 4.3"
DWIN touch display, together with GPS, a performance meter and data logging. It runs on an ESP32-S3 on a custom carrier
board; the firmware, the display design and the PCB are all in this repository. It was developed for the author's Ford
Sierra, and the boot animation shows that car.

**Türkçe:** [README.tr.md](README.tr.md)

| | |
|---|---|
| ![Engine page](docs/screenshots/motor.png) | ![Fuel page](docs/screenshots/yakit.png) |
| ![Trip page](docs/screenshots/yolculuk.png) | ![Performance page](docs/screenshots/performans.png) |

*Previews rendered on a Mac from the generated display files; the values are examples. The user interface is in Turkish.*

## Features

- **Six pages:** MOTOR (rpm, boost/vacuum, coolant and intake air temperature), HARİTA (tuning map: ignition advance, VE,
  injectors), YAKIT (instant and average fuel consumption), YOLCULUK (trip: compass, altitude, distance and direction home,
  sunrise/sunset, weather), PERFORMANS (performance meter) and DURUM (ECU diagnostics).
- **Fuel calibration:** consumption is computed from the injector pulse width. After refuelling you type in the litres
  from the pump and the device corrects its own estimate; partial fill-ups count too. The YAKIT page shows the range left
  in the tank and what this tank's fuel has cost so far.
- **Alarms:** values turn yellow near a limit and flash red beyond it, with the display's own buzzer and an optional red
  warning LED. A red alarm lasts until the value is back in range; there is no snooze. Shift light at the rev limit. All
  limits are set on the screen.
- **Service reminder:** enter the car's odometer once and GPS keeps counting; set the next service by kilometres and month.
  It takes no space on the gauges: a few seconds' notice at power-up when the service is near or due, and a line on the
  DURUM > SİSTEM page.
- **GPS performance meter (10 Hz):** 0-100 and 100-200 km/h, 201 m (1/8 mile) and 402 m (1/4 mile), braking distance,
  lap timer, G-meter.
- **Data logging:** one row per ECU frame (10 Hz), about 7 hours on the board's flash; the oldest drives are deleted when
  it fills up. Logs download from a browser as Excel (CSV), MegaLogViewer or GPX files.
- **Drive charts on the phone:** every recording gets a summary (duration, distance, top speed, rpm, coolant and boost,
  fuel used) and opens as charts of rpm, speed and coolant (other channels on demand) with the GPS track coloured by
  speed. A cursor shows the values at any moment. No internet needed: it works over the device's own WiFi.
- **Wireless updates:** both the ESP32 firmware (OTA) and the display files go over WiFi, so the display needs no SD card.
  Only changed 32 KB blocks are written, and each one is read back and verified.
- **Self-recovery:** a watchdog restarts the device if the firmware hangs, and a WiFi update that restarts within its first
  60 seconds is rolled back to the previous version automatically.
- **System check:** a DURUM > SİSTEM page shows at a glance whether the firmware, the ECU link, GPS, WiFi, log storage, the outside
  sensor and the sensor inputs work, with buttons to test the warning LED and the buzzer. Settings can be downloaded from and
  uploaded to the web page, for example to move them to a new board.
- **Night mode:** the sun's elevation is computed from the GPS position and time; the display dims after dusk.
- **Weather** over WiFi (Open-Meteo), and an optional BME280 for outside temperature and pressure. Up to three
  networks are saved, for example the home WiFi and the phone's hotspot; the first one in the list that is in range
  is used, so updates from home keep working while the phone's hotspot covers the road.
- **Units:** metric or US; seven-colour palette.
- **No DGUS needed:** DWIN's own display tool runs only on Windows. Here every display file (backgrounds, icons, touch and
  display tables, boot animation) is generated from code on macOS with Swift and Python.

## Hardware

| Part | Notes |
|---|---|
| ESP32-S3 N16R8 dev board (44 pins, dual USB-C) | 16 MB flash: two firmware slots for OTA plus 9.9 MB for logs |
| DWIN DMG80480C043_01WTC | 4.3", 800×480, capacitive touch, T5L processor. Datasheet on DWIN's website |
| u-blox NEO-M8N GPS (GY-GPS6MV2 board) | UBX NAV-PVT, 5 Hz (10 Hz while timing) |
| Spark Core-8 R2 ECU (VEMS 1.2.11) | Its FT232R USB cable plugs into the ESP32-S3's USB host |
| Carrier board v2-S3 R2 | 2 layers, 94.6 × 99.2 mm, all through-hole. Details in [hardware/](hardware/) |
| Case and display bezel | 3D printed, draft. [enclosure/](enclosure/) |

## Repository layout

| Folder | Contents |
|---|---|
| [`firmware/trip_computer`](firmware/trip_computer) | Main firmware |
| [`firmware/libraries/SparkEcu`](firmware/libraries/SparkEcu) | Shared library: ECU, GPS, performance meter, sun/distance/barometer maths, with tests that run on a Mac |
| [`firmware/legacy`](firmware/legacy) | Earlier versions: ESP32 with a 2.8" TFT, OLED, first experiments |
| [`display`](display) | DWIN display file generator (`uretici/`), design drafts, the first DGUS experiment |
| [`hardware`](hardware) | PCB: Gerbers, EasyEDA Pro project, assembly guide, parts and shopping lists |
| [`enclosure`](enclosure) | Board case and display bezel (STL) |

## Building and flashing

You need [arduino-cli](https://arduino.github.io/arduino-cli/) and Espressif's ESP32 Arduino core (3.3.x).

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB" --libraries firmware/libraries --build-path build/pcb firmware/trip_computer
```

- Flash the first time over USB, through the ESP32's "COM" USB-C port. After that, over WiFi: turn on
  AYARLAR > BAĞLANTI > KABLOSUZ GÜNCELLEME (settings > connection > wireless update) on the display, then run
  `display/uretici/ota_yukle.sh build/pcb trip.local --onay`. The script waits until the new version has confirmed itself.
- Bench test without an ECU (ESP32-S3 Super Mini, display on GPIO4/5): FQBN
  `esp32:esp32:esp32s3:CDCOnBoot=cdc,PartitionScheme=min_spiffs`, plus
  `--build-property "compiler.cpp.extra_flags=-DSUPER_MINI"`. The demo is switched on under AYARLAR > GÖSTERGE.
- With the Arduino IDE, copy `firmware/libraries/SparkEcu` into the IDE's `libraries` folder.

### Display files

Needs macOS with the Xcode command line tools (Swift) and Python 3 with Pillow.

```bash
cd display/uretici
./uret.sh /tmp/dwin                          # generate all display files into /tmp/dwin/DWIN_SET
./kart_yaz.sh "/Volumes/NO NAME" /tmp/dwin   # write them to the SD card
python3 wifi_yaz.py /tmp/dwin trip.local   # or without an SD card, over WiFi (in update mode)
```

`uret.sh` also rewrites the address table the firmware uses (`firmware/trip_computer/dwin_arayuz.h`).

### Tests

```bash
firmware/libraries/SparkEcu/test/perf_test.sh
firmware/libraries/SparkEcu/test/hesap_test.sh
```

## Status

Work in progress. The firmware and the display run on the bench (ESP32-S3 Super Mini with the DWIN display). The carrier
board has been manufactured but not yet assembled and tested, and nothing has been tested in the car or with a live GPS
yet. Self-recovery is not yet tested on hardware. The board's sensor inputs (such as oil pressure and temperature) are not
read by the firmware yet.

The user interface, code comments and the detailed documents (assembly guide, parts and shopping lists) are in Turkish.

## Warning

This device connects to the car's electrical system. A wrong connection can damage the car's or the device's electronics.
Use it at your own risk; as the license says, it comes with no warranty.

## License

Everything in this repository (firmware, display generator, PCB and enclosure designs, documentation) is licensed under the
[GNU GPL v3 or later](LICENSE). You may use, modify and share it. If you distribute it or a modified version, you must keep the
copyright notice and release the source under the same license.

© 2026 Arda
