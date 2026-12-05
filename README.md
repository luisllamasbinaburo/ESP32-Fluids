<div align="center">

# 🌊 ESP32 Fluids

**Real-time fluid simulation on an M5StickC Plus. Pour ink into a box of fluid and tilt the device to stir it.**

[![Platform](https://img.shields.io/badge/platform-ESP32-orange.svg)](#-hardware)
[![Device](https://img.shields.io/badge/device-M5StickC%20Plus-FF6A13.svg)](#-hardware)
[![Framework](https://img.shields.io/badge/framework-Arduino-00979D.svg)](https://www.arduino.cc/)
[![License](https://img.shields.io/badge/license-AGPL--3.0-blue.svg)](LICENSE)

<img src="docs/images/demo.gif" alt="M5StickC Plus: ink pours from the top and swirls as the device swings, then a rotating jet at the centre draws spirals" width="240">

<sub>Simulated on a PC with the real sketch. On the device the speed depends on its frame rate.</sub>

</div>

---

A small box of fluid on the screen of an M5StickC Plus. An emitter pours ink into it, and the accelerometer
decides where the ink is pushed. The ink curls, folds and forms vortices by itself: nothing in the code draws
a swirl. They come out of solving the equations of an incompressible fluid, live, on a 45x80 grid.

The solver is Jos Stam's *Stable Fluids*, the classic method from games and visual effects. It never blows
up, whatever the time step, which is what makes it possible on a microcontroller.

## ✨ Features

- 🌀 Incompressible 2D fluid: diffusion, semi-Lagrangian advection and pressure projection.
- 📱 Tilt the device to push the ink.
- 🎨 Two emitters: a **curtain** of ink at the top and a **swirl**, a jet at the centre that turns around.
- 🖼️ Smooth image: the grid is scaled up to the full screen with bilinear interpolation and a "plasma" palette.
- 📐 The grid fits the screen: 3x3 pixels per cell (45x80 on the StickC Plus), bigger cells on bigger screens.
- 🖥️ PC simulator that runs the real sketch and generates the images of this README.

## 🖼️ Emitters

| Curtain | Swirl |
|:---:|:---:|
| <img src="docs/images/curtain.gif" alt="Ink falling from a row at the top, pushed left and right by the tilt" width="135"> | <img src="docs/images/swirl.gif" alt="A rotating jet at the centre of the screen drawing spirals of ink" width="135"> |
| A row of emitters near the top. The ink goes where the device is tilted. | A jet at the centre that turns around. Looks good even flat on a table. |

## 🧠 How it works

The fluid lives on a grid. Each cell stores a **velocity** (vx, vy) and a **density**, the amount of ink.
The outer ring of cells is the wall of the box. Every frame runs one step of the solver:

<img src="docs/images/solver-step.svg" alt="One solver step: add forces, diffuse, project, advect and project the velocity; then add ink, diffuse it and advect it with the velocity, fade and draw" width="100%">

- **Add forces.** The emitter adds ink and velocity to a few cells. The velocity follows the tilt.
- **Diffuse.** Viscosity spreads the velocity to the neighbours. It is solved *implicitly*: instead of
  pushing the value out (which explodes with big time steps), each cell is the value that, diffused
  backwards, gives the current one. That is a linear system, solved with a few Gauss-Seidel iterations.
- **Project.** A real liquid cannot be compressed: what flows into a cell must flow out. The solver computes
  the divergence of the velocity, solves a Poisson equation for the pressure and subtracts its gradient.
  This step is what turns a straight push into vortices.
- **Advect.** The fluid carries everything with it, including its own velocity. Instead of moving the values
  forward, each cell traces the velocity *back* in time and takes the bilinear interpolation of what was
  there (semi-Lagrangian advection). It never creates values bigger than the ones it reads, so it is stable.
- **Ink.** The density is diffused (off by default) and advected with the final velocity. Then it fades a
  little (x0.99 per step), so the box never fills up.

Each step costs three advections and four linear solves of 8 Gauss-Seidel iterations (two for the viscosity,
two for the pressure). The ink diffusion is skipped when it is zero, and the solver is compiled with `-O3`.

**Drawing.** The density goes through a 64-colour palette. Instead of blocks of 3x3 pixels, every screen
pixel interpolates the four nearest cells, so the image looks smooth at no extra cost to the solver.

Reference: Jos Stam, [*Real-Time Fluid Dynamics for Games*](http://www.dgp.toronto.edu/people/stam/reality/Research/pdf/GDC03.pdf), GDC 2003.

## 🔌 Hardware

| Device | Status |
|---|---|
| M5StickC Plus | 🟡 Compiles, not tested yet with this version |
| M5StickC Plus2 | 🟡 Compiles, not tested |
| M5StickC | 🟡 Compiles, not tested (80x160: 26x53 cells) |
| M5Stack Core2 / CoreS3 | 🟡 Compiles, not tested (landscape, 64x48 cells of 5x5 pixels). The tilt may push the wrong way: the IMU axes are oriented differently |
| M5AtomS3 | 🟡 Compiles, not tested (42x42 cells) |

It uses [M5Unified](https://github.com/m5stack/M5Unified), so the screen size and the IMU are detected at run
time. The StickC family is used in portrait, other devices in their default orientation. The tilt follows the
axes of the IMU of the StickC family. On a device without IMU the ink is always pushed down.

## 🎮 Controls

| Input | Action |
|---|---|
| Tilt | Push the ink |
| Button A (front) | Emitter on / off. With the emitter off, the ink left keeps moving and fades away |
| Button B (side) | Next emitter (curtain / swirl), and clear the box |

## 🚀 Getting started

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Add the ESP32 boards: *File → Preferences → Additional boards manager URLs*:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
   Then *Tools → Board → Boards Manager*, search **esp32** (by Espressif Systems) and install it.
   Tested with version **4.0.0**.
3. *Tools → Manage Libraries*, search **M5Unified** and install it (version **0.3.1** or later).
   Accept installing its dependency **M5GFX** (0.3.1 or later).
4. Select the board in *Tools → Board → esp32*: **M5StickCPlus** (or your M5Stack device).
5. Open `Fluids/Fluids.ino`, select the port and click **Upload**.

With `arduino-cli`:

```
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus Fluids
arduino-cli upload -b esp32:esp32:m5stack_stickc_plus -p <port> Fluids
```

## ⚙️ Configuration

In [`Fluids.ino`](Fluids/Fluids.ino):

| Constant | Default | Meaning |
|---|---|---|
| `GRID_SCALE` | 3 | Screen pixels per cell. Smaller is finer and slower |
| `MAX_CELLS` | 4096 | Bigger screens use bigger cells to stay under this |
| `SIM_DT` | 0.2 | Time step of the solver |
| `SIM_VISCOSITY` | 0.0000001 | Viscosity: higher makes the fluid thicker |
| `SIM_DIFFUSION` | 0 | Ink diffusion: higher makes it blurry |
| `SIM_ITERATIONS` | 8 | Gauss-Seidel iterations. More is more accurate and slower |
| `DENSITY_FADE` | 0.99 | Ink left after each step |
| `DENSITY_PER_COLOR` | 2 | Density per step of the palette |
| `TILT_FORCE` | 0.4 | Velocity added at the emitter per g of tilt |
| `CURTAIN_*` | | Row, margins and ink of the curtain |
| `SWIRL_FORCE` / `SWIRL_TURN` | 0.5 / 0.05 | Speed of the jet and how fast it turns |
| `SWIRL_DENSITY_*` | 50 / 150 | Ink of the jet |
| `PRINT_FPS` | false | Print the frame rate on the serial port |

The colours are in [`Palette.h`](Fluids/Palette.h).

## 🖥️ Simulator

[`tools/simulator`](tools/simulator) compiles the sketch on a PC against a fake M5Unified, moves the
accelerometer with a script and writes the GIFs of this README:

```
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
tools/simulator/build/Release/fluids_sim docs/images
```

See its [README](tools/simulator/README.md) for details.

## 📁 Project structure

```
Fluids/
├── Fluids.ino        setup / loop: emitters, tilt, buttons and drawing
├── FluidSolver.h     the Stable Fluids solver, no hardware dependencies
├── FluidSolver.cpp
└── Palette.h         64-colour "plasma" palette
tools/simulator/      PC simulator that generates docs/images
```

## 📄 License

[GNU Affero General Public License v3.0](LICENSE).

Made by [Luis Llamas](https://www.luisllamas.es).
