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
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/indicators.h"
#include "gk3/dev/report_system.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const int32 kDeveloperStreamCount = 24;
static const int32 kProductionStreamCount = 3;

static const char *const kWarningIndicatorFont = "f_warning_indicator";
static const char *const kErrorIndicatorFont1 = "f_error_indicator1";
static const char *const kErrorIndicatorFont2 = "f_error_indicator2";

static const char *const kGraphNames[2] = {
	"FrameDelay", "PageFaultDelta"
};

static const int32 kReportBufferLength = 5000;
static const int32 kReportIndentLimit = 50;
static const int32 kReportChunkLength = 256;

ReportScope::ReportScope(const char *file, int32 line, int reportType, const ReportScope *parent) : _indent(0), _reportType(reportType), _file(file), _line(line) {
	if (parent)
		*this = *parent;

	if (Gk3Engine::hasReportMgr())
		g_engine->getApp()->getReportMgr()->beginReport(file, line, _reportType);
}

ReportScope::~ReportScope() {
	if (Gk3Engine::hasReportMgr())
		g_engine->getApp()->getReportMgr()->endReport(_reportType);
}

void ReportScope::vprint(const char *format, va_list args) {
	Gk3Engine::reportV(_file, _line, _reportType, _indent, format, args);
}

void ReportScope::print(const char *format, ...) {
	va_list args;

	va_start(args, format);
	vprint(format, args);
	va_end(args);
}

void ReportScope::writeRaw(const char *text, int32 length) {
	Gk3Engine::reportRaw(_file, _line, _reportType, _indent, text, length);
}

ReportStream::ReportStream(const char *name) : _name(name), _action(kActionLog), _output(kOutputDebugger | kOutputSharedMemory | kOutputConsole), _content(0x32F), _file(nullptr), _fileTruncate(false), _blockLevel(0), _enabled(true), _reporting(false) {
	ClassInfo::registerObject("ReportStream", this);

	if (!Gk3Engine::isDeveloperMode()) {
		_action = kActionFatal;
		_output = kOutputFile;
		_content = 0x37;
		_fileTruncate = true;
	}
}

ReportStream::ReportStream(int dynamicCtor) : _action(0), _output(0), _content(0), _file(nullptr), _fileTruncate(false), _blockLevel(0), _enabled(false), _reporting(false) {
	ClassInfo::registerObject("ReportStream", this);
}

ReportStream::~ReportStream() {
	ClassInfo::unregisterObject("ReportStream", this);

	releaseFile();
}

ClassInfo *ReportStream::initClassInfo() {
	return new ClassInfo("ReportStream", 1, 84, 500, reinterpret_cast<CreateInstanceFunction>(&ReportStream::createInstance), reinterpret_cast<PersistCallbackFunction>(&ReportStream::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ReportStream::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ReportStream", kInstanceKindHeap);
}

void ReportStream::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
		if ((_output & kOutputFile) && !(output & kOutputFile))
			releaseFile();

		_output = output;
	}
}

