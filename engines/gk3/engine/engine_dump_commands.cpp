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

#include "common/memstream.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/host/file_system_tracker.h"
#include "gk3/resources/path_file_mgr.h"

namespace Gk3 {

void Gk3Engine::dumpPathFiles(const ReportScope *parent) {
	if (_customPathMgr)
		_customPathMgr->dumpIndex(parent);

	_defaultPathMgr->dumpIndex(parent);
}

void Gk3Engine::dumpPaths(const ReportScope *parent) {
	if (_customPathMgr)
		_customPathMgr->dumpPaths(parent);

	_defaultPathMgr->dumpPaths(parent);
}

void Gk3Engine::dumpPathFilesNonEmpty(const ReportScope *parent) {
	if (_customPathMgr)
		_customPathMgr->dumpIndexNonEmpty(parent);

	_defaultPathMgr->dumpIndexNonEmpty(parent);
}

void Gk3Engine::dumpFileSystemTrackerCommand(const ReportScope *parent) {
	FileSystemTracker *tracker = g_engine->getFileSystemTracker();
	if (tracker) {
		tracker->dump(parent);
	} else {
		ReportScope scope(__FILE__, __LINE__, 7, parent);

		scope.print("There is no file sys tracker to dump!\n");
	}
}

void Gk3Engine::reportExecutableJournal(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	Common::MemoryWriteStreamDynamic stream(DisposeAfterUse::YES);

	g_engine->_executableJournal.write(&stream);
	scope.writeRaw((const char *)stream.getData(), stream.size());
}

} // End of namespace Gk3
