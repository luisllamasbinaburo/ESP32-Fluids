// PC simulator for the Fluids sketch.
// Runs the real sketch (Fluids.ino and FluidSolver.cpp) against a fake M5Unified and writes the README images:
//   demo.gif      the screen inside a StickC Plus frame: the curtain while the device is tilted, then the swirl
//   curtain.gif   the curtain emitter, screen only
//   swirl.gif     the swirl emitter, screen only
//
// The tilt follows a script: the sketch only sees the accelerometer, as on the device.
//
// Usage: fluids_sim <output folder>

#include "Arduino.h"
#include "M5Unified.h"

#include "../../Fluids/Fluids.ino"

#include "GifWriter.h"

#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

static const int FRAME_DELAY_CS = 4;   // one sketch loop per GIF frame, shown at 25 fps
static const float PI_F = 3.14159265f;

// ---------------------------------------------------------------- palette

static uint32_t Rgb565To888(uint16_t c)
{
	const uint32_t r = ((c >> 11) & 0x1F) * 255 / 31;
	const uint32_t g = ((c >> 5) & 0x3F) * 255 / 63;
	const uint32_t b = (c & 0x1F) * 255 / 31;
	return (r << 16) | (g << 8) | b;
}

static const uint32_t COLOR_TRANSPARENT = 0xFF00FF;   // index 0, never drawn by the sketch
static const uint32_t COLOR_BODY = 0xFF6A13;
static const uint32_t COLOR_BEZEL = 0x111111;
static const uint32_t COLOR_BUTTON = 0x2B2B2B;

struct GifPalette
{
	std::vector<uint32_t> colors;
	std::map<uint32_t, uint8_t> index;

	GifPalette()
	{
		for (uint32_t c : { COLOR_TRANSPARENT, COLOR_BODY, COLOR_BEZEL, COLOR_BUTTON }) Add(c);
		for (uint16_t c : PALETTE) Add(Rgb565To888(c));
	}

	void Add(uint32_t c)
	{
		if (index.count(c)) return;
		index[c] = (uint8_t)colors.size();
		colors.push_back(c);
	}

	uint8_t Of(uint32_t c) const
	{
		auto it = index.find(c);
		if (it != index.end()) return it->second;
		fprintf(stderr, "Colour %06X is not in the palette\n", c);
		return 0;
	}
};

static const GifPalette GIF_PALETTE;

// ---------------------------------------------------------------- frames

struct Frame
{
	int w, h;
	std::vector<uint8_t> px;   // palette indices
	Frame(int w, int h) : w(w), h(h), px(size_t(w) * h, 0) {}

	void FillRoundRect(int x, int y, int rw, int rh, int r, uint32_t c)
	{
		const uint8_t i = GIF_PALETTE.Of(c);
		for (int j = 0; j < rh; j++)
			for (int k = 0; k < rw; k++)
			{
				const int dx = k < r ? r - k : (k >= rw - r ? k - (rw - r - 1) : 0);
				const int dy = j < r ? r - j : (j >= rh - r ? j - (rh - r - 1) : 0);
				if (dx * dx + dy * dy <= r * r) px[(y + j) * w + x + k] = i;
			}
	}

	void Blit(const SimDisplay& screen, int ox, int oy)
	{
		for (int y = 0; y < screen.height(); y++)
			for (int x = 0; x < screen.width(); x++)
				px[(oy + y) * w + ox + x] = GIF_PALETTE.Of(Rgb565To888(screen.readPixel(x, y)));
	}
};

// Portrait StickC Plus, at the real pixel size of the screen: screen at the top, button A below it
static const int BEZEL = 6;
static const int BODY = 13;
static const int BODY_BOTTOM = 60;
static const int RADIUS = 20;

