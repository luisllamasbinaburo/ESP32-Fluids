// Just enough of M5Unified / M5GFX to run the sketch on a PC.
#pragma once

#include "Arduino.h"

#include <algorithm>
#include <vector>

namespace m5
{
	enum class board_t
	{
		board_unknown,
		board_M5StickC,
		board_M5StickCPlus,
		board_M5StickCPlus2,
	};
}

class SimGfx
{
public:
	int32_t width() const { return _w; }
	int32_t height() const { return _h; }
	uint16_t readPixel(int32_t x, int32_t y) const { return Inside(x, y) ? _px[y * _w + x] : 0; }

	void resize(int32_t w, int32_t h)
	{
		_w = w;
		_h = h;
		_px.assign(size_t(w) * h, 0);
	}

	void drawPixel(int32_t x, int32_t y, uint16_t c)
	{
		if (Inside(x, y)) _px[y * _w + x] = c;
	}

	void fillScreen(uint16_t c) { std::fill(_px.begin(), _px.end(), c); }

	void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
	{
		for (int32_t j = y; j < y + h; j++)
			for (int32_t i = x; i < x + w; i++) drawPixel(i, j, c);
	}

	void drawString(const char*, int32_t, int32_t) {}
	void drawFastHLine(int32_t x, int32_t y, int32_t w, uint16_t c) { fillRect(x, y, w, 1, c); }
	void drawFastVLine(int32_t x, int32_t y, int32_t h, uint16_t c) { fillRect(x, y, 1, h, c); }

	void fillCircle(int32_t x0, int32_t y0, int32_t r, uint16_t c)
	{
		for (int32_t y = -r; y <= r; y++)
			for (int32_t x = -r; x <= r; x++)
				if (x * x + y * y <= r * r + r) drawPixel(x0 + x, y0 + y, c);
	}

protected:
	bool Inside(int32_t x, int32_t y) const { return x >= 0 && y >= 0 && x < _w && y < _h; }

	int32_t _w = 0;
	int32_t _h = 0;
	std::vector<uint16_t> _px;
};

class SimDisplay : public SimGfx
{
public:
	int nativeWidth = 135;   // M5StickC Plus
	int nativeHeight = 240;

	void setRotation(uint8_t r) { (r & 1) ? resize(nativeHeight, nativeWidth) : resize(nativeWidth, nativeHeight); }
};

class M5Canvas : public SimGfx
{
public:
	explicit M5Canvas(SimDisplay* parent) : _parent(parent) {}

	void setColorDepth(int) {}
	void* createSprite(int32_t w, int32_t h)
	{
		resize(w, h);
		return _px.data();
	}

	void pushSprite(int32_t x, int32_t y)
	{
		for (int32_t j = 0; j < _h; j++)
			for (int32_t i = 0; i < _w; i++) _parent->drawPixel(x + i, y + j, _px[j * _w + i]);
	}

private:
	SimDisplay* _parent;
};

struct SimButton
{
	bool pending = false;   // set by the simulator script
	bool pressed = false;   // true for exactly one M5.update()
	bool wasPressed() const { return pressed; }
};

struct SimImu
{
	float ax = 0, ay = 0, az = 1;
	bool enabled = true;
	bool isEnabled() const { return enabled; }
	bool getAccel(float* x, float* y, float* z)
	{
		*x = ax;
		*y = ay;
		*z = az;
		return true;
	}
};

struct SimM5
{
	struct Config {};

	SimDisplay Display;
	SimImu Imu;
	SimButton BtnA;
	SimButton BtnB;

	Config config() { return {}; }
	m5::board_t getBoard() const { return m5::board_t::board_M5StickCPlus; }
	void begin(Config = {}) { Display.setRotation(0); }

	void update()
	{
		for (SimButton* b : { &BtnA, &BtnB })
		{
			b->pressed = b->pending;
			b->pending = false;
		}
	}
};

inline SimM5 M5;
