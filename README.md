# Scanner

[![CI](https://github.com/lazyGeeek/3DScanner_STM32/actions/workflows/ci.yml/badge.svg)](https://github.com/lazyGeeek/3DScanner_STM32/actions/workflows/ci.yml)

A hand-held 3D scanner. An STM32F411 "BlackPill" reads a GY-86 (MPU6050
accelerometer and gyroscope, HMC5883L magnetometer, MS5611 barometer) and an
HC-SR04 ultrasonic rangefinder, estimates its own position and orientation,
and streams them over USB, Wi-Fi and radio. The Visualizer draws the path and
the points the rangefinder hits in 3D.

```
 GY-86 ──I2C──┐                       ┌── USB (virtual COM port) ─────────┐
 HC-SR04 ─────┤ STM32F411             ├── ESP-01 ~~ Wi-Fi / UDP ~~~~~~~~~~┤ Visualizer
              │  fusion at 200 Hz ────┤                                   │ (PC)
              └───────────────────────└── HC-12 ~~ 433 MHz ~~ HC-12 + USB-UART
```

| Folder | What |
| --- | --- |
| `Device/` | Firmware (STM32CubeMX project, HAL). Application code in `Device/App/`. |
| `Shared/` | C99 code built into both: the wire protocol, sensor conversions and the navigation (fusion). |
| `Visualizer/` | The PC application (C++23, SDL3, OpenGL, Dear ImGui), with a built-in simulator. |
| `Docs/`, `Images/` | Datasheets and pictures. |

The Visualizer uses three libraries as git submodules, in `Visualizer/external/`:
[Window](https://github.com/lazyGeeek/Window) (branch `SDL3`),
[UI](https://github.com/lazyGeeek/UI) and
[OpenGL](https://github.com/lazyGeeek/OpenGL).

> **Status.** Nothing here has run on real hardware yet. The firmware builds;
> the protocol, fusion and links are covered by tests on the PC, and the
> simulator runs the same fusion code as the firmware. Expect to adjust things
> (the magnetometer axes in particular, see below) on the first real board.

## Wiring

| Part | Pin | BlackPill | Notes |
| --- | --- | --- | --- |
| GY-86 | VCC_IN / GND | 5V / G | or 3.3V to the 3.3V pin |
| | SCL / SDA | **B6 / B7** | I2C1, 400 kHz (as in `Images/Schema.jpg`) |
| HC-SR04 | VCC / GND | 5V / G | |
| | Trig | A4 | |
| | Echo | **A1** | moved from A3 (now USART2). 5 V tolerant input; a 1 k / 2 k divider is still the safer choice |
| ESP-01 | TX / RX | A10 / A9 | USART1, 115200. Crossed: ESP TX → A10 (RX) |
| | VCC, CH_PD (EN) | 3.3 V | **own 3.3 V regulator**: it draws ~300 mA peaks, more than the BlackPill's regulator gives |
| | GND | G | common ground |
| HC-12 | TXD / RXD | A3 / A2 | USART2, 9600. Crossed: HC-12 TXD → A3 (RX) |
| | VCC / GND | 5V / G | |
| | SET | not connected | |
| LED | | C13 | slow blink: running; fast: keep still (gyro calibration); very fast: no IMU |

`Images/Schema.jpg` shows the original wiring; the changes are Echo (A3 → A1)
and the two radios.

On the PC side of the radio link, a second HC-12 goes on a USB-UART adapter
(3.3 V or 5 V logic): HC-12 TXD → adapter RXD, RXD → TXD, VCC → 5 V, GND → GND.
Both HC-12s must use the same settings; the factory default (9600 baud, FU3,
channel 1) works as is.

## Building the Visualizer

Needs CMake 3.27 or later, Ninja, Clang (or GCC) with C++23, Python 3 and the
usual X11/Wayland development packages for SDL3.

```sh
git submodule update --init --recursive
cd Visualizer
python3 thirdparty/build_dependencies.py   # SDL3, ImGui, GLEW... (once)
cmake --preset release
cmake --build --preset release
./bin/x86_64/linux/Release/Visualizer --simulate
```

Presets: `debug`, `release`, `tests`, `asan`, `tsan`, `coverage`. Outputs go to
`bin/<arch>/<os>/<config>`. Run the tests with:

```sh
cmake --preset tests && cmake --build --preset tests && ctest --preset tests
```

CI (`.github/workflows/ci.yml`) runs the `tests`, `asan` and `tsan` presets,
builds `release` and runs it on a virtual display against the simulator, and
builds the firmware in Debug and Release.

Command line: `--simulate` connects to the simulator at start;
`--frames N --screenshot out.ppm` renders N frames and saves the last one
(for smoke tests).

**Linux:** the OpenGL library loads functions with GLEW, which needs a GLX
context, so the Visualizer asks SDL for X11 first (on Wayland desktops that is
XWayland). Set `SDL_VIDEO_DRIVER=x11` if another driver gets picked.

## Building the firmware

Needs the [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
(`arm-none-eabi-gcc` on the `PATH`), CMake and Ninja.

1. Set the Wi-Fi network (or the access-point mode) in `Device/App/app_config.h`.
2. Build:
   ```sh
   cd Device
   cmake --preset Release
   cmake --build --preset Release
   ```
3. Flash `build/Release/Scanner.elf` with an ST-Link (STM32CubeProgrammer,
   `st-flash`, or the IDE you use).

`Device/Scanner.ioc` matches the code: regenerating with STM32CubeMX keeps the
application, which lives in `Device/App/` and in the `USER CODE` sections.

## Using it

1. Power the scanner and **keep it still for 2 s** (fast LED blink): it
   measures the gyroscope bias and the gravity it reads.
2. In the Visualizer's **Connection** panel pick a link and press *Connect*:
   - **USB**: the board's virtual COM port (`/dev/ttyACM*`, `COMx`).
   - **Wi-Fi**: the UDP port (4210). The ESP-01 broadcasts until the
     Visualizer answers, then talks to it directly. Allow UDP 4210 through the
     PC's firewall. In access-point mode, join the `Scanner` network first.
   - **Radio**: the USB-UART adapter's port, at the HC-12's baud rate. The
     radio carries compact frames (pose and distance, 10 per second).
   - **Simulator**: no hardware; a scanner moving through a 5 × 4 m room.
3. **Calibrate the magnetometer** once per build of the device (Calibration
   panel): *Start collecting*, turn the scanner slowly through every
   direction until coverage is near 100 %, then *Apply and save*. The
   Visualizer stores it and sends it on every connect. Without it the heading
   can be off by tens of degrees, and the path drifts sideways.
4. Press **Reset pose** where you want the origin, then scan: point the
   scanner (its X axis, where the HC-SR04 faces) at surfaces and move slowly,
   **pausing for a moment every few seconds**.
5. *Calibrate gyro* (device still) again after the board has warmed up.

### Checking the magnetometer axes

Boards differ in how the HMC5883L sits relative to the MPU6050. With the
scanner flat, turn it slowly to the left: the yaw in the Telemetry panel must
increase, and pointing the scanner's X axis north must read about 0°. If yaw
moves the wrong way or jumps, change `APP_MAG_AXIS_MAP` in
`Device/App/app_config.h` (and the simulator's `scanner_gy86_mag_to_imu` in
`Shared/src/sensors.c` if you want it to match).

## How it works

- **Fusion** (`Shared/src/navigation.c`, the same code on the device and in the
  simulator): a Madgwick filter gives the orientation; gravity is removed from
  the acceleration in the world frame (x north, y west, z up), which is
  integrated twice into velocity and position.
  - *Zero-velocity updates*: when the sensors say the device is still, the
    velocity is reset to zero. This is what keeps the position usable.
  - The accelerometer corrects the tilt only while still. During a move the
    (bias-corrected) gyroscope carries it, because a gentle push is
    indistinguishable from a tilt and each degree of tilt error leaks
    0.17 m/s² of gravity into the position.
  - The gyroscope bias is measured at power-up and then tracked while still.
  - Height comes from the barometer (averaged reference, complementary filter).
- **Protocol** (`Shared/include/scanner/protocol.h`): binary frames, COBS
  framed with a CRC-16, the same on every link. The device sends `STATE`
  (80 bytes) or `STATE_COMPACT` (28 bytes), `INFO` and `ACK`; the Visualizer
  sends `HELLO`, `RESET_POSE`, `CALIBRATE_GYRO`, `SET_MAG_CAL`, `SET_STREAM`.
- **Firmware** (`Device/App/`): the I2C transfers time out, a stuck bus is
  recovered, and a sensor that stops answering is set up again every second;
  the HC-SR04 is timed by interrupts; the UARTs and USB have queues. The main
  loop never blocks.

## Accuracy

Position comes from integrating a consumer accelerometer, so its error grows
with the square of time. In the simulator (realistic noise and bias, a
calibrated magnetometer) the first leg of the scripted path ends about 0.4 m
short, and the path keeps its shape and stays bounded over 40 s. Real sensors will be worse. To get the most out
of it: calibrate, move smoothly, stop often (each stop zeroes the velocity),
and reset the pose often. The orientation (better than 1° in the simulator)
and the rangefinder are much more reliable than the position.

## Known issues

- The Windows code paths (serial port, sockets) are written but haven't been
  compiled.
