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

#include "gk3/gk3.h"
#include "gk3/dev/page_fault_graph.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

PageFaultGraph::PageFaultGraph(const Rect *rect, int32 maxFaults) : ReportGraph(rect, 0x1E1E1E, 0xF0, 0xFF), _maxDelta(0), _lastPageFaultCount(0) {
	setMaxFaults(maxFaults);
}

PageFaultGraph::PageFaultGraph(int dynamicCtor) : ReportGraph(dynamicCtor), _maxDelta(0), _lastPageFaultCount(0) {
}

PageFaultGraph::~PageFaultGraph() {
}

PageFaultGraph *PageFaultGraph::createInstance() {
	return new PageFaultGraph(0);
}

void PageFaultGraph::serializeFieldsCallback(PageFaultGraph *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PageFaultGraph::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mMaxDelta", &_maxDelta, &defaultZero);
}

void PageFaultGraph::draw(int surface, const RectList *clip) {
	if (_visible)
		samplePageFaults();

	ReportGraph::draw(surface, clip);
}

void PageFaultGraph::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	resizeBackBuffer(newRect);
	updateScale();
}

void PageFaultGraph::setMaxFaults(int32 maxFaults) {
	if (_maxDelta != maxFaults) {
		_maxDelta = maxFaults;
		updateScale();
		setToolTipText(Common::String::format("Scale: %d faults", _maxDelta).c_str());
	}
}

void PageFaultGraph::samplePageFaults() {
	// The process page fault counter (PSAPI) is not available through ScummVM.
}

void PageFaultGraph::updateScale() {
	if (!_maxDelta) {
		warning("PageFaultGraph::updateScale(): the maximum delta is zero");
		return;
	}

	float scale = (float)(1.0 / (double)_maxDelta * (double)(_rect.bottom - _rect.top));

	setScale(scale);
}

} // End of namespace Gk3
