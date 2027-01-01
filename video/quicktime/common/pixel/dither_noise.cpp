/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "video/quicktime/common/pixel/dither_noise.h"

namespace QuickTime {

namespace {

// The largest distance from zero that an offset of the table has before it is scaled.
const int kNoiseRange = 24;

// The generator that the display takes its numbers from, the one of QuickDraw: the seed is
// multiplied by 16807 modulo 2^31 - 1 and the number is the low 16 bits of the seed, with 0x8000
// turned into 0.
class RandomNumbers {
public:
	RandomNumbers() : _seed(1) {}

	int next() {
		_seed = (uint32)((uint64)_seed * 16807 % 2147483647);
		const int16 number = (int16)(_seed & 0xFFFF);
		return number == -32768 ? 0 : number;
	}

private:
	uint32 _seed;
};

} // End of anonymous namespace

LumaNoise::LumaNoise(int strength) {
	// The step is the strength that one unit of the table stands for, with 16 bits of fraction: the
	// display divides to a number with 17 bits of fraction, rounds it and drops the last bit
	const int32 step = ((strength * 0x20000 + kNoiseRange / 2) / kNoiseRange) >> 1;

	// The table is made of the first numbers that the generator gives: the top 5 bits of a number
	// as a signed value, which is added to its own half, so that the offsets are between -24 and 22
	RandomNumbers random;
	for (int i = 0; i < kSize; i++) {
		const int value = random.next() >> 11;
		const int offset = value + (value >> 1);
		_offsets[i] = (int8)((0x8000 + offset * step) >> 16);
	}
}

} // End of namespace QuickTime
