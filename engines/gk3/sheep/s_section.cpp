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
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_entry.h"
#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/s_message.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/s_section.h"
#include "gk3/sheep/s_symbol.h"
#include "gk3/sheep/z_reporter.h"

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

SEntry::~SEntry() {
}

int32 SEntry::getNameSize() const {
	return 0;
}

int32 SEntry::getSize() const {
	return 0;
}

void SEntry::writeName(Common::WriteStream *stream) const {
}

void SEntry::write(Common::WriteStream *stream) const {
}

SNamedEntry::SNamedEntry() {
}

SNamedEntry::SNamedEntry(const SNamedEntry &other) : SEntry(), _name(other._name) {
}

SNamedEntry::~SNamedEntry() {
}

int32 SNamedEntry::getNameSize() const {
	if (_name.size() != 0)
		return (int32)_name.size() + 1 + 2;

	return 2;
}

void SNamedEntry::writeName(Common::WriteStream *stream) const {
	uint32 length = _name.size();

	if ((uint16)length != 0) {
		stream->writeUint16LE((uint16)length);

		if ((int16)length != -1)
			stream->write(_name.c_str(), (uint16)length + 1);
	} else {
		stream->writeUint32LE(0);
	}
}

SImportEntry::SImportEntry() : _returnType(0) {
}

SImportEntry::SImportEntry(const SImportEntry &other) : SNamedEntry(other), _returnType(other._returnType), _paramTypes(other._paramTypes) {
}

SImportEntry::~SImportEntry() {
}

SImportEntry &SImportEntry::operator=(const SImportEntry &other) {
	if (this != &other) {
		_name = other._name;
		_returnType = other._returnType;
		_paramTypes = other._paramTypes;
	}

	return *this;
}

int32 SImportEntry::getSize() const {
	return (int32)_paramTypes.size() + 2;
}

void SImportEntry::write(Common::WriteStream *stream) const {
	stream->writeByte((byte)_returnType);
	stream->writeByte((byte)_paramTypes.size());

	for (uint32 i = 0; i < _paramTypes.size(); i++)
		stream->writeByte((byte)_paramTypes[i]);
}

const int32 *SImportEntry::getParamTypes() const {
	if (_paramTypes.empty())
		return nullptr;

	return &_paramTypes[0];
}

SFunctionEntry::SFunctionEntry() : _codeOffset(0) {
}

SFunctionEntry::~SFunctionEntry() {
}

int32 SFunctionEntry::getSize() const {
	return SImportEntry::getSize() + 4;
}

void SFunctionEntry::write(Common::WriteStream *stream) const {
	SImportEntry::write(stream);
	stream->writeSint32LE(_codeOffset);
}

SVariableEntry::SVariableEntry() : _type(0), _value(0) {
}

SVariableEntry::~SVariableEntry() {
}

SVariableEntry &SVariableEntry::operator=(const SVariableEntry &other) {
	if (this != &other)
		_name = other._name;

	return *this;
}

int32 SVariableEntry::getSize() const {
	return 8;
}

void SVariableEntry::write(Common::WriteStream *stream) const {
	stream->writeSint32LE(_type);
	stream->writeSint32LE(_value);
}

SStringEntryBase::SStringEntryBase() {
}

SStringEntryBase::SStringEntryBase(const SStringEntryBase &other) : SEntry(), _text(other._text) {
}

SStringEntryBase::~SStringEntryBase() {
}

int32 SStringEntryBase::getSize() const {
	return 16;
}

void SStringEntryBase::write(Common::WriteStream *stream) const {
	byte raw[16];
	uint32 length = _text.size();

	memset(raw, 0, sizeof(raw));

	if (length > 15)
		length = 15;

	memcpy(raw, _text.c_str(), length);
	stream->write(raw, sizeof(raw));
}

SStringEntry::SStringEntry(const char *text) {
	_text = text;
}

SStringEntry::~SStringEntry() {
}

SStringEntry &SStringEntry::operator=(const SStringEntry &other) {
	if (this != &other)
		_text = other._text;

	return *this;
}

int32 SStringEntry::getSize() const {
	return (int32)_text.size() + 1;
}

void SStringEntry::write(Common::WriteStream *stream) const {
	int32 size = getSize();

	if (size)
		stream->write(_text.c_str(), size);
}

SExportEntry::SExportEntry(int32 functionOffset) : _functionOffset(functionOffset) {
}

