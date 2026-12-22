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

#include "gk3/sheep/s_entry.h"

namespace Gk3 {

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

} // End of namespace Gk3
