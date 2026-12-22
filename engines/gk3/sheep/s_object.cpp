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

#include "gk3/gk3.h"
#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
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

} // End of namespace Gk3