SExportEntry::~SExportEntry() {
}

int32 SExportEntry::getSize() const {
	return 4;
}

void SExportEntry::write(Common::WriteStream *stream) const {
	stream->writeSint32LE(_functionOffset);
}

SIntEntry::SIntEntry(int32 value) : _value(value) {
}

SIntEntry::~SIntEntry() {
}

SIntEntry &SIntEntry::operator=(const SIntEntry &other) {
	if (this != &other)
		_value = other._value;

	return *this;
}

int32 SIntEntry::getSize() const {
	return 4;
}

void SIntEntry::write(Common::WriteStream *stream) const {
	stream->writeSint32LE(_value);
}

SDebugEntry::SDebugEntry(int32 codeOffset, int32 line) : _kind(0), _codeOffset(codeOffset), _line(line) {
}

SDebugEntry::~SDebugEntry() {
}

int32 SDebugEntry::getSize() const {
	return 12;
}

void SDebugEntry::write(Common::WriteStream *stream) const {
	stream->writeSint32LE(_kind);
	stream->writeSint32LE(_codeOffset);
	stream->writeSint32LE(_line);
}

int32 SComponent::getRecordSize(int32 index) const {
	int32 end;

	if (index == getDataCount() - 1)
		end = getDataSize();
	else
		end = getEntryOffset(index + 1);

	return end - getEntryOffset(index);
}

bool SComponent::validate(SLoadContext *context, const char *name) const {
	if (getExtraOffset() < 0 || getDataOffset() < 0 || getDataSize() < 0 || getDataCount() < 0) {
		SMessage *message = context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityFatal);
		message->appendText("corrupt/invalid data in header for component '");
		message->appendText(name);
		message->appendText("'");
		context->getReporter()->report(message);
		return false;
	}

	return true;
}

bool SComponent::nameEqualsBinary(const byte *other) const {
	return memcmp(_data, other, 12) == 0;
}

bool SComponent::nameEquals(const char *text) const {
	return strncmp((const char *)_data, text, 12) == 0;
}

void SComponent::getName(char *buffer) const {
	memcpy(buffer, _data, 12);
	buffer[12] = 0;
}

void SComponent::setName(byte *tag, const char *name) {
	uint32 length = strlen(name);

	if (length > 12) {
		warning("SComponent::setName(): name '%s' is longer than 12 characters", name);
		length = 12;
	}

	memcpy(tag, name, length);

	if (length < 12)
		memset(tag + length, 0, 12 - length);
}

void SComponent::writeName(const byte *tag, Common::WriteStream *stream) {
	stream->write(tag, 12);
}

bool SComponent::nameMatches(const byte *record, const char *text, uint32 length) {
	if (length == 0xFFFFFFFF)
		length = strlen(text);

	if ((uint32)(int32)(int16)READ_LE_UINT16(record) == length)
		return scumm_strnicmp((const char *)record + 2, text, length) == 0;

	return false;
}

int32 SComponent::getFunctionRecordCodeOffset(const byte *record) {
	int16 nameLength = (int16)READ_LE_UINT16(record);
	int32 nameBytes = 0;

	if (nameLength != 0)
		nameBytes = nameLength + 1;

	byte paramCount = record[nameBytes + 3];
	return READ_LE_INT32(record + nameBytes + 4 + paramCount);
}

void SComponent::getVariable(int32 index, int32 *type, int32 *value) const {
	const byte *record = getRecord(index);
	int16 nameLength = (int16)READ_LE_UINT16(record);
	int32 nameBytes = 0;

	if (nameLength != 0)
		nameBytes = nameLength + 1;

	*type = READ_LE_INT32(record + nameBytes + 2);
	*value = READ_LE_INT32(record + nameBytes + 6);
}

const char *SComponent::getVariableName(int32 index) const {
	const byte *record = getRecord(index);

	if (READ_LE_UINT16(record) != 0)
		return (const char *)(record + 2);

	return nullptr;
}

int32 SComponent::getFunctionCodeOffset(int32 index) const {
	return getFunctionRecordCodeOffset(getRecord(index));
}

int32 SComponent::getFunctionLength(int32 index, int32 codeSize) const {
	if (index == getDataCount() - 1)
		return codeSize - getFunctionCodeOffset(index);

	return getFunctionCodeOffset(index + 1) - getFunctionCodeOffset(index);
}

