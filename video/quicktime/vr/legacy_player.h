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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_PLAYER_H
#define VIDEO_QUICKTIME_VR_LEGACY_PLAYER_H

#include "common/ptr.h"

#include "video/quicktime/vr/cursors.h"
#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/player.h"

/**
 * @file
 * What the three players of the first generation have in common: the host,
 * the options, the units of the angles, the cursor and the answers to the
 * calls that these players do not have.
 */

namespace QuickTimeVr {

/** The radians of an angle of the file, a number of degrees in 16.16. */
inline double legacyFixedToRadians(int32 value) {
	return (double)value * 1.52587890625e-05 * 0.017453292222222222;
}

/**
 * The angle of the file, in 16.16 degrees, of a number of radians. The number
 * of units in a radian has seven digits, as in the original.
 */
inline int32 legacyRadiansToFixed(double radians) {
	return ftol32(radians * 3754936.27022167);
}

/**
 * The part of the player of the first generation that does not depend on what
 * it shows. A call that the original has no equivalent of answers
 * kErrUnimplemented, as the interface asks.
 */
class LegacyPlayerBase : public Player {
public:
	/**
	 * @param options       The options of the player.
	 * @param cursorModule  The module of the original that holds the cursors of the player.
	 */
	LegacyPlayerBase(const PlayerOptions &options, const char *cursorModule);

	void setAngularUnits(AngularUnits units) override { _units = units; }
	AngularUnits angularUnits() const override { return _units; }

	const NodeData *node() const override { return &_nodeData; }

	int32 setViewCenter(float x, float y) override { return kErrUnimplemented; }
	void getViewCenter(float &x, float &y) const override;

	int32 getLimits(ViewKind kind, float &minimum, float &maximum) const override { return kErrUnimplemented; }
	int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const override { return kErrUnimplemented; }
	int32 setConstraints(ViewKind kind, float minimum, float maximum) override { return kErrUnimplemented; }
	int32 wrapAndConstrain(ViewKind kind, float value, float &result) const override { return kErrUnimplemented; }
	uint32 constraintStatus() const override { return 0; }

	bool pointToAngles(const Common::Point &point, float &pan, float &tilt) const override { return false; }
	bool anglesToPoint(float pan, float tilt, Common::Point &point) const override { return false; }

	uint32 hotSpotAt(const Common::Point &point) override { return 0; }
	QuickTime::OSType hotSpotType(uint32 id) const override { return 0; }
	int32 visibleHotSpots(Common::Array<uint32> &ids) override { return kErrUnimplemented; }
	int32 hotSpotRegion(uint32 id, QuickTime::Region &region) override { return kErrUnimplemented; }
	int32 enableHotSpot(uint32 kind, uint32 value, bool enable) override { return kErrUnimplemented; }
	int32 triggerHotSpot(uint32 id) override { return kErrBadHotSpot; }

	bool objectFrame(ObjectFrame &frame) const override { return false; }

	void setKeysEnabled(bool enabled) override { _keysEnabled = enabled; }
	CursorRef cursor() const override { return _cursor; }
	const Graphics::Cursor *cursorImage(const CursorRef &cursor) override;
	void pointerLeft() override { setArrowCursor(); }

	int32 setInteractionProperty(uint32 property, double value) override { return kErrBadProperty; }
	int32 getInteractionProperty(uint32 property, double &value) const override { return kErrBadProperty; }

protected:
	/** The angle of the host as 16.16 degrees, and the other way round. */
	int32 fixedAngle(float angle) const;
	float hostAngle(int32 fixed) const;

	/** The time in milliseconds. */
	uint32 milliseconds() const;

	/** Whether a modifier key is held, as the host reports them. */
	bool shiftHeld() const;
	bool controlHeld() const;

	/**
	 * Say that an arrow of the cursor must be shown with a resource of the
	 * original.
	 */
	void setCursor(int32 resourceId);

	void restoreCursor(const CursorRef &cursor);

	/**
	 * The cursor that is not one of the original's: the ordinary arrow, or
	 * none.
	 */
	void setArrowCursor();
	void setNoCursor();

	PlayerOptions _options;
	PlayerHost *_host;
	AngularUnits _units;
	bool _keysEnabled;
	CursorRef _cursor;
	Common::ScopedPtr<CursorSet> _cursorSet;
	NodeData _nodeData;
};

} // End of namespace QuickTimeVr

#endif
