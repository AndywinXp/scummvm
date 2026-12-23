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

#include "common/textconsole.h"

#include "gk3/base/string_tokenizer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_load_db.h"
#include "gk3/persist/persist_reader.h"
#include "gk3/persist/persist_save_db.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/persist/persist_writer.h"
#include "gk3/persist/save_load_reporter.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

PersistScope::PersistScope(Persist *persist, const char *name, int32 kind) : _persist(persist), _kind(kind) {
	if (kind == kScopeMember)
		persist->enterState4(name);
	else if (kind == kScopeObject)
		persist->beginObject(name);
	else if (kind == kScopePrefix)
		_name = Common::String(name) + "-";
}

PersistScope::~PersistScope() {
	if (_kind == kScopeMember)
		_persist->leaveState4();
	else if (_kind == kScopeObject)
		_persist->endObject();
}

PersistReader::PersistReader(PersistLoadDb *owner, bool textMode, GStream *stream) : Persist(nullptr, owner, false, textMode), _stream(stream) {
}

PersistReader::~PersistReader() {
}

void PersistReader::rewind() {
}

PersistWriter::PersistWriter(PersistSaveDb *owner, bool textMode, GOutputStream *stream) : Persist(owner, nullptr, true, textMode), _stream(stream) {
}

PersistWriter::~PersistWriter() {
}

void PersistWriter::rewind() {
	_stream->rewind();
}

void Persist::reportSaveProgress(int32 stage, float fraction) {
	if (_reporter)
		_reporter->reportSaveStageProgress(stage, fraction);
}

void Persist::reportLoadProgress(int32 stage, float fraction) {
	if (_reporter)
		_reporter->reportLoadStageProgress(stage, fraction);
}

void Persist::reportLoadError(int32 errorCode, const char *format, ...) {
	if (!_reporter)
		return;

	va_list arguments;
	va_start(arguments, format);
	Common::String text = Common::String(getLoadErrorText(errorCode)) + ": " + Common::String::vformat(format, arguments);
	va_end(arguments);

	if (text.size() > 1000)
		text = Common::String(text.c_str(), 1000);

	_reporter->reportWarning(text.c_str());
}

bool Persist::persistInstanceReference(const char *name, void **instance, ClassInfo *classInfo) {
	const int32 nullReferenceClassSerial = 0;
	const int32 nullReferenceInstanceSerial = 0;
	const int32 invalidReferenceClassSerial = -1;
	const int32 invalidReferenceInstanceSerial = -1;

	if (!_isSaving) {
		if (_isTextFormat) {
			Common::String text;

			if (!persistString(name, &text, false))
				return false;

			if (text.empty()) {
				*instance = nullptr;
				return true;
			}

			StringTokenizer tokenizer(":", text.c_str(), false);
			int32 classSerial;
			int32 instanceSerial;
			bool ok;

			if (tokenizer.getInt(&classSerial, &ok) && ok && tokenizer.getInt(&instanceSerial, &ok) && ok && (!tokenizer.getText() || !*tokenizer.getText())) {
				*instance = _loadDb->findInstance(classSerial, instanceSerial, this);
				if (*instance)
					return true;

				reportLoadError(9, "Unable to find class #%d and/or instance #%d by serial ID", classSerial, instanceSerial);
			} else {
				reportLoadError(0, "Instance reference '%s'", text.c_str());
			}

			return false;
		}

		int32 serials[2];

		if (!persistBinary(name, serials, 8))
			return false;

		if (serials[0] == nullReferenceClassSerial && serials[1] == nullReferenceInstanceSerial) {
			*instance = nullptr;
		} else {
			*instance = _loadDb->findInstance(serials[0], serials[1], this);
			if (!*instance) {
				reportLoadError(9, "Unable to find class #%d and/or instance #%d by serial ID", serials[0], serials[1]);
				return false;
			}
		}

		return true;
	}

	if (*instance) {
		InstanceRecord *record = classInfo->findInstanceRecord(*instance);

		if (record) {
			_saveDb->noteInstanceReference(classInfo->getSerial(), record->instanceSerial);

			if (_isTextFormat) {
				Common::String text = record->toString();

				return persistString(name, &text, false);
			}

			int32 serials[2];

			if (record->kind == kInstanceKindTransient) {
				serials[0] = 0;
				serials[1] = 0;
			} else {
				serials[0] = record->classInfo->getSerial();
				serials[1] = record->instanceSerial;
			}

			return persistBinary(name, serials, 8);
		}

		if (*instance == (void *)(uintptr)0xDDDDDDDD)
			reportLoadError(8, "Class is '%s', pointer exists in deleted memory!", classInfo->getName());
		else if (*instance == (void *)(uintptr)0xCDCDCDCD)
			reportLoadError(8, "Class is '%s', pointer is uninitialized!", classInfo->getName());
		else
			reportLoadError(8, "Class is '%s'", classInfo->getName());

		if (_isTextFormat) {
			Common::String text = "<unregistered instance>";

			persistString(name, &text, false);
		} else {
			int32 serials[2] = { invalidReferenceClassSerial, invalidReferenceInstanceSerial };

			persistBinary(name, serials, 8);
		}

		return false;
	}

	if (_isTextFormat) {
		Common::String text;

		return persistString(name, &text, false);
	}

	int32 serials[2] = { nullReferenceClassSerial, nullReferenceInstanceSerial };

	return persistBinary(name, serials, 8);
}

bool Persist::persistClassInfo(const char *name, ClassInfo **classInfo) {
	const uint32 nullReferenceClassSerial = 0;

	if (_isSaving) {
		uint32 serial = nullReferenceClassSerial;

		if (*classInfo) {
			serial = (*classInfo)->getSerial();
			_saveDb->noteClassReference(serial);
		}

		if (_isTextFormat)
			return persistTextValue(name, &serial, &nullReferenceClassSerial);

		return persistBinary(name, &serial, 4);
	}

	uint32 serial = nullReferenceClassSerial;

	if (_isTextFormat) {
		persistTextValue(name, &serial, &nullReferenceClassSerial);
	} else if (!persistBinary(name, &serial, 4)) {
		serial = nullReferenceClassSerial;
	}

	if (serial == nullReferenceClassSerial) {
		*classInfo = nullptr;
	} else {
		*classInfo = _loadDb->findClass(serial, this);
		if (!*classInfo) {
			reportLoadError(9, "Unable to find class #%d by serial ID", serial);
			return false;
		}
	}

	return true;
}

} // End of namespace Gk3
