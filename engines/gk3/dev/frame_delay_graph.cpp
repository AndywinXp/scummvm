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
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/frame_delay_graph.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

FrameDelayGraph::FrameDelayGraph(const Rect *rect, int32 maxDelayMs) : ReportGraph(rect, 0x1E1E1E, 0xF000, 0xFF), _maxDelayMs(0), _clockRunning(true), _clockStartMicros(nowMicros()) {
	setMaxDelay(maxDelayMs);
}

FrameDelayGraph::FrameDelayGraph(int dynamicCtor) : ReportGraph(dynamicCtor), _maxDelayMs(0), _clockRunning(true), _clockStartMicros(nowMicros()) {
}

FrameDelayGraph::~FrameDelayGraph() {
}

FrameDelayGraph *FrameDelayGraph::createInstance() {
	return new FrameDelayGraph(0);
}

void FrameDelayGraph::serializeFieldsCallback(FrameDelayGraph *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FrameDelayGraph::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mMaxDelayMs", &_maxDelayMs, &defaultZero);
}

int64 FrameDelayGraph::nowMicros() {
	return (int64)g_system->getMillis() * 1000;
}

void FrameDelayGraph::draw(int surface, const RectList *clip) {
	if (_visible)
		sampleFrameTime();

	ReportGraph::draw(surface, clip);
}

void FrameDelayGraph::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	resizeBackBuffer(newRect);
	updateScale();
}

void FrameDelayGraph::setMaxDelay(int32 maxDelayMs) {
	if (_maxDelayMs != maxDelayMs) {
		_maxDelayMs = maxDelayMs;
		updateScale();
		setToolTipText(Common::String::format("Scale: %d ms", _maxDelayMs).c_str());
	}
}

void FrameDelayGraph::sampleFrameTime() {
	if (_clockRunning) {
		int64 elapsed = nowMicros() - _clockStartMicros;

		_clockRunning = false;
		addSample((int32)(elapsed / 1000));
	}

	_clockStartMicros = nowMicros();
	_clockRunning = true;
}

void FrameDelayGraph::updateScale() {
	if (!_maxDelayMs) {
		warning("FrameDelayGraph::updateScale(): the maximum delay is zero");
		return;
	}

	float scale = (float)(1.0 / (double)_maxDelayMs * (double)(_rect.bottom - _rect.top));

	setScale(scale);
}

} // End of namespace Gk3
