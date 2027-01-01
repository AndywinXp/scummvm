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

#include "video/quicktime/modern/compositor.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/indexed_tables.h"
#include "video/quicktime/modern/matte.h"
#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

using namespace QuickTime;

Layer::Layer(const Common::Rect &bounds, const Graphics::PixelFormat &format) : _bounds(bounds), _colors(256), _seed(0), _displayOrder(false) {
	if (!bounds.isEmpty())
		_surface.create(bounds.width(), bounds.height(), format);

	memset(_palette, 0, sizeof(_palette));
}

void Layer::setPalette(const byte *rgb, uint colors, uint32 seed) {
	_colors = MIN<uint>(colors, 256);
	memcpy(_palette, rgb, _colors * 3);
	_seed = seed;
}

Compositor::Compositor(const DisplayModel &display, Version version) : _display(display), _version(version), _background(0), _paletteChanged(false),
		_damaged(false), _composite(nullptr) {
	memset(_palette, 0, sizeof(_palette));

	if (!display.isIndexed())
		return;

	// the first picture brings the palette to the host
	_paletteChanged = true;

	// the modern releases show the default colour table of the depth, with white first, where the
	// display model of a depth has the one of the drivers of the older engines; a palette that the
	// host has set is the display's own
	if (display.paletteMode == DisplayModel::kPaletteCustom)
		memcpy(_palette, display.palette, sizeof(_palette));
	else
		memcpy(_palette, defaultIndexedPalette(display.depth), display.paletteSize() * 3);
}

Compositor::~Compositor() {
	for (uint i = 0; i < _layers.size(); i++)
		delete _layers[i];
}

void Compositor::setBox(const Common::Rect &box) {
	_box = box;
	_surface.free();

	if (!box.isEmpty() && box.isValidRect()) {
		_surface.create(box.width(), box.height(), _display.frameFormat());
		fillSurface(_surface);
	}

	damage(box);
}

void Compositor::setPalette(const byte *rgb, uint colors, uint32 seed) {
	memcpy(_palette, rgb, MIN<uint>(colors, 256) * 3);
	_paletteChanged = true;
}

void Compositor::damage(const Common::Rect &area) {
	Common::Rect local = area;
	local.translate(-_box.left, -_box.top);

	if (local.isEmpty())
		return;

	if (!_damaged) {
		_damagedArea = local;
		_damaged = true;
	} else {
		_damagedArea.extend(local);
	}
}

void Compositor::clearDamage() {
	_damaged = false;
	_damagedArea = Common::Rect();
	_paletteChanged = false;
}

Layer *Compositor::newLayer(const Common::Rect &bounds, const Graphics::PixelFormat &format) {
	Layer *layer = new Layer(bounds, format);
	_layers.push_back(layer);
	return layer;
}

void Compositor::releaseLayer(Layer *layer) {
	for (uint i = 0; i < _layers.size(); i++) {
		if (_layers[i] == layer) {
			_layers.remove_at(i);
			if (_composite == layer)
				_composite = nullptr;

			delete layer;
			return;
		}
	}
}

void Compositor::setCompositeNeeded(bool needed) {
	if (needed && !_composite) {
		_composite = newLayer(_box, _display.frameFormat());
		fillRect(TransferTarget(*_composite->surface().surfacePtr()), Common::Rect(_composite->surface().w, _composite->surface().h),
			eraseColor(_composite->surface().format));
	} else if (!needed && _composite) {
		releaseLayer(_composite);
	}
}

void Compositor::fillSurface(Graphics::ManagedSurface &surface) {
	if (!surface.w || !surface.h)
		return;

	fillRect(TransferTarget(*surface.surfacePtr()), Common::Rect(surface.w, surface.h), _background);
}

uint32 Compositor::eraseColor(const Graphics::PixelFormat &format) const {
	// 4.1.2 erases through the raster of QuickDraw, which widens the five green bits of a 5-6-5 word with a clear low bit
	if (_version >= kVersion4_12 && format.bytesPerPixel == 2 && format.gBits() == 6)
		return _background & ~0x20u;

	return _background;
}

void Compositor::eraseSurface(Graphics::ManagedSurface &surface, const Region &area, int originX, int originY, bool quickDraw) {
	if (!surface.w || !surface.h)
		return;

	TransferTarget target(*surface.surfacePtr());
	Common::Rect bounds = area.bounds();
	bounds.translate(-originX, -originY);

	const uint32 color = quickDraw ? eraseColor(surface.format) : _background;

	if (area.isRect()) {
		fillRect(target, bounds, color);
		return;
	}

	bounds.clip(Common::Rect(surface.w, surface.h));

	for (int y = bounds.top; y < bounds.bottom; y++) {
		for (int x = bounds.left; x < bounds.right; x++) {
			if (area.contains(x + originX, y + originY))
				fillRect(target, Common::Rect(x, y, x + 1, y + 1), color);
		}
	}
}

void Compositor::erase(const Region &area, bool quickDraw) {
	if (area.isEmpty())
		return;

	eraseSurface(_surface, area, _box.left, _box.top, quickDraw);

	if (_composite)
		eraseSurface(_composite->surface(), area, _composite->bounds().left, _composite->bounds().top, quickDraw);

	damage(area.bounds());
}