int32 SComponent::getFunctionLength(int32 index, const SComponent &code) const {
	return getFunctionLength(index, code.getDataSize());
}

int32 SComponent::findFunction(const char *name, uint32 length) const {
	if (length == 0xFFFFFFFF)
		length = strlen(name);

	int32 count = getDataCount();

	for (int32 i = 0; i < count; i++) {
		if (nameMatches(getRecord(i), name, length))
			return i;
	}

	return -1;
}

const byte *SComponent::getFunctionAtOffset(int32 codeOffset) const {
	int32 count = getDataCount();
	int32 index = 0;

	if (count <= 0) {
		warning("SComponent::getFunctionAtOffset(): the component has no functions");
		return nullptr;
	}

	if (count != 1) {
		int32 next = 1;

		while (next < count && codeOffset >= getFunctionCodeOffset(next))
			next++;

		index = next - 1;
	}

	return getRecord(index);
}

int32 SComponent::getLineForOffset(int32 codeOffset) const {
	int32 result = -1;
	int32 count = getDataCount();

	for (int32 i = 0; i < count; i++) {
		const byte *record = getRecord(i);

		if (READ_LE_INT32(record) == 0) {
			if (codeOffset < READ_LE_INT32(record + 4))
				return result;

			result = READ_LE_INT32(record + 8);
		}
	}

	return result;
}

SMessage::SMessage() : _currentStream(kManipulatorText), _origin(kOriginGeneric), _severity(kSeverityInfo) {
	reset();
}

SMessage::~SMessage() {
}

void SMessage::beginMessage() {
	reset();
}

void SMessage::reset() {
	_origin = kOriginGeneric;
	_severity = kSeverityInfo;
	_currentStream = kManipulatorText;
	_location.clear();
	_text.clear();
}

void SMessage::terminateStreams() {
}

SMessage *SMessage::applyManipulator(int manipulator) {
	if (manipulator == kManipulatorBegin)
		beginMessage();
	else if (manipulator > 1 && manipulator <= 3)
		_currentStream = manipulator;

	return this;
}

Common::String SMessage::format() {
	Common::String result;

	terminateStreams();

	result = Common::String("GK3 ") + getOriginName(_origin) + " " + getSeverityName(_severity);

	if (!_location.empty())
		result += " at " + _location;

	result += "\n";

	if (!_text.empty())
		result += _text + "\n";

	return result;
}

SMessage *SMessage::appendText(const char *text) {
	if (!text)
		return this;

	if (_currentStream == kManipulatorLocation)
		_location += text;
	else if (_currentStream == kManipulatorText)
		_text += text;

	return this;
}

SMessage *SMessage::appendUShort(uint16 value) {
	if (_currentStream == kManipulatorLocation)
		_location += Common::String::format("%u", (uint)value);
	else if (_currentStream == kManipulatorText)
		_text += Common::String::format("%u", (uint)value);

	return this;
}

SMessage *SMessage::appendInt(int32 value) {
	if (_currentStream == kManipulatorLocation)
		_location += Common::String::format("%d", (int)value);
	else if (_currentStream == kManipulatorText)
		_text += Common::String::format("%d", (int)value);

	return this;
}

SMessage *SMessage::appendSymbol(const SSymbol &symbol) {
	if (_currentStream == kManipulatorLocation)
		_location += symbol.text;
	else if (_currentStream == kManipulatorText)
		_text += symbol.text;

	return this;
}

SMessage *SMessage::appendIndirectText(const char *const *text) {
	return appendText(*text);
}

SMessage *SMessage::appendPrefix(const char *where) {
	applyManipulator(kManipulatorText);

	if (where && *where) {
		appendText(where);
		appendText(" - ");
	}

	return this;
}

const char *SMessage::getSeverityName(int severity) {
	static const char *const kSeverityNames[4] = {
		"info", "warning", "error", "fatal"
	};

	if (severity < 0 || severity > kSeverityFatal) {
		warning("SMessage::getSeverityName(): severity %d out of range", severity);
		return "";
	}

	return kSeverityNames[severity];
}

const char *SMessage::getOriginName(int origin) {
	static const char *const kOriginNames[4] = {
		"<generic>", "compiler", "sheep launcher", "virtual machine"
	};

	if (origin < 0 || origin > kOriginMachine) {
		warning("SMessage::getOriginName(): origin %d out of range", origin);
		return "";
	}

	return kOriginNames[origin];
}

} // End of namespace Gk3
