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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_NAVIGATION_H
#define VIDEO_QUICKTIME_VR_LEGACY_NAVIGATION_H

#include "common/rect.h"

#include "video/quicktime/vr/legacy_player.h"

/**
 * @file
 * The navigation controller of the releases before the object player.
 *
 * A movie that carries a 'NAVG' item in its user data and no name of a player is
 * a grid of views in an ordinary video track: a row after the other, of
 * columns views each, or a row from left to right and the next one from right
 * to left. The controller divides the picture into a grid of three by three
 * zones; a press in a zone moves the view one step that way, and the view
 * keeps moving while the pointer is held.
 */

namespace QuickTimeVr {

class LegacyNavigationPlayer : public LegacyPlayerBase {
public:
	/**
	 * Make the controller of a movie.
	 *
	 * @return the player, 0 when the movie has no video track, no 'NAVG' item,
	 *         or one without a grid
	 */
	static LegacyNavigationPlayer *create(const PlayerOptions &options);

	MovieFormat format() const override { return kFormatObject1; }
	uint nodeCount() const override { return 1; }
	uint32 nodeIdAt(uint index) const override { return index == 0 ? kNodeId : 0; }
	uint32 nodeId() const override { return kNodeId; }
	QuickTime::OSType nodeType(uint32 id) const override { return id == kNodeId ? kNodeObject : 0; }
	int32 goToNode(uint32 id, uint32 validMask, const ViewState *view) override;

	int32 setPan(float pan) override { return kErrUnimplemented; }
	int32 setTilt(float tilt) override { return kErrUnimplemented; }
	int32 setFieldOfView(float fieldOfView) override { return kErrUnimplemented; }
	float pan() const override { return 0.0f; }
	float tilt() const override { return 0.0f; }
	float fieldOfView() const override { return 0.0f; }
	int32 showDefaultView() override;
	int32 nudge(int direction) override;

	int32 update(ImagingMode mode) override;
	int32 setImagingProperty(ImagingMode mode, ImagingProperty property, int32 value) override { return kErrUnimplemented; }
	bool needsDraw() const override { return false; }
	bool draw(Graphics::ManagedSurface &target) override { return false; }
	bool objectFrame(ObjectFrame &frame) const override;

	bool handleEvent(const Common::Event &event) override;
	void idle() override;
	void setActive(bool active) override { _active = active; }

	/**
	 * The view that the controller is at: the column and the row of the grid.
	 */
	int currentColumn() const { return _currentColumn; }
	int currentRow() const { return _currentRow; }

private:
	/** The only node of a movie of this kind. */
	enum {
		kNodeId = 1
	};

	/**
	 * The directions of a step, as the zones number them from the one at the
	 * top.
	 */
	enum Direction {
		kNone = 0,
		kNorth = 1,
		kNorthEast = 2,
		kEast = 3,
		kSouthEast = 4,
		kSouth = 5,
		kSouthWest = 6,
		kWest = 7,
		kNorthWest = 8,
		kMiddle = 9
	};

	struct Zone {
		int32 left;
		int32 top;
		int32 right;
		int32 bottom;
	};

	explicit LegacyNavigationPlayer(const PlayerOptions &options);

	bool setUp();
	int32 word(int32 value) const;
	int32 coordinate(int value) const;
	int32 scaledDistance(int32 distance, int32 span) const;
	int32 repeatDelay(int direction) const;
	void buildZones();
	int hitTestZone(int32 x, int32 y) const;
	void moveOneView(int direction);
	void showCurrentView();
	void setDirectionCursor(int zone);

	QuickTime::Version _version;
	Common::Rect _box;
	uint32 _duration;
	int32 _shownTime;
	bool _active;
	bool _tracking;
	uint32 _nextRepeat;
	Common::Point _mouse;
	CursorRef _savedCursor;

	int16 _columns;
	int16 _rowLimit;        // The number of rows less one: the rows run from 0 to one less than this.
	bool _serpentine;
	int16 _frameDuration;
	int32 _currentColumn;
	int32 _currentRow;
	Zone _zones[9];
	int32 _zoneWidth;
	int32 _zoneHeight;
};

} // End of namespace QuickTimeVr

#endif
