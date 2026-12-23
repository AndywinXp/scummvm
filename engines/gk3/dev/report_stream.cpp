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

#include "common/array.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/dev/report_stream.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int32 kReportBufferLength = 5000;
static const int32 kReportIndentLimit = 50;
static const int32 kReportChunkLength = 256;

ReportStream::ReportStream(const char *name) : _name(name), _action(kActionLog), _output(kOutputDebugger | kOutputSharedMemory | kOutputConsole), _content(0x32F), _fileTruncate(false), _blockLevel(0), _enabled(true), _reporting(false) {
	if (!Gk3Engine::isDeveloperMode()) {
		_action = kActionFatal;
		_output = kOutputFile;
		_content = 0x37;
		_fileTruncate = true;
	}
}

ReportStream::ReportStream(int dynamicCtor) : _action(0), _output(0), _content(0), _fileTruncate(false), _blockLevel(0), _enabled(false), _reporting(false) {
}

ReportStream::~ReportStream() {
	if (_file.isOpen())
		_file.close();
}

ReportStream *ReportStream::createInstance() {
	return new ReportStream(0);
}

void ReportStream::serializeFieldsCallback(ReportStream *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ReportStream::serializeFields(Persist *persist, int version) {
	const int defaultAction = 0;
	const uint32 defaultOutput = 0;
	const uint32 defaultContent = 0;
	const bool defaultFalse = false;
	const int32 defaultZero = 0;

	Persist::persistString(persist, "mName", &_name);
	persist->persistReportAction("mAction", &_action, &defaultAction);
	persist->persistReportOutput("mOutput", &_output, &defaultOutput);
	persist->persistReportContent("mContent", &_content, &defaultContent);
	Persist::persistString(persist, "mFilename", &_filename);
	Persist::persistBool(persist, "mFileTruncate", &_fileTruncate, &defaultFalse);
	Persist::persistString(persist, "mBuffer", &_buffer);
	Persist::persistValue(persist, "mBlockLevel", &_blockLevel, &defaultZero);
	Persist::persistBool(persist, "mEnabled", &_enabled, &defaultFalse);
	Persist::persistBool(persist, "mReporting", &_reporting, &defaultFalse);
}

bool ReportStream::isValidAction(int action) {
	return action >= 0 && action <= 5;
}

void ReportStream::setOutput(uint32 output) {
	if (_output != output) {
		if ((_output & kOutputFile) && !(output & kOutputFile) && _file.isOpen())
			_file.close();

		_output = output;
	}
}

void ReportStream::setFilename(const char *filename) {
	if (_filename.compareToIgnoreCase(filename) != 0) {
		if (_file.isOpen())
			_file.close();

		_filename = filename;
	}
}

int ReportStream::beginReport(const char *file, int32 line) {
	int result = _blockLevel;

	_reporting = false;
	_blockLevel = result + 1;

	if (!result && _enabled && (_content & kContentBegin)) {
		Common::String text = "-----";
		bool separator = false;

		if (_content & kContentCategory) {
			separator = true;
			text += Common::String::format(" '%s' ", _name.c_str());
		}

		if (_content & kContentMachine) {
			if (separator)
				text += '*';
			else
				separator = true;

			text += Common::String::format(" \\\\%s ", Gk3Engine::getComputerName());
		}

		if (_content & kContentUser) {
			if (separator)
				text += '*';
			else
				separator = true;

			text += Common::String::format(" [%s] ", Gk3Engine::getUserName());
		}

		if ((_content & kContentTimeblock) && Gk3Engine::hasStageMgr()) {
			if (separator)
				text += '*';
			else
				separator = true;

			text += Common::String::format(" TB: '%s' ", Gk3Engine::timeblockToCode(g_engine->getApp()->getStageMgr()->getCurrentTime()));
		}

		if ((_content & kContentLocation) && Gk3Engine::hasStageMgr()) {
			if (separator)
				text += '*';
			else
				separator = true;

			text += Common::String::format(" Loc: '%s' ", Gk3Engine::locationToCode(g_engine->getApp()->getStageMgr()->getCurrentLocation()));
		}

		const TimeDate &startTime = g_engine->getStartTime();

		if (_content & kContentDate) {
			if (separator)
				text += '*';
			else
				separator = true;

			text += Common::String::format(" %02d/%02d/%4d ", startTime.tm_mon + 1, startTime.tm_mday, startTime.tm_year + 1900);
		}

		if (_content & kContentTime) {
			if (separator)
				text += '*';
			else
				separator = true;

			text += Common::String::format(" %02d:%02d:%02d ", startTime.tm_hour, startTime.tm_min, startTime.tm_sec);
		}

		if ((_content & kContentDebugInfo) && file && *file) {
			if (separator)
				text += '*';
			else
				separator = true;

			text += Common::String::format(" %s:%d ", file, line);
		}

		text += separator ? "-----\n" : "--------------------\n";
		write(text.c_str(), -1);
	}

	return result;
}

void ReportStream::endReport() {
	bool last = _blockLevel-- == 1;

	_reporting = false;

	if (!Gk3Engine::isDeveloperMode())
		return;

	if (last && _enabled) {
		if (_content & kContentEnd)
			write("\n", 1);

		if ((_output & kOutputDialog) && !_buffer.empty()) {
			g_engine->showMessageBox(_buffer.c_str(), nullptr, 0);
			_buffer.clear();
		}

		switch (_action) {
		case kActionWarning:
			g_engine->getApp()->getReportMgr()->incrementWarnings();
			break;

		case kActionError:
			g_engine->getApp()->getReportMgr()->incrementErrors();
			break;

		case kActionFatal:
			if (!g_engine->isInFatalError())
				error("Cannot continue after previous error (category '%s') [see error log for more information]. Aborting...", _name.c_str());

			break;

		default:
			if (_action == kActionPrompt && g_engine->showMessageBox("An error has occurred and we recommend that you quit and reload the game. Ignore this advice and keep playing anyway?", "Continue Playing?", 20) != 6)
				error("Smart move");

			break;
		}
	}
}

void ReportStream::reportV(const char *file, int32 line, int indent, const char *format, va_list args) {
	if (_enabled && (_content & kContentContent)) {
		Common::String text = Common::String::vformat(format, args);
		int32 length = (int32)text.size();

		if (length >= kReportBufferLength) {
			g_system->logMessage(LogMessageType::kDebug, "Warning: report truncated due to length via _vsnprintf > buffer size. Consider using ReportRaw() instead.\n");
			length = kReportBufferLength;
		}

		reportRaw(file, line, indent, text.c_str(), length);
	}
}

void ReportStream::reportRaw(const char *file, int32 line, int indent, const char *text, int32 length) {
	if (_enabled && _output) {
		bool inBlock = _blockLevel != 0;

		if (!inBlock)
			beginReport(file, line);

		if (_content & kContentContent) {
			int32 remaining = length;

			if (length == -1)
				remaining = (int32)strlen(text);

			if (indent <= 0) {
				write(text, remaining);
			} else {
				char padding[kReportIndentLimit + 1];

				if (indent > kReportIndentLimit) {
					warning("ReportStream::reportRaw(): indent %d is larger than %d", indent, kReportIndentLimit);
					indent = kReportIndentLimit;
				}

				memset(padding, ' ', indent);
				padding[indent] = 0;

				if (!_reporting) {
					_reporting = true;
					write(padding, indent);
				}

				const char *newline = remaining > 0 ? (const char *)memchr(text, '\n', remaining) : nullptr;

				while (newline) {
					const char *next = newline + 1;

					remaining -= (int32)(next - text);
					write(text, (int32)(next - text));
					text = next;

					if (*next && remaining)
						write(padding, -1);
					else
						_reporting = false;

					newline = remaining > 0 ? (const char *)memchr(text, '\n', remaining) : nullptr;
				}

				write(text, remaining);
			}
		}

		if (!inBlock)
			endReport();
	}
}

void ReportStream::write(const char *text, int32 length) {
	if (_output == 0)
		return;

	if (!*text)
		return;

	if (length == 0)
		return;

	int32 count = length;

	if (length == -1)
		count = (int32)strlen(text);

	char buffer[kReportChunkLength + 1];

	buffer[kReportChunkLength] = 0;

	if (count > kReportChunkLength) {
		uint32 chunks = (uint32)(count - 1) >> 8;

		count -= kReportChunkLength * (int32)chunks;

		do {
			memcpy(buffer, text, kReportChunkLength);
			writeChunk(buffer, kReportChunkLength);
			text += kReportChunkLength;
			chunks--;
		} while (chunks);
	}

	if (count > 0) {
		memcpy(buffer, text, count);
		buffer[count] = 0;
		writeChunk(buffer, count);
	}
}

void ReportStream::writeChunk(const char *text, int32 length) {
	if (!Gk3Engine::isDeveloperMode())
		return;

	if ((_output & kOutputFile) && openFile()) {
		const char *current = text;
		bool success = true;
		bool failed = false;
		const char *newline = length > 0 ? (const char *)memchr(current, '\n', length) : nullptr;

		while (newline) {
			int32 count = (int32)(newline - current);

			if (count > 0) {
				g_engine->pulseBlinkyLight(0, count);
				success = _file.write(current, count) == (uint32)count;
			}

			if (success) {
				g_engine->pulseBlinkyLight(0, 2);
				success = _file.write("\r\n", 2) == 2;
			}

			current = newline + 1;
			length += -1 - count;

			if (!success) {
				failed = true;
				break;
			}

			newline = length > 0 ? (const char *)memchr(current, '\n', length) : nullptr;
		}

		if (!failed) {
			g_engine->pulseBlinkyLight(0, length);

			if (length > 0 && _file.write(current, length) != (uint32)length)
				failed = true;
		}

		if (failed)
			disableFileOutput("write stream to file");
	}

	if (_output & kOutputDialog)
		_buffer += Common::String(text, (uint32)length);

	if (_output & kOutputDebugger)
		g_system->logMessage(LogMessageType::kDebug, text);

	if (_output & kOutputConsole) {
		DebugMgr *debugMgr = g_engine->getApp()->getDebugMgr();

		if (debugMgr)
			debugMgr->printToConsole(text);
		else
			warning("ReportStream::writeChunk(): there is no debug manager");
	}
}

Common::String ReportStream::makeAbsoluteReportPath(const Common::String &path) {
	Common::String result = path;

	for (uint32 i = 0; i < result.size(); i++) {
		if (result[i] == '\\')
			result.setChar('/', i);
	}

	if (result.contains(':') || (!result.empty() && result[0] == '/'))
		return result;

	return Gk3Engine::findWritableDirectory(true) + result;
}

bool ReportStream::openFileAt(const Common::String &path) {
	Common::Array<byte> previous;
	Common::FSNode node = Common::FSNode(Common::Path(path));

	if (!_fileTruncate && node.exists()) {
		Common::SeekableReadStream *stream = node.createReadStream();

		if (stream) {
			previous.resize((uint32)stream->size());

			if (!previous.empty())
				stream->read(previous.data(), previous.size());

			delete stream;
		}
	}

	if (!_file.open(Common::Path(path)))
		return false;

	if (!previous.empty())
		_file.write(previous.data(), previous.size());

	return true;
}

bool ReportStream::openFile() {
	if (!_file.isOpen()) {
		if (_filename.empty())
			_filename = _name + ".log";

		_filename = makeAbsoluteReportPath(_filename);

		if (!openFileAt(_filename)) {
			Common::String fileName = Common::Path(_filename).baseName();

			_filename = Gk3Engine::findWritableDirectory(true) + fileName;

			if (!openFileAt(_filename)) {
				disableFileOutput("create or open file");
				return false;
			}
		}
	}

	return true;
}

void ReportStream::disableFileOutput(const char *operation) {
	g_engine->errorBox(Common::String::format("Unable to %s '%s' for reporting. Shutting off file reporting for category '%s'.", operation, _filename.c_str(), _name.c_str()));

	if (_file.isOpen())
		_file.close();

	_output &= ~(uint32)kOutputFile;
}

} // End of namespace Gk3
