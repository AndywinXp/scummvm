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
#include "common/memstream.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/sheep/s_compiler.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/s_object_header.h"
#include "gk3/sheep/sheep_code_cursor.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

SObject::SObject() : _used(false), _lastUsedMs(0), _refCount(0), _data(nullptr), _noCache(false) {
	uint16 &nextMagic = g_engine->getSheepObjectMagicCounter();

	_magic = nextMagic++;

	if (!nextMagic)
		nextMagic = 1;

	touch();
}

SObject::~SObject() {
	delete _data;
	_data = nullptr;
	g_engine->getSheepObjectMagicCounter() = 0;
}

void SObject::setUsed(bool used) {
	_used = used;

	if (used)
		touch();
}

int32 SObject::touch() {
	_lastUsedMs = g_engine->getTime();
	return _lastUsedMs;
}

const char *SObject::getStringConstant(int32 offset) const {
	if (!_data || !_data->getStringConsts().isPresent()) {
		warning("SObject::getStringConstant(): the object has no string constants");
		return "";
	}

	const SComponent &stringConsts = _data->getStringConsts();
	return (const char *)(stringConsts.getData() + stringConsts.getDataOffset() + offset);
}

const SysExport *SObject::getImport(int32 index) const {
	if (index < 0 || (uint32)index >= _imports.size()) {
		warning("SObject::getImport(): import index %d out of range", index);
		return nullptr;
	}

	return _imports[index];
}

bool SObject::link(SLoadContext *context, SysExports *exports) {
	bool result = true;

	delete _data;
	_data = context->takeObjectData();
	_imports.clear();

	const SComponent &sysImports = _data->getSysImports();

	if (sysImports.isPresent()) {
		int32 count = sysImports.getDataCount();

		_imports.resize(count);

		for (int32 i = 0; i < count; i++) {
			const byte *record = sysImports.getRecord(i);
			int16 nameLength = (int16)READ_LE_UINT16(record);
			const char *name = nullptr;
			int32 nameBytes = 0;

			if (nameLength != 0) {
				name = (const char *)(record + 2);
				nameBytes = nameLength + 1;
			}

			const SysExport *found = exports->findExport(name, (uint32)(int32)nameLength);

			if (!found) {
				SMessage *message = context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

				message->setSeverity(SMessage::kSeverityError);
				message->appendText("Sheep file uses SysExport '");
				message->appendText(name);
				message->appendText("' - not found in GK3 system");
				context->getReporter()->report(message);
				_imports[i] = nullptr;
				result = false;
				continue;
			}

			if (!found->matchesSignature(record + nameBytes + 2)) {
				SMessage *message = context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

				message->setSeverity(SMessage::kSeverityError);
				message->appendText("Sheep file uses SysExport '");
				message->appendText(name);
				message->appendText("' - function specifier does not match pattern found in GK3 system");
				context->getReporter()->report(message);
				_imports[i] = nullptr;
				result = false;
				continue;
			}

			_imports[i] = found;
		}
	}

	_variables.clear();

	const SComponent &variables = _data->getVariables();

	if (variables.isPresent()) {
		int32 count = variables.getDataCount();

		_variables.resize(count);

		for (int32 i = 0; i < count; i++) {
			int32 type;
			int32 value;
			SheepValue slot;

			variables.getVariable(i, &type, &value);
			slot.stringValue = nullptr;

			if (type == 3)
				slot.stringValue = getStringConstant(value);
			else
				slot.intValue = value;

			_variables[i] = slot;
		}
	}

	setUsed(true);
	return result;
}

