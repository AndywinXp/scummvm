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

namespace QuickTimeModern {

using namespace QuickTime;

Layer::Layer(const Common::Rect &bounds, const Graphics::PixelFormat &format) : _bounds(bounds), _seed(0) {
	if (!bounds.isEmpty())
		_surface.create(bounds.width(), bounds.height(), format);

	memset(_palette, 0, sizeof(_palette));
}

void Layer::setPalette(const byte *rgb, uint colors, uint32 seed) {
	memcpy(_palette, rgb, MIN<uint>(colors, 256) * 3);
	_seed = seed;
}

Compositor::Compositor(const DisplayModel &display, Version version) : _display(display), _version(version), _background(0), _paletteChanged(false),
		_damaged(false), _composite(nullptr) {
	memset(_palette, 0, sizeof(_palette));
	if (display.isIndexed())
		memcpy(_palette, display.palette, sizeof(_palette));
}

Compositor::~Compositor() {
	for (uint i = 0; i < _layers.size(); i++)
		delete _layers[i];
}

void Compositor::setBox(const Common::Rect &box) {
	_box = box;
	_surface.free();

	if (!box.isEmpty() && box.isValidRect())
		_surface.create(box.width(), box.height(), _display.frameFormat());

	damage(Common::Rect(box.width(), box.height()));
}

void Compositor::setPalette(const byte *rgb, uint colors, uint32 seed) {
	memcpy(_palette, rgb, MIN<uint>(colors, 256) * 3);
	_paletteChanged = true;
}

void Compositor::damage(const Common::Rect &area) {
	if (area.isEmpty())
		return;

	if (!_damaged) {
		_damagedArea = area;
		_damaged = true;
	} else {
		_damagedArea.extend(area);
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
	if (needed && !_composite)
		_composite = newLayer(Common::Rect(_box.width(), _box.height()), _display.frameFormat());
	else if (!needed && _composite)
		releaseLayer(_composite);
}

void Compositor::erase(const Region &area) {
	warning("QuickTimeModern: the compositor does not erase yet");
}

void Compositor::draw(const Layer &source, const Common::Rect &sourceRect, const Matrix &matrix, const Region *clip, const Matte *matte,
		const GraphicsMode &mode, Layer *destination) {
	warning("QuickTimeModern: the compositor does not draw yet");
}

void Compositor::flushComposite(const Region &mask) {
	warning("QuickTimeModern: the compositor does not flush the composite yet");
}

} // End of namespace QuickTimeModern
