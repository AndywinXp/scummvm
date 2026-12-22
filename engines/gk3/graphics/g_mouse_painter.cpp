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
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const uint32 kEngineFlagMouseTicks = 0x4000;

GMousePainter::GMousePainter() : _sprite(0), _size(0, 0), _hotSpot(0, 0) {
	_oldPainter = g_engine->getMousePainter();
	g_engine->setMousePainter(this);
}

GMousePainter::GMousePainter(int dynamicCtor) : _sprite(0), _size(0, 0), _hotSpot(0, 0), _oldPainter(nullptr) {
}

GMousePainter::~GMousePainter() {
	g_engine->setMousePainter(_oldPainter);
}

GMousePainter *GMousePainter::getPainter() {
	return g_engine->getMousePainter();
}

GMousePainter *GMousePainter::createDefaultPainter() {
	g_engine->setDefaultMousePainter(new GMousePainter());
	return g_engine->getDefaultMousePainter();
}

void GMousePainter::destroyDefaultPainter() {
	delete g_engine->getDefaultMousePainter();
	g_engine->setDefaultMousePainter(nullptr);
}

void GMousePainter::invalidateInterface(int visible) {
}

void GMousePainter::setSprite(int spriteHandle) {
	_sprite = spriteHandle;

	const Point *size = g_engine->getSpriteSize(spriteHandle);

	_size.x = size->x;
	_size.y = size->y;
}

void GMousePainter::setBlitFx(const BlitFx *blitFx) {
	if (blitFx)
		_blitFx = *blitFx;
	else
		_blitFx.function = 0;
}

void GMousePainter::setHotSpot(const Point *hotSpot) {
	_hotSpot.x = hotSpot->x;
	_hotSpot.y = hotSpot->y;
}

Rect GMousePainter::getRect(const Point *position) {
	int32 left = position->x - _hotSpot.x;
	int32 top = position->y - _hotSpot.y;
	return Rect(left, top, left + _size.x, top + _size.y);
}

void GMousePainter::draw(int surface, const Point *position) {
	Rect rect = getRect(position);
	Point origin(rect.left, rect.top);

	if (_sprite)
		g_engine->blitSprite(surface, _sprite, &origin, nullptr, &_blitFx);
}

void GMousePainter::paintHook4() {
	if ((g_engine->getEngineFlags() & kEngineFlagMouseTicks) != 0)
		g_engine->drawPaintIndicator(false, 0, 255, 0);
}

void GMousePainter::paintHook5() {
	if ((g_engine->getEngineFlags() & kEngineFlagMouseTicks) != 0)
		g_engine->drawPaintIndicator(true, 255, 0, 0);
}

void GMousePainter::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const BlitFx defaultBlitFx;

	persist->persistInstanceReference("oldPainter", (void **)&_oldPainter, ClassInfo::findByName("GMousePainter"));
	persist->persistSpriteHandle("mSprite", &_sprite, &defaultSpriteHandle);
	Persist::persistPointWithDefault(persist, "mSize", &_size.x);
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistPointWithDefault(persist, "mHotSpot", &_hotSpot.x);
}

void GMousePainter::serializeStatics(Persist *persist) {
	persist->persistInstanceReference("painter", (void **)g_engine->getMousePainterSlot(), ClassInfo::findByName("GMousePainter"));
}

} // End of namespace Gk3
