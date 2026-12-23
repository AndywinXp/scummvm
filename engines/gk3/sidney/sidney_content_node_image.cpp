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
#include "gk3/base/rect_list.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_content_node_image.h"

namespace Gk3 {

SidneyContentNodeImage::SidneyContentNodeImage() : SidneyContentNode(), _dirty(false), _width(0), _sprite(0) {
}

SidneyContentNodeImage::SidneyContentNodeImage(int dynamicCtor) : SidneyContentNode(dynamicCtor), _dirty(false), _width(0), _sprite(0) {
}

SidneyContentNodeImage::~SidneyContentNodeImage() {
}

SidneyContentNodeImage *SidneyContentNodeImage::createInstance() {
	return new SidneyContentNodeImage(0);
}

void SidneyContentNodeImage::serializeFieldsCallback(SidneyContentNodeImage *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyContentNodeImage::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;
	const int defaultSpriteHandle = 0;

	Persist::persistBool(persist, "mDirty", &_dirty, &defaultFalse);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZero);
	persist->persistSpriteHandle("mSprite", &_sprite, &defaultSpriteHandle);
}

void SidneyContentNodeImage::setWidth(int32 width) {
	_width = width;
}

int SidneyContentNodeImage::getNodeType() {
	return 1;
}

bool SidneyContentNodeImage::isInline() {
	return true;
}

bool SidneyContentNodeImage::getLinkAt(int32 x, int32 y, Common::String &link) {
	return false;
}

int32 SidneyContentNodeImage::getWidth() {
	return g_engine->getSpriteSize(_sprite)->x;
}

int32 SidneyContentNodeImage::getHeightForWidth(int32 width) {
	return g_engine->getSpriteSize(_sprite)->y;
}

void SidneyContentNodeImage::setSprite(const Common::String &name) {
	int sprite = g_engine->getSprite(name.c_str(), 0, 0);

	if (_sprite != sprite) {
		_sprite = sprite;
		_dirty = true;
	}
}

void SidneyContentNodeImage::setXY(int32 x, int32 y) {
	_y = y;
	_x = x;

	Point position(x, y);

	moveTo(&position);
}

void SidneyContentNodeImage::draw(int surface, const RectList *clip) {
	if (_dirty) {
		const Point *size = g_engine->getSpriteSize(_sprite);
		int32 width = size->x;
		int32 height = size->y;

		_dirty = false;

		if (width > _width)
			width = _width;

		Rect oldRect = _rect;
		Rect newRect(_x, _y, _x + width, _y + height);

		setRect(&newRect);

		if (oldRect.left == newRect.left && oldRect.top == newRect.top && oldRect.right == newRect.right && oldRect.bottom == newRect.bottom)
			invalidate();

		if (!_visible)
			setVisible(true);
	}

	if (!_visible)
		return;

	if (_sprite) {
		RectList clipped;
		Rect bounds = _rect;

		if (clip->clip(&bounds, &clipped)) {
			Point position(_rect.left, _rect.top);

			g_engine->blitSpriteClipped(surface, _sprite, &position, nullptr, &clipped, nullptr);
		}
	}
}

} // End of namespace Gk3
