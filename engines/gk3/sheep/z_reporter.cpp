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
#include "gk3/sheep/s_message.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

ZReporter::ZReporter() : _infos(0), _warnings(0), _errors(0), _fatals(0), _printInfos(true) {
}

ZReporter::ZReporter(int dynamicCtor) {
}

ZReporter::~ZReporter() {
}

int ZReporter::reset() {
	return 0;
}

int ZReporter::report(SMessage *message) {
	int severity = message->getSeverity();

	if (severity == SMessage::kSeverityInfo)
		_infos++;
	else if (severity == SMessage::kSeverityWarning)
		_warnings++;
	else if (severity == SMessage::kSeverityError)
		_errors++;
	else if (severity == SMessage::kSeverityFatal)
		_fatals++;

	return severity;
}

ZBasicReporter::ZBasicReporter() {
}

ZBasicReporter::ZBasicReporter(int dynamicCtor) : ZReporter() {
}

ZBasicReporter::~ZBasicReporter() {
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