void ReportStream::setFilename(const char *filename) {
	if (_filename.compareToIgnoreCase(filename) != 0) {
		releaseFile();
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

		if (length > kReportBufferLength) {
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
				success = _file->file.write(current, count) == (uint32)count;
			}

			if (success) {
				g_engine->pulseBlinkyLight(0, 2);
				success = _file->file.write("\r\n", 2) == 2;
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

			if (length > 0 && _file->file.write(current, length) != (uint32)length)
				failed = true;
		}

		if (failed)
			disableFileOutput("write stream to file");
		else
			_file->file.flush();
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

ReportFile *ReportStream::acquireFile(const Common::String &path) const {
	Common::Array<ReportFile *> &files = g_engine->getReportFiles();
	ReportFile *entry = nullptr;

	for (uint32 i = 0; i < files.size(); i++) {
		if (files[i]->path.compareToIgnoreCase(path) == 0) {
			entry = files[i];
			break;
		}
	}

	if (entry) {
		if (_fileTruncate) {
			entry->file.close();

			if (!entry->file.open(Common::Path(path)))
				return nullptr;
		}

		if (!entry->file.isOpen())
			return nullptr;

		entry->users++;
		return entry;
	}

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

	entry = new ReportFile();

	if (!entry->file.open(Common::Path(path))) {
		delete entry;
		return nullptr;
	}

	if (!previous.empty())
		entry->file.write(previous.data(), previous.size());

	entry->path = path;
	entry->users = 1;
	files.push_back(entry);
	return entry;
}

void ReportStream::releaseFile() {
	if (!_file)
		return;

	Common::Array<ReportFile *> &files = g_engine->getReportFiles();

	_file->users--;

	if (_file->users <= 0) {
		for (uint32 i = 0; i < files.size(); i++) {
			if (files[i] == _file) {
				files.remove_at(i);
				break;
			}
		}

		if (_file->file.isOpen())
			_file->file.close();

		delete _file;
	}

	_file = nullptr;
}

bool ReportStream::openFile() {
	if (!_file) {
		if (_filename.empty())
			_filename = _name + ".log";

		_filename = makeAbsoluteReportPath(_filename);
		_file = acquireFile(_filename);
		if (!_file) {
			Common::String fileName = Common::Path(_filename).baseName();

			_filename = Gk3Engine::findWritableDirectory(true) + fileName;
			_file = acquireFile(_filename);
			if (!_file) {
				disableFileOutput("create or open file");
				return false;
			}
		}
	}

	return true;
}

void ReportStream::disableFileOutput(const char *operation) {
	g_engine->errorBox(Common::String::format("Unable to %s '%s' for reporting. Shutting off file reporting for category '%s'.", operation, _filename.c_str(), _name.c_str()));

	releaseFile();
	_output &= ~(uint32)kOutputFile;
}

ReportMgr::ReportMgr() : _warnings(nullptr), _errors(nullptr) {
	ClassInfo::registerObject("ReportMgr", this);

	bool developer = Gk3Engine::isDeveloperMode();
	int32 count = developer ? kDeveloperStreamCount : kProductionStreamCount;

	for (int32 i = 0; i < count; i++)
		_streams.push_back(new ReportStream(Gk3Engine::reportTypeToString(i)));

	if (!developer) {
		ReportStream *stream = _streams[1];

		stream->setAction(ReportStream::kActionError);
		stream->setOutput(stream->getOutput() | ReportStream::kOutputFile);
		stream->setContent(stream->getContent() | 0xD0);
		stream->setFilename("errors.log");
		return;
	}

	Common::String suffix = Common::String("-") + Gk3Engine::getComputerName() + ".log";
	ReportStream *stream = _streams[1];

	stream->setAction(ReportStream::kActionError);
	stream->setOutput(stream->getOutput() | ReportStream::kOutputFile);
	stream->setContent(stream->getContent() | 0xD0);
	stream->setFilename((Common::String("errors") + suffix).c_str());

	stream = _streams[0];
	stream->setAction(ReportStream::kActionFatal);
	stream->setOutput(ReportStream::kOutputFile | ReportStream::kOutputDebugger);
	stream->setContent(0xFFFF);
	stream->setFilename((Common::String("errors") + suffix).c_str());

	stream = _streams[6];
	stream->setAction(ReportStream::kActionError);
	stream->setOutput(stream->getOutput() | ReportStream::kOutputFile);
	stream->setContent(stream->getContent() | 0xD0);
	stream->setFilename((Common::String("errors") + suffix).c_str());

	stream = _streams[5];
	stream->setAction(ReportStream::kActionWarning);
	stream->setOutput(stream->getOutput() | ReportStream::kOutputFile);
	stream->setContent(stream->getContent() | 0xD0);
	stream->setFilename((Common::String("errors") + suffix).c_str());

	stream = _streams[9];
	stream->setOutput(ReportStream::kOutputDebugger);
	stream->setContent(2);

	stream = _streams[2];
	stream->setAction(ReportStream::kActionResTrack);
	stream->setOutput(ReportStream::kOutputFile);
	stream->setContent(stream->getContent() | 0x300);
	stream->setFilename((Common::String("ResTrack") + suffix).c_str());
	stream->setFileTruncate(true);
	stream->beginReport(__FILE__, __LINE__);

	stream = _streams[10];
	stream->setAction(ReportStream::kActionWarning);
	stream->setOutput(ReportStream::kOutputFile | ReportStream::kOutputDialog | ReportStream::kOutputDebugger);
	stream->setContent(stream->getContent() | 0xD0);
	stream->setFilename((Common::String("errors") + suffix).c_str());

	_streams[13]->setContent(2);
	_streams[3]->setContent(2);
	_streams[8]->setContent(2);

	stream = _streams[12];
	stream->setContent(2);
	stream->setOutput(stream->getOutput() & ~(uint32)ReportStream::kOutputConsole);

	stream = _streams[15];
	stream->setContent(2);
	stream->setOutput(stream->getOutput() & ~(uint32)ReportStream::kOutputConsole);

	_streams[4]->setContent(2);
	_streams[16]->setEnabled(false);
	_streams[17]->setAction(ReportStream::kActionWarning);
	_streams[18]->setAction(ReportStream::kActionError);
	_streams[19]->setAction(ReportStream::kActionError);
	_streams[23]->setContent(2);
}

ReportMgr::ReportMgr(int dynamicCtor) : ParentControl(dynamicCtor), _warnings(nullptr), _errors(nullptr) {
	ClassInfo::registerObject("ReportMgr", this);
}

ReportMgr::~ReportMgr() {
	ClassInfo::unregisterObject("ReportMgr", this);
}

ClassInfo *ReportMgr::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("ReportMgr", 2, 240, 200, reinterpret_cast<CreateInstanceFunction>(&ReportMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&ReportMgr::serializeFieldsCallback), nullptr, 1, parents);
}

void *ReportMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ReportMgr", kInstanceKindHeap);
}

void ReportMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ReportMgr *ReportMgr::createInstance() {
	return new ReportMgr(0);
}

void ReportMgr::serializeFieldsCallback(ReportMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ReportMgr::serializeFields(Persist *persist, int version) {
	persistStreams(persist, "mStreams", kScopeMember);

	if (Gk3Engine::isDeveloperMode()) {
		persist->persistInstanceReference("mWarnings", (void **)&_warnings, ClassInfo::findByName("ReportIndicator"));
		persist->persistInstanceReference("mErrors", (void **)&_errors, ClassInfo::findByName("ReportIndicator"));
		persistGraphs(persist, "mGraphs", kScopeMember);
	}
}

bool ReportMgr::persistStreams(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_streams.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("ReportMgr::persistStreams(): negative count %d", count);
		count = 0;
	}

	_streams.resize(count, nullptr);

	if (count > 0 && !persist->persistVectorElements(&_streams[0], &_streams[0] + count))
		result = false;

	return result;
}

bool ReportMgr::persistGraphs(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_graphs.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("ReportMgr::persistGraphs(): negative count %d", count);
		count = 0;
	}

	_graphs.resize(count, nullptr);

	if (count > 0 && !persist->persistVectorElements(&_graphs[0], &_graphs[0] + count))
		result = false;

	return result;
}

bool ReportMgr::isValidGraph(int graph) {
	return graph >= 0 && graph <= 1;
}

int ReportMgr::graphToIndex(int graph) {
	return graph;
}

bool ReportMgr::parseGraphName(const char *name, int *graph) {
	int index = Gk3Engine::searchStringTable(kGraphNames, 2, name, false);

	*graph = index == -1 ? -1 : index;
	return index != -1;
}