SObjectHeader::SObjectHeader() : _version((uint32)kSupportedVersionMinor | ((uint32)kSupportedVersionMajor << 16)), _checksum(0xFFFFFFFF), _text("Gabriel Knight 3 Sheep File\nCopyright 1998 Sierra Studios. All rights reserved.") {
	TimeDate now;

	g_system->getTimeAndDate(now);
	_compiled.year = (uint16)(now.tm_year + 1900);
	_compiled.month = (uint16)(now.tm_mon + 1);
	_compiled.dayOfWeek = (uint16)now.tm_wday;
	_compiled.day = (uint16)now.tm_mday;
	_compiled.hour = (uint16)now.tm_hour;
	_compiled.minute = (uint16)now.tm_min;
	_compiled.second = (uint16)now.tm_sec;
	_compiled.milliseconds = 0;
}

SObjectHeader::SObjectHeader(const byte *data, int32 size) : _version(0), _checksum(0) {
	_compiled.year = 0;
	_compiled.month = 0;
	_compiled.dayOfWeek = 0;
	_compiled.day = 0;
	_compiled.hour = 0;
	_compiled.minute = 0;
	_compiled.second = 0;
	_compiled.milliseconds = 0;

	if (size < 25) {
		warning("SObjectHeader::SObjectHeader(): header of %d bytes is too small", size);
		return;
	}

	_version = READ_LE_UINT32(data);
	_checksum = READ_LE_UINT32(data + 4);
	_compiled.year = READ_LE_UINT16(data + 8);
	_compiled.month = READ_LE_UINT16(data + 10);
	_compiled.dayOfWeek = READ_LE_UINT16(data + 12);
	_compiled.day = READ_LE_UINT16(data + 14);
	_compiled.hour = READ_LE_UINT16(data + 16);
	_compiled.minute = READ_LE_UINT16(data + 18);
	_compiled.second = READ_LE_UINT16(data + 20);
	_compiled.milliseconds = READ_LE_UINT16(data + 22);

	uint32 length = 0;

	while (length < (uint32)(size - 24) && data[24 + length] != 0)
		length++;

	_text = Common::String((const char *)(data + 24), length);
}

uint32 SObjectHeader::getSupportedVersion() {
	return (uint32)kSupportedVersionMinor | ((uint32)kSupportedVersionMajor << 16);
}

bool SObjectHeader::checkVersion(SLoadContext *context) const {
	uint32 supported = getSupportedVersion();

	if (_version == supported)
		return true;

	SMessage *message = context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

	message->setSeverity(SMessage::kSeverityError);
	message->appendText("file version of v");
	message->appendUShort((uint16)(_version >> 16));
	message->appendText(".");
	message->appendUShort((uint16)_version);
	message->appendText(" not supported by GK3 virtual machine ");
	message->appendText("v");
	message->appendUShort((uint16)(supported >> 16));
	message->appendText(".");
	message->appendUShort((uint16)supported);
	context->getReporter()->report(message);
	return false;
}

void SObjectHeader::write(Common::WriteStream *stream) const {
	stream->writeUint32LE(_version);
	stream->writeUint32LE(_checksum);
	stream->writeUint16LE(_compiled.year);
	stream->writeUint16LE(_compiled.month);
	stream->writeUint16LE(_compiled.dayOfWeek);
	stream->writeUint16LE(_compiled.day);
	stream->writeUint16LE(_compiled.hour);
	stream->writeUint16LE(_compiled.minute);
	stream->writeUint16LE(_compiled.second);
	stream->writeUint16LE(_compiled.milliseconds);
	stream->write(_text.c_str(), _text.size() + 1);
}

int32 SObjectHeader::getSize() const {
	return (int32)_text.size() + 25;
}

SObjectData::SObjectData(int compileMode, int functionSet) : _header(nullptr), _compileMode(0), _functionSet(0), _ownedBuffer(nullptr) {
	clear();
	_compileMode = compileMode;
	_functionSet = functionSet;
}

SObjectData::~SObjectData() {
	delete[] _ownedBuffer;
	delete _header;
}

