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

#ifndef GK3_DEV_REPORT_MGR_H
#define GK3_DEV_REPORT_MGR_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Persist;
class ReportGraph;
class ReportIndicator;
class ReportStream;

struct SheepCall;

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

private:
	bool persistStreams(Persist *persist, const char *name, int32 kind);
	bool persistGraphs(Persist *persist, const char *name, int32 kind);

	Common::Array<ReportStream *> _streams;
	ReportIndicator *_warnings;
	ReportIndicator *_errors;
	Common::Array<ReportGraph *> _graphs;
};

} // End of namespace Gk3

#endif // GK3_DEV_REPORT_MGR_H
