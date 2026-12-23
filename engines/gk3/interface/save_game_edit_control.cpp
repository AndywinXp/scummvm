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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/interface/save_game_edit_control.h"
#include "gk3/interface/save_game_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

SaveGameEditControl::SaveGameEditControl() : SingleLineEditBox(), _parent(nullptr) {
}

SaveGameEditControl::SaveGameEditControl(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _parent(nullptr) {
}

SaveGameEditControl::~SaveGameEditControl() {
}

SaveGameEditControl *SaveGameEditControl::createInstance() {
	return new SaveGameEditControl(0);
}

void SaveGameEditControl::serializeFieldsCallback(SaveGameEditControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SaveGameEditControl::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SaveGameLayer"));
}

int SaveGameEditControl::onChar(int key, int modifiers) {
	if (key != 27)
		return SingleLineEditBox::onChar(key, modifiers);

	if (!_parent) {
		warning("SaveGameEditControl::onChar(): there is no parent layer");
		return 1;
	}

	_parent->cancelEdit();
	return 1;
}

void SaveGameEditControl::onReturnKey() {
	if (!_parent) {
		warning("SaveGameEditControl::onReturnKey(): there is no parent layer");
		return;
	}

	_parent->commitSave(_text.c_str());
}

void SaveGameEditControl::setParent(SaveGameLayer *parent) {
	_parent = parent;
}

} // End of namespace Gk3
