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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/soft_light_tables.h"
#include "gk3/graphics/soft_multiply_tables.h"

namespace Gk3 {

SoftLightTables::SoftLightTables() : _gamma(1.0f), _fullLightRow(0) {
	memset(_red, 0, sizeof(_red));
	memset(_green, 0, sizeof(_green));
	memset(_blue, 0, sizeof(_blue));
}

void SoftLightTables::buildTables(float gamma) {
	if (!(gamma > 0.0f)) {
		warning("SoftLightTables::buildTables(): gamma %f is not positive", gamma);
		return;
	}

	bool overbright = (g_engine->getRenderOptionFlags() & 2) != 0;

	_fullLightRow = (overbright ? 0 : 32) | 0x1F;
	_gamma = gamma;

	float exponent = (float)Gk3Engine::truncateToFloatPrecision(1.0 / gamma);
	double scale = Gk3Engine::truncateToFloatPrecision(255.0 / pow(255.0, exponent));
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(0);

	for (int32 row = 0; row < 64; row++) {
		int32 product = 0;

		for (int32 column = 0; column < 64; column++) {
			float input = (float)Gk3Engine::truncateToFloatPrecision((double)product * 0.064247921f);

			if (overbright)
				input = input + input;

			double lit = Gk3Engine::truncateToFloatPrecision(pow((double)input, (double)exponent) * scale);
			float output = (float)Gk3Engine::truncateToFloatPrecision(lit + 0.5);
			int32 value = (int32)output;

			if (value < 0)
				value = 0;
			else if (value > 255)
				value = 255;

			int32 index = row * 64 + column;

			_red[index] = (uint16)(value >> format->red.loss << format->red.shift);
			_green[index] = (uint16)(value >> format->green.loss << format->green.shift);
			_blue[index] = (uint16)(value >> format->blue.loss << format->blue.shift);
			product += row;
		}
	}
}

SoftMultiplyTables::SoftMultiplyTables() {
	memset(_red, 0, sizeof(_red));
	memset(_green, 0, sizeof(_green));
	memset(_blue, 0, sizeof(_blue));
}

void SoftMultiplyTables::build() {
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(0);

	for (int32 first = 0; first < 32; first++) {
		int32 product = 0;

		for (int32 second = 0; second < 32; second++) {
			int32 index = first * 32 + second;
			int32 value = product / 4;

			_red[index] = (uint16)(value >> format->red.loss << format->red.shift);
			_green[index] = (uint16)(value >> format->green.loss << format->green.shift);
			_blue[index] = (uint16)(value >> format->blue.loss << format->blue.shift);
			product += first;
		}
	}
}

} // End of namespace Gk3