void SObjectData::clear() {
	_root = SComponent();
	delete _header;
	_header = nullptr;
	_sysImports = SComponent();
	_sheepImports = SComponent();
	_sheepExports = SComponent();
	_stringConsts = SComponent();
	_variables = SComponent();
	_functions = SComponent();
	_code = SComponent();
	_debug = SComponent();
	_name.clear();

	if (_ownedBuffer) {
		delete[] _ownedBuffer;
		_ownedBuffer = nullptr;
	}
}

bool SObjectData::load(SLoadContext *context) {
	bool result = true;

	if (_root.isPresent())
		clear();

	_name = context->getName();

	if (context->getLength() > 0x20 && SComponent(context->getBuffer()).nameEquals(getComponentName(0))) {
		byte *copy = new byte[context->getLength()];

		if (_ownedBuffer != copy) {
			delete[] _ownedBuffer;
			_ownedBuffer = copy;
		}

		memcpy(_ownedBuffer, context->getBuffer(), context->getLength());
		context->setBuffer(_ownedBuffer, context->getLength());
	} else {
		Common::MemoryReadStream source(context->getBuffer(), context->getLength());
		SCompiler compiler(_compileMode, _functionSet, context->getSysExports());

		if (compiler.compile(context->getName(), &source, context->getReporter())) {
			int32 outputSize = compiler.getOutputSize();
			byte *output = new byte[outputSize];

			if (_ownedBuffer != output) {
				delete[] _ownedBuffer;
				_ownedBuffer = output;
			}

			Common::MemoryWriteStream sink(_ownedBuffer, outputSize);

			compiler.writeOutput(&sink);
			context->setBuffer(_ownedBuffer, outputSize);
		} else {
			result = false;
		}
	}

	if (!result)
		return result;

	_root = SComponent(context->getBuffer());

	if (!_root.nameEquals(getComponentName(0)))
		return result;

	int32 rootCount = _root.getDataCount();

	if (rootCount < 0 || 28 + 4 * (int64)rootCount > (int64)context->getLength()) {
		warning("SObjectData::load(): the root component does not fit in the buffer");
		return false;
	}

	int32 headerSize = _root.getDataOffset() - _root.getExtraOffset();

	if (headerSize != 0)
		_header = new SObjectHeader(_root.getData() + _root.getExtraOffset(), headerSize);

	if (_header && !_header->checkVersion(context))
		return result;

	for (int32 i = 0; i < rootCount; i++) {
		int64 position = (int64)_root.getDataOffset() + _root.getEntryOffset(i);

		if (position < 0 || position + 28 > (int64)context->getLength()) {
			warning("SObjectData::load(): component %d lies outside the buffer", i);
			return false;
		}

		SComponent candidate(_root.getRecord(i));
		int accepted = acceptSysImports(context, &_sysImports, candidate);

		if (accepted == kAcceptNo)
			accepted = acceptSheepImports(context, &_sheepImports, candidate);

		if (accepted == kAcceptNo)
			accepted = acceptSheepExports(context, &_sheepExports, candidate);

		if (accepted == kAcceptNo)
			accepted = acceptStringConsts(context, &_stringConsts, candidate);

		if (accepted == kAcceptNo)
			accepted = acceptVariables(context, &_variables, candidate);

		if (accepted == kAcceptNo)
			accepted = acceptFunctions(context, &_functions, candidate);

		if (accepted == kAcceptNo)
			accepted = acceptCode(context, &_code, candidate);

		if (accepted == kAcceptNo)
			accepted = acceptDebug(context, &_debug, candidate);

		if (accepted == kAcceptNo || accepted == kAcceptDuplicate) {
			char name[13];
			SMessage *message = context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

			candidate.getName(name);

			if (accepted == kAcceptNo) {
				message->setSeverity(SMessage::kSeverityWarning);
				message->appendText("unrecognized component '");
			} else {
				message->setSeverity(SMessage::kSeverityError);
				message->appendText("duplicate component '");
			}

			message->appendText(name);
			message->appendText("' in object data");
			context->getReporter()->report(message);
			return false;
		}
	}

	return result;
}