static Frame ComposeDevice(const SimDisplay& screen)
{
	const int sw = screen.width(), sh = screen.height();
	Frame f(BODY * 2 + BEZEL * 2 + sw, BODY + BEZEL * 2 + sh + BODY_BOTTOM);
	f.FillRoundRect(0, 0, f.w, f.h, RADIUS, COLOR_BODY);
	f.FillRoundRect(BODY, BODY, sw + BEZEL * 2, sh + BEZEL * 2, 5, COLOR_BEZEL);
	f.FillRoundRect(f.w / 2 - 22, BODY + BEZEL * 2 + sh + (BODY_BOTTOM - 25) / 2, 45, 25, 8, COLOR_BUTTON);
	f.Blit(screen, BODY + BEZEL, BODY + BEZEL);
	return f;
}

static Frame ComposeScreen(const SimDisplay& screen)
{
	Frame f(screen.width(), screen.height());
	f.Blit(screen, 0, 0);
	return f;
}

class Recorder
{
public:
	Recorder(const std::string& path, bool device) : _device(device), _path(path) {}

	void Capture()
	{
		const Frame f = _device ? ComposeDevice(M5.Display) : ComposeScreen(M5.Display);
		if (!_open)
		{
			_open = _gif.Open(_path.c_str(), f.w, f.h, 1, GIF_PALETTE.colors, _device ? 0 : -1);
			printf("Writing %s\n", _path.c_str());
		}
		_gif.AddFrame(f.px, FRAME_DELAY_CS);
		_frames++;
	}

	void Close()
	{
		_gif.Close();
		printf("  %d frames\n", _frames);
	}

private:
	bool _device;
	std::string _path;
	GifWriter _gif;
	bool _open = false;
	int _frames = 0;
};

// ---------------------------------------------------------------- tilt script

// Push of the tilt in screen axes (x right, y down), in g: the inverse of ReadTilt() in the sketch
static void SetPush(float px, float py)
{
	M5.Imu.ax = px;
	M5.Imu.ay = -py;
	M5.Imu.az = sqrtf(std::max(0.0f, 1 - px * px - py * py));
}

using Script = std::function<void(int step)>;

static void Run(Recorder* rec, int steps, const Script& script)
{
	for (int s = 0; s < steps; s++)
	{
		script(s);
		loop();
		if (rec) rec->Capture();
		SimAdvance(33);
	}
}

static void Press(SimButton& button)
{
	button.pending = true;
}

// Upright, then swinging left and right
static void CurtainTilt(int s)
{
	const float swing = s < 60 ? 0 : 0.7f * sinf((s - 60) * 2 * PI_F / 140);
	SetPush(swing, 0.7f);
}

// Almost flat, with a slow tilt that goes round
static void SwirlTilt(int s)
{
	SetPush(0.25f * cosf(s * 2 * PI_F / 200), 0.25f * sinf(s * 2 * PI_F / 200));
}

static void ResetTo(Emitter e)
{
	while (emitter != e)
	{
		Press(M5.BtnB);
		Run(nullptr, 1, [](int) {});
	}
	fluid.Clear();
	swirlAngle = 0;
}

int main(int argc, char** argv)
{
	const std::string folder = argc > 1 ? argv[1] : ".";

	SetPush(0, 0.7f);
	setup();

	// Hero: the curtain while the device swings, then button B and the swirl
	{
		Recorder rec(folder + "/demo.gif", true);
		Run(&rec, 230, CurtainTilt);
		Press(M5.BtnB);
		Run(&rec, 200, SwirlTilt);
		rec.Close();
	}

	// One clip per emitter, screen only, after a warm-up
	{
		ResetTo(Emitter::Curtain);
		Run(nullptr, 60, CurtainTilt);
		Recorder rec(folder + "/curtain.gif", false);
		Run(&rec, 140, [](int s) { CurtainTilt(s + 60); });
		rec.Close();
	}
	{
		ResetTo(Emitter::Swirl);
		Run(nullptr, 60, SwirlTilt);
		Recorder rec(folder + "/swirl.gif", false);
		Run(&rec, 125, [](int s) { SwirlTilt(s + 60); });
		rec.Close();
	}
	return 0;
}
