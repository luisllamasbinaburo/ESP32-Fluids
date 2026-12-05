/***************************************************
Copyright (c) 2021-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

// The solver is most of the CPU time: compile it for speed, not size (Arduino builds use -Os)
#if defined(ESP_PLATFORM)
#pragma GCC optimize("O3")
#endif

#include "FluidSolver.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const int FIELDS = 6;

FluidSolver::~FluidSolver()
{
	free(_memory);
}

bool FluidSolver::Begin(int width, int height)
{
	free(_memory);
	_memory = nullptr;
	_w = _h = 0;
	if (width < 4 || height < 4) return false;

	const size_t cells = size_t(width) * height;
	_memory = (float*)malloc(cells * FIELDS * sizeof(float));
	if (!_memory) return false;

	_w = width;
	_h = height;
	_n = float((width < height ? width : height) - 2);

	_density = _memory;
	_densityPrev = _density + cells;
	_vx = _densityPrev + cells;
	_vy = _vx + cells;
	_vxPrev = _vy + cells;
	_vyPrev = _vxPrev + cells;
	Clear();
	return true;
}

void FluidSolver::Clear()
{
	if (_memory) memset(_memory, 0, size_t(_w) * _h * FIELDS * sizeof(float));
}

void FluidSolver::AddDensity(int x, int y, float amount)
{
	if (Inside(x, y)) _density[Index(x, y)] += amount;
}

void FluidSolver::AddVelocity(int x, int y, float vx, float vy)
{
	if (!Inside(x, y)) return;
	_vx[Index(x, y)] += vx;
	_vy[Index(x, y)] += vy;
}

void FluidSolver::Fade(float factor)
{
	const int cells = _w * _h;
	for (int i = 0; i < cells; i++) _density[i] *= factor;
}

void FluidSolver::Step()
{
	if (!_memory) return;

	// Velocity: diffuse into the "prev" buffers, make them incompressible,
	// then advect the velocity along itself back into vx, vy
	Diffuse(BOUND_X, _vxPrev, _vx, viscosity);
	Diffuse(BOUND_Y, _vyPrev, _vy, viscosity);
	Project(_vxPrev, _vyPrev, _vx, _vy);   // vx, vy are free here: used as scratch

	Advect(BOUND_X, _vx, _vxPrev, _vxPrev, _vyPrev);
	Advect(BOUND_Y, _vy, _vyPrev, _vxPrev, _vyPrev);
	Project(_vx, _vy, _vxPrev, _vyPrev);

	// Density: diffuse, then carry it with the velocity
	Diffuse(BOUND_NONE, _densityPrev, _density, diffusion);
	Advect(BOUND_NONE, _density, _densityPrev, _vx, _vy);
}

// Implicit diffusion: solves x = x0 + rate * laplacian(x), which is stable for any rate
void FluidSolver::Diffuse(Bound bound, float* x, const float* x0, float rate)
{
	const float a = dt * rate * _n * _n;
	if (a == 0)
	{
		// No diffusion (the default for the ink): skip the solver
		memcpy(x, x0, size_t(_w) * _h * sizeof(float));
		SetBoundary(bound, x);
		return;
	}
	LinearSolve(bound, x, x0, a, 1 + 4 * a);
}

// Gauss-Seidel relaxation of x = (x0 + a * sum of the 4 neighbours) / c
void FluidSolver::LinearSolve(Bound bound, float* x, const float* x0, float a, float c)
{
	const float invC = 1.0f / c;
	for (int k = 0; k < iterations; k++)
	{
		for (int y = 1; y < _h - 1; y++)
		{
			for (int i = Index(1, y), end = Index(_w - 1, y); i < end; i++)
			{
				x[i] = (x0[i] + a * (x[i - 1] + x[i + 1] + x[i - _w] + x[i + _w])) * invC;
			}
		}
		SetBoundary(bound, x);
	}
}

// Makes the velocity divergence free (mass conserving), which is what creates the swirls:
// solve a Poisson equation for the pressure p and subtract its gradient from the velocity
void FluidSolver::Project(float* vx, float* vy, float* p, float* div)
{
	const float h = 1.0f / _n;
	for (int y = 1; y < _h - 1; y++)
	{
		for (int i = Index(1, y), end = Index(_w - 1, y); i < end; i++)
		{
			div[i] = -0.5f * h * (vx[i + 1] - vx[i - 1] + vy[i + _w] - vy[i - _w]);
			p[i] = 0;
		}
	}
	SetBoundary(BOUND_NONE, div);
	SetBoundary(BOUND_NONE, p);
	LinearSolve(BOUND_NONE, p, div, 1, 4);

	for (int y = 1; y < _h - 1; y++)
	{
		for (int i = Index(1, y), end = Index(_w - 1, y); i < end; i++)
		{
			vx[i] -= 0.5f * _n * (p[i + 1] - p[i - 1]);
			vy[i] -= 0.5f * _n * (p[i + _w] - p[i - _w]);
		}
	}
	SetBoundary(BOUND_X, vx);
	SetBoundary(BOUND_Y, vy);
}

// Semi-Lagrangian advection: each cell traces its velocity back in time
// and takes the bilinear interpolation of d0 at that point
void FluidSolver::Advect(Bound bound, float* d, const float* d0, const float* vx, const float* vy)
{
	const float dt0 = dt * _n;
	const float maxX = _w - 1.5f;   // keep the 2x2 interpolation inside the grid
	const float maxY = _h - 1.5f;

	for (int y = 1; y < _h - 1; y++)
	{
		for (int xi = 1; xi < _w - 1; xi++)
		{
			const int i = Index(xi, y);
			float x = xi - dt0 * vx[i];
			float yy = y - dt0 * vy[i];

			if (x < 0.5f) x = 0.5f;
			if (x > maxX) x = maxX;
			if (yy < 0.5f) yy = 0.5f;
			if (yy > maxY) yy = maxY;

			const int x0 = (int)x;   // x, yy >= 0.5, so the cast is a floor
			const int y0 = (int)yy;
			const float s1 = x - x0, s0 = 1 - s1;
			const float t1 = yy - y0, t0 = 1 - t1;
			const int j = Index(x0, y0);

			d[i] = s0 * (t0 * d0[j] + t1 * d0[j + _w]) + s1 * (t0 * d0[j + 1] + t1 * d0[j + 1 + _w]);
		}
	}
	SetBoundary(bound, d);
}

// Walls: scalars copy the neighbour inside the box,
// the velocity component normal to the wall is reflected so nothing goes through
void FluidSolver::SetBoundary(Bound bound, float* x)
{
	const int right = _w - 1;
	const int bottom = _h - 1;

	for (int i = 1; i < right; i++)
	{
		x[Index(i, 0)] = bound == BOUND_Y ? -x[Index(i, 1)] : x[Index(i, 1)];
		x[Index(i, bottom)] = bound == BOUND_Y ? -x[Index(i, bottom - 1)] : x[Index(i, bottom - 1)];
	}
	for (int j = 1; j < bottom; j++)
	{
		x[Index(0, j)] = bound == BOUND_X ? -x[Index(1, j)] : x[Index(1, j)];
		x[Index(right, j)] = bound == BOUND_X ? -x[Index(right - 1, j)] : x[Index(right - 1, j)];
	}

	x[Index(0, 0)] = 0.5f * (x[Index(1, 0)] + x[Index(0, 1)]);
	x[Index(0, bottom)] = 0.5f * (x[Index(1, bottom)] + x[Index(0, bottom - 1)]);
	x[Index(right, 0)] = 0.5f * (x[Index(right - 1, 0)] + x[Index(right, 1)]);
	x[Index(right, bottom)] = 0.5f * (x[Index(right - 1, bottom)] + x[Index(right, bottom - 1)]);
}
