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

#include "common/str.h"
#include "common/textconsole.h"

#include "gui/message.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const int32 kReportFormatLength = 5999;

static const char *const kReportTypeNames[26] = {
	"Unknown", "Fatal", "SeriousError", "ResTrack", "Generic", "GEngine", "Warning", "Error", "Dump", "Status",
	"Debugger", "MessageBox", "Actions", "BarnFileMgr", "Console", "GameLogic", "PathFileMgr", "SheepCompilerInfo",
	"SheepCompilerWarning", "SheepCompilerError", "SheepCompilerFatal", "SheepMachine", "SheepEngine", "SheepScript",
	"SheepSysCalls", "Unknown"
};

int Gk3Engine::reportTypeToIndex(int value) {
	return value + 1;
}

const char *Gk3Engine::reportTypeToString(int value) {
	int index = reportTypeToIndex(value);
	int last = isDeveloperMode() ? 25 : 4;

	if (index < 0 || index > last) {
		warning("Gk3Engine::reportTypeToString(): report type %d out of range", value);
		return kReportTypeNames[0];
	}

	if (last == 4 && index == 4)
		return kReportTypeNames[0];

	return kReportTypeNames[index];
}

bool Gk3Engine::parseReportType(const char *text, int *value) {
	int32 count = isDeveloperMode() ? 24 : 3;
	int index = searchStringTable(&kReportTypeNames[1], count, text, false);

	*value = index;
	return index != -1;
}

void Gk3Engine::reportV(const char *file, int32 line, int reportType, int indent, const char *format, va_list args) {
	if (!isDeveloperMode())
		return;

	if (hasReportMgr() && g_engine->_startupComplete) {
		g_engine->getApp()->getReportMgr()->reportV(file, line, reportType, indent, format, args);
	} else if (reportType == 0) {
		Common::String text = Common::String::vformat(format, args);

		error("%s", text.c_str());
	}
}

void Gk3Engine::reportRaw(const char *file, int32 line, int reportType, int indent, const char *text, int32 length) {
	if (!isDeveloperMode())
		return;

	if (hasReportMgr() && g_engine->_startupComplete) {
		g_engine->getApp()->getReportMgr()->reportRaw(file, line, reportType, indent, text, length);
	} else if (reportType == 0) {
		int32 count = length == -1 ? (int32)strlen(text) : length;

		if (count > kReportFormatLength) {
			warning("Gk3Engine::reportRaw(): fatal report text of %d bytes is truncated", count);
			count = kReportFormatLength;
		}

		error("%s", Common::String(text, count).c_str());
	}
}

void Gk3Engine::report(const char *file, int32 line, int reportType, int indent, const char *format, ...) {
	va_list args;

	va_start(args, format);
	reportV(file, line, reportType, indent, format, args);
	va_end(args);
}

void Gk3Engine::reportRawToStream(const char *file, int32 line, const char *streamName, int indent, const char *text, int32 length) {
	if (!isDeveloperMode())
		return;

	int stream = 3;

	if (hasReportMgr() && g_engine->_startupComplete)
		stream = g_engine->getApp()->getReportMgr()->findOrCreateStream(streamName);

	reportRaw(file, line, stream, indent, text, length);
}

void Gk3Engine::reportToStream(const char *file, int32 line, const char *streamName, int indent, const char *format, ...) {
	va_list args;

	if (!isDeveloperMode())
		return;

	int stream = 3;

	if (hasReportMgr() && g_engine->_startupComplete)
		stream = g_engine->getApp()->getReportMgr()->findOrCreateStream(streamName);

	va_start(args, format);
	reportV(file, line, stream, indent, format, args);
	va_end(args);
}

void Gk3Engine::reportError(const char *format, va_list args) {
	va_list copy;

	scumm_va_copy(copy, args);

	Common::String text = Common::String::vformat(format, copy);

	va_end(copy);
	warning("%s", text.c_str());

	if (_startupComplete && hasReportMgr())
		reportV(__FILE__, __LINE__, 6, 0, format, args);
}

void Gk3Engine::reportErrorf(const char *format, ...) {
	va_list args;

	va_start(args, format);
	reportError(format, args);
	va_end(args);
}

void Gk3Engine::logMessage(const char *format, ...) {
	va_list args;

	if (_startupComplete && hasReportMgr()) {
		va_start(args, format);
		reportV(__FILE__, __LINE__, 4, 0, format, args);
		va_end(args);
	}
}

int Gk3Engine::showMessageBox(const char *text, const char *caption, uint32 type) {
	if (type & 4) {
		GUI::MessageDialog dialog(Common::String(text), "Yes", "No");

		return dialog.runModal() == GUI::kMessageOK ? 6 : 7;
	}

	GUI::MessageDialog dialog((Common::String(text)));

	dialog.runModal();
	return 1;
}

} // End of namespace Gk3
