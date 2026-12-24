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

#ifndef GK3_SHEEP_OBJECT_H
#define GK3_SHEEP_OBJECT_H

#include "common/array.h"
#include "common/endian.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"
#include "common/util.h"

#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

class ReportScope;
class SLoadContext;
class SLoader;
class SObject;
class SObjectData;
class SObjectHeader;
class SysExports;
class ZReporter;
struct SSymbol;
struct SysExport;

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

class SEntry {
public:
	virtual ~SEntry();

	virtual int32 getNameSize() const;
	virtual int32 getSize() const;
	virtual void writeName(Common::WriteStream *stream) const;
	virtual void write(Common::WriteStream *stream) const;
};

class SNamedEntry : public SEntry {
public:
	SNamedEntry();
	SNamedEntry(const SNamedEntry &other);
	~SNamedEntry() override;

	int32 getNameSize() const override;
	void writeName(Common::WriteStream *stream) const override;

	void setName(const char *name) { _name = name; }

protected:
	Common::String _name;
};

class SImportEntry : public SNamedEntry {
public:
	SImportEntry();
	SImportEntry(const SImportEntry &other);
	~SImportEntry() override;

	SImportEntry &operator=(const SImportEntry &other);

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

	const int32 *getParamTypes() const;
	int32 getReturnType() const { return _returnType; }
	void setReturnType(int32 returnType) { _returnType = returnType; }
	void addParamType(int32 type) { _paramTypes.push_back(type); }
	int32 getParamCount() const { return (int32)_paramTypes.size(); }

protected:
	int32 _returnType;
	Common::Array<int32> _paramTypes;
};

class SFunctionEntry : public SImportEntry {
public:
	SFunctionEntry();
	~SFunctionEntry() override;

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

	void setCodeOffset(int32 codeOffset) { _codeOffset = codeOffset; }

private:
	int32 _codeOffset;
};

class SVariableEntry : public SNamedEntry {
public:
	SVariableEntry();
	SVariableEntry(const SVariableEntry &other) = default;
	~SVariableEntry() override;

	SVariableEntry &operator=(const SVariableEntry &other);

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

	int32 getType() const { return _type; }
	void setType(int32 type) { _type = type; }
	void setValue(int32 value) { _value = value; }

private:
	int32 _type;
	int32 _value;
};

class SStringEntryBase : public SEntry {
public:
	SStringEntryBase();
	SStringEntryBase(const SStringEntryBase &other);
	~SStringEntryBase() override;

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

protected:
	Common::String _text;
};

class SStringEntry : public SStringEntryBase {
public:
	explicit SStringEntry(const char *text);
	SStringEntry(const SStringEntry &other) = default;
	~SStringEntry() override;

	SStringEntry &operator=(const SStringEntry &other);

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;
};

class SExportEntry : public SEntry {
public:
	explicit SExportEntry(int32 functionOffset);
	~SExportEntry() override;

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

private:
	int32 _functionOffset;
};

class SIntEntry : public SEntry {
public:
	explicit SIntEntry(int32 value);
	~SIntEntry() override;

	SIntEntry &operator=(const SIntEntry &other);

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

private:
	int32 _value;
};

class SDebugEntry : public SEntry {
public:
	SDebugEntry(int32 codeOffset, int32 line);
	~SDebugEntry() override;

	int32 getSize() const override;
	void write(Common::WriteStream *stream) const override;

private:
	int32 _kind;
	int32 _codeOffset;
	int32 _line;
};

class SMessage {
public:
	enum Manipulator {
		kManipulatorBegin = 0,
		kManipulatorLocation = 2,
		kManipulatorText = 3
	};

	enum Origin {
		kOriginGeneric = 0,
		kOriginCompiler = 1,
		kOriginLoader = 2,
		kOriginMachine = 3
	};

	enum Severity {
		kSeverityInfo = 0,
		kSeverityWarning = 1,
		kSeverityError = 2,
		kSeverityFatal = 3
	};

	SMessage();
	virtual ~SMessage();

	virtual void beginMessage();

	void reset();
	void terminateStreams();
	SMessage *applyManipulator(int manipulator);
	Common::String format();

	SMessage *appendText(const char *text);
	SMessage *appendUShort(uint16 value);
	SMessage *appendInt(int32 value);
	SMessage *appendSymbol(const SSymbol &symbol);
	SMessage *appendIndirectText(const char *const *text);
	SMessage *appendPrefix(const char *where);

	static const char *getSeverityName(int severity);
	static const char *getOriginName(int origin);

	int getOrigin() const { return _origin; }
	int getSeverity() const { return _severity; }
	void setOrigin(int origin) { _origin = origin; }
	void setSeverity(int severity) { _severity = severity; }

protected:
	int _currentStream;
	int _origin;
	int _severity;
	Common::String _location;
	Common::String _text;
};

class SLoadMessage : public SMessage {
public:
	SLoadMessage();
	~SLoadMessage() override;

	void beginMessage() override;

private:
	friend class SLoadContext;

	SLoadContext *_context;
};

class SLoadContext {
public:
	SLoadContext();
	virtual ~SLoadContext();

	virtual void attach();
	virtual bool isLoaded(bool nameOnly);

	SLoadMessage *getMessage() { return &_message; }
	const char *getName() const { return _name; }
	const byte *getBuffer() const { return _buffer; }
	uint32 getLength() const { return _length; }
	SysExports *getSysExports() const { return _sysExports; }
	ZReporter *getReporter() const { return _reporter; }
	SObjectData *getObjectData() const { return _objectData; }

