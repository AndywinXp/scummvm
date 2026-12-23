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

#include "gk3/gk3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/s_object_header.h"
#include "gk3/sheep/sheep_code_cursor.h"

namespace Gk3 {

void SComponent::appendHexField(Common::String *out, uint32 value, int32 width, bool prefix) {
	if (prefix)
		*out += "0x";

	*out += Common::String::format("%0*X", (int)width, (uint)value);
}

void SComponent::appendPaddedInt(Common::String *out, int32 value, int32 width) {
	*out += Common::String::format("%-*d", (int)width, (int)value);
}

void SComponent::dumpHeader(Common::String *out) const {
	char name[13];

	getName(name);
	*out += "--------------------------------------------------------------------------\n";
	*out += "Component   : ";
	*out += name;
	*out += "\n";
	*out += "--------------------------------------------------------------------------\n";
	*out += "Extra offset: ";
	appendHexField(out, (uint32)getExtraOffset(), 4, true);
	*out += "\n";
	*out += "Data offset : ";
	appendHexField(out, (uint32)getDataOffset(), 4, true);
	*out += "\n";
	*out += "Data size   : ";
	appendHexField(out, (uint32)getDataSize(), 4, true);
	*out += "\n";
	*out += "Data count  : ";
	appendHexField(out, (uint32)getDataCount(), 4, true);
	*out += "\n";
	*out += "Data array  : ";

	int32 count = getDataCount();
	if (count != 0) {
		for (int32 i = 0; i < count; i++) {
			int32 column = i % 8;
			if (column == 0 && i > column)
				*out += "\n              ";

			if (column != 0)
				*out += ", ";

			appendHexField(out, (uint32)getEntryOffset(i), 4, true);
		}
	} else {
		*out += "<none>";
	}

	*out += "\n";
}

void SComponent::dumpSignature(const byte *record, Common::String *out, const char *name) {
	*out += SObjectData::getTypeName(record[0]);
	*out += " ";
	*out += name ? name : "";
	*out += "(";

	int32 paramCount = record[1];
	if (paramCount != 0) {
		*out += SObjectData::getTypeName(record[2]);

		for (int32 i = 1; i < paramCount; i++) {
			*out += ", ";
			*out += SObjectData::getTypeName(record[i + 2]);
		}
	} else {
		*out += "void";
	}

	*out += ")";
}

void SComponent::dumpSysImports(Common::String *out) const {
	dumpHeader(out);
	*out += "Imports     :\n";

	int32 count = getDataCount();
	for (int32 i = 0; i < count; i++) {
		const byte *record = getRecord(i);
		int16 nameLength = (int16)READ_LE_UINT16(record);
		int32 nameBytes = 0;

		if (nameLength != 0)
			nameBytes = nameLength + 1;

		*out += "  ";
		appendPaddedInt(out, i, 4);
		*out += " - ";
		dumpSignature(record + nameBytes + 2, out, nameLength != 0 ? (const char *)(record + 2) : nullptr);
		*out += "\n";
	}

	*out += "\n";
}

void SComponent::dumpSheepImports(Common::String *out) const {
	dumpHeader(out);
	*out += "Imports     :\n";

	int32 count = getDataCount();
	for (int32 i = 0; i < count; i++) {
		const byte *record = getRecord(i);
		int16 nameLength = (int16)READ_LE_UINT16(record);
		int32 nameBytes = 0;

		if (nameLength != 0)
			nameBytes = nameLength + 1;

		*out += "  ";
		appendPaddedInt(out, i, 4);
		*out += " - ";
		dumpSignature(record + nameBytes + 2, out, nameLength != 0 ? (const char *)(record + 2) : nullptr);
		*out += "\n";
	}

	*out += "\n";
}

void SComponent::dumpSheepExports(Common::String *out, const SComponent &functions) const {
	dumpHeader(out);
	*out += "Exports     :\n";

	int32 count = getDataCount();
	for (int32 i = 0; i < count; i++) {
		const byte *record = functions.getData() + functions.getDataOffset() + READ_LE_INT32(getRecord(i));

		*out += "  ";
		appendPaddedInt(out, i, 4);
		*out += " - ";

		if (READ_LE_UINT16(record) != 0)
			*out += (const char *)(record + 2);

		*out += "\n";
	}

	*out += "\n";
}

void SComponent::dumpStringConsts(Common::String *out) const {
	dumpHeader(out);
	*out += "Strings     :\n";

	int32 count = getDataCount();
	for (int32 i = 0; i < count; i++) {
		*out += "  ";
		appendPaddedInt(out, i, 4);
		*out += " - \"";
		*out += (const char *)getRecord(i);
		*out += "\"\n";
	}

	*out += "\n";
}

void SComponent::dumpVariables(Common::String *out, const SComponent &stringConsts) const {
	dumpHeader(out);
	*out += "Variables   :\n";

	int32 count = getDataCount();
	for (int32 i = 0; i < count; i++) {
		int32 type;
		int32 value;

		*out += "  ";
		appendPaddedInt(out, i, 4);
		*out += " - ";
		getVariable(i, &type, &value);

		const char *name = getVariableName(i);

		*out += SObjectData::getTypeName(type);
		*out += " ";
		*out += name ? name : "";
		*out += " = ";

		if (type == 1) {
			*out += Common::String::format("%d", (int)value);
		} else if (type == 2) {
			float floatValue;

			memcpy(&floatValue, &value, sizeof(floatValue));
			*out += Common::String::format("%g", (double)floatValue);
		} else if (type == 3) {
			*out += "(";
			appendHexField(out, (uint32)value, 4, true);
			*out += ") \"";
			*out += (const char *)(stringConsts.getData() + stringConsts.getDataOffset() + value);
			*out += "\"";
		}

		*out += "\n";
	}

	*out += "\n";
}

void SComponent::dumpFunctions(Common::String *out) const {
	dumpHeader(out);
	*out += "Functions   :\n";

	int32 count = getDataCount();
	for (int32 i = 0; i < count; i++) {
		const byte *record = getRecord(i);
		int16 nameLength = (int16)READ_LE_UINT16(record);
		int32 nameBytes = 0;

		if (nameLength != 0)
			nameBytes = nameLength + 1;

		const byte *signature = record + nameBytes + 2;

		*out += "  ";
		appendPaddedInt(out, i, 4);
		*out += " - (";
		appendHexField(out, (uint32)READ_LE_INT32(signature + 2 + signature[1]), 4, true);
		*out += ") ";
		dumpSignature(signature, out, nameLength != 0 ? (const char *)(record + 2) : nullptr);
		*out += "\n";
	}

	*out += "\n";
}

void SComponent::dumpDisassembly(Common::String *out, const SComponent &functions) const {
	dumpHeader(out);
	*out += "Disassembly :\n";

	int32 count = functions.getDataCount();
	for (int32 i = 0; i < count; i++) {
		const byte *record = functions.getRecord(i);

		*out += "\n  ";
		appendPaddedInt(out, i, 4);
		*out += " - ";

		if (READ_LE_UINT16(record) != 0)
			*out += (const char *)(record + 2);

		*out += "\n";

		SheepCodeCursor cursor;
		const byte *base = getData() + getDataOffset();
		int32 codeOffset = SComponent::getFunctionRecordCodeOffset(record);
		int32 length = functions.getFunctionLength(i, *this);

		cursor.setCode(base + codeOffset, length);
		cursor.disassemble(out, 4);
	}

	*out += "\n";
}

void SComponent::dumpDebugLines(Common::String *out, const SComponent &functions) const {
	dumpHeader(out);
	*out += "Debug Lines :\n";

	int32 count = getDataCount();
	for (int32 i = 0; i < count; i++) {
		const byte *record = getRecord(i);
		int32 codeOffset = READ_LE_INT32(record + 4);
		const byte *function = functions.getFunctionAtOffset(codeOffset);

		*out += "  ";
		appendPaddedInt(out, i, 4);
		*out += " - ";

		if (!function)
			continue;

		int32 relative = codeOffset - SComponent::getFunctionRecordCodeOffset(function);

		*out += "line ";
		appendPaddedInt(out, READ_LE_INT32(record + 8), 4);
		*out += ", absolute offset ";
		appendHexField(out, (uint32)codeOffset, 4, true);
		*out += ", (";
		appendHexField(out, (uint32)relative, 4, true);
		*out += " relative to ";

		if (READ_LE_UINT16(function) != 0)
			*out += (const char *)(function + 2);

		*out += ")\n";
	}

	*out += "\n";
}

void SObjectHeader::dump(Common::String *out) const {
	*out += "Version     : ";
	*out += Common::String::format("%u", (uint)(_version >> 16));
	*out += ".";
	*out += Common::String::format("%u", (uint)(_version & 0xFFFF));
	*out += "\nCompiled    : ";
	*out += Common::String::format("%02u/%02u/%04u %02u:%02u:%02u", (uint)_compiled.month, (uint)_compiled.day, (uint)_compiled.year, (uint)_compiled.hour, (uint)_compiled.minute, (uint)_compiled.second);
	*out += "\nChecksum    : ";
	SComponent::appendHexField(out, _checksum, 8, true);
	*out += "\n\n";
}

void SObjectData::dump(Common::String *out) const {
	if (_header) {
		*out += _header->getText();
		*out += "\n\n";
	}

	if (_root.isPresent())
		_root.dumpHeader(out);

	if (_header)
		_header->dump(out);

	if (_sysImports.isPresent())
		_sysImports.dumpSysImports(out);

	if (_sheepImports.isPresent())
		_sheepImports.dumpSheepImports(out);

	if (_sheepExports.isPresent()) {
		if (_functions.isPresent())
			_sheepExports.dumpSheepExports(out, _functions);
		else
			warning("SObjectData::dump(): exports without a functions component");
	}

	if (_stringConsts.isPresent())
		_stringConsts.dumpStringConsts(out);

	if (_variables.isPresent()) {
		if (_stringConsts.isPresent())
			_variables.dumpVariables(out, _stringConsts);
		else
			warning("SObjectData::dump(): variables without a string constants component");
	}

	if (_functions.isPresent())
		_functions.dumpFunctions(out);

	if (_code.isPresent()) {
		if (_functions.isPresent())
			_code.dumpDisassembly(out, _functions);
		else
			warning("SObjectData::dump(): code without a functions component");
	}

	if (_debug.isPresent()) {
		if (_functions.isPresent())
			_debug.dumpDebugLines(out, _functions);
		else
			warning("SObjectData::dump(): debug lines without a functions component");
	}
}

void SLoader::dumpObjectData(Common::String *out) {
	_objectData->dump(out);
}

void SObject::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *usedText = "used";

	if (!_used)
		usedText = "not used";

	if (_data)
		scope.print("<%s> - <object data is '%s'>\n", usedText, _data->getName().c_str());
	else
		scope.print("<%s> - <no object data>\n", usedText);

	int32 now = g_engine->getTime();

	scope.print("last used time (ms): %d (%d ms ago)\n", (int)_lastUsedMs, (int)(now - _lastUsedMs));
	scope.print("reference count: %d\n", _refCount);
}

void SObject::dumpBrief(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	if (_data)
		scope.writeRaw(_data->getName().c_str(), -1);
	else
		scope.writeRaw("<no object data>", -1);

	scope.print(", last used %d ms ago, ref count = %d", (int)(g_engine->getTime() - _lastUsedMs), _refCount);
}

} // End of namespace Gk3
