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
#include "gk3/config/config_parser.h"
#include "gk3/config/config_scanner.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/file_view_holder.h"

namespace Gk3 {

ConfigParser::ConfigParser(const char *filename, const char *basename) : _filename(filename) {
	if (!basename) {
		uint32 position = (uint32)_filename.rfind('.');

		if (position == Common::String::npos)
			_basename = _filename;
		else
			_basename = _filename.substr(0, position);
	} else {
		_basename = basename;
	}
}

ConfigParser::ConfigParser(int dynamicCtor) {
}

ConfigParser::~ConfigParser() {
}

bool ConfigParser::load(bool reset) {
	bool result = true;

	if (reset)
		clear();

	FileMgr *fileMgr = g_engine->getFileMgr();
	int fileHandle = 0;
	FileViewHolder view;

	fileMgr->open(&fileHandle, _filename.c_str(), 1);
	view.createView(fileHandle, 0, -1);

	const char *data = (const char *)fileMgr->getViewPointer(view.getViewHandle(), nullptr);
	int32 size = fileMgr->getViewSize(view.getViewHandle());

	if (_filename.findFirstOf("/\\:") != Common::String::npos && size == 0)
		data = nullptr;

	if (data) {
		ConfigScanner scanner(this, data, size);
		scanner.parse();
	} else {
		result = false;
	}

	view.release();

	if (fileHandle)
		fileMgr->close(fileHandle);

	return result;
}

void ConfigParser::clear() {
}

bool ConfigParser::onSection(const Common::String &section) {
	return true;
}

bool ConfigParser::addEntry(const Common::String &section, const Common::String &key, const Common::String &value) {
	return true;
}

} // End of namespace Gk3
