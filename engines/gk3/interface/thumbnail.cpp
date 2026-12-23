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
#include "gk3/interface/thumbnail.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Thumbnail::Thumbnail(const Rect *rect, const Notify *notify) : SpriteViewport(rect) {
	_notify.setTarget(0);
	_notify.setCode(0);

	if (notify) {
		_notify.setTarget(notify->getTarget());
		_notify.setCode(notify->getCode());
	}
}

Thumbnail::Thumbnail(int dynamicCtor) : SpriteViewport(dynamicCtor) {
	_notify.setTarget(0);
	_notify.setCode(0);
}

Thumbnail::~Thumbnail() {
}

Thumbnail *Thumbnail::createInstance() {
	return new Thumbnail(0);
}

void Thumbnail::serializeFieldsCallback(Thumbnail *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Thumbnail::serializeFields(Persist *persist, int version) {
	_notify.persistWithoutAutoSend(persist, "mNotify");
}

void Thumbnail::setVisible(bool visible) {
	Control::setVisible(visible);
	markDirty();
}

void Thumbnail::onEnable(int time) {
	_isActive = true;
	markDirty();
}

int Thumbnail::onLeftClick(const Point *point, int buttons) {
	g_engine->postNotify(&_notify);
	return 1;
}

} // End of namespace Gk3