const char *ReportMgr::graphToString(int graph) {
	int index = graphToIndex(graph);

	if (index < 0 || index > 1) {
		warning("ReportMgr::graphToString(): graph %d out of range", graph);
		return kGraphNames[0];
	}

	return kGraphNames[index];
}

void ReportMgr::getIndicatorFonts(Font **warningFont, Font **errorFont) {
	*warningFont = g_engine->getFontMgr()->getFont(kWarningIndicatorFont);
	*errorFont = g_engine->getFontMgr()->getFont(kErrorIndicatorFont1);
}

void ReportMgr::init() {
	if (!Gk3Engine::isDeveloperMode())
		return;

	g_engine->getApp()->getInterfaceMgr()->getGlobalLayer()->addChildFirst(this, true);

	Font *warningFont;
	Font *errorFont;

	getIndicatorFonts(&warningFont, &errorFont);

	_warnings = new ReportIndicator(kWarningIndicatorFont, kWarningIndicatorFont, 0);
	_warnings->setToolTipText("Number of current warnings");
	_errors = new ReportIndicator(kErrorIndicatorFont1, kErrorIndicatorFont2, 0);
	_errors->setToolTipText("Number of current errors");
	layoutIndicators();
	_graphs.resize(kGraphCount, nullptr);
	addChildLast(_warnings, true);
	addChildLast(_errors, true);
	setRect(g_engine->getScreenRect());
	setVisible(true);
}

void ReportMgr::shutdown() {
	for (uint32 i = 0; i < _streams.size(); i++) {
		delete _streams[i];
		_streams[i] = nullptr;
	}

	if (_warnings) {
		removeChild(_warnings);
		delete _warnings;
		_warnings = nullptr;
	}

	if (_errors) {
		removeChild(_errors);
		delete _errors;
		_errors = nullptr;
	}

	for (uint32 i = 0; i < _graphs.size(); i++) {
		if (_graphs[i]) {
			removeChild(_graphs[i]);
			delete _graphs[i];
			_graphs[i] = nullptr;
		}
	}
}

void ReportMgr::incrementWarnings() {
	if (!_warnings) {
		warning("ReportMgr::incrementWarnings(): there is no warning indicator");
		return;
	}

	_warnings->_currentCount++;
	_warnings->_totalCount++;

	if (!_warnings->isVisible())
		_warnings->setVisible(true);

	_warnings->invalidate();
}

void ReportMgr::incrementErrors() {
	if (!_errors) {
		warning("ReportMgr::incrementErrors(): there is no error indicator");
		return;
	}

	_errors->_currentCount++;
	_errors->_totalCount++;

	if (!_errors->isVisible())
		_errors->setVisible(true);

	_errors->invalidate();
}

void ReportMgr::setGraphShown(int graph, bool shown) {
	if (graph < 0 || graph >= (int)_graphs.size()) {
		warning("ReportMgr::setGraphShown(): graph %d out of range", graph);
		return;
	}

	if (!shown && !_graphs[graph])
		return;

	if (!_graphs[graph]) {
		int32 top = g_engine->getScreenHeight() - 2 * (5 * graph + 20);
		Rect rect(20, top, 120, top + 25);

		if (graph == kGraphFrameDelay) {
			_graphs[graph] = new FrameDelayGraph(&rect, 250);
		} else if (graph == kGraphPageFaultDelta) {
			Gk3Engine::reportRaw(__FILE__, __LINE__, 6, 0, "Unable to create graph - PSAPI.DLL not available on this system", -1);
		}

		if (_graphs[graph])
			addChildLast(_graphs[graph], true);
	}

	if (!_graphs[graph]) {
		warning("ReportMgr::setGraphShown(): graph %d could not be created", graph);
		return;
	}

	if (_graphs[graph]->isVisible() != shown)
		_graphs[graph]->setVisible(shown);
}

