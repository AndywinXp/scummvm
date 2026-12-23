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

#include "common/debug.h"
#include "common/str.h"

#include "gk3/dev/report_scope.h"
#include "gk3/persist/persist_dump_sink.h"

namespace Gk3 {

PersistDumpSink::PersistDumpSink(ReportScope *scope) : _scope(scope) {
}

PersistDumpSink::~PersistDumpSink() {
}

int32 PersistDumpSink::write(const void *buffer, int32 size, int32 count) {
	int32 length = size * count;

	if (_scope) {
		_scope->writeRaw((const char *)buffer, length);
	} else {
		Common::String text((const char *)buffer, length);

		debug("%s", text.c_str());
	}

	return count;
}

int PersistDumpSink::seek(int32 offset, int whence) {
	return 0;
}

int32 PersistDumpSink::getPosition() {
	return 0;
}

} // End of namespace Gk3
