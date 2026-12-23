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
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/surface_blend_processor.h"
#include "gk3/graphics/surface_rect_processor.h"
#include "gk3/graphics/surface_tint_processor.h"

namespace Gk3 {

SurfaceRectProcessor::SurfaceRectProcessor(GSurface *surface, const Rect *rect) : _surface(surface), _rect(*rect) {
}

SurfaceRectProcessor::~SurfaceRectProcessor() {
}

void SurfaceRectProcessor::process() {
	byte *bits = (byte *)_surface->lock(0xFFFF);
	int32 pitch = _surface->getPitch();
	byte *start = bits + 2 * _rect.left + 2 * _rect.top * (pitch / 2);
	Point size(_rect.right - _rect.left, _rect.bottom - _rect.top);
	Point origin(0, 0);

	processTile(start, pitch, &size, &origin);
	_surface->unlock();
}

byte *SurfaceRectProcessor::getAlphaTile(const void *pixels, int32 pitch) {
	int32 offset = (int32)((const byte *)pixels - (const byte *)_surface->getLockedBits());
	int32 row = offset / pitch;
	int32 column = (offset - row * pitch) / 2;

	return _surface->getAlphaPlane() + row * _surface->getAlphaPitch() + column;
}

SurfaceBlendProcessor::SurfaceBlendProcessor(GSurface *destination, GSurface *source, const Rect *rect, const Point *sourceOrigin, const BlitFx *blitFx) : SurfaceRectProcessor(destination, rect) {
	_srcOpacityFixed = (int32)(blitFx->srcOpacity * 65536.0f);
	_dstOpacityFixed = (int32)(blitFx->dstOpacity * 65536.0f);
	_sourceSurface = source;
	_sourcePixels = (uint16 *)source->lock(1);
	_sourcePitch = source->getPitch();
	_sourceColorKey = -1;

	if ((source->getFlags() & GSurface::kFlagTransparent) != 0)
		_sourceColorKey = source->getColorKeyPixel();

	_sourcePixels = &_sourcePixels[sourceOrigin->x + sourceOrigin->y * (_sourcePitch / 2)];

	if (blitFx->alphaChannel) {
		_alphaMask = g_engine->getBitmap8Object(blitFx->alphaChannel);
		_alphaPixels = (byte *)_alphaMask->lockPixels();
		_alphaPitch = _alphaMask->getPitch();

		double scaled = Gk3Engine::truncateToFloatPrecision((double)_srcOpacityFixed * 1.0039216f);

		_srcOpacityFixed = (int32)Gk3Engine::truncateToFloatPrecision(scaled + 0.5);
		_alphaPixels += sourceOrigin->x + sourceOrigin->y * _alphaPitch;
	} else {
		_alphaMask = nullptr;
		_alphaPixels = nullptr;
		_alphaPitch = 0;
	}
}

SurfaceBlendProcessor::~SurfaceBlendProcessor() {
	_sourceSurface->unlock();

	if (_alphaMask)
		_alphaMask->unlockPixels();
}

void SurfaceBlendProcessor::processTile(void *pixels, int32 pitch, const Point *size, const Point *origin) {
	if (_surface->hasAlphaPlane()) {
		processTileWithAlpha(pixels, pitch, size, origin);
		return;
	}

	int32 destinationStride = pitch / 2;
	int32 sourceStride = _sourcePitch / 2;
	const uint16 *sourceRow = &_sourcePixels[origin->x + sourceStride * origin->y];
	const byte *alphaRow = _alphaPixels;
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(_sourceSurface->getFormat());
	uint16 *destinationRow = (uint16 *)pixels;

	if (alphaRow)
		alphaRow += origin->x + origin->y * _alphaPitch;

	for (int32 y = 0; y < size->y; y++) {
		for (int32 x = 0; x < size->x; x++) {
			uint32 sourcePixel = sourceRow[x];

			if ((int32)sourcePixel == _sourceColorKey)
				continue;

			uint32 destinationPixel = destinationRow[x];
			uint32 sourceColor = _sourceSurface->pixelToColorRef(sourcePixel);
			uint32 destinationColor = _sourceSurface->pixelToColorRef(destinationPixel);
			int32 sourceOpacity = _srcOpacityFixed;
			int32 destinationOpacity = _dstOpacityFixed;

			if (alphaRow) {
				sourceOpacity = (_srcOpacityFixed * alphaRow[x]) >> 8;
				destinationOpacity = 0x10000 - sourceOpacity;
			}

			int32 red = (sourceOpacity * (int32)(sourceColor & 0xFF) + destinationOpacity * (int32)(destinationColor & 0xFF)) >> 16;
			int32 green = (sourceOpacity * (int32)((sourceColor >> 8) & 0xFF) + destinationOpacity * (int32)((destinationColor >> 8) & 0xFF)) >> 16;
			int32 blue = (sourceOpacity * (int32)((sourceColor >> 16) & 0xFF) + destinationOpacity * (int32)((destinationColor >> 16) & 0xFF)) >> 16;

			if (red < 0)
				red = 0;
			else if (red > 255)
				red = 255;

			if (green < 0)
				green = 0;
			else if (green > 255)
				green = 255;

			if (blue < 0)
				blue = 0;
			else if (blue > 255)
				blue = 255;

			destinationRow[x] = (uint16)((green >> format->green.loss << format->green.shift) | (blue >> format->blue.loss << format->blue.shift) | (red >> format->red.loss << format->red.shift));
		}

		destinationRow += destinationStride;
		sourceRow += sourceStride;

		if (alphaRow)
			alphaRow += _alphaPitch;
	}
}

void SurfaceBlendProcessor::processTileWithAlpha(void *pixels, int32 pitch, const Point *size, const Point *origin) {
	int32 destinationStride = pitch / 2;
	int32 sourceStride = _sourcePitch / 2;
	const uint16 *sourceRow = &_sourcePixels[origin->x + sourceStride * origin->y];
	const byte *maskRow = _alphaPixels;
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(_sourceSurface->getFormat());
	uint16 *destinationRow = (uint16 *)pixels;
	byte *planeRow = getAlphaTile(pixels, pitch);
	int32 planeStride = _surface->getAlphaPitch();
	int32 sourceFixed = _srcOpacityFixed;
	int32 destinationFixed = _dstOpacityFixed;
	bool clamped = false;

	if (maskRow)
		maskRow += origin->x + origin->y * _alphaPitch;

	if (sourceFixed < 0) {
		sourceFixed = 0;
		clamped = true;
	} else if (sourceFixed > 0x400000) {
		sourceFixed = 0x400000;
		clamped = true;
	}

	if (destinationFixed < 0) {
		destinationFixed = 0;
		clamped = true;
	} else if (destinationFixed > 0x10000) {
		destinationFixed = 0x10000;
		clamped = true;
	}

	for (int32 y = 0; y < size->y; y++) {
		for (int32 x = 0; x < size->x; x++) {
			uint32 sourcePixel = sourceRow[x];

			if ((int32)sourcePixel == _sourceColorKey)
				continue;

			uint32 destinationPixel = destinationRow[x];
			uint32 sourceColor = _sourceSurface->pixelToColorRef(sourcePixel);
			uint32 destinationColor = _sourceSurface->pixelToColorRef(destinationPixel);
			int32 sourceOpacity = sourceFixed;
			int32 destinationOpacity = destinationFixed;

			if (maskRow) {
				sourceOpacity = (sourceFixed * maskRow[x]) >> 8;
				destinationOpacity = 0x10000 - sourceOpacity;

				if (destinationOpacity < 0) {
					destinationOpacity = 0;
					clamped = true;
				}
			}

			int32 red = (sourceOpacity * (int32)(sourceColor & 0xFF) + destinationOpacity * (int32)(destinationColor & 0xFF)) >> 16;
			int32 green = (sourceOpacity * (int32)((sourceColor >> 8) & 0xFF) + destinationOpacity * (int32)((destinationColor >> 8) & 0xFF)) >> 16;
			int32 blue = (sourceOpacity * (int32)((sourceColor >> 16) & 0xFF) + destinationOpacity * (int32)((destinationColor >> 16) & 0xFF)) >> 16;

			if (red > 255)
				red = 255;

			if (green > 255)
				green = 255;

			if (blue > 255)
				blue = 255;

			destinationRow[x] = (uint16)((green >> format->green.loss << format->green.shift) | (blue >> format->blue.loss << format->blue.shift) | (red >> format->red.loss << format->red.shift));

			uint32 transmittance = 255 - planeRow[x];

			transmittance = ((uint32)destinationOpacity * transmittance + 0x8000) >> 16;
			planeRow[x] = (byte)(255 - transmittance);
		}

		destinationRow += destinationStride;
		sourceRow += sourceStride;
		planeRow += planeStride;

		if (maskRow)
			maskRow += _alphaPitch;
	}

	if (clamped)
		_surface->warnAlphaClamp("blend opacity is outside the range 0 to 1");
}

SurfaceTintProcessor::SurfaceTintProcessor(GSurface *surface, const Rect *rect, uint32 color, const BlitFx *blitFx) : SurfaceRectProcessor(surface, rect), _format(surface->getFormat()) {
	int32 amount = (int32)(int64)(blitFx->srcOpacity * 256.0);
	int32 inverse = 256 - amount;

	if (surface->hasAlphaPlane() && (amount < 0 || amount > 256)) {
		surface->warnAlphaClamp("tint opacity is outside the range 0 to 1");
		amount = amount < 0 ? 0 : 256;
		inverse = 256 - amount;
	}

	_inverse = inverse;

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

void SurfaceTintProcessor::processTileWithAlpha(void *pixels, int32 pitch, const Point *size) {
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(_format);
	int32 stride = pitch / 2;
	uint16 *row = (uint16 *)pixels;
	byte *planeRow = getAlphaTile(pixels, pitch);
	int32 planeStride = _surface->getAlphaPitch();

	for (int32 y = 0; y < size->y; y++) {
		for (int32 x = 0; x < size->x; x++) {
			uint32 pixel = row[x];

			row[x] = _blueTable[(byte)(pixel >> format->blue.shift << format->blue.loss)] | _redTable[(byte)(pixel >> format->red.shift << format->red.loss)] | _greenTable[(byte)(pixel >> format->green.shift << format->green.loss)];

			int32 transmittance = ((255 - planeRow[x]) * _inverse + 128) >> 8;

			planeRow[x] = (byte)(255 - transmittance);
		}

		row += stride;
		planeRow += planeStride;
	}
}

void SurfaceTintProcessor::processTile(void *pixels, int32 pitch, const Point *size, const Point *origin) {
	if (_surface->hasAlphaPlane()) {
		processTileWithAlpha(pixels, pitch, size);
		return;
	}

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
