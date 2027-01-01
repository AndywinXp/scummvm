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

#ifndef VIDEO_QUICKTIME_VR_VIEW_H
#define VIDEO_QUICKTIME_VR_VIEW_H

#include "common/array.h"
#include "common/rect.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/common/region.h"
#include "video/quicktime/vr/types.h"

namespace QuickTimeVr {

/**
 * What the player asks of the view of a node: where it looks, how far it may
 * look, what is under a point, and how to draw it. The view of a panorama, of
 * a cube and of an object implement it; the player and the controller work
 * with this class alone.
 *
 * Every angle is in radians. A setter keeps the value inside the limits of the
 * view and answers kErrConstrained when it had to change it; the value that
 * is read back afterwards is the one that was kept. A call that a kind of
 * view does not have answers kErrUnimplemented (or false, or an empty result)
 * as the original does: a cube has no conversion between points and angles.
 */
class NodeView {
public:
	virtual ~NodeView() {}

	/**
	 * The type of the node that the view shows: kNodePanorama or kNodeObject.
	 */
	virtual QuickTime::OSType type() const = 0;

	/**
	 * Set the size of the picture. The limits are worked out again for it.
	 *
	 * @param width   In pixels.
	 * @param height  In pixels.
	 */
	virtual void setViewSize(int width, int height) {}

	/** Go back to the view that the node starts in. */
	virtual void resetToDefaults() {}

	/** @name Where the view looks */
	//@{
	virtual int32 setPan(float pan) { return kErrUnimplemented; }
	virtual int32 setTilt(float tilt) { return kErrUnimplemented; }
	virtual int32 setFieldOfView(float fieldOfView) { return kErrUnimplemented; }

	/** Set the centre of the part of the image that an object shows. */
	virtual int32 setViewCenter(float x, float y) { return kErrUnimplemented; }

	virtual ViewState viewState() const { return ViewState(); }
	//@}

	/**
	 * The limits of the node: what the file allows.
	 *
	 * @param minimum  Receives the lowest value.
	 * @param maximum  Receives the highest.
	 * @return kErrNone, or kErrUnimplemented for a kind that the view has no
	 *         limits for
	 */
	virtual int32 getLimits(ViewKind kind, float &minimum, float &maximum) const { return kErrUnimplemented; }

	/**
	 * The constraints of the view: the range it keeps inside now, which is
	 * inside the limits and moves with the field of view and the size.
	 */
	virtual int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const { return kErrUnimplemented; }

	/** Narrow the constraints; the range is cut to the limits. */
	virtual int32 setConstraints(ViewKind kind, float minimum, float maximum) { return kErrUnimplemented; }

	/**
	 * Bring a value into the constraints, wrapping it where the node wraps,
	 * without touching the view.
	 *
	 * @return kErrNone, or kErrConstrained when the value had to change
	 */
	virtual int32 wrapAndConstrain(ViewKind kind, float value, float &result) const { return kErrUnimplemented; }

	/** Which limits the view is at, as ConstraintBits. */
	virtual uint32 constraintStatus() const { return 0; }

	/** @name Points and angles */
	//@{
	/**
	 * The pan and the tilt of the ray through a point of the picture.
	 *
	 * @param point  In the coordinates of the picture, from its top left corner.
	 * @return false when the view cannot tell
	 */
	virtual bool pointToAngles(const Common::Point &point, float &pan, float &tilt) const { return false; }

	/**
	 * The point of the picture where a direction shows, false when it does not.
	 */
	virtual bool anglesToPoint(float pan, float tilt, Common::Point &point) const { return false; }
	//@}

	/** @name Hot spots */
	//@{
	/**
	 * The hot spot under a point.
	 *
	 * @param point  In the coordinates of the picture.
	 * @return the id, 0 for none
	 */
	virtual uint32 hotSpotAt(const Common::Point &point) { return 0; }

	/**
	 * The ids of the hot spots that show in the picture now, in ascending
	 * order.
	 */
	virtual void visibleHotSpots(Common::Array<uint32> &ids) {}

	/**
	 * The pixels of a hot spot in the picture.
	 *
	 * @return false when the id is not visible
	 */
	virtual bool hotSpotRegion(uint32 id, QuickTime::Region &region) { return false; }
	//@}

	/**
	 * Set a property of an imaging mode for the node.
	 *
	 * @param mode      kImagingStatic, kImagingMotion or both.
	 */
	virtual void setImaging(ImagingMode mode, ImagingProperty property, uint32 value) {}

	/**
	 * Whether the view draws its own picture. An object does not: its picture is
	 * a frame of a video track that the movie draws; the player tells the movie
	 * which frame and through which matrix.
	 */
	virtual bool drawsItself() const { return true; }

	/**
	 * The pixel format that the view makes its picture in when it is not the one of the
	 * display; 0 when the picture is made in the format of the target.
	 */
	virtual const Graphics::PixelFormat *pictureFormat() const { return nullptr; }

	/**
	 * Whether the picture is out of date: the view or the size changed since
	 * the last draw.
	 */
	virtual bool needsDraw() const { return false; }

	/**
	 * Draw the view.
	 *
	 * @param area    The rectangle of the surface that the picture fills.
	 * @param mode    kImagingStatic or kImagingMotion.
	 * @return false when nothing could be drawn
	 */
	virtual bool draw(Graphics::ManagedSurface &target, const Common::Rect &area, ImagingMode mode) { return false; }
};

} // End of namespace QuickTimeVr

#endif