ReportStream *ReportMgr::getStream(int index) const {
	if (index < 0 || index >= (int)_streams.size()) {
		warning("ReportMgr::getStream(): report type %d out of range", index);
		return nullptr;
	}

	return _streams[index];
}

int ReportMgr::beginReport(const char *file, int32 line, int reportType) {
	ReportStream *stream = getStream(reportType);

	if (!stream)
		return 0;

	return stream->beginReport(file, line);
}

void ReportMgr::endReport(int reportType) {
	ReportStream *stream = getStream(reportType);

	if (stream)
		stream->endReport();
}

void ReportMgr::reportV(const char *file, int32 line, int reportType, int indent, const char *format, va_list args) {
	ReportStream *stream = getStream(reportType);

	if (stream)
		stream->reportV(file, line, indent, format, args);
}

void ReportMgr::reportRaw(const char *file, int32 line, int reportType, int indent, const char *text, int32 length) {
	ReportStream *stream = getStream(reportType);

	if (stream)
		stream->reportRaw(file, line, indent, text, length);
}

int ReportMgr::findOrCreateStream(const char *name) {
	int type;

	Gk3Engine::parseReportType(name, &type);

	if (type == -1) {
		int32 first = Gk3Engine::isDeveloperMode() ? kDeveloperStreamCount : kProductionStreamCount;

		for (int32 i = first; i < (int32)_streams.size(); i++) {
			if (Gk3Engine::stringsEqualIgnoreCase(_streams[i]->getName().c_str(), name)) {
				type = i;
				break;
			}
		}

		if (type == -1) {
			_streams.push_back(new ReportStream(name));
			return (int)_streams.size() - 1;
		}
	}

	return type;
}

void ReportMgr::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	setRect(g_engine->getScreenRect());

	if (Gk3Engine::isDeveloperMode())
		layoutIndicators();
}

void ReportMgr::update(uint32 now) {
}

void ReportMgr::layoutIndicators() {
	Font *warningFont;
	Font *errorFont;

	if (!_warnings || !_errors) {
		warning("ReportMgr::layoutIndicators(): there are no indicators");
		return;
	}

	getIndicatorFonts(&warningFont, &errorFont);

	const Rect *screenRect = g_engine->getScreenRectCopy();

	_warnings->positionAtRight(screenRect->right - warningFont->getLineExtra() - errorFont->getLineExtra() - warningFont->getLineHeight() - errorFont->getLineHeight() - 14);
	_errors->positionAtRight(screenRect->right - errorFont->getLineExtra() - errorFont->getLineHeight() - 12);
}

int ReportMgr::callPrintFloat(SheepCall *call) {
	Gk3Engine::report("include\\Generics.inc", 3603, 22, 0, "%f", (double)call->args[0].floatValue);
	return 0;
}

int ReportMgr::callPrintFloatX(SheepCall *call) {
	Gk3Engine::reportToStream("include\\Generics.inc", 3605, call->args[0].stringValue, 0, "%f", (double)call->args[1].floatValue);
	return 0;
}

int ReportMgr::callPrintInt(SheepCall *call) {
	Gk3Engine::report("include\\Generics.inc", 3607, 22, 0, "%d", call->args[0].intValue);
	return 0;
}

int ReportMgr::callPrintIntX(SheepCall *call) {
	Gk3Engine::reportToStream("include\\Generics.inc", 3609, call->args[0].stringValue, 0, "%d", call->args[1].intValue);
	return 0;
}

int ReportMgr::callPrintIntHex(SheepCall *call) {
	Gk3Engine::report("include\\Generics.inc", 3611, 22, 0, "0x%X", call->args[0].intValue);
	return 0;
}

int ReportMgr::callPrintIntHexX(SheepCall *call) {
	Gk3Engine::reportToStream("include\\Generics.inc", 3613, call->args[0].stringValue, 0, "0x%X", call->args[1].intValue);
	return 0;
}