int32 SObjectData::getLineForOffset(int32 codeOffset) const {
	if (_debug.isPresent())
		return _debug.getLineForOffset(codeOffset);

	return -1;
}

const char *SObjectData::getComponentName(int index) {
	static const char *const kComponentNames[9] = {
		"GK3Sheep", "SysImports", "SheepImports", "SheepExports", "StringConsts", "Variables", "Functions", "Code", "Debug"
	};

	if (index < 0 || index > 8) {
		warning("SObjectData::getComponentName(): index %d out of range", index);
		return "";
	}

	return kComponentNames[index];
}

const char *SObjectData::getTypeName(int type) {
	static const char *const kTypeNames[4] = {
		"void", "int", "float", "string"
	};

	if (type < 0 || type > 3) {
		warning("SObjectData::getTypeName(): type %d out of range", type);
		return "";
	}

	return kTypeNames[type];
}

const char *SObjectData::getDebugKindName(int kind) {
	static const char *const kDebugKindNames[1] = {
		"line numbers"
	};

	if (kind != 0) {
		warning("SObjectData::getDebugKindName(): kind %d out of range", kind);
		return "";
	}

	return kDebugKindNames[kind];
}

int SObjectData::acceptSysImports(SLoadContext *context, SComponent *slot, const SComponent &candidate) {
	int result = kAcceptNo;

	if (candidate.nameEquals(getComponentName(1))) {
		if (slot->isPresent())
			return kAcceptDuplicate;

		if (candidate.validate(context, getComponentName(1))) {
			result = kAcceptYes;
			*slot = candidate;
		}
	}

	return result;
}

int SObjectData::acceptSheepImports(SLoadContext *context, SComponent *slot, const SComponent &candidate) {
	int result = kAcceptNo;

	if (candidate.nameEquals(getComponentName(2))) {
		if (slot->isPresent())
			return kAcceptDuplicate;

		if (candidate.validate(context, getComponentName(2))) {
			result = kAcceptYes;
			*slot = candidate;
		}
	}

	return result;
}

int SObjectData::acceptSheepExports(SLoadContext *context, SComponent *slot, const SComponent &candidate) {
	int result = kAcceptNo;

	if (candidate.nameEquals(getComponentName(3))) {
		if (slot->isPresent())
			return kAcceptDuplicate;

		if (candidate.validate(context, getComponentName(3))) {
			result = kAcceptYes;
			*slot = candidate;
		}
	}

	return result;
}

int SObjectData::acceptStringConsts(SLoadContext *context, SComponent *slot, const SComponent &candidate) {
	int result = kAcceptNo;

	if (candidate.nameEquals(getComponentName(4))) {
		if (slot->isPresent())
			return kAcceptDuplicate;

		if (candidate.validate(context, getComponentName(4))) {
			result = kAcceptYes;
			*slot = candidate;
		}
	}

	return result;
}

int SObjectData::acceptVariables(SLoadContext *context, SComponent *slot, const SComponent &candidate) {
	int result = kAcceptNo;

	if (candidate.nameEquals(getComponentName(5))) {
		if (slot->isPresent())
			return kAcceptDuplicate;

		if (candidate.validate(context, getComponentName(5))) {
			result = kAcceptYes;
			*slot = candidate;
		}
	}

	return result;
}

int SObjectData::acceptFunctions(SLoadContext *context, SComponent *slot, const SComponent &candidate) {
	int result = kAcceptNo;

	if (candidate.nameEquals(getComponentName(6))) {
		if (slot->isPresent())
			return kAcceptDuplicate;

		if (candidate.validate(context, getComponentName(6))) {
			result = kAcceptYes;
			*slot = candidate;
		}
	}

	return result;
}

int SObjectData::acceptCode(SLoadContext *context, SComponent *slot, const SComponent &candidate) {
	int result = kAcceptNo;

	if (candidate.nameEquals(getComponentName(7))) {
		if (slot->isPresent())
			return kAcceptDuplicate;

		if (candidate.validate(context, getComponentName(7))) {
			result = kAcceptYes;
			*slot = candidate;
		}
	}

	return result;
}

