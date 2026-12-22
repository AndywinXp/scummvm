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
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/surface_tint_processor.h"

namespace Gk3 {

SurfaceTintProcessor::SurfaceTintProcessor(GSurface *surface, const Rect *rect, uint32 color, const BlitFx *blitFx) : SurfaceRectProcessor(surface, rect), _format(surface->getFormat()) {
	int32 amount = (int32)(int64)(blitFx->srcOpacity * 256.0);
	int32 inverse = 256 - amount;
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(_format);
	uint32 redTerm = amount * (color & 0xFF);
	uint32 blueTerm = amount * ((color >> 16) & 0xFF);
	uint32 greenTerm = amount * ((color >> 8) & 0xFF);

	for (int32 n = 0; n < 256; n++) {
		uint32 step = greenTerm + n * inverse;

		_redTable[n] = (uint16)((redTerm - greenTerm + step) >> (format->red.loss + 8) << format->red.shift);
		_greenTable[n] = (uint16)(step >> (format->green.loss + 8) << format->green.shift);
		_blueTable[n] = (uint16)((blueTerm - greenTerm + step) >> (format->blue.loss + 8) << format->blue.shift);
	}
}

SurfaceTintProcessor::~SurfaceTintProcessor() {
}

void SurfaceTintProcessor::processTile(void *pixels, int32 pitch, const Point *size, const Point *origin) {
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(_format);
	int32 stride = pitch / 2;
	uint16 *row = (uint16 *)pixels;

	for (int32 y = 0; y < size->y; y++) {
		for (int32 x = 0; x < size->x; x++) {
			uint32 pixel = row[x];

			row[x] = _blueTable[(byte)(pixel >> format->blue.shift << format->blue.loss)] | _redTable[(byte)(pixel >> format->red.shift << format->red.loss)] | _greenTable[(byte)(pixel >> format->green.shift << format->green.loss)];
		}

		row += stride;
	}
}

} // End of namespace Gk3
