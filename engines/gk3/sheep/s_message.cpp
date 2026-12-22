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

#include "gk3/sheep/s_message.h"
#include "gk3/sheep/s_symbol.h"

namespace Gk3 {

SMessage::SMessage() : _currentStream(kManipulatorText), _origin(kOriginGeneric), _severity(kSeverityInfo) {
	reset();
}

SMessage::~SMessage() {
}

void SMessage::beginMessage() {
	reset();
}

void SMessage::reset() {
	_origin = kOriginGeneric;
	_severity = kSeverityInfo;
	_currentStream = kManipulatorText;
	_location.clear();
	_text.clear();
}

void SMessage::terminateStreams() {
}

SMessage *SMessage::applyManipulator(int manipulator) {
	if (manipulator == kManipulatorBegin)
		beginMessage();
	else if (manipulator > 1 && manipulator <= 3)
		_currentStream = manipulator;

	return this;
}

Common::String SMessage::format() {
	Common::String result;

	terminateStreams();

	result = Common::String("GK3 ") + getOriginName(_origin) + " " + getSeverityName(_severity);

	if (!_location.empty())
		result += " at " + _location;

	result += "\n";

	if (!_text.empty())
		result += _text + "\n";

	return result;
}

SMessage *SMessage::appendText(const char *text) {
	if (!text)
		return this;

	if (_currentStream == kManipulatorLocation)
		_location += text;
	else if (_currentStream == kManipulatorText)
		_text += text;

	return this;
}

SMessage *SMessage::appendUShort(uint16 value) {
	if (_currentStream == kManipulatorLocation)
		_location += Common::String::format("%u", (uint)value);
	else if (_currentStream == kManipulatorText)
		_text += Common::String::format("%u", (uint)value);

	return this;
}

SMessage *SMessage::appendInt(int32 value) {
	if (_currentStream == kManipulatorLocation)
		_location += Common::String::format("%d", (int)value);
	else if (_currentStream == kManipulatorText)
		_text += Common::String::format("%d", (int)value);

	return this;
}

SMessage *SMessage::appendSymbol(const SSymbol &symbol) {
	if (_currentStream == kManipulatorLocation)
		_location += symbol.text;
	else if (_currentStream == kManipulatorText)
		_text += symbol.text;

	return this;
}

SMessage *SMessage::appendIndirectText(const char *const *text) {
	return appendText(*text);
}

SMessage *SMessage::appendPrefix(const char *where) {
	applyManipulator(kManipulatorText);

	if (where && *where) {
		appendText(where);
		appendText(" - ");
	}

	return this;
}

const char *SMessage::getSeverityName(int severity) {
	static const char *const kSeverityNames[4] = {
		"info", "warning", "error", "fatal"
	};

	if (severity < 0 || severity > kSeverityFatal) {
		warning("SMessage::getSeverityName(): severity %d out of range", severity);
		return "";
	}

	return kSeverityNames[severity];
}

const char *SMessage::getOriginName(int origin) {
	static const char *const kOriginNames[4] = {
		"<generic>", "compiler", "sheep launcher", "virtual machine"
	};

	if (origin < 0 || origin > kOriginMachine) {
		warning("SMessage::getOriginName(): origin %d out of range", origin);
		return "";
	}

	return kOriginNames[origin];
}

} // End of namespace Gk3
