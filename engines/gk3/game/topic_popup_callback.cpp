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

#include "gk3/game/noun_object.h"
#include "gk3/game/topic_popup_callback.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

TopicPopupCallback::TopicPopupCallback(NounObject *object) {
	_object = object;
}

TopicPopupCallback::TopicPopupCallback(int dynamicCtor) {
	_object = nullptr;
}

TopicPopupCallback::~TopicPopupCallback() {
}

void TopicPopupCallback::execute() {
	VerbChooser::create(_object, true);
}

TopicPopupCallback *TopicPopupCallback::createInstance() {
	return new TopicPopupCallback(0);
}

void TopicPopupCallback::serializeFieldsCallback(TopicPopupCallback *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TopicPopupCallback::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpObj", (void **)&_object, ClassInfo::findByName("NounObject"));
}

} // End of namespace Gk3
