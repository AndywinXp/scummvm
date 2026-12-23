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

#ifndef GK3_DEV_FRAME_DELAY_GRAPH_H
#define GK3_DEV_FRAME_DELAY_GRAPH_H

#include "common/scummsys.h"

#include "gk3/dev/report_graph.h"

namespace Gk3 {

class ClassInfo;
class Persist;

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

private:
	static int64 nowMicros();

	int32 _maxDelayMs;
	bool _clockRunning;
	int64 _clockStartMicros;
};

} // End of namespace Gk3

#endif // GK3_DEV_FRAME_DELAY_GRAPH_H
