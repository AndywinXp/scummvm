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

#include "common/debug.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sheep/object.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

ZReporter::ZReporter() : _infos(0), _warnings(0), _errors(0), _fatals(0), _printInfos(true) {
	ClassInfo::registerObject("ZReporter", this);
}

ZReporter::ZReporter(int dynamicCtor) {
	ClassInfo::registerObject("ZReporter", this);
}

ZReporter::~ZReporter() {
	ClassInfo::unregisterObject("ZReporter", this);
}

ClassInfo *ZReporter::initClassInfo() {
	return new ClassInfo("ZReporter", 1, 24, 100, reinterpret_cast<CreateInstanceFunction>(&ZReporter::createInstance), reinterpret_cast<PersistCallbackFunction>(&ZReporter::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ZReporter::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ZReporter", kInstanceKindHeap);
}

void ZReporter::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ZReporter *ZReporter::createInstance() {
	return new ZReporter(0);
}

int ZReporter::reset() {
	return 0;
}

void ZReporter::serializeFieldsCallback(ZReporter *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ZReporter::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mInfos", &_infos, &defaultZeroInt);
	Persist::persistValue(persist, "mWarnings", &_warnings, &defaultZeroInt);
	Persist::persistValue(persist, "mErrors", &_errors, &defaultZeroInt);
	Persist::persistValue(persist, "mFatals", &_fatals, &defaultZeroInt);
	Persist::persistBool(persist, "mPrintInfos", &_printInfos, &defaultFalse);
}

int ZReporter::report(SMessage *message) {
	int result = message->getSeverity();

	if (result == 0) {
		_infos++;
		return result;
	}

	result--;
	if (result == 0) {
		_warnings++;
		return result;
	}

	result--;
	if (result == 0) {
		_errors++;
		return result;
	}

	result--;
	if (result == 0)
		_fatals++;

	return result;
}

ZBasicReporter::ZBasicReporter() {
	ClassInfo::registerObject("ZBasicReporter", this);
}

ZBasicReporter::ZBasicReporter(int dynamicCtor) : ZReporter() {
	ClassInfo::registerObject("ZBasicReporter", this);
}

ZBasicReporter::~ZBasicReporter() {
	ClassInfo::unregisterObject("ZBasicReporter", this);
}

ClassInfo *ZBasicReporter::initClassInfo() {
	static const char *const parents[] = {"ZReporter"};

	return new ClassInfo("ZBasicReporter", 1, 28, 100, reinterpret_cast<CreateInstanceFunction>(&ZBasicReporter::createInstance), nullptr, nullptr, 1, parents);
}

void *ZBasicReporter::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ZBasicReporter", kInstanceKindHeap);
}

void ZBasicReporter::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ZBasicReporter *ZBasicReporter::createInstance() {
	return new ZBasicReporter(0);
}

int ZBasicReporter::report(SMessage *message) {
	int result = ZReporter::report(message);
	Common::String text = message->format();
	int severity = message->getSeverity();

	if (severity == SMessage::kSeverityInfo) {
		if (_printInfos && Gk3Engine::getExecutableMode() == kExecutableModeRelease)
			debug("%s", text.c_str());
	} else if (severity == SMessage::kSeverityWarning || severity == SMessage::kSeverityError || severity == SMessage::kSeverityFatal) {
		warning("%s", text.c_str());
	}

	return result;
}

int ZBasicReporter::reset() {
	if (_warnings || _errors || _fatals) {
		_infos = 0;
		_warnings = 0;
		_errors = 0;
		_fatals = 0;
	}

	return 0;
}

} // End of namespace Gk3
