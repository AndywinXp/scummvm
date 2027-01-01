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

namespace {

const uint32 kVga16[16] = {
	0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0,
	0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF
};

const uint32 kSystemLow[10] = {
	0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0, 0xC0DCC0, 0xA6CAF0
};

const uint32 kSystemHigh[10] = {
	0xFFFBF0, 0xA0A0A4, 0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF
};

void setColor(byte *palette, uint index, uint32 rgb) {
	palette[index * 3] = (byte)(rgb >> 16);
	palette[index * 3 + 1] = (byte)(rgb >> 8);
	palette[index * 3 + 2] = (byte)rgb;
}

void fillSystemPalette(byte *palette) {
	uint next = 0;
	for (uint i = 0; i < ARRAYSIZE(kSystemLow); i++)
		setColor(palette, next++, kSystemLow[i]);

	for (uint red = 0; red < 6; red++) {
		for (uint green = 0; green < 6; green++) {
			for (uint blue = 0; blue < 6; blue++)
				setColor(palette, next++, ((red * 51) << 16) | ((green * 51) << 8) | (blue * 51));
		}
	}

	for (uint i = 0; i < 20; i++) {
		uint level = (i * 255 + 9) / 19;
		setColor(palette, next++, (level << 16) | (level << 8) | level);
	}

	for (uint i = 0; i < ARRAYSIZE(kSystemHigh); i++)
		setColor(palette, next++, kSystemHigh[i]);
}

} // End of anonymous namespace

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

DisplayModel DisplayModel::forDepth(uint depth) {
	DisplayModel model;

	switch (depth) {
	case 1:
		model.depth = 1;
		setColor(model.palette, 1, 0xFFFFFF);
		break;
	case 2:
		model.depth = 2;
		for (uint i = 0; i < 4; i++)
			setColor(model.palette, i, (i * 85) * 0x010101);
		break;
	case 4:
		model.depth = 4;
		for (uint i = 0; i < ARRAYSIZE(kVga16); i++)
			setColor(model.palette, i, kVga16[i]);
		break;
	case 8:
		model.depth = 8;
		fillSystemPalette(model.palette);
		break;
	case 15:
		model.depth = 15;
		model.format = Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
		break;
	case 16:
		model.depth = 16;
		model.format = Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		break;
	case 24:
		model.depth = 24;
		model.format = Graphics::PixelFormat::createFormatRGB24();
		break;
	default:
		break;
	}

	if (model.isIndexed())
		model.format = Graphics::PixelFormat::createFormatCLUT8();

	return model;
}

} // End of namespace QuickTime
