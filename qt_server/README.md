# CPU Monitor — Qt UDP Server

Qt app that listens on `udp://127.0.0.1:<port>` for JSON lines from the client and renders live charts.

## Features
- Total line + one line per CPU core (auto-detected).
- Wheel zoom (factor editable), reset zoom.
- Window length (seconds) for X axis.
- Auto Y scale (with smart headroom) or manual Y max.
- Smoothing (EMA α=0.2 / α=0.5 / Off).
- Alerts: highlight if `total > X%` for `N` seconds.
- Dark/Light theme toggle.
- Export PNG/CSV (CI-friendly, no dialogs).
- Handy hotkeys.

## Build
### Qt 5 (default on many Ubuntu versions)
```bash
sudo apt install -y qtbase5-dev libqt5charts5-dev qttools5-dev
cd qt_server_pro
mkdir -p build && cd build
cmake -DBUILD_TESTS=ON ..
make -j
```

### Qt 6 (if you prefer)
- Change `find_package`/targets in `CMakeLists.txt` to `Qt6::…`.
- Install: `qt6-base-dev qt6-charts-dev qt6-tools-dev`.

## Run
```bash
./QtUdpCpuServerPro --port=1234 --window=300
```
Start **server first**, then launch the client (in another terminal):
```bash
../c_client/udp_client
```

## Controls / Shortcuts
- **Toolbar**
  - `Window (s)` — X-axis window (10…3600).
  - `Smoothing` — Off / EMA(0.2) / EMA(0.5).
  - `Show Total` — toggle total series.
  - `Cores` list — per-core visibility.
  - `Auto Y` / `Y max`.
  - `Alert > [X]% for [N] s`.
  - `Dark` — theme toggle.
  - `Export PNG` / `Export CSV`.
  - `Zoom` — wheel zoom factor (e.g., 1.15).
- **Hotkeys**
  - `Space` Pause/Resume
  - `E` Export PNG
  - `Ctrl+S` Export CSV
  - `C` Clear
  - `T` Toggle Show Total
  - `Ctrl+D` Dark/Light
  - `+` Increase Window
  - `-` Decrease Window
  - `R` Reset Zoom

## Exports in CI (no dialogs)
Set these env vars before running the app to bypass save dialogs:
```bash
export CI_SAVE_PNG=/tmp/qt_cpu_graph.png
export CI_SAVE_CSV=/tmp/qt_cpu_data.csv
```

## Tests (Qt Test, offscreen)
```bash
cd qt_server_pro/build
QT_QPA_PLATFORM=offscreen ./qt_server_tests
# or
QT_QPA_PLATFORM=offscreen ctest -V
```

## Coverage (optional)
Enable in CMake:
```cmake
option(COVERAGE "Enable coverage" ON)
```
Rebuild, run tests, then:
```bash
sudo apt -y install lcov
cd build
lcov --capture --directory . --base-directory .. --output-file server_raw.info
lcov --extract server_raw.info '*/qt_server_pro/*.cpp' --output-file server.info
genhtml server.info --output-directory out_cov_server
```

## Protocol
One JSON object per UDP datagram + newline:
```json
{"ts":1696500000,"total":72.34,"per_core":[66.2,70.5,74.1,78.0]}
```

## Notes
- Use `-platform offscreen` (or `QT_QPA_PLATFORM=offscreen`) to run tests headless.
- Server tolerates late arrival of `per_core`; it creates core series dynamically.

