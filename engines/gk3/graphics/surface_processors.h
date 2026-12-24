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

#ifndef GK3_GRAPHICS_SURFACE_PROCESSORS_H
#define GK3_GRAPHICS_SURFACE_PROCESSORS_H

#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"

namespace Gk3 {

class GBitmap8;
class GSurface;

class BlitFx {
public:
	BlitFx() : function(0), srcOpacity(1.0f), dstOpacity(1.0f), alphaChannel(0), padding(0) {}

	int function;
	float srcOpacity;
	float dstOpacity;
	int alphaChannel;
	int padding;
};

struct PixelChannelInfo {
	uint32 shift;
	uint32 loss;
	uint32 mask;
	uint32 max;
};

struct PixelFormatInfo {
	PixelChannelInfo alpha;
	PixelChannelInfo red;
	PixelChannelInfo green;
	PixelChannelInfo blue;
};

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

class SurfaceBlendProcessor : public SurfaceRectProcessor {
public:
	SurfaceBlendProcessor(GSurface *destination, GSurface *source, const Rect *rect, const Point *sourceOrigin, const BlitFx *blitFx);
	~SurfaceBlendProcessor() override;

	void processTile(void *pixels, int32 pitch, const Point *size, const Point *origin) override;

private:
	void processTileWithAlpha(void *pixels, int32 pitch, const Point *size, const Point *origin);

	GSurface *_sourceSurface;
	uint16 *_sourcePixels;
	int32 _sourcePitch;
	int32 _sourceColorKey;
	GBitmap8 *_alphaMask;
	byte *_alphaPixels;
	int32 _alphaPitch;
	int32 _srcOpacityFixed;
	int32 _dstOpacityFixed;
};

class SurfaceTintProcessor : public SurfaceRectProcessor {
public:
	SurfaceTintProcessor(GSurface *surface, const Rect *rect, uint32 color, const BlitFx *blitFx);
	~SurfaceTintProcessor() override;

	void processTile(void *pixels, int32 pitch, const Point *size, const Point *origin) override;

private:
	void processTileWithAlpha(void *pixels, int32 pitch, const Point *size);

	int _format;
	int32 _inverse;
	uint16 _redTable[256];
	uint16 _greenTable[256];
	uint16 _blueTable[256];
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_SURFACE_PROCESSORS_H
