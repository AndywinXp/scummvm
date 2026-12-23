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
#include "gk3/interface/sprite_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

SpriteControl::SpriteControl() : Control(), _sprite(0), _useBlitFx(false) {
}

SpriteControl::SpriteControl(const Rect *rect) : Control(rect), _sprite(0), _useBlitFx(false) {
}

SpriteControl::SpriteControl(const Point *position, int sprite) : Control(), _sprite(0), _useBlitFx(false) {
	setSprite(position, sprite);
}

SpriteControl::SpriteControl(const SpriteControl &other) : Control(other), _sprite(other._sprite), _blitFx(other._blitFx), _useBlitFx(other._useBlitFx) {
}

SpriteControl::SpriteControl(int dynamicCtor) : Control(dynamicCtor), _sprite(0), _useBlitFx(false) {
}

SpriteControl::~SpriteControl() {
}

SpriteControl *SpriteControl::createInstance() {
	return new SpriteControl(0);
}

void SpriteControl::serializeFieldsCallback(SpriteControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SpriteControl::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const BlitFx defaultBlitFx;
	const bool defaultFalse = false;

	persist->persistSpriteHandle("mSprite", &_sprite, &defaultSpriteHandle);
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistBool(persist, "mUseBlitFx", &_useBlitFx, &defaultFalse);
}

void SpriteControl::acquireResources() {
	if (_sprite) {
		g_engine->addSpriteRef(_sprite);
		g_engine->releaseSpriteRef(_sprite);
	}
}

void SpriteControl::releaseResources() {
	if (_sprite)
		g_engine->unloadSpriteIfUnused(_sprite);
}

void SpriteControl::draw(int surface, const RectList *clip) {
	if (_visible && _sprite) {
		Point position(_rect.left, _rect.top);

		g_engine->blitSpriteClipped(surface, _sprite, &position, nullptr, clip, _useBlitFx ? &_blitFx : nullptr);
	}
}

void SpriteControl::setSprite(const Point *position, int sprite) {
	if (_sprite == sprite) {
		moveTo(position);
		return;
	}

	_sprite = sprite;

	const Point *size = g_engine->getSpriteSize(sprite);
	Rect oldRect = _rect;
	Rect rect(position->x, position->y, position->x + size->x, position->y + size->y);

	setRect(&rect);

	if (oldRect.left == rect.left && oldRect.top == rect.top && oldRect.right == rect.right && oldRect.bottom == rect.bottom)
		refresh();
}

int SpriteControl::getSpriteHandle() const {
	return _sprite;
}

bool SpriteControl::isPixelOpaque(const Point *point) {
	return isSpritePixelOpaque(point, _sprite);
}

void SpriteControl::clearSprite() {
	if (_sprite) {
		_sprite = 0;
		refresh();
	}
}

bool SpriteControl::isSpritePixelOpaque(const Point *point, int sprite) {
	if (!_visible)
		return false;

	Point local(point->x - _rect.left, point->y - _rect.top);
	return g_engine->isSpritePixelOpaque(sprite, &local);
}

} // End of namespace Gk3
