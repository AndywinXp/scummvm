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

#ifndef GK3_SHEEP_S_SECTION_H
#define GK3_SHEEP_S_SECTION_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stream.h"
#include "common/util.h"

#include "gk3/sheep/s_entry.h"

namespace Gk3 {

class SSection {
public:
	SSection();
	virtual ~SSection();

	virtual void write(Common::WriteStream *stream);
	virtual int32 getSize();
	virtual int32 getHeaderSize();
	virtual void writeHeader(Common::WriteStream *stream);
	virtual int32 getEntryCount();
	virtual int32 getEntriesSize();
	virtual int32 getEntrySize(int32 index);
	virtual void writeEntries(Common::WriteStream *stream);

	int32 getTableSize();

protected:
	byte _tag[12];
};

class SSysImportSection : public SSection {
public:
	SSysImportSection();
	~SSysImportSection() override;

	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	int32 addRecord(const SImportEntry &record, int32 *outOffset, int32 *outIndex);
	const SImportEntry &getEntry(int32 index) const { return _entries[index]; }

private:
	Common::Array<SImportEntry> _entries;
	int32 _entriesSize;
};

class SSheepImportSection : public SSection {
public:
	SSheepImportSection();
	~SSheepImportSection() override;

	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

private:
	Common::Array<SImportEntry> _entries;
	int32 _entriesSize;
};

class SExportSection : public SSection {
public:
	SExportSection();
	~SExportSection() override;

	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	int32 addRecord(const SExportEntry &record, int32 *outOffset, int32 *outIndex);

private:
	Common::Array<SExportEntry> _entries;
	int32 _entriesSize;
};

class SStringSection : public SSection {
public:
	SStringSection();
	~SStringSection() override;

	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	int32 addRecord(const SStringEntry &record, int32 *outOffset, int32 *outIndex);

private:
	Common::Array<SStringEntry> _entries;
	int32 _entriesSize;
};

class SVariableSection : public SSection {
public:
	SVariableSection();
	~SVariableSection() override;

	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	int32 addRecord(const SVariableEntry &record, int32 *outOffset, int32 *outIndex);
	const SVariableEntry &getEntry(int32 index) const { return _entries[index]; }

private:
	Common::Array<SVariableEntry> _entries;
	int32 _entriesSize;
};

class SFunctionSection : public SSection {
public:
	SFunctionSection();
	~SFunctionSection() override;

	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	int32 addRecord(const SFunctionEntry &record, int32 *outOffset, int32 *outIndex);

private:
	Common::Array<SFunctionEntry> _entries;
	int32 _entriesSize;
};

class SCodeSection : public SSection {
public:
	SCodeSection();
	~SCodeSection() override;

	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	void appendInt(int32 value);
	void patchInt(int32 offset, int32 value);
	void appendByte(byte value) { _code.push_back(value); }
	int32 getCodeSize() const { return (int32)_code.size(); }

private:
	Common::Array<byte> _code;
};

class SDebugSection : public SSection {
public:
	SDebugSection();
	~SDebugSection() override;

	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	void addLineEntry(int32 codeOffset, int32 line);

private:
	Common::Array<SDebugEntry> _lineEntries;
	Common::Array<Common::Pair<int32, int32> > _blockPairs;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_SECTION_H
