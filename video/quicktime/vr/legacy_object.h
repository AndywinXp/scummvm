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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_OBJECT_H
#define VIDEO_QUICKTIME_VR_LEGACY_OBJECT_H

#include "common/rect.h"

#include "video/quicktime/vr/legacy_movie.h"
#include "video/quicktime/vr/legacy_player.h"

/**
 * @file
 * The object player of the first generation (QuickTime 2.12).
 *
 * An object movie of the first file format is a grid of pictures in an ordinary
 * video track: the columns turn the object around and the rows tilt it, and every
 * picture may be a short animation of frames. The player picks the time of the
 * movie that shows the view that the pan and the tilt name and tells its host to
 * go there.
 */

namespace QuickTimeVr {

/**
 * A rectangle that the pointer is tested against. Unlike Common::Rect it may be
 * inverted or empty, as the rectangles of the original were.
 */
struct LegacyZone {
	int32 left;
	int32 top;
	int32 right;
	int32 bottom;

	/** Whether a point lies inside; the right and bottom edges do not. */
	bool contains(int32 x, int32 y) const { return x >= left && x < right && y >= top && y < bottom; }
};

/**
 * The directions of the zones of the pointer are the bits 8 (above), 4 (below),
 * 2 (right) and 1 (left). Each function answers the direction of a point from a
 * zone, 0 when it is inside, and the number of rows and columns that a step in
 * that direction moves the view by and the distance of the point from the zone.
 * The outputs are left alone for a point inside the zone.
 *
 * @param h            The horizontal coordinate of the point.
 * @param v            The vertical coordinate.
 * @param rowDelta     Receives -1, 0 or 1.
 * @param columnDelta  Receives -1, 0 or 1.
 */
//@{
int16 legacyRadialDirection(int16 h, int16 v, const LegacyZone &zone, int16 &rowDelta, int16 &columnDelta, int16 &distance);
int16 legacyRectangularDirection(int16 h, int16 v, const LegacyZone &zone, int16 &rowDelta, int16 &columnDelta, int16 &distance);
int16 legacyDominantAxisDirection(int16 h, int16 v, const LegacyZone &zone, int16 &rowDelta, int16 &columnDelta, int16 &distance);
//@}

/**
 * The number of the cursor that shows how far the object is tilted.
 *
 * @param tilt  The tilt in degrees.
 */
int16 legacyTiltCursorIndex(double tilt);

/**
 * Where the view of an object is: the grid that the navigation record names, the
 * angles and the cell that they fall in.
 *
 * The angles are degrees. The pan runs along the columns, wrapping around when
 * its range is 360 degrees, and the tilt down the rows. The time of a view is
 * the frame duration times the number of frames before it.
 */
class LegacyObjectView {
public:
	int16 columns;
	int16 rows;
	int16 framesPerView;
	int16 frameDuration;
	int16 navigationMode;
	int16 animationFlags;
	double mouseMotionScale;   // Degrees of turn for a drag across the shorter side of the picture.
	double minPan;
	double maxPan;
	double minTilt;
	double maxTilt;
	double defaultPan;
	double defaultTilt;

	double panRange;
	double tiltRange;
	double panAngle;
	double tiltAngle;
	int32 currentViewOffset;     // The frame inside the view that is shown.
	int32 currentSampleTime;     // The movie time of that frame.
	int16 currentRow;
	int16 currentColumn;

	LegacyObjectView();

	/**
	 * Take the settings of the navigation record.
	 *
	 * @param record  The record; the angles are 16.16 degrees.
	 */
	void setSettings(const LegacyObjectRecord &record);

	/**
	 * The settings of a movie that has no record: a turn of half the seconds of
	 * the movie in columns, two rows and a second for each view.
	 */
	void setDefaultSettings(uint32 duration, uint32 timeScale);

	/**
	 * Work out the ranges, bring the settings that cannot work to the ones that
	 * can, and put the view at its default.
	 */
	void start();

	/**
	 * Bring the pan and the tilt inside their limits, wrapping the pan when it
	 * turns all the way round.
	 */
	void recompute();

