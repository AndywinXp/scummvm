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

#ifndef VIDEO_QUICKTIME_VR_TYPES_H
#define VIDEO_QUICKTIME_VR_TYPES_H

#include "common/endian.h"
#include "common/scummsys.h"

#include "video/quicktime/types.h"

/**
 * @file
 * The names that a host and every part of the QuickTime VR code share: node
 * and hot spot types, the kinds of limit, the status bits and the answers of
 * the calls. The values are those of the original, because callers compare
 * against them.
 */

namespace QuickTimeVr {

/** @name The type of a node, as the call that asks for it answers. */
//@{
static const QuickTime::OSType kNodePanorama = MKTAG('p', 'a', 'n', 'o');
static const QuickTime::OSType kNodeObject = MKTAG('o', 'b', 'j', 'e');
//@}

/** @name The types of hot spot. */
//@{
static const QuickTime::OSType kHotSpotLink = MKTAG('l', 'i', 'n', 'k');       // Goes to another node.
static const QuickTime::OSType kHotSpotUrl = MKTAG('u', 'r', 'l', ' ');        // Names an address for the host.
static const QuickTime::OSType kHotSpotUndefined = MKTAG('u', 'n', 'd', 'f');  // Does nothing by itself.
static const QuickTime::OSType kHotSpotNavigation = MKTAG('n', 'a', 'v', 'g'); // Of the first file format: left to the host.
//@}

/**
 * @name Node ids with a meaning of their own
 *
 * A call that goes to a node takes an id; these three are not ids of nodes.
 */
//@{
static const uint32 kNodeIdCurrent = 0;           // The node that is shown now.
static const uint32 kNodeIdBack = 0x80000000u;    // The node before the current one, with the view that was left.
static const uint32 kNodeIdDefault = 0x80000001u; // The node that the movie starts in.
//@}

/** The quantities that a view has limits for, as the calls number them. */
enum ViewKind {
	kViewPan = 0,
	kViewTilt = 1,
	kViewFieldOfView = 2,
	kViewCenterH = 4,   // Objects only: the centre of a zoomed view.
	kViewCenterV = 5
};

/** The bits that say which limit a view has reached. */
enum ConstraintBits {
	kLimitPanHigh = 0x01,
	kLimitPanLow = 0x02,
	kLimitTiltHigh = 0x04,
	kLimitTiltLow = 0x08,
	kLimitFovMin = 0x10,
	kLimitFovMax = 0x20
};

/** The units of the angles that the calls of a host take and answer. */
enum AngularUnits {
	kUnitsDegrees = 0, // The default; a read back is rounded down to 1/65536 of a degree.
	kUnitsRadians = 1
};

/** The two ways a view is drawn: at rest and while the user moves it. */
enum ImagingMode {
	kImagingStatic = 1,
	kImagingMotion = 2,
	kImagingAll = 100  // Only to set a property for both.
};

enum ImagingProperty {
	kPropertyCorrection = 1,
	kPropertyQuality = 2,
	kPropertyDirectDraw = 3
};

/**
 * The values of kPropertyCorrection: how much of the perspective is corrected.
 */
enum ImagingCorrection {
	kCorrectionNone = 0,
	kCorrectionPartial = 1,
	kCorrectionFull = 2
};

/** The properties of the interaction, as the calls number them. */
enum InteractionProperty {
	kInteractionHysteresis = 1,         // Pixels of play before a drag starts.
	kInteractionClickTimeout = 2,       // Ticks within which a press on a hot spot is a click.
	kInteractionPanTiltSpeed = 3,       // 1 to 10.
	kInteractionZoomSpeed = 4,          // 1 to 10.
	kInteractionTranslateOnMouseDown = 101,
	kInteractionMouseMotionScale = 102, // Degrees of an object turn for a drag across the view.
	kInteractionNudgeMode = 103         // 0 rotate, 1 translate, 2 either by what the user holds.
};

static const uint32 kInteractionRestoreDefault = 0x80000000u; // Added to a property to put its default back.

/**
 * The parameters of the calls that set and get a view parameter by number
 * (5.02).
 */
enum ViewParameter {
	kParameterPan = 0x100,
	kParameterTilt = 0x101,
	kParameterFieldOfView = 0x103,
	kParameterCenter = 0x104,
	kParameterHotSpotsVisible = 0x200
};

enum ViewParameterFlags {
	kParameterRelative = 1,        // The value is added to the current one.
	kParameterRate = 2,            // The value is a rate of change per second.
	kParameterUserPreference = 4   // The value is scaled by the speed that the user chose.
};

/** The answers of the calls that are not a QuickTime error. */
enum Error {
	kErrNone = 0,
	kErrUserCanceled = -128,        // The host refused to let the view leave a node.
	kErrParam = -50,
	kErrInvalidNodeType = -2010,
	kErrBadVersion = -30540,        // The world of the movie is of a version that is not known.
	kErrConstrained = -30541,       // The value was changed to keep the view inside its limits.
	kErrUnimplemented = -30542,
	kErrNodeNotFound = -30544,
	kErrBadProperty = -30547,
	kErrScaleTooSmall = -30549,
	kErrBadNodeData = -30550,       // The node has no usable data: the player of its kind is missing or its sample is damaged.
	kErrBadHotSpot = -30551,
	kErrNoObjectPlayer = -30552,
	kErrNotReady = -30553
};

/**
 * Where a view looks. The angles are in radians, as a view keeps them; the calls
 * of a host convert them.
 */
struct ViewState {
	float pan;
	float tilt;
	float fieldOfView;
	float centerX;  // Objects only: the centre of the part of the image that is shown, in pixels of the image.
	float centerY;

	ViewState() : pan(0.0f), tilt(0.0f), fieldOfView(0.0f), centerX(0.0f), centerY(0.0f) {}
};

} // End of namespace QuickTimeVr

#endif
