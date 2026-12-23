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

#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/arcadia_edit_control.h"
#include "gk3/sidney/sidney_translate_screen.h"

namespace Gk3 {

ArcadiaEditControl::ArcadiaEditControl() : SingleLineEditBox(), _parent(nullptr) {
}

ArcadiaEditControl::ArcadiaEditControl(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _parent(nullptr) {
}

ArcadiaEditControl::~ArcadiaEditControl() {
}

ArcadiaEditControl *ArcadiaEditControl::createInstance() {
	return new ArcadiaEditControl(0);
}

void ArcadiaEditControl::serializeFieldsCallback(ArcadiaEditControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ArcadiaEditControl::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyTranslateScreen"));
}

void ArcadiaEditControl::onReturnKey() {
	if (!_parent) {
		warning("ArcadiaEditControl::onReturnKey(): there is no parent screen");
		return;
	}

	_parent->onInputEntered(_text.c_str());
}

void ArcadiaEditControl::setParent(SidneyTranslateScreen *parent) {
	_parent = parent;
}

} // End of namespace Gk3
