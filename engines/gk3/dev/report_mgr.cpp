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

#include "gk3/gk3.h"
#include "gk3/dev/frame_delay_graph.h"
#include "gk3/dev/report_graph.h"
#include "gk3/dev/report_indicator.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/dev/report_stream.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sheep/sheep_call.h"

namespace Gk3 {

static const int32 kDeveloperStreamCount = 24;
static const int32 kProductionStreamCount = 3;

static const char *const kWarningIndicatorFont = "f_warning_indicator";
static const char *const kErrorIndicatorFont1 = "f_error_indicator1";
static const char *const kErrorIndicatorFont2 = "f_error_indicator2";

static const char *const kGraphNames[2] = {
	"FrameDelay", "PageFaultDelta"
};

ReportMgr::ReportMgr() : _warnings(nullptr), _errors(nullptr) {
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
}

ReportMgr::~ReportMgr() {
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

} // End of namespace Gk3
