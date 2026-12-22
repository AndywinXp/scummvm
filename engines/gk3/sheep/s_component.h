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

#ifndef GK3_SHEEP_S_COMPONENT_H
#define GK3_SHEEP_S_COMPONENT_H

#include "common/endian.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"

namespace Gk3 {

class SLoadContext;

class SComponent {
public:
	SComponent() : _data(nullptr) {}
	explicit SComponent(const byte *data) : _data(data) {}

	bool isPresent() const { return _data != nullptr; }
	const byte *getData() const { return _data; }
	int32 getExtraOffset() const { return READ_LE_INT32(_data + 12); }
	int32 getDataOffset() const { return READ_LE_INT32(_data + 16); }
	int32 getDataSize() const { return READ_LE_INT32(_data + 20); }
	int32 getDataCount() const { return READ_LE_INT32(_data + 24); }
	int32 getEntryOffset(int32 index) const { return READ_LE_INT32(_data + 28 + 4 * index); }
	const byte *getRecord(int32 index) const { return _data + getDataOffset() + getEntryOffset(index); }

	int32 getRecordSize(int32 index) const;
	bool validate(SLoadContext *context, const char *name) const;
	bool nameEqualsBinary(const byte *other) const;
	bool nameEquals(const char *text) const;
	void getName(char *buffer) const;

	static void setName(byte *tag, const char *name);
	static void writeName(const byte *tag, Common::WriteStream *stream);

	static bool nameMatches(const byte *record, const char *text, uint32 length);
	static int32 getFunctionRecordCodeOffset(const byte *record);

	void getVariable(int32 index, int32 *type, int32 *value) const;
	const char *getVariableName(int32 index) const;
	int32 getFunctionCodeOffset(int32 index) const;
	int32 getFunctionLength(int32 index, int32 codeSize) const;
	int32 getFunctionLength(int32 index, const SComponent &code) const;
	int32 findFunction(const char *name, uint32 length) const;
	const byte *getFunctionAtOffset(int32 codeOffset) const;
	int32 getLineForOffset(int32 codeOffset) const;

	void dumpHeader(Common::String *out) const;
	static void dumpSignature(const byte *record, Common::String *out, const char *name);
	void dumpSysImports(Common::String *out) const;
	void dumpSheepImports(Common::String *out) const;
	void dumpSheepExports(Common::String *out, const SComponent &functions) const;
	void dumpStringConsts(Common::String *out) const;
	void dumpVariables(Common::String *out, const SComponent &stringConsts) const;
	void dumpFunctions(Common::String *out) const;
	void dumpDisassembly(Common::String *out, const SComponent &functions) const;
	void dumpDebugLines(Common::String *out, const SComponent &functions) const;

	static void appendHexField(Common::String *out, uint32 value, int32 width, bool prefix);
	static void appendPaddedInt(Common::String *out, int32 value, int32 width);

private:
	const byte *_data;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_COMPONENT_H
