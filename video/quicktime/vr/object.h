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

#ifndef VIDEO_QUICKTIME_VR_OBJECT_H
#define VIDEO_QUICKTIME_VR_OBJECT_H

#include "common/rect.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/vr/view.h"
#include "video/quicktime/vr/world.h"

namespace QuickTimeVr {

/**
 * Where the movie has to be to show the view of an object: the time of the
 * frame of the image track and the matrix that zooms and moves the track.
 */
struct ObjectFrame {
	QuickTime::TimeValue movieTime; // The movie time to show.
	QuickTime::TimeValue start;     // The first time of the view: the frames of one view play between start and start + duration.
	QuickTime::TimeValue duration;
	QuickTime::Matrix matrix;       // The matrix of the image track.
	Common::Rect clip;              // The part of the box of the track that the picture covers.

	ObjectFrame();
};

/**
 * The view of an object: a grid of pictures that the pan and the tilt choose
 * from, and a zoom that scales and moves the chosen one.
 *
 * Nothing is warped. The angles are rounded to a cell of the grid, the frame of
 * that cell is a time in the movie, and the zoom is a matrix of the image track.
 * The view draws nothing itself (drawsItself() is false): the player gives the
 * movie the ObjectFrame and the movie draws it, which is also what decides the
 * pixels of a zoomed view.
 */
class ObjectView : public NodeView {
public:
	/**
	 * @param node        The node as the world loaded it.
	 * @param trackStart  The movie time at which the image track of the node
	 *                    starts: the first view is a view duration from it.
	 */
	ObjectView(QuickTime::Version version, const NodeData &node, QuickTime::TimeValue trackStart);

	QuickTime::Version version() const { return _version; }

	QuickTime::OSType type() const override { return kNodeObject; }
	bool drawsItself() const override { return false; }
	void resetToDefaults() override;
	ViewState viewState() const override { return _state; }

	/**
	 * The cell of the grid that the pan and the tilt fall in.
	 *
	 * @param pan   In radians.
	 * @param tilt  In radians.
	 * @param row   Receives the row, 0 at the highest tilt.
	 */
	void anglesToIndex(float pan, float tilt, int &row, int &column) const;

	/**
	 * The angles of the centre of a cell, with the bias that the original adds.
	 */
	void indexToAngles(int row, int column, float &pan, float &tilt) const;

	/** The movie time at which the frames of a cell start. */
	QuickTime::TimeValue frameStartTime(int row, int column) const;

	/**
	 * The frame that shows the view now.
	 *
	 * @param trackBox  The box of the image track in the picture.
	 * @param frame     Receives the time, the range and the matrix.
	 */
	void frame(const Common::Rect &trackBox, ObjectFrame &frame) const;

private:
	QuickTime::Version _version;
	ObjectSample _sample;
	QuickTime::TimeValue _trackStart;
	ViewState _state;
	uint16 _viewState;
};

} // End of namespace QuickTimeVr

#endif
