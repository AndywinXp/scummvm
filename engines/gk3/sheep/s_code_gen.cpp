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

#include "gk3/sheep/s_code_gen.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_object_data.h"

namespace Gk3 {

SCodeGen::SCodeGen(int mode) : _mode(mode), _lineStarted(false), _currentLine(1), _activeCount(0) {
	SComponent::setName(_tag, SObjectData::getComponentName(0));

	_sectionPtrs[0] = &_sysImports;
	_sectionPtrs[1] = &_sheepImports;
	_sectionPtrs[2] = &_exports;
	_sectionPtrs[3] = &_strings;
	_sectionPtrs[4] = &_variables;
	_sectionPtrs[5] = &_functions;
	_sectionPtrs[6] = &_code;

	if (mode)
		_sectionPtrs[7] = nullptr;
	else
		_sectionPtrs[7] = &_debug;

	memset(_activeSections, 0, sizeof(_activeSections));

	SStringEntry record("");
	int32 outOffset;
	int32 outIndex;

	_strings.addRecord(record, &outOffset, &outIndex);
}

SCodeGen::~SCodeGen() {
}

void SCodeGen::write(Common::WriteStream *stream) {
	updateActiveSections();
	SSection::write(stream);
}

int32 SCodeGen::getSize() {
	updateActiveSections();
	return SSection::getSize();
}

int32 SCodeGen::getHeaderSize() {
	if (_mode == 2)
		return 0;

	return _header.getSize();
}

void SCodeGen::writeHeader(Common::WriteStream *stream) {
	if (_mode != 2)
		_header.write(stream);
}

void SCodeGen::emitOpcode(byte opcode) {
	if (!_lineStarted) {
		_debug.addLineEntry(getCodeSize(), _currentLine + 1);
		_lineStarted = true;
	}

	_code.appendByte(opcode);
}

int32 SCodeGen::getCodeSize() const {
	return _code.getCodeSize();
}

int32 SCodeGen::getEntryCount() {
	return _activeCount;
}

int32 SCodeGen::getEntriesSize() {
	int32 size = 0;

	for (int32 i = 0; i < _activeCount; i++)
		size += _activeSections[i]->getSize();

	return size;
}

int32 SCodeGen::getEntrySize(int32 index) {
	return _activeSections[index]->getSize();
}

void SCodeGen::writeEntries(Common::WriteStream *stream) {
	for (int32 i = 0; i < _activeCount; i++)
		_activeSections[i]->write(stream);
}

void SCodeGen::updateActiveSections() {
	_activeCount = 0;

	for (int32 i = 0; i < 8; i++) {
		if (_sectionPtrs[i] && _sectionPtrs[i]->getSize())
			_activeSections[_activeCount++] = _sectionPtrs[i];
	}
}

int32 SCodeGen::addStringConstant(const char *text) {
	SStringEntry record(text);
	int32 outOffset;
	int32 outIndex;

	_strings.addRecord(record, &outOffset, &outIndex);
	return outOffset;
}

} // End of namespace Gk3
