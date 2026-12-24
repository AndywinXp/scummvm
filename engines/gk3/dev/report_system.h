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

#ifndef GK3_DEV_REPORT_SYSTEM_H
#define GK3_DEV_REPORT_SYSTEM_H

#include "common/array.h"
#include "common/file.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Persist;
class ReportIndicator;

struct SheepCall;

class ReportScope {
public:
	ReportScope(const char *file, int32 line, int reportType, const ReportScope *parent);
	~ReportScope();

	void vprint(const char *format, va_list args);
	void print(const char *format, ...) GCC_PRINTF(2, 3);
	void writeRaw(const char *text, int32 length);

	void indent() { _indent++; }
	void unindent() { _indent--; }

private:
	int32 _indent;
	int _reportType;
	const char *_file;
	int32 _line;
};

struct ReportFile {
	Common::String path;
	Common::DumpFile file;
	int users;

	ReportFile() : users(0) {}
};

class ReportStream {
public:
	enum {
		kActionLog = 0,
		kActionWarning = 1,
		kActionError = 2,
		kActionFatal = 3,
		kActionResTrack = 4,
		kActionPrompt = 5
	};

	enum {
		kOutputFile = 1,
		kOutputDialog = 2,
		kOutputDebugger = 4,
		kOutputSharedMemory = 8,
		kOutputConsole = 0x10
	};

	enum {
		kContentBegin = 1,
		kContentContent = 2,
		kContentEnd = 4,
		kContentCategory = 8,
		kContentDate = 0x10,
		kContentTime = 0x20,
		kContentUser = 0x40,
		kContentMachine = 0x80,
		kContentTimeblock = 0x100,
		kContentLocation = 0x200,
		kContentDebugInfo = 0x400
	};

	explicit ReportStream(const char *name);
	explicit ReportStream(int dynamicCtor);
	virtual ~ReportStream();

	static bool isValidAction(int action);

	void setOutput(uint32 output);
	void setFilename(const char *filename);
	int beginReport(const char *file, int32 line);
	void endReport();
	void reportV(const char *file, int32 line, int indent, const char *format, va_list args);
	void reportRaw(const char *file, int32 line, int indent, const char *text, int32 length);
	void write(const char *text, int32 length);
	void writeChunk(const char *text, int32 length);
	bool openFile();
	void disableFileOutput(const char *operation);

	const Common::String &getName() const { return _name; }
	int getAction() const { return _action; }
	void setAction(int action) { _action = action; }
	uint32 getOutput() const { return _output; }
	uint32 getContent() const { return _content; }
	void setContent(uint32 content) { _content = content; }
	const Common::String &getFilename() const { return _filename; }
	bool getFileTruncate() const { return _fileTruncate; }
	void setFileTruncate(bool truncate) { _fileTruncate = truncate; }
	bool isEnabled() const { return _enabled; }
	void setEnabled(bool enabled) { _enabled = enabled; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ReportStream *object, Persist *persist, int version);
	static ReportStream *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	ReportFile *acquireFile(const Common::String &path) const;
	void releaseFile();
	static Common::String makeAbsoluteReportPath(const Common::String &path);

	Common::String _name;
	int _action;
	uint32 _output;
	uint32 _content;
	Common::String _filename;
	ReportFile *_file;
	bool _fileTruncate;
	Common::String _buffer;
	int _blockLevel;
	bool _enabled;
	bool _reporting;
};

class ReportGraph : public SpriteControl {
public:
	ReportGraph(const Rect *rect, uint32 backgroundColor, uint32 foregroundColor, uint32 peakColor);
	explicit ReportGraph(int dynamicCtor);
	~ReportGraph() override;

	void onDisable(int value) override;
	int onLeftDown(const Point *point) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void setRect(const Rect *rect) override;
	CursorSpec *getCursorAt(const Point *point) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void clearHistory();
	void addSample(int32 value);
	void setScale(float scale);
	void resizeBackBuffer(const Rect *rect);
	void renderBackBuffer();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ReportGraph *object, Persist *persist, int version);
	static ReportGraph *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	MoveResizeUtil _moveResizeUtil;
	GAutoSprite _backBuffer;
	bool _backInvalid;
	uint32 _background;
	uint32 _foreground;
	uint32 _peak;
	float _scale;
	Common::Array<int32> _history;
};

class FrameDelayGraph : public ReportGraph {
public:
	FrameDelayGraph(const Rect *rect, int32 maxDelayMs);
	explicit FrameDelayGraph(int dynamicCtor);
	~FrameDelayGraph() override;

	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void setMaxDelay(int32 maxDelayMs);
	void sampleFrameTime();
	void updateScale();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(FrameDelayGraph *object, Persist *persist, int version);
	static FrameDelayGraph *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	static int64 nowMicros();

	int32 _maxDelayMs;
	bool _clockRunning;
	int64 _clockStartMicros;
};

class PageFaultGraph : public ReportGraph {
public:
	PageFaultGraph(const Rect *rect, int32 maxFaults);
	explicit PageFaultGraph(int dynamicCtor);
	~PageFaultGraph() override;

	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void setMaxFaults(int32 maxFaults);
	void samplePageFaults();
	void updateScale();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PageFaultGraph *object, Persist *persist, int version);
	static PageFaultGraph *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int32 _maxDelta;
	uint32 _lastPageFaultCount;
};

class ReportMgr : public ParentControl {
public:
	enum {
		kGraphCount = 2,
		kGraphFrameDelay = 0,
		kGraphPageFaultDelta = 1
	};

	ReportMgr();
	explicit ReportMgr(int dynamicCtor);
	~ReportMgr() override;

	void init();
	void shutdown();
	void incrementWarnings();
	void incrementErrors();
	void setGraphShown(int graph, bool shown);
	int beginReport(const char *file, int32 line, int reportType);
	void endReport(int reportType);
	void reportV(const char *file, int32 line, int reportType, int indent, const char *format, va_list args);
	void reportRaw(const char *file, int32 line, int reportType, int indent, const char *text, int32 length);
	int findOrCreateStream(const char *name);
	void layoutIndicators();

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void update(uint32 now) override;

	ReportStream *getStream(int index) const;
	int32 getStreamCount() const { return (int32)_streams.size(); }

	static void getIndicatorFonts(Font **warningFont, Font **errorFont);
	static bool isValidGraph(int graph);
	static bool parseGraphName(const char *name, int *graph);
	static int graphToIndex(int graph);
	static const char *graphToString(int graph);

	static int callPrintFloat(SheepCall *call);
	static int callPrintFloatX(SheepCall *call);
	static int callPrintInt(SheepCall *call);
	static int callPrintIntX(SheepCall *call);
	static int callPrintIntHex(SheepCall *call);
	static int callPrintIntHexX(SheepCall *call);
	static int callPrintString(SheepCall *call);
	static int callPrintStringX(SheepCall *call);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ReportMgr *object, Persist *persist, int version);
	static ReportMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool persistStreams(Persist *persist, const char *name, int32 kind);
	bool persistGraphs(Persist *persist, const char *name, int32 kind);

	Common::Array<ReportStream *> _streams;
	ReportIndicator *_warnings;
	ReportIndicator *_errors;
	Common::Array<ReportGraph *> _graphs;
};

} // End of namespace Gk3

#endif // GK3_DEV_REPORT_SYSTEM_H
