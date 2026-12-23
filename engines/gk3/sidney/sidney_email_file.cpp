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
#include "gk3/sidney/sidney_email_file.h"

namespace Gk3 {

SidneyEMailFile::SidneyEMailFile(int type) : SidneyFile(type), _read(false), _available(false) {
}

SidneyEMailFile::SidneyEMailFile(void *dynamicCtor) : SidneyFile(dynamicCtor), _read(false), _available(false) {
}

SidneyEMailFile::~SidneyEMailFile() {
}

SidneyEMailFile *SidneyEMailFile::createInstance() {
	return new SidneyEMailFile((void *)nullptr);
}

void SidneyEMailFile::serializeFieldsCallback(SidneyEMailFile *object, Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mRead", &object->_read, &defaultFalse);
	Persist::persistBool(persist, "mAvailable", &object->_available, &defaultFalse);
}

} // End of namespace Gk3