void Compositor::draw(const Layer &source, const Common::Rect &sourceRect, const Matrix &matrix, const Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination) {
	drawThrough(source, sourceRect, matrix, clip, matte, mode, destination, kPathCopyBits, false);
}

void Compositor::drawImage(const Layer &source, const Common::Rect &sourceRect, const Matrix &matrix, const Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination) {
	drawThrough(source, sourceRect, matrix, clip, matte, mode, destination, kPathImageCodec, false);
}

void Compositor::drawMoved(const Layer &source, const Common::Rect &sourceRect, const Matrix &matrix, const Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination) {
	drawThrough(source, sourceRect, matrix, clip, matte, mode, destination, kPathImageCodec, true);
}

void Compositor::drawThrough(const Layer &source, const Common::Rect &sourceRect, const Matrix &matrix, const Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination, TransferPath path, bool moved) {
	Graphics::ManagedSurface &out = destination ? destination->surface() : _surface;

	if (!out.w || !out.h || !source.surface().w || !source.surface().h)
		return;

	// The surfaces start at the top left corner of their area; the matrix and the clip are in movie
	// coordinates
	int originX = destination ? destination->bounds().left : _box.left;
	int originY = destination ? destination->bounds().top : _box.top;
	Matrix local = matrix;
	local.m[2][0] -= (Fixed)((uint32)originX << 16);
	local.m[2][1] -= (Fixed)((uint32)originY << 16);

	Region clipped;
	TransferOptions options;
	options.mode = mode;
	options.matte = matte;
	options.path = path;
	options.smoothDouble = path == kPathImageCodec;
	options.raster = matte != nullptr;
	options.displayOrder = path == kPathImageCodec && source.isDisplayOrder();

	if (clip) {
		clipped = *clip;
		clipped.offset(-originX, -originY);
		options.clip = &clipped;
	}

	const Graphics::Surface &sourcePixels = source.surface().rawSurface();
	TransferSource from = sourcePixels.format.bytesPerPixel == 1 ? TransferSource(sourcePixels, 8, source.palette(), source.paletteColors()) : TransferSource(sourcePixels);
	TransferTarget to(*out.surfacePtr());

	if (out.format.bytesPerPixel == 1) {
		// A layer of an indexed display holds the indices of the display, in its depth and with its palette; the layer of an indexed
		// track on a display of full colour holds the indices of the track
		if (destination && !_display.isIndexed())
			to = TransferTarget(*out.surfacePtr(), 8, destination->palette(), 256);
		else
			to = TransferTarget(*out.surfacePtr(), _display.depth, destination && destination != _composite ? destination->palette() : _palette,
				_display.paletteSize());
	}

	// The matte of a track is dithered where the clip lets the picture through and the picture is
	// copied through the bits of it
	Region shown;
	if (matte && matte->shortRows && path == kPathCopyBits && matrixType(local) < kMatrixRotate && local.m[0][0] > 0 && local.m[1][1] > 0) {
		Common::Rect placed = sourceRect;
		transformRect(local, placed);
		MatteMask::ofImage(*matte, sourceRect, placed, options.clip, _version, shown);
		options.matte = nullptr;
		options.clip = &shown;
	} else if (matte && matte->shortRows && path == kPathImageCodec && matrixType(local) <= kMatrixTranslate) {
		Common::Rect placed = sourceRect;
		transformRect(local, placed);

		const uint bits = to.isIndexed() ? to.depth : out.format.bytesPerPixel * 8;
		if (MatteMask::ofSequence(*matte, sourceRect, placed, sourceRect.top, options.clip, Common::Rect(out.w, out.h), MatteMask::pixelShift(bits), _version,
				shown)) {
			options.matte = nullptr;
			options.clip = &shown;
			options.mode = GraphicsMode();
		}
	}

	// A picture that only moves goes through the converter that copies it as it is
	if (moved && !options.matte && matrixType(local) <= kMatrixTranslate) {
		Common::Rect placed = sourceRect;
		transformRect(local, placed);
		transferRect(from, sourceRect, to, placed, options, _version);
	} else {
		transferWarp(from, sourceRect, local, to, options, _version);
	}

	if (!destination) {
		Common::Rect area = sourceRect;
		transformRect(matrix, area);
		damage(area);
	}
}

void Compositor::flushComposite(const Region &mask) {
	if (!_composite || mask.isEmpty() || !_surface.w || !_composite->surface().w)
		return;

	Region local = mask;
	local.offset(-_box.left, -_box.top);

	const Graphics::Surface &compositePixels = _composite->surface().rawSurface();
	TransferSource from = compositePixels.format.bytesPerPixel == 1 ? TransferSource(compositePixels, 8, _composite->palette(), _composite->paletteColors()) :
		TransferSource(compositePixels);
	TransferTarget to(*_surface.surfacePtr());

	if (_surface.format.bytesPerPixel == 1)
		to = TransferTarget(*_surface.surfacePtr(), _display.depth, _palette, _display.paletteSize());

	TransferOptions options;
	options.mode.mode = kModeDitherCopy;
	options.clip = &local;

	transferRect(from, Common::Rect(compositePixels.w, compositePixels.h), to, Common::Rect(_surface.w, _surface.h), options, _version);
	damage(mask.bounds());
}

} // End of namespace QuickTimeModern