	void setBuffer(const byte *buffer, uint32 length) {
		_buffer = buffer;
		_length = length;
	}

	SObjectData *takeObjectData() {
		SObjectData *objectData = _objectData;

		_objectData = nullptr;
		return objectData;
	}

private:
	friend class SLoader;
	friend class SLoadMessage;

	SLoadMessage _message;
	char _componentName[13];
	const char *_name;
	const byte *_buffer;
	uint32 _length;
	SysExports *_sysExports;
	SObjectData *_objectData;
	ZReporter *_reporter;
	SLoader *_loader;
};

class SLoaderBase {
public:
	SLoaderBase();
	virtual ~SLoaderBase();

	virtual void setContext(SLoadContext *context);
	virtual void setContextViaSlot1(SLoadContext *context);
	virtual bool contextIsReady();
	virtual bool onLoaded() = 0;

protected:
	SLoadContext *_context;
};

class SLoader : public SLoaderBase {
public:
	SLoader(int compileMode, int functionSet);
	~SLoader() override;

	bool onLoaded() override;

	bool load(const char *name, const byte *buffer, uint32 length, ZReporter *reporter, SysExports *sysExports);
	bool loadAndLink(const char *name, const byte *buffer, uint32 length, SObject *target, SysExports *sysExports, ZReporter *reporter);
	void dumpObjectData(Common::String *out);

protected:
	SObjectData *_objectData;
	SObject *_target;
	SysExports *_sysExports;
};

class CompileSession : public SLoader {
public:
	CompileSession(int compileMode, int functionSet);
	~CompileSession() override;

	bool onLoaded() override;
};

class SObject {
public:
	SObject();
	virtual ~SObject();

	void setUsed(bool used);
	int32 touch();
	bool link(SLoadContext *context, SysExports *exports);
	const SObjectData *getData() const { return _data; }
	const char *getStringConstant(int32 offset) const;

	void dump(const ReportScope *parent) const;
	void dumpBrief(const ReportScope *parent) const;

	bool isUsed() const { return _used; }
	int32 getLastUsedMs() const { return _lastUsedMs; }
	int getRefCount() const { return _refCount; }
	void setRefCount(int refCount) { _refCount = refCount; }
	uint16 getMagic() const { return _magic; }
	bool getNoCache() const { return _noCache; }
	void setNoCache(bool noCache) { _noCache = noCache; }
	const SysExport *getImport(int32 index) const;
	int32 getImportCount() const { return (int32)_imports.size(); }
	SheepValue *getVariables() { return _variables.empty() ? nullptr : &_variables[0]; }
	int32 getVariableCount() const { return (int32)_variables.size(); }

private:
	bool _used;
	int32 _lastUsedMs;
	int _refCount;
	Common::Array<const SysExport *> _imports;
	Common::Array<SheepValue> _variables;
	SObjectData *_data;
	uint16 _magic;
	bool _noCache;
};

class SObjectData {
public:
	SObjectData(int compileMode, int functionSet);
	~SObjectData();

	void clear();
	bool load(SLoadContext *context);
	int32 getLineForOffset(int32 codeOffset) const;
	void dump(Common::String *out) const;

	static const char *getComponentName(int index);
	static const char *getTypeName(int type);
	static const char *getDebugKindName(int kind);

	const SComponent &getRoot() const { return _root; }
	const SObjectHeader *getHeader() const { return _header; }
	const SComponent &getSysImports() const { return _sysImports; }
	const SComponent &getSheepImports() const { return _sheepImports; }
	const SComponent &getSheepExports() const { return _sheepExports; }
	const SComponent &getStringConsts() const { return _stringConsts; }
	const SComponent &getVariables() const { return _variables; }
	const SComponent &getFunctions() const { return _functions; }
	const SComponent &getCode() const { return _code; }
	const SComponent &getDebug() const { return _debug; }
	const Common::String &getName() const { return _name; }
	int getCompileMode() const { return _compileMode; }
	int getFunctionSet() const { return _functionSet; }

private:
	enum AcceptResult {
		kAcceptNo = 0,
		kAcceptYes = 1,
		kAcceptDuplicate = 2
	};

	static int acceptSysImports(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptSheepImports(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptSheepExports(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptStringConsts(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptVariables(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptFunctions(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptCode(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptDebug(SLoadContext *context, SComponent *slot, const SComponent &candidate);

	SComponent _root;
	SObjectHeader *_header;
	SComponent _sysImports;
	SComponent _sheepImports;
	SComponent _sheepExports;
	SComponent _stringConsts;
	SComponent _variables;
	SComponent _functions;
	SComponent _code;
	SComponent _debug;
	int _compileMode;
	int _functionSet;
	Common::String _name;
	byte *_ownedBuffer;
};

class SObjectHeader {
public:
	struct CompileTime {
		uint16 year;
		uint16 month;
		uint16 dayOfWeek;
		uint16 day;
		uint16 hour;
		uint16 minute;
		uint16 second;
		uint16 milliseconds;
	};

	SObjectHeader();
	SObjectHeader(const byte *data, int32 size);

	bool checkVersion(SLoadContext *context) const;
	void write(Common::WriteStream *stream) const;
	int32 getSize() const;
	void dump(Common::String *out) const;
	const Common::String &getText() const { return _text; }

	static uint32 getSupportedVersion();

private:
	static const uint16 kSupportedVersionMajor = 0;
	static const uint16 kSupportedVersionMinor = 5;

	uint32 _version;
	uint32 _checksum;
	CompileTime _compiled;
	Common::String _text;
};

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

#endif // GK3_SHEEP_OBJECT_H
