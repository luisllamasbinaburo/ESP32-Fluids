# Simulator

Runs the real Fluids sketch on a PC and generates the images of the main README.

## Build and run

Requires CMake and a C++17 compiler (Visual Studio 2022, GCC or Clang). From the repository root:

```
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
tools/simulator/build/Release/fluids_sim docs/images
```

With GCC or Clang the executable is `tools/simulator/build/fluids_sim`. The argument is the output folder.

## Output

| File | Content |
|---|---|
| `demo.gif` | The screen inside a StickC Plus frame: the curtain while the device swings left and right, then button B and the swirl |
| `curtain.gif` | The curtain emitter, screen only |
| `swirl.gif` | The swirl emitter, screen only |

Every run produces the same images: `random()` has a fixed seed.

## How it works

- `main.cpp` includes `Fluids.ino` and compiles `FluidSolver.cpp` unchanged.
- `fake/M5Unified.h` implements only what the sketch uses: a 135x240 display, a canvas, an IMU and two buttons.
- `fake/Arduino.h` provides `millis()`, `random()` with a fixed seed and an empty `Serial`.
- The tilt follows a script (`CurtainTilt`, `SwirlTilt`). The sketch only sees the accelerometer, as on the device.
- One sketch loop is one GIF frame, shown at 25 fps. The speed on the device depends on its frame rate.
- `GifWriter.h` encodes the frames, storing only the rectangle that changed since the previous frame.