int SObjectData::acceptDebug(SLoadContext *context, SComponent *slot, const SComponent &candidate) {
	int result = kAcceptNo;

	if (candidate.nameEquals(getComponentName(8))) {
		if (slot->isPresent())
			return kAcceptDuplicate;

		if (candidate.validate(context, getComponentName(8))) {
			result = kAcceptYes;
			*slot = candidate;
		}
	}

	return result;
}

SLoadMessage::SLoadMessage() : _context(nullptr) {
}

SLoadMessage::~SLoadMessage() {
}

void SLoadMessage::beginMessage() {
	reset();
	_origin = kOriginLoader;
	applyManipulator(kManipulatorLocation);
	appendText("'");
	appendText(_context->_name);
	appendText("'");

	if (_context && _context->_componentName[0]) {
		appendText(" in component '");
		appendText(_context->_componentName);
		appendText("'");
	}

	applyManipulator(kManipulatorText);
}

SLoadContext::SLoadContext() : _name(nullptr), _buffer(nullptr), _length(0), _sysExports(nullptr), _objectData(nullptr), _reporter(nullptr), _loader(nullptr) {
	memset(_componentName, 0, sizeof(_componentName));
}

SLoadContext::~SLoadContext() {
	if (_reporter)
		_reporter->reset();
	else
		warning("SLoadContext::~SLoadContext(): the context has no reporter");
}

bool SLoadContext::isLoaded(bool nameOnly) {
	bool result = _name && *_name && _reporter;

	if (!nameOnly && result)
		return _buffer && (int32)_length > 0 && _objectData;

	return result;
}

void SLoadContext::attach() {
	_message._context = this;
	_message.beginMessage();

	if (_loader)
		_loader->setContextViaSlot1(this);
}

SLoaderBase::SLoaderBase() : _context(nullptr) {
}

SLoaderBase::~SLoaderBase() {
}

void SLoaderBase::setContext(SLoadContext *context) {
	_context = context;
}

void SLoaderBase::setContextViaSlot1(SLoadContext *context) {
	setContext(context);
}

bool SLoaderBase::contextIsReady() {
	return _context && _context->isLoaded(false);
}

SLoader::SLoader(int compileMode, int functionSet) : _target(nullptr), _sysExports(nullptr) {
	_objectData = new SObjectData(compileMode, functionSet);
}

SLoader::~SLoader() {
	delete _objectData;
	_objectData = nullptr;
}

bool SLoader::onLoaded() {
	return true;
}

bool SLoader::load(const char *name, const byte *buffer, uint32 length, ZReporter *reporter, SysExports *sysExports) {
	SLoadContext localContext;
	SLoadContext *context = _context;

	if (!context)
		context = &localContext;

	context->_name = name;
	context->_buffer = buffer;
	context->_length = length;
	context->_sysExports = sysExports;
	context->_objectData = _objectData;
	context->_reporter = reporter;
	context->_loader = this;
	context->attach();

	bool result = _objectData->load(context);

	if (result)
		result = onLoaded();

	if (!context->_objectData)
		_objectData = nullptr;

	if (reporter->getErrors() > 0 || reporter->getFatals() > 0) {
		reporter->reset();
		result = false;
	}

	if (_context == &localContext)
		_context = nullptr;

	return result;
}

bool SLoader::loadAndLink(const char *name, const byte *buffer, uint32 length, SObject *target, SysExports *sysExports, ZReporter *reporter) {
	_target = target;
	_sysExports = sysExports;
	return load(name, buffer, length, reporter, sysExports);
}

CompileSession::CompileSession(int compileMode, int functionSet) : SLoader(compileMode, functionSet) {
}

CompileSession::~CompileSession() {
}

bool CompileSession::onLoaded() {
	return _target->link(_context, _sysExports);
}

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
