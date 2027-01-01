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

#include "video/quicktime/vr/object.h"

namespace QuickTimeVr {

ObjectFrame::ObjectFrame() : movieTime(0), start(0), duration(0) {
	QuickTime::matrixIdentity(matrix);
}

ObjectView::ObjectView(QuickTime::Version version, const NodeData &node, QuickTime::TimeValue trackStart)
	: _version(version), _sample(node.object), _trackStart(trackStart), _viewState(node.object.defaultViewState) {
	resetToDefaults();
}

void ObjectView::resetToDefaults() {
	_state.pan = _sample.defaultPan;
	_state.tilt = _sample.defaultTilt;
	_state.fieldOfView = _sample.defaultFieldOfView;
	_state.centerX = _sample.defaultCenterX;
	_state.centerY = _sample.defaultCenterY;
	_viewState = _sample.defaultViewState;
}

QuickTime::TimeValue ObjectView::frameStartTime(int row, int column) const {
	// The views follow each other in the image track, a row after the other.
	return _trackStart + (QuickTime::TimeValue)(_sample.columns * (uint32)row + (uint32)column) * (QuickTime::TimeValue)_sample.viewDuration;
}

void ObjectView::anglesToIndex(float pan, float tilt, int &row, int &column) const {
	// The mapping of the angles to the grid is the work of the object package.
	row = 0;
	column = 0;
}

void ObjectView::indexToAngles(int row, int column, float &pan, float &tilt) const {
	pan = _sample.minPan;
	tilt = _sample.maxTilt;
}

void ObjectView::frame(const Common::Rect &trackBox, ObjectFrame &frame) const {
	int row = 0;
	int column = 0;
	anglesToIndex(_state.pan, _state.tilt, row, column);
	frame = ObjectFrame();
	frame.start = frameStartTime(row, column);
	frame.movieTime = frame.start;
	frame.duration = (QuickTime::TimeValue)_sample.viewDuration;
	frame.clip = trackBox;
}

} // End of namespace QuickTimeVr
