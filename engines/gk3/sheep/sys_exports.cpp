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
#include "common/textconsole.h"

#include "gk3/sheep/sys_exports.h"

namespace Gk3 {

bool SysExport::matchesSignature(const byte *pattern) const {
	if (returnType != pattern[0])
		return false;

	if (paramCount != pattern[1])
		return false;

	for (int32 i = 0; i < paramCount; i++) {
		if (paramTypes[i] != pattern[i + 2])
			return false;
	}

	return true;
}

bool SysExport::matchesNoArgSignature(const byte *pattern) const {
	return returnType == pattern[0] && !pattern[1];
}

SysExports::~SysExports() {
}

SysExports::SysExports(int32 count, const SysExport *const *source) {
	setRecords(nullptr, count);
	assignSorted(source);
}

void SysExports::assignSorted(const SysExport *const *source) {
	for (uint32 i = 0; i < _records.size(); i++)
		_records[i] = source[i];

	for (uint32 i = 1; i < _records.size(); i++) {
		const SysExport *current = _records[i];
		uint32 position = i;

		while (position > 0 && compareExportNames(_records[position - 1], current) > 0) {
			_records[position] = _records[position - 1];
			position--;
		}

		_records[position] = current;
	}
}

const SysExport *SysExports::findExport(const char *name, uint32 length) const {
	if (length == 0xFFFFFFFF)
		length = strlen(name);

	for (uint32 i = 0; i < _records.size(); i++) {
		const SysExport *record = _records[i];

		if ((uint32)record->nameLength == length && scumm_strnicmp(record->name, name, length) == 0)
			return record;
	}

	return nullptr;
}

int SysExports::compareExportNames(const SysExport *first, const SysExport *second) {
	return scumm_stricmp(first->name, second->name);
}

int32 SysExports::setRecords(const SysExport *const *source, int32 count) {
	if ((int32)_records.size() != count)
		_records.resize(count);

	int32 index = 0;

	if (source && !_records.empty()) {
		while (index < (int32)_records.size()) {
			_records[index] = source[index];
			index++;
		}
	}

	return index;
}

} // End of namespace Gk3
