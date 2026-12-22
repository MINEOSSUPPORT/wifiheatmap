# WiFi Heatmap

![WiFi Heatmap](docs/screenshot.png)

A native Omarchy/Linux desktop app for visualising Wi-Fi signal coverage in a
3D building model. It works with **real** Wi-Fi data: live scans and signal
readings from NetworkManager (`nmcli`), plus your own on-site measurements.

## What it does

- **3D building coverage**: isometric 3D view of a 3-floor building
  (10 × 10 m per floor, 2.5 m each: basement, 1st floor, attic) with the saddle roof on top. Rotate with left-drag,
  zoom with the scroll wheel, switch floors with `1`/`2`/`3`.
- **Computed RF heatmap**: log-distance path loss with per-floor attenuation,
  computed from the placed access points. Clearly a model — not invented
  measurements.
- **Real signal measurement**: click anywhere on the 2D floor plan to record
  the live RSSI at that position (dBm from the active connection, or the
  strongest scanned network). Drag an AP marker in the 2D plan to reposition it;
  the coverage model updates immediately.
- **Model + measurements blended**: IDW interpolation of your recorded samples
  is blended over the computed coverage, so the heatmap becomes more accurate
  the more points you measure.
- **Live network panel**: currently connected SSID, signal dBm/percent, band,
  channel, rate, plus nearby networks sorted by signal strength.
- **Generic**: works with any Wi-Fi network; default APs place the FRITZ!Box in the middle of the 1st floor and the
  repeater on the attic (top floor); both are fully editable.
- **Sessions**: AP positions, samples, floor and view options are saved
  atomically to `~/.config/wifiheatmap/session.json`.
- **No fake data**: if Wi-Fi is unavailable, the app says so clearly instead of
  showing synthetic readings.

## Shortcuts

| Key | Action |
| --- | --- |
| `R` / `Ctrl+R` | Rescan Wi-Fi networks |
| `S` | Toggle simulation / measurements-only view |
| `1` / `2` / `3` | Ground floor / 1st floor / Attic |
| `C` | Clear measurement samples |
| `Ctrl+S` | Save session |
| `?` / `F1` | Shortcut help overlay |
| `Q` / `Ctrl+W` | Quit |

## Building and testing

```sh
./bin/build
./bin/test
```

Requires Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-svg`, `qt6-wayland`) and
`networkmanager` for `nmcli`. No `sudo` is needed for scanning.

Install for the current user so it appears in the Omarchy launcher
(`Super + Space`):

```sh
cmake --install build --prefix ~/.local
```

## How the coverage is computed

For each 1 × 1 m grid cell on each floor, the strongest access point is chosen
from the log-distance path-loss model (free-space loss at 1 m, indoor path-loss
exponent 3.0, 15 dB attenuation per floor between AP and target). Measured
samples on that floor are interpolated with inverse-distance weighting and
blended with the model. This gives a useful planning estimate; for certified
RF surveys, use calibrated measurement hardware.

## References

Design and RF ideas were informed by open-source projects including
[Valeronoi](https://github.com/ccoors/Valeronoi),
[WifiMapLinux](https://github.com/thongor77/WifiMapLinux),
[rfmap](https://github.com/saalineo/rfmap),
[Ondalux Heatmap](https://github.com/auchavez98/ondalux-heatmap),
[SpectraLens](https://github.com/xdr7/SpectraLens),
[WifiScannerLinux](https://github.com/dl5rcw/WifiScannerLinux),
[QWi-Fi](https://github.com/oclay1st/QWi-Fi) and
[Y-Fi](https://github.com/Antonovvv/Y-Fi).

## Windows version

A standalone Windows build is available at `windows/wifiheatmap.exe` (also copied
to `~/Desktop/wifiheatmap.exe` on this machine). It is a single 64-bit `.exe`
with no extra runtime or installer needed — just copy it to your Windows PC and
double-click. It uses the same 3-floor + saddle-roof model and RF heatmap, and
reads real Wi-Fi data via `netsh wlan` (live scan every 8 s, `R` to rescan).
Session data is saved to `%APPDATA%\WiFiHeatmap\session.json`.

Rebuild on Linux with `windows/build.sh` (requires `mingw-w64-gcc`).

## Linux AppImage

`dist/wifiheatmap-x86_64.AppImage` (rebuilt with `packaging/build-appimage.sh`)
bundles Qt 6 and its QML modules/plugins. On systems without `libfuse2`, run
it with `./wifiheatmap-x86_64.AppImage --appimage-extract-and-run`.