int ReportMgr::callPrintString(SheepCall *call) {
	Gk3Engine::reportRaw("include\\Generics.inc", 3615, 22, 0, call->args[0].stringValue, -1);
	return 0;
}

int ReportMgr::callPrintStringX(SheepCall *call) {
	Gk3Engine::reportRawToStream("include\\Generics.inc", 3617, call->args[0].stringValue, 0, call->args[1].stringValue, -1);
	return 0;
}

ReportIndicator::ReportIndicator(const char *fontName1, const char *fontName2, int top) : Control(), _nextTime(0), _currentCount(0), _totalCount(0) {
	ClassInfo::registerObject("ReportIndicator", this);

	_font1 = g_engine->getFontMgr()->getFont(fontName1);
	_font2 = g_engine->getFontMgr()->getFont(fontName2);
	_currentFont = _font1;
	positionAtRight(top);
}

ReportIndicator::ReportIndicator(int dynamicCtor) : Control(dynamicCtor), _font1(nullptr), _font2(nullptr), _currentFont(nullptr), _nextTime(0), _currentCount(0), _totalCount(0) {
	ClassInfo::registerObject("ReportIndicator", this);
}

ReportIndicator::~ReportIndicator() {
	ClassInfo::unregisterObject("ReportIndicator", this);
}

ClassInfo *ReportIndicator::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("ReportIndicator", 2, 68, 500, reinterpret_cast<CreateInstanceFunction>(&ReportIndicator::createInstance), reinterpret_cast<PersistCallbackFunction>(&ReportIndicator::serializeFieldsCallback), nullptr, 1, parents);
}

void *ReportIndicator::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ReportIndicator", kInstanceKindHeap);
}

void ReportIndicator::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ReportIndicator *ReportIndicator::createInstance() {
	return new ReportIndicator(0);
}

