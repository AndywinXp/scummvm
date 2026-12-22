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

#include "gk3/gk3.h"
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/soft_multiply_tables.h"

namespace Gk3 {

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
