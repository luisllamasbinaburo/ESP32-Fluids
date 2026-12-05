/***************************************************
Copyright (c) 2021-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

// Real-time fluid simulation on the screen of an M5StickC Plus.
// An emitter pours ink into a box of fluid. Tilt the device to push it around.
//   Button A: emitter on / off
//   Button B: next emitter (curtain / swirl) and clear the box

#include <M5Unified.h>
#include <math.h>

#include "FluidSolver.h"
#include "Palette.h"

// ---- Configuration ----
constexpr int GRID_SCALE = 3;               // screen pixels per fluid cell (45x80 cells on the StickC Plus)
constexpr int MAX_CELLS = 4096;             // bigger screens use bigger cells, to keep the speed and the memory
constexpr float SIM_DT = 0.2f;              // solver time step
constexpr float SIM_VISCOSITY = 0.0000001f;
constexpr float SIM_DIFFUSION = 0.0f;
constexpr int SIM_ITERATIONS = 8;
constexpr float DENSITY_FADE = 0.99f;       // the ink left after each step
constexpr float DENSITY_PER_COLOR = 2.0f;   // density for each step of the palette

constexpr float TILT_FORCE = 0.4f;          // velocity added at the emitter per g of tilt
constexpr int CURTAIN_ROW = 3;              // curtain: a row of emitters near the top
constexpr int CURTAIN_MARGIN = 4;           // cells left free at each side
constexpr long CURTAIN_DENSITY_MIN = 8;
constexpr long CURTAIN_DENSITY_MAX = 40;
constexpr float SWIRL_FORCE = 0.5f;         // swirl: a jet at the centre that turns around
constexpr float SWIRL_TURN = 0.05f;         // radians per step
constexpr long SWIRL_DENSITY_MIN = 50;
constexpr long SWIRL_DENSITY_MAX = 150;

constexpr bool PRINT_FPS = false;           // print the frame rate on the serial port

enum class Emitter
{
	Curtain,
	Swirl,
};

M5Canvas canvas(&M5.Display);
FluidSolver fluid;

Emitter emitter = Emitter::Curtain;
bool emitting = true;
float swirlAngle = 0;
float pushX = 0;   // push of the tilt on the ink, in g, screen axes
float pushY = 1;

// Bilinear upscaling: for each screen column / row, the first fluid cell and the weight of the second one
int* columnCell = nullptr;
float* columnWeight = nullptr;
int* rowCell = nullptr;
float* rowWeight = nullptr;

uint32_t fpsStartMs = 0;
int fpsFrames = 0;

void BuildScaleTable(int pixels, int cells, int* cell, float* weight)
{
	for (int p = 0; p < pixels; p++)
	{
		// Centre of the pixel, in cell coordinates
		float c = (p + 0.5f) * cells / pixels - 0.5f;
		if (c < 0) c = 0;
		if (c > cells - 1) c = cells - 1;
		int c0 = (int)c;
		if (c0 > cells - 2) c0 = cells - 2;
		cell[p] = c0;
		weight[p] = c - c0;
	}
}

void ReadTilt()
{
	float ax, ay, az;
	if (!M5.Imu.isEnabled() || !M5.Imu.getAccel(&ax, &ay, &az)) return;   // no IMU: the ink is pushed down

	// Same axes as the original M5StickCPlus sketch: X of the IMU pushes along the screen x,
	// Y of the IMU against the screen y
	pushX = ax;
	pushY = -ay;
}

void Emit()
{
	const int w = fluid.Width();
	const int h = fluid.Height();

	switch (emitter)
	{
	case Emitter::Curtain:
		for (int x = CURTAIN_MARGIN; x < w - CURTAIN_MARGIN; x++)
		{
			fluid.AddDensity(x, CURTAIN_ROW, random(CURTAIN_DENSITY_MIN, CURTAIN_DENSITY_MAX));
			fluid.AddVelocity(x, CURTAIN_ROW, pushX * TILT_FORCE, pushY * TILT_FORCE);
		}
		break;

	case Emitter::Swirl:
	{
		swirlAngle += SWIRL_TURN;
		const float vx = cosf(swirlAngle) * SWIRL_FORCE + pushX * TILT_FORCE;
		const float vy = sinf(swirlAngle) * SWIRL_FORCE + pushY * TILT_FORCE;
		const int cx = w / 2;
		const int cy = h / 2;
		for (int j = -1; j <= 1; j++)
		{
			for (int i = -1; i <= 1; i++)
			{
				fluid.AddDensity(cx + i, cy + j, random(SWIRL_DENSITY_MIN, SWIRL_DENSITY_MAX));
			}
		}
		fluid.AddVelocity(cx, cy, vx, vy);
		break;
	}
	}
}

void Render()
{
	const int w = fluid.Width();
	const float* density = fluid.Density();
	const float toColor = 1.0f / DENSITY_PER_COLOR;

	for (int y = 0; y < canvas.height(); y++)
	{
		const float* row0 = density + rowCell[y] * w;
		const float* row1 = row0 + w;
		const float ty = rowWeight[y];

		for (int x = 0; x < canvas.width(); x++)
		{
			const int c = columnCell[x];
			const float tx = columnWeight[x];
			const float top = row0[c] + (row0[c + 1] - row0[c]) * tx;
			const float bottom = row1[c] + (row1[c + 1] - row1[c]) * tx;
			int index = (int)((top + (bottom - top) * ty) * toColor);
			if (index < 0) index = 0;
			if (index > PALETTE_SIZE - 1) index = PALETTE_SIZE - 1;
			canvas.drawPixel(x, y, PALETTE[index]);
		}
	}
	canvas.pushSprite(0, 0);
}

void PrintFps()
{
	fpsFrames++;
	const uint32_t now = millis();
	if (now - fpsStartMs < 2000) return;
	Serial.printf("%.1f fps\n", fpsFrames * 1000.0f / (now - fpsStartMs));
	fpsStartMs = now;
	fpsFrames = 0;
}

void setup()
{
	auto cfg = M5.config();
	M5.begin(cfg);
	// The StickC family in portrait, other devices in their default orientation
	const auto board = M5.getBoard();
	if (board == m5::board_t::board_M5StickC || board == m5::board_t::board_M5StickCPlus || board == m5::board_t::board_M5StickCPlus2)
	{
		M5.Display.setRotation(0);
	}

	canvas.setColorDepth(16);
	canvas.createSprite(M5.Display.width(), M5.Display.height());

	// The biggest grid that fits in MAX_CELLS
	int scale = GRID_SCALE;
	while ((canvas.width() / scale) * (canvas.height() / scale) > MAX_CELLS) scale++;
	const int gridW = canvas.width() / scale;
	const int gridH = canvas.height() / scale;

	fluid.dt = SIM_DT;
	fluid.viscosity = SIM_VISCOSITY;
	fluid.diffusion = SIM_DIFFUSION;
	fluid.iterations = SIM_ITERATIONS;
	if (!fluid.Begin(gridW, gridH))
	{
		M5.Display.drawString("Not enough memory", 0, 0);
		while (true) delay(1000);
	}

	columnCell = new int[canvas.width()];
	columnWeight = new float[canvas.width()];
	rowCell = new int[canvas.height()];
	rowWeight = new float[canvas.height()];
	BuildScaleTable(canvas.width(), gridW, columnCell, columnWeight);
	BuildScaleTable(canvas.height(), gridH, rowCell, rowWeight);

	fpsStartMs = millis();
}

void loop()
{
	M5.update();
	if (M5.BtnA.wasPressed()) emitting = !emitting;
	if (M5.BtnB.wasPressed())
	{
		emitter = emitter == Emitter::Curtain ? Emitter::Swirl : Emitter::Curtain;
		fluid.Clear();
		emitting = true;
	}

	ReadTilt();
	if (emitting) Emit();
	fluid.Step();
	fluid.Fade(DENSITY_FADE);

	Render();
	if (PRINT_FPS) PrintFps();
}
