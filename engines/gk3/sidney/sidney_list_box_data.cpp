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

#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_list_box_data.h"

namespace Gk3 {

SidneyListBoxData::SidneyListBoxData() : ListItemData(), _file(nullptr) {
}

SidneyListBoxData::SidneyListBoxData(int dynamicCtor) : ListItemData(dynamicCtor), _file(nullptr) {
}

SidneyListBoxData *SidneyListBoxData::createInstance() {
	return new SidneyListBoxData(0);
}

void SidneyListBoxData::serializeFieldsCallback(SidneyListBoxData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyListBoxData::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpFile", (void **)&_file, ClassInfo::findByName("SidneyFile"));
}

} // End of namespace Gk3
