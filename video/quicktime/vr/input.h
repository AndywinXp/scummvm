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

#ifndef VIDEO_QUICKTIME_VR_INPUT_H
#define VIDEO_QUICKTIME_VR_INPUT_H

#include "common/rect.h"

#include "video/quicktime/vr/cursors.h"
#include "video/quicktime/vr/player.h"
#include "video/quicktime/vr/view.h"
#include "video/quicktime/vr/world.h"

/**
 * @file
 * What the pointer and the keys do to a view: the drag of a panorama, the zoom
 * and the nudge of both kinds of node, and the ways an object is turned by the
 * pointer. The classes work on a NodeView and on what the player lends them
 * through ControlHost, so that they can be tried without a movie.
 */

namespace QuickTimeVr {

/**
 * The bits of ControlHost::keyFlags(): the keys that zoom while they are held.
 */
enum KeyFlags {
	kKeyZoomIn = 1,   // Shift.
	kKeyZoomOut = 2   // Control.
};

/**
 * What the input code asks of the player that owns it.
 *
 * Points are in the coordinates of the picture of the movie.
 */
class ControlHost {
public:
	virtual ~ControlHost() {}

	virtual NodeView &view() = 0;
	virtual QuickTime::Version version() const = 0;

	/** The time in sixtieths of a second. */
	virtual uint32 ticks() const = 0;

	/** The time in microseconds. */
	virtual uint64 microseconds() const = 0;

	/** The zoom keys that are held, as KeyFlags. */
	virtual uint32 keyFlags() const = 0;

	/**
	 * Whether the key that turns an object into a translation is held (Alt).
	 */
	virtual bool translateKeyHeld() const = 0;

	/** Where the picture lies in the picture of the movie. */
	virtual Common::Rect viewRect() const = 0;

	/** How much of the pan a picture covers, in radians. */
	virtual float horizontalFieldOfView() = 0;

	/** The node as it was loaded. */
	virtual const NodeData &node() const = 0;

	/**
	 * Draw the picture again with the settings of an imaging mode: a view that is
	 * being moved is drawn with the settings for motion, a view at rest with
	 * the ones for rest.
	 */
	virtual void updateView(ImagingMode mode) = 0;

	virtual void setDrawMode(ImagingMode mode) = 0;

	/** The hot spot under a point, 0 for none. */
	virtual uint32 hotSpotAt(const Common::Point &point) = 0;

	/**
	 * The pointer is over a place that may hold a hot spot: the host is told and
	 * the cursor of the hot spot is shown.
	 *
	 * @return whether the hot spot answers
	 */
	virtual bool hotSpotOver(uint32 id) = 0;

	/** The pointer is pressed on a hot spot; false when it does not answer. */
	virtual bool hotSpotPressed(uint32 id) = 0;

	/**
	 * The pointer is released on the hot spot that it was pressed on: the hot spot
	 * does what it is for.
	 *
	 * @return whether the hot spot answers
	 */
	virtual bool hotSpotReleased(uint32 id) = 0;

	virtual void showCursor(const CursorRef &cursor) = 0;

	/** The cell of the grid of an object that an angle falls in. */
	virtual void objectCell(float pan, float tilt, int &row, int &column) = 0;

	/** The angles of the centre of a cell of the grid of an object. */
	virtual void objectAngles(int row, int column, float &pan, float &tilt) = 0;

	/** Set the view state of an object: 1 to the number of states. */
	virtual void setObjectViewState(uint16 state) {}

	/**
	 * The picture of an object that turns by itself stops, as it does when the
	 * user presses it.
	 */
	virtual void stopViewAnimation() {}
};

/**
 * The time that a step of a drag stands for. The time between two steps is
 * smoothed, so that one slow frame does not jolt the view.
 */
class DragClock {
public:
	DragClock() : _average(0), _last(0) {}

	/** The next step is the first of a run: it has no time of its own. */
	void restart() { _last = 0; }

	/**
	 * Take a step.
	 *
	 * @param now  The time in microseconds.
	 * @return the time of the step in microseconds, at most half a second
	 */
	uint32 step(uint64 now);

private:
	uint32 _average;
	uint64 _last;
};

/**
 * The settings that the user can change for the pointer and the keys of a
 * panorama.
 */
struct PanoramaTuning {
	int16 hysteresis;       // Pixels that the pointer must move before the view does.
	uint32 clickTimeout;    // Ticks within which a press on a hot spot is a click.
	float panTiltSpeed;     // The factor of the speed of the drag.
	float zoomSpeed;        // The factor by which a second of zoom changes the focal length.
	float keyStepScale;     // The part of the field of view that a key moves the view by.

