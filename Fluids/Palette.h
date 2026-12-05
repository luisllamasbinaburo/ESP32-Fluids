/***************************************************
Copyright (c) 2021-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

// "Plasma" colour ramp, RGB565: dark purple (no ink) to yellow (dense ink)
#ifndef FLUID_PALETTE_h
#define FLUID_PALETTE_h

#include <stdint.h>

constexpr int PALETTE_SIZE = 64;

constexpr uint16_t PALETTE[PALETTE_SIZE] =
{
	0x1030, 0x1850, 0x2050, 0x2850, 0x3050, 0x3870, 0x4070, 0x4870,
	0x5070, 0x5890, 0x6090, 0x68B0, 0x68B0, 0x70D0, 0x78D0, 0x80F0,
	0x88F0, 0x8910, 0x9130, 0x9930, 0x994F, 0xA16F, 0xA96F, 0xA98F,
	0xB1AF, 0xB9AF, 0xB9CF, 0xC1EE, 0xC20E, 0xCA2E, 0xCA4E, 0xD26E,
	0xD28E, 0xD2AD, 0xDACD, 0xDAED, 0xE30D, 0xE32D, 0xE34C, 0xE36C,
	0xEB8C, 0xEBCB, 0xEBEB, 0xEC0B, 0xF42B, 0xF46A, 0xF48A, 0xF4AA,
	0xF4E9, 0xF509, 0xF529, 0xF568, 0xF588, 0xF5C8, 0xF5E7, 0xFE27,
	0xF647, 0xF686, 0xF6C6, 0xF6E5, 0xF725, 0xF765, 0xF784, 0xF7A4,
};

#endif
