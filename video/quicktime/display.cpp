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

#include "video/quicktime/display.h"

#include "common/util.h"

namespace QuickTime {

DisplayModel::DisplayModel() : depth(32), format(4, 8, 8, 8, 8, 16, 8, 0, 24), paletteMode(kPaletteSystem), dither(kDitherAuto), scale(kScaleOriginal) {
	memset(palette, 0, sizeof(palette));
}

DisplayModel DisplayModel::truecolor32() {
	return DisplayModel();
}

DisplayModel DisplayModel::indexed8(const byte *palette) {
	DisplayModel model;
	model.depth = 8;
	model.format = Graphics::PixelFormat::createFormatCLUT8();
	model.paletteMode = kPaletteCustom;
	if (palette)
		memcpy(model.palette, palette, sizeof(model.palette));
	return model;
}

} // End of namespace QuickTime
