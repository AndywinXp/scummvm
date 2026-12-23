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

#include "gk3/dev/report_scope.h"
#include "gk3/resources/path_file_mgr.h"

namespace Gk3 {

void PathFileMgr::dumpIndex(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (Common::StableMap<Common::String, Common::String>::iterator it = _fileIndex.begin(); it != _fileIndex.end(); ++it)
		scope.print("%s\\%s (%d\\%d)\n", it->second.c_str(), it->first.c_str(), (int)it->second.size(), (int)it->first.size());
}

void PathFileMgr::dumpPaths(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("Override paths:\n");
	scope.indent();
	reportPathSet(_overridePaths, &scope);
	scope.unindent();
	scope.print("Direct paths:\n");
	scope.indent();
	reportPathSet(_directPaths, &scope);
	scope.unindent();
	scope.print("Indexed paths:\n");
	scope.indent();
	reportPathSet(_indexedPaths, &scope);
	scope.unindent();
}

void PathFileMgr::dumpIndexNonEmpty(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (Common::StableMap<Common::String, Common::String>::iterator it = _fileIndex.begin(); it != _fileIndex.end(); ++it) {
		if (it->first.size() > 0)
			scope.print("%s\\%s (%d\\%d)\n", it->second.c_str(), it->first.c_str(), (int)it->second.size(), (int)it->first.size());
	}
}

void PathFileMgr::reportPathSet(const PathSet &paths, ReportScope *scope) {
	for (PathSet::const_iterator it = paths.begin(); it != paths.end(); ++it) {
		if (it->first.size() > 0)
			scope->print("%s (%d)\n", it->first.c_str(), (int)it->first.size());
	}
}

} // End of namespace Gk3
