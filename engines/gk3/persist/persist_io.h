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

#ifndef GK3_PERSIST_PERSIST_IO_H
#define GK3_PERSIST_PERSIST_IO_H

#include "common/array.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/config/config.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/streams.h"

namespace Gk3 {

class ReportScope;

class PersistDumpSink : public GOutputStream {
public:
	explicit PersistDumpSink(ReportScope *scope);
	~PersistDumpSink() override;

	int32 write(const void *buffer, int32 size, int32 count) override;
	int seek(int32 offset, int whence) override;
	int32 getPosition() override;

private:
	ReportScope *_scope;
};

class PersistReader : public Persist {
public:
	PersistReader(PersistLoadDb *owner, bool textMode, GStream *stream);
	~PersistReader() override;

	void rewind() override;

protected:
	GStream *_stream;
};

class PersistBinaryReader : public PersistReader {
public:
	PersistBinaryReader(PersistLoadDb *owner, GStream *stream);
	~PersistBinaryReader() override;

	bool persistString(const char *name, Common::String *value, bool multiLine) override;
	bool persistCString(const char *name, char **value, bool multiLine) override;
	bool persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) override;
	bool persistBinary(const char *name, void *data, int32 size) override;
};

typedef Common::StableMap<Common::String, GConfigSection *, StringLessNoCase> ReaderSectionMap;

struct ReaderInstanceEntry {
	ReaderInstanceEntry() : cursor(0) {}

	Common::Array<GConfigSection *> records;
	int32 cursor;
	ReaderSectionMap memberMap;
	ReaderSectionMap stringMap;
	ReaderSectionMap binaryMap;
};

typedef Common::StableMap<int32, ReaderInstanceEntry> ReaderInstanceMap;

struct ReaderClassEntry {
	ReaderClassEntry() : record(nullptr) {}

	GConfigSection *record;
	ReaderInstanceMap instanceMap;
};

typedef Common::StableMap<Common::String, ReaderClassEntry, StringLessNoCase> ReaderClassMap;

class PersistTextReader : public PersistReader {
public:
	PersistTextReader(PersistLoadDb *owner, GStream *stream, const char *skipSection);
	~PersistTextReader() override;

	void enterState1(const char *name) override;
	void leaveState1() override;
	void enterState2(const char *name) override;
	void leaveState2() override;
	void enterState3(int32 serial) override;
	void leaveState3() override;
	void enterState4(const char *name) override;
	void leaveState4() override;
	void beginObject(const char *name) override;
	void endObject() override;
	bool persistString(const char *name, Common::String *value, bool multiLine) override;
	bool persistCString(const char *name, char **value, bool multiLine) override;
	bool persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) override;
	bool persistBinary(const char *name, void *data, int32 size) override;

private:
	friend class PersistConfigFile;

	static const int32 kUnquoteBufferSize = 1000;

	bool indexSection(const char *sectionName, GConfigSection *record);
	bool ensureIndexed();
	bool locateSection(int32 what, const char *key);
	bool readCString(const char *name, char **buffer, int32 size, bool multiLine);
	const char *lookupKey(const char *key, const char *defaultValue);
	const char *unquoteValue(const char *text, bool doubleQuotes);

	PersistConfigFile _configFile;
	ReaderSectionMap _sectionMap;
	ReaderClassMap _classMap;
	Common::String _skipSection;
	bool _needsIndex;
	bool _indexOk;
	Common::String _groupName;
	Common::String _className;
	int32 _instanceSerial;
	Common::String _memberName;
	GFieldParser _inlineParser;
	char _unquoteBuffer[kUnquoteBufferSize] = {};
	ReaderInstanceEntry *_currentInstance;
};

class PersistWriter : public Persist {
public:
	PersistWriter(PersistSaveDb *owner, bool textMode, GOutputStream *stream);
	~PersistWriter() override;

	void rewind() override;

protected:
	GOutputStream *_stream;
};

class PersistBinaryWriter : public PersistWriter {
public:
	PersistBinaryWriter(PersistSaveDb *owner, GOutputStream *stream);
	~PersistBinaryWriter() override;

	bool persistString(const char *name, Common::String *value, bool multiLine) override;
	bool persistCString(const char *name, char **value, bool multiLine) override;
	bool persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) override;
	bool persistBinary(const char *name, void *data, int32 size) override;

private:
	bool writeString(const char *text);
};

class PersistTextWriter : public PersistWriter {
public:
	PersistTextWriter(PersistSaveDb *owner, GOutputStream *stream);
	~PersistTextWriter() override;

	void enterState1(const char *name) override;
	void leaveState1() override;
	void enterState2(const char *name) override;
	void leaveState2() override;
	void enterState3(int32 serial) override;
	void leaveState3() override;
	void enterState4(const char *name) override;
	void leaveState4() override;
	void beginObject(const char *name) override;
	void endObject() override;
	void comment(const char *format, ...) override;
	void rewind() override;
	bool persistString(const char *name, Common::String *value, bool multiLine) override;
	bool persistCString(const char *name, char **value, bool multiLine) override;
	bool persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) override;
	bool persistBinary(const char *name, void *data, int32 size) override;

	void writeFormatted(bool newline, const char *format, ...);

private:
	static const int32 kEscapeBufferSize = 999;

	void writeToStream(const char *text, int32 length);
	void writeContextHeader();
	void writeLine(const char *text, int32 length);
	void writeNewline();
	bool writeValue(const char *name, const char *value, bool multiLine);
	const char *escapeValue(const char *text, bool inlineValue);

	bool _headerPending;
	Common::String _groupName;
	Common::String _className;
	int32 _instanceSerial;
	Common::String _memberName;
	bool _inlineValueWritten;
	char _escapeBuffer[kEscapeBufferSize] = {};
};

class PersistDumpWriter : public PersistTextWriter {
public:
	explicit PersistDumpWriter(ReportScope *scope);
	~PersistDumpWriter() override;

	bool persistInstanceReference(const char *name, void **instance, ClassInfo *classInfo) override;

private:
	PersistDumpSink _sink;
};

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_IO_H
