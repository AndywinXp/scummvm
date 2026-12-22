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

#include "common/memstream.h"
#include "common/textconsole.h"

#include "gk3/sheep/s_compiler.h"
#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/s_object_header.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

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

} // End of namespace Gk3
