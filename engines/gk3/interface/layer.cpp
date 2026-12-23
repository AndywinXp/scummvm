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
#include "gk3/events/cursor_time_event.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_transition.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Layer::Layer() : ParentControl(), _timeDelay(0) {
	_savedTime = g_engine->getTime();
}

Layer::Layer(const Rect *rect) : ParentControl(rect), _timeDelay(0) {
	_savedTime = g_engine->getTime();
}

Layer::Layer(const Point *position, int sprite) : ParentControl(position, sprite), _timeDelay(0) {
	_savedTime = g_engine->getTime();
}

Layer::Layer(int dynamicCtor) : ParentControl(dynamicCtor), _timeDelay(0), _savedTime(0) {
}

Layer::~Layer() {
}

Layer *Layer::createInstance() {
	return new Layer(0);
}

void Layer::serializeFieldsCallback(Layer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Layer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mTimeDelay", &_timeDelay, &defaultZero);
	Persist::persistValue(persist, "mSavedTime", &_savedTime, &defaultZero);
	_left.persist(persist, "mLeft");
	_top.persist(persist, "mTop");
	_right.persist(persist, "mRight");
	_bottom.persist(persist, "mBottom");

	if (Gk3Engine::isDeveloperMode())
		Persist::persistString(persist, "mLayerName", &_layerName);
}

void Layer::enable() {
	if (!_isActive) {
		_left.clear();
		_top.clear();
		_right.clear();
		_bottom.clear();
		BroadcastTarget::enable();
		_timeDelay += g_engine->getTime() - _savedTime;
	}
}

void Layer::disable() {
	if (_isActive) {
		_savedTime = g_engine->getTime();
		BroadcastTarget::disable();
	}
}

void Layer::dispatchEvent(const RefPtr<ActionEvent> &event) {
	RefPtr<ActionEvent> rebased = event;
	ActionEvent *action = event.get();
	if (action && action->getCategory() == 2) {
		int time = static_cast<CursorTimeEvent *>(action)->getTime();

		if (!_isActive)
			time = _savedTime;

		rebased = CursorTimeEvent::create(action->getId(), time - _timeDelay);
	}

	BroadcastTarget::dispatchEvent(rebased);
	forwardToAll(rebased, &BroadcastTarget::dispatchEvent);
}

void Layer::onLayerActivated(Layer *layer, Layer *other) {
	acquireResources();
}

void Layer::push(int mode) {
	LayerPush transition(this, mode);

	transition.finishPush();
}

void Layer::popIfTopMode1() {
	if (isTop()) {
		LayerPop transition(true);

		transition.finishPop();
	}
}

void Layer::popIfTopMode0() {
	if (isTop()) {
		LayerPop transition(false);

		transition.finishPop();
	}
}

bool Layer::isTop() {
	return this == InterfaceMgr::getTopOrPendingLayer();
}

bool Layer::isOpen() {
	return g_engine->getApp()->getInterfaceMgr()->isLayerOnStack(this);
}

void Layer::captureBorders(int surface, const Rect *rect) {
	Rect inner = *rect;
	Rect leftRect;
	Rect topRect;
	Rect rightRect;
	Rect bottomRect;
	const Point origin(0, 0);

	g_engine->getScreenRect()->getBorderRects(&inner, &leftRect, &topRect, &rightRect, &bottomRect);

	if (leftRect.left | leftRect.bottom | leftRect.right | leftRect.top) {
		_left.create("Layer", &leftRect);
		_left._sprite.blitFrom(surface, &origin, &_left._rect);
		g_engine->fillSpriteRectFactor(_left._sprite.getHandle(), 0, nullptr, 0.5f);
	}

	if (topRect.left | topRect.bottom | topRect.right | topRect.top) {
		_top.create("Layer", &topRect);
		_top._sprite.blitFrom(surface, &origin, &_top._rect);
		g_engine->fillSpriteRectFactor(_top._sprite.getHandle(), 0, nullptr, 0.5f);
	}

	if (rightRect.left | rightRect.bottom | rightRect.right | rightRect.top) {
		_right.create("Layer", &rightRect);
		_right._sprite.blitFrom(surface, &origin, &_right._rect);
		g_engine->fillSpriteRectFactor(_right._sprite.getHandle(), 0, nullptr, 0.5f);
	}

	if (bottomRect.left | bottomRect.bottom | bottomRect.right | bottomRect.top) {
		_bottom.create("Layer", &bottomRect);
		_bottom._sprite.blitFrom(surface, &origin, &_bottom._rect);
		g_engine->fillSpriteRectFactor(_bottom._sprite.getHandle(), 0, nullptr, 0.5f);
	}
}

void Layer::drawBorders(int surface, const RectList *clip) {
	if (_left._sprite.getHandle())
		_left.draw(surface, clip);

	if (_top._sprite.getHandle())
		_top.draw(surface, clip);

	if (_right._sprite.getHandle())
		_right.draw(surface, clip);

	if (_bottom._sprite.getHandle())
		_bottom.draw(surface, clip);
}

void Layer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	const Rect *currentScreen = g_engine->getScreenRect();
	Point layerSize;

	_rect.getSize(&layerSize);

	if (layerSize.x == size->x && layerSize.y == size->y) {
		setRect(currentScreen);
	} else {
		Rect centered = _rect;

		centered.centerOn(designRect);

		if (centered.left == _rect.left && centered.top == _rect.top && centered.right == _rect.right && centered.bottom == _rect.bottom) {
			centered.centerOn(screenRect);

			Point position(centered.left, centered.top);

			moveTo(&position);
		}
	}

	int32 bottom = size->y;
	int32 right = size->x;
	int32 top = 0;
	int32 left = 0;

	if (_bottom._rect.left < _bottom._rect.right && _bottom._rect.top < _bottom._rect.bottom)
		bottom = _bottom._rect.top;

	if (_right._rect.left < _right._rect.right && _right._rect.top < _right._rect.bottom)
		right = _right._rect.left;

	if (_top._rect.left < _top._rect.right && _top._rect.top < _top._rect.bottom)
		top = _top._rect.bottom;

	if (_left._rect.left < _left._rect.right && _left._rect.top < _left._rect.bottom)
		left = _left._rect.right;

	Rect covered(left, top, right, bottom);

	if (left == currentScreen->left && top == currentScreen->top && right == currentScreen->right && bottom == currentScreen->bottom) {
		_left.clear();
		_top.clear();
		_right.clear();
		_bottom.clear();
	} else {
		Rect leftRect;
		Rect topRect;
		Rect rightRect;
		Rect bottomRect;
		Point borderSize;

		covered.centerOn(currentScreen);
		currentScreen->getBorderRects(&covered, &leftRect, &topRect, &rightRect, &bottomRect);

		_left._rect = leftRect;
		_left._rect.getSize(&borderSize);
		_left._sprite.create("Layer", &borderSize, 0);
		_top._rect = topRect;
		_top._rect.getSize(&borderSize);
		_top._sprite.create("Layer", &borderSize, 0);
		_right.create("Layer", &rightRect);
		_bottom.create("Layer", &bottomRect);
	}
}

int32 Layer::getTime() {
	int32 time = g_engine->getTime();

	if (!_isActive)
		time = _savedTime;

	return time - _timeDelay;
}

} // End of namespace Gk3