void ReportIndicator::serializeFieldsCallback(ReportIndicator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ReportIndicator::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;

	Gk3Engine::persistFont(persist, "mFont1", &_font1);
	Gk3Engine::persistFont(persist, "mFont2", &_font2);
	Gk3Engine::persistFont(persist, "mCurrentFont", &_currentFont);
	Persist::persistValue(persist, "mNextTime", &_nextTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mCurrentCount", &_currentCount, &defaultZero);
	Persist::persistValue(persist, "mTotalCount", &_totalCount, &defaultZero);
}

void ReportIndicator::positionAtRight(int top) {
	Rect rect;

	rect.top = top;
	rect.bottom = top + _font1->getLineHeight() + _font1->getLineExtra();
	rect.right = g_engine->getScreenWidth() - 12;
	rect.left = rect.right - 4 * (_font1->getMaxGlyphWidth() + _font1->getCharExtra());
	setRect(&rect);
}

void ReportIndicator::update(uint32 now) {
	if (_font1 != _font2 && now > _nextTime) {
		bool wasFirstFont = _currentFont == _font1;

		_nextTime = now + 1000;
		_currentFont = wasFirstFont ? _font2 : _font1;
		invalidate();
	}
}

int ReportIndicator::onLeftClick(const Point *point, int buttons) {
	if (buttons & 0x10)
		_currentCount = 0;

	if (_visible)
		hide();

	return 1;
}

int ReportIndicator::onDragBegin(const Point *point, const Point *delta, int buttons) {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();
	if (!interfaceMgr->_mouseCaptured) {
		interfaceMgr->setMouseCapture(this);
		return 1;
	}

	return 0;
}

int ReportIndicator::onDrag(const Point *point, const Point *delta, int buttons) {
	Rect rect = _rect;

	rect.offset(delta);

	if (!(buttons & 0x10)) {
		const Rect *screenRect = g_engine->getScreenRect();

		if (rect.left < 0) {
			int32 shift = -rect.left;

			rect.left += shift;
			rect.right += shift;
		} else if (rect.right > screenRect->right) {
			int32 shift = screenRect->right - rect.right;

			rect.left += shift;
			rect.right += shift;
		}

		if (rect.top < 0) {
			int32 shift = -rect.top;

			rect.top += shift;
			rect.bottom += shift;
		} else if (rect.bottom > screenRect->bottom) {
			int32 shift = screenRect->bottom - rect.bottom;

			rect.top += shift;
			rect.bottom += shift;
		}
	}

	Point position(rect.left, rect.top);

	moveTo(&position);
	return 1;
}

int ReportIndicator::onDragEnd(const Point *point, int buttons) {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();
	if (interfaceMgr->_mouseCaptured == this) {
		interfaceMgr->releaseMouseCapture();
		return 1;
	}

	return 0;
}

void ReportIndicator::draw(int surface, const RectList *clip) {
	if (!_visible || !_currentCount)
		return;

	RectList clipped;
	if (clip->clip(&_rect, &clipped)) {
		Common::String text = Common::String::format("%d", _currentCount);

		for (uint32 i = 0; i < clipped.getCount(); i++) {
			Rect clipRect = clipped.getRect(i);
			Point position(_rect.right, _rect.top);

			_currentFont->drawText(surface, &position, 4, 8, text.c_str(), -1, &clipRect, nullptr);
		}
	}
}

ReportGraph::ReportGraph(const Rect *rect, uint32 backgroundColor, uint32 foregroundColor, uint32 peakColor) : SpriteControl(rect), _moveResizeUtil(0xFFFF, 0xFFFF) {
	ClassInfo::registerObject("ReportGraph", this);

	_moveResizeUtil.setControl(this);
	_moveResizeUtil.setConstrainRect(g_engine->getScreenRect());
	_background = backgroundColor;
	_foreground = foregroundColor;
	_peak = peakColor;
	_scale = 1.0f;
	_backInvalid = true;
	resizeBackBuffer(rect);
}

ReportGraph::ReportGraph(int dynamicCtor) : SpriteControl(dynamicCtor), _moveResizeUtil(dynamicCtor), _backInvalid(false), _background(0), _foreground(0), _peak(0), _scale(0.0f) {
	ClassInfo::registerObject("ReportGraph", this);
}

ReportGraph::~ReportGraph() {
	ClassInfo::unregisterObject("ReportGraph", this);

	_backBuffer.release();
}

ClassInfo *ReportGraph::initClassInfo() {
	static const char *const parents[] = {"SpriteControl"};

	return new ClassInfo("ReportGraph", 2, 248, 500, reinterpret_cast<CreateInstanceFunction>(&ReportGraph::createInstance), reinterpret_cast<PersistCallbackFunction>(&ReportGraph::serializeFieldsCallback), nullptr, 1, parents);
}

void *ReportGraph::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ReportGraph", kInstanceKindHeap);
}

void ReportGraph::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ReportGraph *ReportGraph::createInstance() {
	return new ReportGraph(0);
}

void ReportGraph::serializeFieldsCallback(ReportGraph *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ReportGraph::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;

	persist->comment("member: type=%s, owner type=%s", "MoveResizeUtil", "ReportGraph");
	_backBuffer.persist(persist, "mBackBuffer");
	Persist::persistBool(persist, "mBackInvalid", &_backInvalid, &defaultFalse);
	Persist::persistHexValue(persist, "mBackground", &_background, &defaultZeroUnsigned);
	Persist::persistHexValue(persist, "mForeground", &_foreground, &defaultZeroUnsigned);
	Persist::persistHexValue(persist, "mPeak", &_peak, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mScale", &_scale, &defaultZeroFloat);
	persist->persistIntDeque("mHistory", &_history, kScopeMember);

	if (!persist->isSaving()) {
		_backInvalid = true;
		invalidate();
	}
}

void ReportGraph::onDisable(int value) {
	_isActive = false;
	_moveResizeUtil.onCaptureLost(value);
}

int ReportGraph::onLeftDown(const Point *point) {
	return _moveResizeUtil.startResize(point) != 0;
}

int ReportGraph::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return _moveResizeUtil.startMove(point, delta, buttons) != 0;
}