	/**
	 * Put the view on a cell. The pan and the tilt become the angles of the cell.
	 * A column outside the grid wraps when the pan does and is cut otherwise.
	 */
	void setRowAndColumn(int16 row, int16 column);

	/** The cell that a pan and a tilt fall in. */
	void computeCell(int16 &row, int16 &column, double pan, double tilt) const;

	/** The movie time of a frame of a cell. */
	int32 sampleTime(int16 row, int16 column, int32 viewOffset) const;

	/** Put the cell and the time of the angles that the view has now. */
	void updateRowAndColumnFromTime();
};

/**
 * The object player of the first generation.
 *
 * Nothing is drawn here: the picture of an object is a frame of its movie, and
 * the player tells the host which one (showObjectFrame). A host that shows the
 * window calls update() once, as the original did when its window was shown;
 * until then the movie stays where it is.
 */
class LegacyObjectPlayer : public LegacyPlayerBase {
public:
	/**
	 * Make the player of a movie.
	 *
	 * @return the player, 0 when the movie has no video track
	 */
	static LegacyObjectPlayer *create(const PlayerOptions &options);

	MovieFormat format() const override { return kFormatObject1; }
	uint nodeCount() const override { return 1; }
	uint32 nodeIdAt(uint index) const override { return index == 0 ? kNodeId : 0; }
	uint32 nodeId() const override { return kNodeId; }
	QuickTime::OSType nodeType(uint32 id) const override { return id == kNodeId ? kNodeObject : 0; }
	int32 goToNode(uint32 id, uint32 validMask, const ViewState *view) override;

	int32 setPan(float pan) override;
	int32 setTilt(float tilt) override;
	int32 setFieldOfView(float fieldOfView) override { return kErrUnimplemented; }
	float pan() const override;
	float tilt() const override;
	float fieldOfView() const override { return 0.0f; }
	int32 showDefaultView() override;

	int32 getLimits(ViewKind kind, float &minimum, float &maximum) const override;
	int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const override { return getLimits(kind, minimum, maximum); }
	int32 nudge(int direction) override;

	int32 update(ImagingMode mode) override;
	int32 setImagingProperty(ImagingMode mode, ImagingProperty property, int32 value) override { return kErrUnimplemented; }
	bool needsDraw() const override { return false; }
	bool draw(Graphics::ManagedSurface &target) override { return false; }
	bool objectFrame(ObjectFrame &frame) const override;

	bool handleEvent(const Common::Event &event) override;
	void idle() override;
	void setActive(bool active) override { _active = active; }

private:
	/** The only node of an object movie. */
	enum {
		kNodeId = 1
	};

	explicit LegacyObjectPlayer(const PlayerOptions &options);

	void setUp(const QuickTime::MovieInfo &info);

	// The time of the movie that the player works with, in the units of the original: the 17 ms
	// tick of the animation.
	uint32 animationClock() const;

	// Where the movie is.
	void forward(int32 movieTime);
	void servicePlayback();
	void updatePlayback(bool force);
	void stepView(int rowDelta, int columnDelta);
	void nudgeView(int angle);
	bool keyNavigation(int keycode);

	// The pointer.
	LegacyZone boxZone() const;
	void mouseMove(const Common::Point &point);
	void mouseNavigation(const Common::Point &point);
	void cursorInMode(const Common::Point &point, int mode);
	void hoverCursor();
	void cursorForDirection(const Common::Point &point, int direction);
	void setViewCursor(int index);
	void dragByMode(const Common::Point &point, double scale);
	void dragRadially(const Common::Point &point, int mode, double scale, bool invert);
	void trackDirectionalDrag(const Common::Point &point, const LegacyZone &zone, int mode, double scale, bool invert);
	void trackFreeDrag(const Common::Point &point, double scale);
	void objectPlayerIdle();

	LegacyObjectView _view;
	Common::Rect _box;
	uint32 _duration;
	int32 _shownTime;
	bool _active;
	bool _mouseCaptured;
	int _phase;
	bool _buttonDown;
	Common::Point _mouse;
	Common::Point _lastMouse;
	uint32 _animationTick;
};

} // End of namespace QuickTimeVr

#endif