	PanoramaTuning() : hysteresis(2), clickTimeout(30), panTiltSpeed(3.0f), zoomSpeed(2.0f), keyStepScale(0.125f) {}
};

/**
 * The settings that the user can change for the pointer and the keys of an
 * object.
 */
struct ObjectTuning {
	int hysteresis;           // Pixels of movement after which a press on a hot spot is no click.
	int zoomSpeed;            // 1 to 10: the percent that a zoom step changes the field of view is a hundredth of 100 over this.
	bool translateOnMouseDown;
	int nudgeMode;            // 0 turn the object, 1 move its picture, 2 either, by the Alt key.
	float mouseMotionScale;   // Radians of turn for a drag across the picture.

	ObjectTuning() : hysteresis(5), zoomSpeed(5), translateOnMouseDown(false), nudgeMode(2), mouseMotionScale(0.0f) {}
};

/**
 * The pointer and the keys of a cylindrical or cubic panorama.
 *
 * A press starts a click. A click on a hot spot is a click when the pointer does
 * not move and is released soon; any other press, or a hot spot that is held, is
 * a drag: the view is turned at a rate that grows with the distance of the
 * pointer from where it was pressed, so the picture keeps turning while the
 * pointer is held away. With a zoom key held, the click zooms.
 */
class PanoramaPointer {
public:
	PanoramaPointer(ControlHost &host, const PanoramaTuning &tuning);

	/**
	 * A press.
	 *
	 * @param when   The time in ticks.
	 * @return whether the press is in the picture
	 */
	bool begin(const Common::Point &point, uint32 when);

	/** The pointer is held at a place: one step of the drag or the zoom. */
	void step(const Common::Point &point, uint32 when);

	void end();

	bool pressed() const { return _phase != kIdle; }

	/**
	 * Move the view by a step of the keys in a direction.
	 *
	 * @param direction  Counter-clockwise from the right in degrees; 0, 45, 90 and so on.
	 *                   Another value moves nothing.
	 * @return whether the view moved
	 */
	bool nudge(int direction);

	/**
	 * What the player does between two events: a zoom key that is held keeps
	 * zooming, and a picture that was zoomed is drawn again at rest.
	 */
	void idle();

	void leave();

	/** Whether the view is being zoomed: a hot spot is not looked for then. */
	bool zooming() const { return (_motion & (kMotionZoomingIn | kMotionZoomingOut)) != 0; }

	/**
	 * The focal length in pixels that goes with a field of view in a picture of
	 * a height.
	 */
	static double focalLength(float fieldOfView, int height);

	/** The field of view of a focal length: the inverse of focalLength(). */
	static double fieldOfViewOf(float focalLength, int height);

private:
	enum Phase {
		kIdle = 0,
		kHotSpotDown = 1,
		kDragPending = 2,
		kZoomPending = 3,
		kDragging = 4,
		kZooming = 5
	};

	enum Motion {
		kMotionDrag = 0x1,
		kMotionZoomingIn = 0x2,
		kMotionZoomingOut = 0x4,
		kMotionZoomLimit = 0x8
	};

	void scroll(int deltaH, int deltaV, float speed, uint32 frameTime);
	void applyZoom(float factor, uint32 frameTime);
	bool zoomWithKeys();
	int dampen(int delta) const;

	ControlHost &_host;
	const PanoramaTuning &_tuning;
	DragClock _clock;
	bool _clockStarted;
	Phase _phase;
	Common::Point _start;
	uint32 _startTime;
	uint32 _hotSpotId;
	uint32 _clickKeys;
	bool _boxKnown;
	Common::Rect _box;
	float _focalLength;
	float _pan;
	float _tilt;
	uint32 _motion;
	bool _redrawPending;
};

/**
 * The pointer and the keys of an object.
 *
 * The object turns by what the author chose for it: dragged like something held
 * in the hand, steered from the edges of the picture, steered like a joystick
 * or set by where the pointer is. The Alt key moves the picture instead, and
 * Shift and Control zoom it.
 */
class ObjectPointer {
public:
	/**
	 * @param host    The player; it must outlive the pointer.
	 * @param tuning  The settings that the user can change; they must outlive the pointer.
	 */
	ObjectPointer(ControlHost &host, ObjectTuning &tuning);

