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

#ifndef VIDEO_QUICKTIME_TYPES_H
#define VIDEO_QUICKTIME_TYPES_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * The release of QuickTime that the runtime reproduces. Numeric and ordered, so a check is a
 * comparison; the macro engine is chosen from it once. The value is major * 100 + minor * 10 +
 * patch: 2.01 is 2.0.1, 2.12 is 2.1.2, 4.12 is 4.1.2, 5.02 is 5.0.2.
 */
enum Version {
	kVersion1_1 = 110,  // 16-bit
	kVersion2_01 = 201, // 16-bit
	kVersion2_12 = 212, // 32-bit
	kVersion3_0 = 300,
	kVersion4_12 = 412, // QuickTime 4.1.2
	kVersion5_02 = 502  // QuickTime 5.0.2: QuickTime 4.1.2 plus SVQ3, MPEG and cubic VR
};

inline bool isLegacy(Version version) { return version < kVersion3_0; }

typedef int32 Fixed;     // 16.16
typedef int32 TimeValue; // in time scale units
typedef int32 TimeScale;
typedef uint32 OSType;   // four character code, MKTAG order
typedef int32 ComponentResult;

/**
 * Values of the original headers (Errors.h of the SDK); callers compare against
 * them, so they are part of the contract.
 */
enum {
	kNoErr = 0,
	kBadComponentType = -2005,
	kBadComponentInstance = (int32)0x80008001,
	kBadComponentSelector = (int32)0x80008002
};

enum LoopMode {
	kLoopNone,
	kLoopNormal,
	kLoopPalindrome
};

/**
 * 3x3 matrix as in the original: a b u / c d v / tx ty w, 16.16 except the last
 * column (2.30).
 */
struct Matrix {
	Fixed m[3][3];
};

/** The look and the geometry of the bar under a QuickTime VR movie. */
enum BarLayout {
	kBarWhiteIcons, // 3.0: white icons on the cells of the standard controller, buttons 16 pixels apart, numbered from 1.
	kBarGreyRound,  // 4.1.2: bevelled grey round buttons, 15 pixels apart, numbered from 1.
	kBarPicture     // 5.02: every part is cut from one picture, buttons 16 pixels apart, numbered from 0.
};

/** How the pictures of the tiles lie in the canvas that the warp reads. */
enum CanvasLayout {
	kCanvasRotated, // As stored in the file: a row of the canvas is a column of the panorama.
	kCanvasUpright  // Every tile is turned when it is decoded: a row of the canvas is a row of the panorama.
};

/** How the limits of the tilt and of the field of view are derived. */
enum ConstraintModel {
	kConstraintsPlain, // The limits of the node, cut by the tilt that the field of view leaves.
	kConstraintsInset  // The limits are moved in by about one source pixel and the corners of the view are kept inside.
};

/**
 * How the bar of the standard movie controller looks and how it measures.
 */
enum ControllerChrome {
	kChromeFlat,    // QuickTime 3.0: flat buttons, a recessed time track and a square thumb.
	kChromeRounded, // QuickTime 4.1.2: round buttons, a grooved track and an oval thumb.
	kChromeImage    // QuickTime 5.0.2: every part is cut from one picture.
};

/**
 * How the standard movie controller answers a mouse press on the movie that
 * the host hands to it.
 */
enum ControllerMovieClick {
	kMovieClickStopsOnly,   // 1.1: a click stops a movie that plays; a double click starts it again.
	kMovieClickToggles      // 2.01 and 2.12: a click starts or stops the movie, a double click plays it at its own rate.
};

/**
 * How the hot spots that the pointer is over are shown when the user asks to
 * see them.
 */
enum HotSpotOverlay {
	kOverlayRegions,       // 3.0: the region of every hot spot is blended with a colour and framed.
	kOverlayPicture,       // 4.1.2: the picture of the hot spot ids is shaded pixel by pixel, with a white and a black edge.
	kOverlayPictureShaded  // 5.02: the same with a stronger shade and a different rule at the right edge.
};

/**
 * The algorithm that draws a cylindrical panorama. Each release has one; they
 * do not give the same pixels.
 */
enum PanoramaWarp {
	kWarpNone,   // The release has no panorama player.
	kWarpLegacy, // QuickTime 2.12: columns of a 10 bit map and a blit for every display layout.
	kWarpColumn, // QuickTime 3.0: a pass over the columns and a pass over the rows, in 16.16.
	kWarpQuad    // QuickTime 4.1.2 and 5.02: every pixel from a piecewise quadratic fit of the projection.
};

static const uint32 kMaxDescriptions = 0x8000;

} // End of namespace QuickTime

#endif
