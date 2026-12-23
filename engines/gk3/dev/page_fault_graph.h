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

#ifndef GK3_DEV_PAGE_FAULT_GRAPH_H
#define GK3_DEV_PAGE_FAULT_GRAPH_H

#include "common/scummsys.h"

#include "gk3/dev/report_graph.h"

namespace Gk3 {

class ClassInfo;
class Persist;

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

private:
	int32 _maxDelta;
	uint32 _lastPageFaultCount;
};

} // End of namespace Gk3

#endif // GK3_DEV_PAGE_FAULT_GRAPH_H
