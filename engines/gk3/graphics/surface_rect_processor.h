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

#ifndef GK3_GRAPHICS_SURFACE_RECT_PROCESSOR_H
#define GK3_GRAPHICS_SURFACE_RECT_PROCESSOR_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"

namespace Gk3 {

class GSurface;

class SurfaceRectProcessor {
public:
	SurfaceRectProcessor(GSurface *surface, const Rect *rect);
	virtual ~SurfaceRectProcessor();

	virtual void process();
	virtual void processTile(void *pixels, int32 pitch, const Point *size, const Point *origin) = 0;

protected:
	byte *getAlphaTile(const void *pixels, int32 pitch);

	GSurface *_surface;
	Rect _rect;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_SURFACE_RECT_PROCESSOR_H
