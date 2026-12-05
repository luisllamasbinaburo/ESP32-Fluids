/***************************************************
Copyright (c) 2021-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

// 2D "Stable Fluids" solver (Jos Stam, 1999) on a regular grid.
// The fluid is a velocity field (vx, vy) that carries a scalar density (the "ink").
// Each step: diffuse the velocity, make it incompressible, move it along itself,
// make it incompressible again, then diffuse and move the density with the velocity.
// The outer ring of cells is the wall of the box.
//
// No hardware dependencies: the same code runs on the ESP32 and in the PC simulator.
#ifndef FLUID_SOLVER_h
#define FLUID_SOLVER_h

#include <stdint.h>

class FluidSolver
{
public:
	float dt = 0.2f;              // time step
	float diffusion = 0.0f;       // how fast the ink spreads by itself
	float viscosity = 0.0000001f; // how fast the velocity spreads by itself
	int iterations = 8;           // Gauss-Seidel iterations of the linear solver

	// Allocates a width x height grid, walls included. Returns false if there is not enough memory
	bool Begin(int width, int height);
	~FluidSolver();
	void Clear();

	int Width() const { return _w; }
	int Height() const { return _h; }
	const float* Density() const { return _density; }

	void AddDensity(int x, int y, float amount);
	void AddVelocity(int x, int y, float vx, float vy);

	// Multiplies the density by factor (< 1), so the ink fades away
	void Fade(float factor);

	void Step();

private:
	enum Bound
	{
		BOUND_NONE,   // scalar: walls copy their neighbour
		BOUND_X,      // x velocity: reflected by the left and right walls
		BOUND_Y,      // y velocity: reflected by the top and bottom walls
	};

	int _w = 0;
	int _h = 0;
	float _n = 1;   // grid size used to scale the equations, the same on both axes so the fluid is isotropic

	float* _memory = nullptr;   // one block for the six fields
	float* _density = nullptr;
	float* _densityPrev = nullptr;
	float* _vx = nullptr;
	float* _vy = nullptr;
	float* _vxPrev = nullptr;
	float* _vyPrev = nullptr;

	int Index(int x, int y) const { return x + y * _w; }
	bool Inside(int x, int y) const { return x > 0 && y > 0 && x < _w - 1 && y < _h - 1; }

	void Diffuse(Bound bound, float* x, const float* x0, float rate);
	void LinearSolve(Bound bound, float* x, const float* x0, float a, float c);
	void Project(float* vx, float* vy, float* p, float* div);
	void Advect(Bound bound, float* d, const float* d0, const float* vx, const float* vy);
	void SetBoundary(Bound bound, float* x);
};

#endif
