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

#include "common/str.h"

#include "gk3/persist/class_info.h"
#include "gk3/persist/persist_dump_writer.h"

namespace Gk3 {

PersistDumpWriter::PersistDumpWriter(ReportScope *scope) : PersistTextWriter(nullptr, &_sink), _sink(scope) {
}

PersistDumpWriter::~PersistDumpWriter() {
}

bool PersistDumpWriter::persistInstanceReference(const char *name, void **instance, ClassInfo *classInfo) {
	Common::String text = Common::String(classInfo->getName()) + " : ";

	if (!*instance) {
		text += "NULL";
	} else {
		InstanceRecord *record = classInfo->findInstanceRecord(*instance);
		if (!record)
			text += "UNREGISTERED";
		else
			text += Common::String::format("%d (0x%08X)", record->instanceSerial, (uint32)(uintptr)*instance);
	}

	return persistString(name, &text, false);
}

} // End of namespace Gk3