	/** Work out what depends on the size of the picture again. */
	void refresh();

	void enter(const Common::Point &point);

	void within(const Common::Point &point);

	void leave(const Common::Point &point);

	/**
	 * A press.
	 *
	 * @return whether the press is in the picture of the object
	 */
	bool down(const Common::Point &point, uint32 when);

	void stillDown(const Common::Point &point);

	void up(const Common::Point &point);

	/**
	 * Move the view by cells of the grid of views, or the picture by pixels.
	 *
	 * @param angle     The direction in radians, counter-clockwise from the right.
	 * @param distance  How many cells.
	 * @param mode      0 turns, 1 moves the picture, 2 either by the Alt key.
	 * @return kErrNone, or kErrConstrained when the view could not move
	 */
	int32 nudge(float angle, float distance, int mode);

	/**
	 * What the player does between two events: a zoom key that is held zooms.
	 */
	void idle();

	/**
	 * Whether the pointer is over the picture or a hot spot answered: the cursor
	 * is then the pointer's, and the ordinary arrow otherwise.
	 */
	bool handledOver() const { return _overPicture || _hotSpotHandled; }

	/**
	 * What the keys that are held make the pointer do: 1 zoom in, 2 zoom out, 3
	 * both, 0 none.
	 */
	int modifierMode() const;

	/** The ratio by which the picture is scaled for a field of view. */
	double zoomRatio(float fieldOfView) const;

private:
	enum Region {
		kRegionInside = 0,
		kRegionLeft = 1,
		kRegionRight = 2,
		kRegionBottom = 4,
		kRegionTop = 8
	};

	/**
	 * How the picture outside the middle is cut into the sectors that steer.
	 */
	enum Classifier {
		kClassifyDominantAxis = 1,
		kClassifyCorners = 2,
		kClassifyRadial = 3
	};

	void pointerEvent(int event);
	void moveOver(const Common::Point &point);
	void buttonStep(const Common::Point &point, int event);
	bool stepZoom();
	void showCursor(int kind, int index);
	int classify(const Common::Point &point);
	int classify(const Common::Point &point, int &rowDirection, int &columnDirection, int &distance);
	int classifyRadial(const Common::Point &point, int &rowDirection, int &columnDirection, int &distance) const;
	int classifyCorners(const Common::Point &point, int &rowDirection, int &columnDirection, int &distance) const;
	int classifyDominantAxis(const Common::Point &point, int &rowDirection, int &columnDirection, int &distance) const;
	void updateRegionCursor(int region);
	float constrained(ViewKind kind, float value);
	void joystickDown();
	void joystickStillDown();
	void grabberStillDown();
	void absoluteStillDown();
	void setAnglesIfChanged(float pan, float tilt);
	void releaseHotSpotPress();
	void trackHotSpotPress(const Common::Point &point);
	bool scrollViewCenter(float deltaH, float deltaV);
	int32 nudgeStep(int deltaRow, int deltaColumn, int mode);
	bool fieldOfViewBelowLargest() const;
	static double toRadians(double degrees, bool folded);
	bool swapped() const;
	bool reversedH() const;
	bool reversedV() const;
	bool wrapsPan() const;
	bool wrapsTilt() const;
	bool canZoom() const;
	bool canTranslate() const;
	int interfaceType() const;

	ControlHost &_host;
	ObjectTuning &_tuning;
	Common::Point _position;
	Common::Point _lastPosition;
	Common::Point _downPosition;
	Common::Rect _viewport;
	Common::Rect _exclude;
	int _regionMode;
	int _lastRegion;
	uint32 _lastMoveTime;
	float _radiansPerPixel;
	bool _insideExclude;
	bool _scrolling;
	bool _overPicture;
	bool _hotSpotHandled;
	bool _pressed;
	uint32 _hotSpotUnder;
	uint32 _mouseDownHotSpot;
	uint32 _trackedHotSpot;
	uint32 _tracking;
	uint32 _mouseDownTime;
	uint32 _lastZoomStep;
};

} // End of namespace QuickTimeVr

#endif
