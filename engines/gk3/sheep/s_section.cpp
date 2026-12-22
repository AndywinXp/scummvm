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

#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/s_section.h"

namespace Gk3 {

SSection::SSection() {
	memset(_tag, 0, sizeof(_tag));
}

SSection::~SSection() {
}

void SSection::write(Common::WriteStream *stream) {
	if (getSize()) {
		SComponent::writeName(_tag, stream);

		int32 tableSize = getTableSize();

		stream->writeSint32LE(tableSize);
		stream->writeSint32LE(tableSize + getHeaderSize());
		stream->writeSint32LE(getEntriesSize());

		int32 count = getEntryCount();

		stream->writeSint32LE(count);

		if (count) {
			stream->writeSint32LE(0);

			int32 offset = 0;

			for (int32 i = 1; i < count; i++) {
				offset += getEntrySize(i - 1);
				stream->writeSint32LE(offset);
			}
		}

		writeHeader(stream);
		writeEntries(stream);
	}
}

int32 SSection::getSize() {
	int32 size = getEntriesSize();

	size += getHeaderSize();

	if (size)
		size += getTableSize();

	return size;
}

int32 SSection::getTableSize() {
	return 4 * getEntryCount() + 28;
}

int32 SSection::getHeaderSize() {
	return 0;
}

void SSection::writeHeader(Common::WriteStream *stream) {
}

int32 SSection::getEntryCount() {
	return 0;
}

int32 SSection::getEntriesSize() {
	return 0;
}

int32 SSection::getEntrySize(int32 index) {
	return 0;
}

void SSection::writeEntries(Common::WriteStream *stream) {
}

SSysImportSection::SSysImportSection() : _entriesSize(0) {
	SComponent::setName(_tag, SObjectData::getComponentName(1));
}

SSysImportSection::~SSysImportSection() {
}

int32 SSysImportSection::getEntryCount() {
	return (int32)_entries.size();
}

int32 SSysImportSection::getEntriesSize() {
	return _entriesSize;
}

int32 SSysImportSection::getEntrySize(int32 index) {
	return _entries[index].getSize() + _entries[index].getNameSize();
}

void SSysImportSection::writeEntries(Common::WriteStream *stream) {
	for (uint32 i = 0; i < _entries.size(); i++) {
		_entries[i].writeName(stream);
		_entries[i].write(stream);
	}
}

int32 SSysImportSection::addRecord(const SImportEntry &record, int32 *outOffset, int32 *outIndex) {
	*outIndex = getEntryCount();
	*outOffset = _entriesSize;
	_entries.push_back(record);

	int32 size = record.getSize() + record.getNameSize();

	_entriesSize += size;
	return record.getNameSize();
}

SSheepImportSection::SSheepImportSection() : _entriesSize(0) {
	SComponent::setName(_tag, SObjectData::getComponentName(2));
}

SSheepImportSection::~SSheepImportSection() {
}

int32 SSheepImportSection::getEntryCount() {
	return (int32)_entries.size();
}

int32 SSheepImportSection::getEntriesSize() {
	return _entriesSize;
}

int32 SSheepImportSection::getEntrySize(int32 index) {
	return _entries[index].getSize() + _entries[index].getNameSize();
}

void SSheepImportSection::writeEntries(Common::WriteStream *stream) {
	for (uint32 i = 0; i < _entries.size(); i++) {
		_entries[i].writeName(stream);
		_entries[i].write(stream);
	}
}

SExportSection::SExportSection() : _entriesSize(0) {
	SComponent::setName(_tag, SObjectData::getComponentName(3));
}

SExportSection::~SExportSection() {
}

int32 SExportSection::getEntryCount() {
	return (int32)_entries.size();
}

int32 SExportSection::getEntriesSize() {
	return _entriesSize;
}

int32 SExportSection::getEntrySize(int32 index) {
	return _entries[index].getSize() + _entries[index].getNameSize();
}

void SExportSection::writeEntries(Common::WriteStream *stream) {
	for (uint32 i = 0; i < _entries.size(); i++) {
		_entries[i].writeName(stream);
		_entries[i].write(stream);
	}
}

int32 SExportSection::addRecord(const SExportEntry &record, int32 *outOffset, int32 *outIndex) {
	*outIndex = getEntryCount();
	*outOffset = _entriesSize;
	_entries.push_back(record);

	int32 size = record.getSize() + record.getNameSize();

	_entriesSize += size;
	return record.getNameSize();
}

SStringSection::SStringSection() : _entriesSize(0) {
	SComponent::setName(_tag, SObjectData::getComponentName(4));
}

SStringSection::~SStringSection() {
}

int32 SStringSection::getEntryCount() {
	return (int32)_entries.size();
}

int32 SStringSection::getEntriesSize() {
	return _entriesSize;
}

int32 SStringSection::getEntrySize(int32 index) {
	return _entries[index].getSize() + _entries[index].getNameSize();
}

void SStringSection::writeEntries(Common::WriteStream *stream) {
	for (uint32 i = 0; i < _entries.size(); i++) {
		_entries[i].writeName(stream);
		_entries[i].write(stream);
	}
}

int32 SStringSection::addRecord(const SStringEntry &record, int32 *outOffset, int32 *outIndex) {
	*outIndex = getEntryCount();
	*outOffset = _entriesSize;
	_entries.push_back(record);

	int32 size = record.getSize() + record.getNameSize();

	_entriesSize += size;
	return record.getNameSize();
}

SVariableSection::SVariableSection() : _entriesSize(0) {
	SComponent::setName(_tag, SObjectData::getComponentName(5));
}

SVariableSection::~SVariableSection() {
}

int32 SVariableSection::getEntryCount() {
	return (int32)_entries.size();
}

int32 SVariableSection::getEntriesSize() {
	return _entriesSize;
}

int32 SVariableSection::getEntrySize(int32 index) {
	return _entries[index].getSize() + _entries[index].getNameSize();
}

void SVariableSection::writeEntries(Common::WriteStream *stream) {
	for (uint32 i = 0; i < _entries.size(); i++) {
		_entries[i].writeName(stream);
		_entries[i].write(stream);
	}
}

int32 SVariableSection::addRecord(const SVariableEntry &record, int32 *outOffset, int32 *outIndex) {
	*outIndex = getEntryCount();
	*outOffset = _entriesSize;
	_entries.push_back(record);

	int32 size = record.getSize() + record.getNameSize();

	_entriesSize += size;
	return record.getNameSize();
}

SFunctionSection::SFunctionSection() : _entriesSize(0) {
	SComponent::setName(_tag, SObjectData::getComponentName(6));
}

SFunctionSection::~SFunctionSection() {
}

int32 SFunctionSection::getEntryCount() {
	return (int32)_entries.size();
}

int32 SFunctionSection::getEntriesSize() {
	return _entriesSize;
}

int32 SFunctionSection::getEntrySize(int32 index) {
	return _entries[index].getSize() + _entries[index].getNameSize();
}

void SFunctionSection::writeEntries(Common::WriteStream *stream) {
	for (uint32 i = 0; i < _entries.size(); i++) {
		_entries[i].writeName(stream);
		_entries[i].write(stream);
	}
}

int32 SFunctionSection::addRecord(const SFunctionEntry &record, int32 *outOffset, int32 *outIndex) {
	*outIndex = getEntryCount();
	*outOffset = _entriesSize;
	_entries.push_back(record);

	int32 size = record.getSize() + record.getNameSize();

	_entriesSize += size;
	return record.getNameSize();
}

SCodeSection::SCodeSection() {
	SComponent::setName(_tag, SObjectData::getComponentName(7));
}

SCodeSection::~SCodeSection() {
}

int32 SCodeSection::getEntryCount() {
	return 1;
}

int32 SCodeSection::getEntriesSize() {
	return (int32)_code.size();
}

int32 SCodeSection::getEntrySize(int32 index) {
	return getEntriesSize();
}

void SCodeSection::writeEntries(Common::WriteStream *stream) {
	int32 size = getEntriesSize();

	if (size)
		stream->write(&_code[0], size);
}

void SCodeSection::appendInt(int32 value) {
	uint32 size = _code.size();

	_code.resize(size + 4);
	WRITE_LE_INT32(&_code[size], value);
}

void SCodeSection::patchInt(int32 offset, int32 value) {
	if (offset < 0 || (uint32)offset + 4 > _code.size()) {
		warning("SCodeSection::patchInt(): offset %d lies outside the code of %u bytes", offset, (uint)_code.size());
		return;
	}

	WRITE_LE_INT32(&_code[offset], value);
}

SDebugSection::SDebugSection() {
	SComponent::setName(_tag, SObjectData::getComponentName(8));
}

SDebugSection::~SDebugSection() {
}

int32 SDebugSection::getEntryCount() {
	return (int32)_blockPairs.size();
}

int32 SDebugSection::getEntriesSize() {
	int32 size = 0;

	for (uint32 i = 0; i < _lineEntries.size(); i++)
		size += _lineEntries[i].getSize() + _lineEntries[i].getNameSize();

	return size;
}

int32 SDebugSection::getEntrySize(int32 index) {
	if (_blockPairs[index].first == 0) {
		const SDebugEntry &entry = _lineEntries[_blockPairs[index].second];

		return entry.getSize() + entry.getNameSize();
	}

	return 0;
}

void SDebugSection::writeEntries(Common::WriteStream *stream) {
	int32 count = getEntryCount();

	for (int32 i = 0; i < count; i++) {
		if (_blockPairs[i].first == 0) {
			const SDebugEntry &entry = _lineEntries[_blockPairs[i].second];

			entry.writeName(stream);
			entry.write(stream);
		}
	}
}

void SDebugSection::addLineEntry(int32 codeOffset, int32 line) {
	int32 index = (int32)_lineEntries.size();

	_lineEntries.push_back(SDebugEntry(codeOffset, line));
	_blockPairs.push_back(Common::Pair<int32, int32>(0, index));
}

} // End of namespace Gk3
