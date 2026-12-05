// Minimal Arduino API for the PC simulator.
// Time only moves when main.cpp calls SimAdvance(), and random() has a fixed seed,
// so every run produces the same images.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <random>

inline uint32_t g_simMillis = 0;
inline std::mt19937 g_simRandom(2020);

inline uint32_t millis() { return g_simMillis; }
inline void SimAdvance(uint32_t ms) { g_simMillis += ms; }
inline void delay(uint32_t ms) { g_simMillis += ms; }

struct SimSerial
{
	void begin(unsigned long) {}
	template <typename... Args> void printf(const char*, Args...) {}
};
inline SimSerial Serial;

inline long random(long max)
{
	if (max <= 0) return 0;
	return (long)(g_simRandom() % (uint32_t)max);
}

inline long random(long min, long max) { return min + random(max - min); }
inline void randomSeed(unsigned long seed) { g_simRandom.seed((uint32_t)seed); }
