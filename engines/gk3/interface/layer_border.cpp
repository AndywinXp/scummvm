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
#include "gk3/interface/layer_border.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

LayerBorder::LayerBorder() : _rect(Rect::zero) {
}

LayerBorder::~LayerBorder() {
	_sprite.release();
}

void LayerBorder::create(const char *name, const Rect *rect) {
	_rect = *rect;
	_sprite.create(name, _rect.right - _rect.left, _rect.bottom - _rect.top, 0);
}

void LayerBorder::clear() {
	_rect = Rect::zero;
	_sprite.assign(0);
}

void LayerBorder::draw(int surface, const RectList *clip) {
	Point position(_rect.left, _rect.top);

	g_engine->blitSpriteClipped(surface, _sprite.getHandle(), &position, nullptr, clip, nullptr);
}

bool LayerBorder::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = _sprite.persist(persist, name);

	if (!Persist::serializeRect(persist, "mRect", &_rect.left, &Rect::zero.left))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