int ReportGraph::onDrag(const Point *point, const Point *delta, int buttons) {
	return _moveResizeUtil.updateDrag(point, delta, buttons) != 0;
}

int ReportGraph::onDragEnd(const Point *point, int buttons) {
	return _moveResizeUtil.onMouseUp(point, buttons) != 0;
}

void ReportGraph::setRect(const Rect *rect) {
	Rect constrained;

	_moveResizeUtil.getConstrainedRect(&constrained, rect);
	Control::setRect(&constrained);
}

CursorSpec *ReportGraph::getCursorAt(const Point *point) {
	return _moveResizeUtil.getCursorAt(point);
}

void ReportGraph::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	resizeBackBuffer(newRect);
}

void ReportGraph::clearHistory() {
	for (uint32 i = 0; i < _history.size(); i++)
		_history[i] = -1;

	_backInvalid = true;
	invalidate();
}

void ReportGraph::addSample(int32 value) {
	_history.insert_at(0, value);
	_history.pop_back();
	_backInvalid = true;
	invalidate();
}

void ReportGraph::setScale(float scale) {
	if (ABS((double)_scale - (double)scale) >= 0.0000009999999974752427) {
		_scale = scale;
		_backInvalid = true;
		invalidate();
	}
}

void ReportGraph::draw(int surface, const RectList *clip) {
	if (_visible) {
		if (_backInvalid) {
			renderBackBuffer();
			_backInvalid = false;
		}

		SpriteControl::draw(surface, clip);
		_moveResizeUtil.drawStats(surface, clip);
	}
}

void ReportGraph::resizeBackBuffer(const Rect *rect) {
	int32 width = rect->right - rect->left;
	Point position(_rect.left, _rect.top);

	_backBuffer.create("ReportGraph", width, rect->bottom - rect->top, 0);
	setSprite(&position, _backBuffer.getHandle());

	while (_history.size() > (uint32)width)
		_history.pop_back();

	while (_history.size() < (uint32)width)
		_history.push_back(-1);

	_backInvalid = true;
	invalidate();
}

void ReportGraph::renderBackBuffer() {
	int handle = _backBuffer.getHandle();

	g_engine->fillSpriteRectFactor(handle, _background, nullptr, 1.0f);

	GSprite *sprite = g_engine->getSpriteObject(handle);

	sprite->touch();

	int32 pitch = (uint32)sprite->getSurface()->getPitch() >> 1;

	sprite->touch();

	int32 width = sprite->getSurface()->getWidth();
	int32 height = sprite->getSurface()->getHeight();
	uint16 *column = (uint16 *)sprite->lockBits();
	uint16 peakPixel = (uint16)Gk3Engine::packRgbPixel(_peak & 0xFF, (_peak >> 8) & 0xFF, (_peak >> 16) & 0xFF);
	uint16 foregroundPixel = (uint16)Gk3Engine::packRgbPixel(_foreground & 0xFF, (_foreground >> 8) & 0xFF, (_foreground >> 16) & 0xFF);
	int32 x = 0;

	for (int32 index = _history.size(); index > 0; index--) {
		int32 sample = _history[index - 1];

		if (x >= width) {
			warning("ReportGraph::renderBackBuffer(): the history is wider than the graph");
			break;
		}

		if (sample != -1) {
			int64 top = (int64)((double)sample * _scale);
			if ((int32)top >= height - 1) {
				*column = peakPixel;
				top = height - 2;
			}

			if ((int32)top >= 0) {
				uint16 *pixel = &column[pitch * (height - (int32)top - 1)];
				int32 count = (int32)top + 1;

				do {
					*pixel = foregroundPixel;
					pixel += pitch;
					count--;
				} while (count);
			}
		}

		column++;
		x++;
	}

	sprite->unlockBits();
}

} // End of namespace Gk3
