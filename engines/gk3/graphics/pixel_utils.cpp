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

#include "common/scummsys.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/surface_processors.h"

namespace Gk3 {

static const PixelFormatInfo kPixelFormatTable[6] = {
	{ { 0, 8, 0x0000, 0 }, { 11, 3, 0xF800, 0x1F }, { 5, 2, 0x07E0, 0x3F }, { 0, 3, 0x001F, 0x1F } },
	{ { 0, 8, 0x0000, 0 }, { 11, 3, 0xF800, 0x1F }, { 5, 2, 0x07E0, 0x3F }, { 0, 3, 0x001F, 0x1F } },
	{ { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
	{ { 0, 8, 0x0000, 0 }, { 11, 3, 0xF800, 0x1F }, { 5, 2, 0x07E0, 0x3F }, { 0, 3, 0x001F, 0x1F } },
	{ { 15, 7, 0x8000, 1 }, { 10, 3, 0x7C00, 0x1F }, { 5, 3, 0x03E0, 0x1F }, { 0, 3, 0x001F, 0x1F } },
	{ { 12, 4, 0xF000, 0xF }, { 8, 4, 0x0F00, 0xF }, { 4, 4, 0x00F0, 0xF }, { 0, 4, 0x000F, 0xF } }
};

const PixelFormatInfo *Gk3Engine::getPixelFormat(int format) {
	if (format < 0 || format >= 6) {
		warning("Gk3Engine::getPixelFormat(): format %d is outside the pixel format table", format);
		return &kPixelFormatTable[0];
	}

	return &kPixelFormatTable[format];
}

uint16 GSurface::convertRgb444ToArgb4444(uint32 index) {
	uint32 red = (index >> 8) & 0xF;
	uint32 green = (index >> 4) & 0xF;
	uint32 blue = index & 0xF;
	uint32 average = (16 * (red + green + blue)) / 3 + 1;
	uint32 alpha = (255 * average << 8) & 0xF000;

	return (uint16)((red << 8) | (green << 4) | blue | alpha);
}

void GSurface::composeOverScene(uint16 *destination, int32 destinationPitch, const uint16 *ui, int32 uiPitch, const byte *alpha, int32 alphaPitch, const uint16 *scene, int32 scenePitch, int32 width, int32 height) {
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(kFormat565);

	for (int32 y = 0; y < height; y++) {
		uint16 *out = (uint16 *)((byte *)destination + y * destinationPitch);
		const uint16 *uiRow = (const uint16 *)((const byte *)ui + y * uiPitch);
		const byte *alphaRow = alpha + y * alphaPitch;
		const uint16 *sceneRow = (const uint16 *)((const byte *)scene + y * scenePitch);

		for (int32 x = 0; x < width; x++) {
			uint32 uiPixel = uiRow[x];
			uint32 scenePixel = sceneRow[x];
			uint32 transmittance = 255 - alphaRow[x];
			uint32 red = (byte)(uiPixel >> format->red.shift << format->red.loss) + ((byte)(scenePixel >> format->red.shift << format->red.loss) * transmittance + 127) / 255;
			uint32 green = (byte)(uiPixel >> format->green.shift << format->green.loss) + ((byte)(scenePixel >> format->green.shift << format->green.loss) * transmittance + 127) / 255;
			uint32 blue = (byte)(uiPixel >> format->blue.shift << format->blue.loss) + ((byte)(scenePixel >> format->blue.shift << format->blue.loss) * transmittance + 127) / 255;

			if (red > 255)
				red = 255;

			if (green > 255)
				green = 255;

			if (blue > 255)
				blue = 255;

			out[x] = (uint16)((green >> format->green.loss << format->green.shift) | (blue >> format->blue.loss << format->blue.shift) | (red >> format->red.loss << format->red.shift));
		}
	}
}

int32 Gk3Engine::halveImage16(uint16 *destination, const Point *destinationSize, int32 destinationPitch, const uint16 *source, const Point *sourceSize, int32 sourcePitch, int format) {
	int32 dither = 0;
	const PixelFormatInfo *info = getPixelFormat(format);
	const byte *sourceRow = (const byte *)source;
	byte *destinationRow = (byte *)destination;

	switch (format) {
	case 3:
		for (int32 y = 0; y < destinationSize->y; y++) {
			const uint16 *in = (const uint16 *)sourceRow;
			uint16 *out = (uint16 *)destinationRow;

			for (int32 x = 0; x < destinationSize->x; x++) {
				const uint16 *below = (const uint16 *)((const byte *)in + sourcePitch);
				uint32 first = in[0];
				uint32 second = in[1];
				uint32 third = below[0];
				uint32 fourth = below[1];

				uint32 blue = (((second & 0x1F) + (fourth & 0x1F) + (third & 0x1F) + (first & 0x1F) - dither + 2) >> 2) & 0x1F;
				uint32 red = (((second & 0xF800) + (fourth & 0xF800) + (third & 0xF800) + (first & 0xF800) - dither + 4096) >> 2) & 0xF800;
				uint32 green = (((second & 0x7E0) + (fourth & 0x7E0) + (third & 0x7E0) + (first & 0x7E0) - dither + 64) >> 2) & 0x7E0;

				dither ^= 1;
				*out = (uint16)(green | blue | red);
				out++;
				in += 2;
			}

			dither ^= 1;
			sourceRow += 2 * sourcePitch;
			destinationRow += destinationPitch;
		}

		break;
	case 4:
		for (int32 y = 0; y < destinationSize->y; y++) {
			const uint16 *in = (const uint16 *)sourceRow;
			uint16 *out = (uint16 *)destinationRow;

			for (int32 x = 0; x < destinationSize->x; x++) {
				const uint16 *below = (const uint16 *)((const byte *)in + sourcePitch);
				uint32 first = in[0];
				uint32 second = in[1];
				uint32 third = below[0];
				uint32 fourth = below[1];

				uint32 red = (((second & 0x7C00) + (fourth & 0x7C00) + (first & 0x7C00) + (third & 0x7C00) - dither + 2048) >> 2) & 0x7C00;
				uint32 alpha = (((second & 0x8000) + (fourth & 0x8000) + (first & 0x8000) + (third & 0x8000) - dither + 0x10000) >> 2) & 0x8000;
				uint32 blue = (((second & 0x1F) + (fourth & 0x1F) + (first & 0x1F) + (third & 0x1F) - dither + 2) >> 2) & 0x1F;
				uint32 green = (((second & 0x3E0) + (fourth & 0x3E0) + (first & 0x3E0) + (third & 0x3E0) - dither + 64) >> 2) & 0x3E0;

				dither ^= 1;
				*out = (uint16)(green | red | alpha | blue);
				out++;
				in += 2;
			}

			dither ^= 1;
			sourceRow += 2 * sourcePitch;
			destinationRow += destinationPitch;
		}

		break;
	case 5:
		for (int32 y = 0; y < destinationSize->y; y++) {
			const uint16 *in = (const uint16 *)sourceRow;
			uint16 *out = (uint16 *)destinationRow;

			for (int32 x = 0; x < destinationSize->x; x++) {
				const uint16 *below = (const uint16 *)((const byte *)in + sourcePitch);
				uint32 first = in[0];
				uint32 second = in[1];
				uint32 third = below[0];
				uint32 fourth = below[1];

				uint32 alpha = (((second & 0xF000) + (fourth & 0xF000) + (third & 0xF000) + (first & 0xF000) - dither + 0x2000) >> 2) & 0xF000;
				uint32 blue = (((fourth & 0xF) + (third & 0xF) + (first & 0xF) + (second & 0xF) - dither + 2) >> 2) & 0xF;
				uint32 green = (((fourth & 0xF0) + (third & 0xF0) + (first & 0xF0) + (second & 0xF0) - dither + 32) >> 2) & 0xF0;
				uint32 red = (((second & 0xF00) + (fourth & 0xF00) + (third & 0xF00) + (first & 0xF00) - dither + 512) >> 2) & 0xF00;

				dither ^= 1;
				*out = (uint16)(red | alpha | blue | green);
				out++;
				in += 2;
			}

			dither ^= 1;
			sourceRow += 2 * sourcePitch;
			destinationRow += destinationPitch;
		}

		break;
	default: {
		uint32 redBias = 2 << info->red.shift;
		uint32 greenBias = 2 << info->green.shift;
		uint32 blueBias = 2 << info->blue.shift;
		uint32 alphaBias = 2 << info->alpha.shift;

		for (int32 y = 0; y < destinationSize->y; y++) {
			const uint16 *in = (const uint16 *)sourceRow;
			uint16 *out = (uint16 *)destinationRow;

			for (int32 x = 0; x < destinationSize->x; x++) {
				const uint16 *below = (const uint16 *)((const byte *)in + sourcePitch);
				uint32 first = in[0];
				uint32 second = in[1];
				uint32 third = below[0];
				uint32 fourth = below[1];

				uint32 redMask = info->red.mask;
				uint32 blueMask = info->blue.mask;
				uint32 alphaMask = info->alpha.mask;
				uint32 greenMask = info->green.mask;

				uint32 redBlue = (redMask & ((redBias + (redMask & first) + (redMask & fourth) + (redMask & third) + (redMask & second) - dither) >> 2)) | (blueMask & ((blueBias + (blueMask & first) + (blueMask & fourth) + (blueMask & third) + (blueMask & second) - dither) >> 2));
				uint32 alpha = alphaMask & ((alphaBias + (alphaMask & first) + (alphaMask & fourth) + (alphaMask & third) + (alphaMask & second) - dither) >> 2);
				uint32 green = greenMask & ((greenBias + (greenMask & fourth) + (greenMask & third) + (greenMask & second) + (greenMask & first) - dither) >> 2);

				*out = (uint16)(green | alpha | redBlue);
				out++;
				in += 2;
				dither ^= 1;
			}

			dither ^= 1;
			sourceRow += 2 * sourcePitch;
			destinationRow += destinationPitch;
		}

		break;
	}
	}

	return dither;
}

void Gk3Engine::fillWords16(void *destination, uint32 value, uint32 count) {
	uint16 *words = (uint16 *)destination;

	if (count == 0)
		return;

	if (((uintptr)destination & 3) != 0) {
		*words = (uint16)value;
		words++;
		count--;
	}

	uint32 pairs = count >> 1;

	for (uint32 i = 0; i < pairs; i++) {
		words[0] = (uint16)value;
		words[1] = (uint16)(value >> 16);
		words += 2;
	}

	if (count & 1)
		*words = (uint16)value;
}

void Gk3Engine::copyWords16(void *destination, const void *source, uint32 count) {
	if (count == 0)
		return;

	memcpy(destination, source, 2 * count);
}

} // End of namespace Gk3
