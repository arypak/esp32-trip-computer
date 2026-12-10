# Case and display bezel

**Draft:** not yet printed or tested.

| Board case | Display bezel |
|---|---|
| ![Case](kutu-1-kapali-on.png) | ![Bezel](cerceve-1-on.png) |

| File | Contents |
|---|---|
| `kart-kutusu_tepsi.stl`, `kart-kutusu_kapak.stl` | Board case: tray and lid (the lid sits upside down, in print orientation). Outside 100.8 × 105.4 × 39.4 mm. Four M3 × 12 screws go in from below and clamp the tray, the board and the lid together |
| `ekran-cercevesi_taslak.stl` | Bezel that fits the DWIN display into the dashboard opening. The display is held from behind with four M3 × 6 screws |
| `ekran-cercevesi_deneme-halkasi.stl` | Thin ring for a quick fit test of the bezel outline |
| `kart.json` | Board component positions (mm) the case was designed around |
| `kutu-*.png`, `cerceve-*.png` | Renders |
| `ekran-boslugu-olcu-yerleri.jpg` | Where the dashboard opening was measured |

Notes:

- Car interiors get very hot: print in PETG or ASA.
- The clearance above the board (28 mm) is an estimate; it will be measured once the board is assembled.
- The buzzer holes in the lid are no longer needed: the board's buzzer is not fitted.
- The models are generated from Python code; those scripts are not in this repository yet.
