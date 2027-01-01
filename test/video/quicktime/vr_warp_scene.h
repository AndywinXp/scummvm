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

#ifndef TEST_VIDEO_QUICKTIME_VR_WARP_SCENE_H
#define TEST_VIDEO_QUICKTIME_VR_WARP_SCENE_H

// The scenes that the tests of the panorama warps draw: a canvas of random pixels and a view of it,
// made from a seed, with the numbers that the view of a node would hand to the warp. The same
// header makes the scenes for the test and for the program that recorded what the original engine
// drew for them, so it uses nothing but plain C++ and the integer types of the including file. A
// seed that gives a view the canvas cannot hold (one that would read outside it) makes makeScene
// answer false and the caller takes the next seed. The file that includes this one has to have the
// math functions.

#ifdef _MSC_VER
#pragma fp_contract(off)
#else
#pragma STDC FP_CONTRACT OFF
#endif

namespace QuickTimeVrWarpScene {

// A small deterministic generator: the same numbers on every host.
class Rng {
public:
	explicit Rng(uint32 seed) : _state(seed * 2654435761u + 0x9E3779B9u) {
		if (!_state)
			_state = 1;

		next();
		next();
	}

	uint32 next() {
		_state ^= _state << 13;
		_state ^= _state >> 17;
		_state ^= _state << 5;
		return _state;
	}

	int range(int low, int high) { return low + (int)(next() % (uint32)(high - low + 1)); }
	double real(double low, double high) { return low + (high - low) * ((double)(next() >> 8) / 16777216.0); }
	bool chance(int percent) { return (int)(next() % 100) < percent; }

private:
	uint32 _state;
};

// The layouts of the pixels, in the order of QuickTimeVr::PixelKind without the none.
enum Layout {
	kLayoutIndexed8,
	kLayoutRgb555Be,
	kLayoutRgb555Le,
	kLayoutRgb565Be,
	kLayoutRgb565Le,
	kLayoutRgb24,
	kLayoutBgr24,
	kLayoutArgb32,
	kLayoutAbgr32,
	kLayoutBgra32,
	kLayoutRgba32,
	kLayoutCount
};

inline int layoutBytes(int layout) {
	switch (layout) {
	case kLayoutIndexed8:
		return 1;
	case kLayoutRgb555Be:
	case kLayoutRgb555Le:
	case kLayoutRgb565Be:
	case kLayoutRgb565Le:
		return 2;
	case kLayoutRgb24:
	case kLayoutBgr24:
		return 3;
	default:
		return 4;
	}
}

// One canvas and one view, in the numbers of a warp packet.
struct Scene {
	int layout;
	int bytes;
	bool rotated;         // a row of the canvas is a column of the panorama (the first file layout)
	uint32 quality;
	int projectionKind;   // 0 none, 1 partial, 2 full
	int fullCircle;

	int extentX;          // the packet's canvas extents: pixels of a row, and rows, without the added ones
	int extentY;
	int rowBytes;
	int rows;             // the rows that the canvas has, with the added ones
	uint32 canvasSeed;

	int destWidth;
	int destHeight;
	int destPadBytes;     // bytes added to the end of every row of the destination

	int tileOffsetX;
	int tileOffsetY;
	int imageWidth;
	int imageHeight;
	float panPixelsPerTwoPi;
	float projectionHeight;
	float zoom;
	float halfTiltRange;
	float tiltCenter;
	float panRangeMin;
	float panRangeMax;
	float tanHalfTiltRange;
	float maxTiltForFieldOfView;
	float verticalScale;
	float horizontalScale;
	float verticalOffset;
	int panLimitPixels;
	float pan;
	float tilt;
	float halfFieldOfView;
	float focalLength;
	float halfHorizontalFieldOfView;
	float tanTop;
	float tanBottom;
	float visibleHalfWidth;
	float panPixel;
};

// The bytes of a canvas: random, and for the upright layout the first columns copied after the last
// one.
inline void fillCanvas(const Scene &scene, uint8 *canvas) {
	Rng rng(scene.canvasSeed);
	const unsigned long total = (unsigned long)scene.rows * (unsigned long)scene.rowBytes;
	for (unsigned long i = 0; i < total; i++)
		canvas[i] = (uint8)(rng.next() >> 11);

	if (!scene.rotated) {
		for (int row = 0; row < scene.rows; row++) {
			uint8 *line = canvas + (unsigned long)row * (unsigned long)scene.rowBytes;
			for (int i = 0; i < 4 * scene.bytes; i++)
				line[scene.extentX * scene.bytes + i] = line[i];
		}
	}
}

inline double sceneDegrees(double value) {
	return value * 0.017453292519943295;
}

// The elevation of a ray through a pixel of the view, which is looking up by the tilt.
inline double rayElevation(double u, double v, double focal, double tilt) {
	const double length = sqrt(u * u + v * v + focal * focal);
	return asin((focal * sin(tilt) + v * cos(tilt)) / length);
}

// Make a scene. The layout and the quality are the caller's; everything else follows from the seed.
// A large scene is a view as big as the screens of the time on a canvas of a few thousand pixels.
inline bool makeScene(Scene &scene, uint32 seed, int layout, uint32 quality, bool rotated, bool large = false) {
	Rng rng(seed);

	scene.layout = layout;
	scene.bytes = layoutBytes(layout);
	scene.rotated = rotated;
	scene.quality = quality;
	scene.projectionKind = rng.range(0, 2);
	scene.canvasSeed = rng.next();

	// The canvas
	const int circumference = large ? rng.range(900, 1800) : rng.range(96, 360);
	const int vertical = large ? rng.range(300, 520) : rng.range(56, 150);
	scene.fullCircle = rng.chance(55) ? 1 : 0;
	const double panSpan = scene.fullCircle ? 6.2831853071796 : rng.real(1.6, 5.0);
	const double panStart = rng.real(-3.0, 0.5);
	scene.panRangeMin = (float)panStart;
	scene.panRangeMax = (float)(panStart + panSpan);

	const double tiltTop = sceneDegrees(rng.real(24.0, 70.0));
	const double tiltBottom = -sceneDegrees(rng.real(24.0, 70.0));
	const float top = (float)tiltTop;
	const float bottom = (float)tiltBottom;
	scene.halfTiltRange = (float)(fabs((double)top) > fabs((double)bottom) ? fabs((double)top) : fabs((double)bottom));
	scene.tiltCenter = (float)(((double)top + (double)bottom) * 0.5);
	scene.maxTiltForFieldOfView = 0.0f;
	scene.zoom = 1.0f;

	const float tanTopImage = (float)tan((double)top);
	const float tanSpan = (float)((double)tanTopImage - tan((double)bottom));
	const float pixelsAround = (float)(circumference - (scene.fullCircle ? 0 : 1));
	const float panSpanFloat = (float)((double)scene.panRangeMax - (double)scene.panRangeMin);
	scene.horizontalScale = (float)((double)pixelsAround / (double)panSpanFloat);
	const double verticalScale = (double)(vertical - 1) / (double)tanSpan;
	scene.verticalScale = (float)verticalScale;
	scene.verticalOffset = (float)(verticalScale * (double)tanTopImage);
	scene.tanHalfTiltRange = (float)tan((double)scene.halfTiltRange);
	scene.projectionHeight = (float)((double)scene.tanHalfTiltRange * (double)scene.verticalScale * 2.0);
	scene.panPixelsPerTwoPi = (float)(((double)scene.horizontalScale * 2.0f) * 3.1415926535898);

	if (rotated) {
		scene.extentX = vertical;
		scene.extentY = circumference;
		scene.rows = circumference + 2 * scene.bytes;
		scene.rowBytes = ((vertical * scene.bytes * 8 + 31) >> 3) & ~3;
	} else {
		scene.extentX = circumference;
		scene.extentY = vertical;
		scene.rows = vertical;
		scene.rowBytes = (((circumference + 4) * scene.bytes * 8 + 31) >> 3) & ~3;
	}

	scene.tileOffsetX = 0;
	scene.tileOffsetY = 0;
	scene.imageWidth = rotated ? vertical : circumference;
	scene.imageHeight = rotated ? circumference : vertical;

	// The picture
	scene.destWidth = large ? rng.range(300, 640) : rng.range(2, 150);
	scene.destHeight = large ? rng.range(200, 480) : rng.range(2, 110);
	if (rng.chance(15))
		scene.destWidth |= 1;

	scene.destPadBytes = rng.range(0, 3) * 4;

	const float halfFov = (float)sceneDegrees(rng.real(3.0, 32.0));
	scene.halfFieldOfView = halfFov;
	scene.focalLength = (float)((double)(scene.destHeight - 1) / tan((double)halfFov) * 0.5);
	const double halfHeight = (double)(scene.destHeight - 1) * 0.5;
	const double halfWidth = (double)(scene.destWidth - 1) * 0.5;
	const double horizontal = ((double)(float)scene.destWidth - 1.0) / (double)scene.focalLength * 0.5;
	scene.halfHorizontalFieldOfView = (float)(scene.projectionKind ? atan2(horizontal, 1.0) : horizontal);

	// The tilt that keeps the whole picture inside the canvas, with two pixels to spare for what a
	// blend reads
	double tilt = 0.0;
	if (!rng.chance(25))
		tilt = sceneDegrees(rng.real(-60.0, 60.0));

	scene.tilt = (float)tilt;
	const double t = (double)scene.tilt;
	const double focal = (double)scene.focalLength;
	const double spare = 3.0 / (double)scene.verticalScale;
	const double lowestTangent = tan((double)bottom) + spare;
	const double highestTangent = tan((double)top) - spare;
	const double reach = focal * cos(t) - halfHeight * fabs(sin(t));

	if (scene.projectionKind) {
		if (reach <= 0.0)
			return false;

		// The rays that reach furthest are at the corners and in the middle of the top and the
		// bottom edge
		for (int point = 0; point < 6; point++) {
			const double u = point < 4 ? ((point & 1) ? halfWidth : -halfWidth) : 0.0;
			const double v = point < 4 ? ((point & 2) ? halfHeight : -halfHeight) : (point == 4 ? halfHeight : -halfHeight);
			const double elevation = tan(rayElevation(u, v, focal, t));
			if (elevation < lowestTangent || elevation > highestTangent)
				return false;
		}
	} else if (tan(t) - halfHeight / focal < lowestTangent || tan(t) + halfHeight / focal > highestTangent) {
		return false;
	}

	scene.tanTop = (float)tan((double)scene.halfFieldOfView + t);
	scene.tanBottom = (float)tan(t - (double)scene.halfFieldOfView);

	// How far the picture reaches along the pan, in canvas pixels
	if (scene.projectionKind)
		scene.visibleHalfWidth = (float)(atan2(halfWidth / reach, 1.0) * (double)scene.horizontalScale);
	else
		scene.visibleHalfWidth = (float)((double)scene.horizontalScale / focal * halfWidth);

	const double reachPixels = (double)scene.visibleHalfWidth + 3.0;
	const double canvasWidth = (double)circumference;
	const double rangeMiddle = ((double)scene.panRangeMin + (double)scene.panRangeMax) * 0.5;

	scene.panPixel = 0.0f;
	scene.pan = (float)rangeMiddle;
	if (rotated) {
		// The first warp measures the pan in pixels from the start of the canvas
		if (scene.fullCircle) {
			scene.panPixel = (float)rng.real(0.0, canvasWidth - 0.001);
		} else {
			if (canvasWidth - 1.0 - reachPixels <= reachPixels)
				return false;

			scene.panPixel = (float)rng.real(reachPixels, canvasWidth - 1.0 - reachPixels);
		}
	} else {
		// The second measures the angle from the end of the range, which is the first pixel of the
		// canvas
		double fromEnd = 0.0;
		if (scene.fullCircle) {
			fromEnd = rng.real(0.0, canvasWidth - 0.001);
		} else {
			if (canvasWidth - 1.0 - reachPixels <= reachPixels)
				return false;

			fromEnd = rng.real(reachPixels, canvasWidth - 1.0 - reachPixels);
		}

		scene.pan = (float)((double)scene.panRangeMax - fromEnd / (double)scene.horizontalScale);
	}

	scene.panLimitPixels = rng.chance(50) ? 0 : rng.range(0, 3 * circumference);
	return true;
}

} // End of namespace QuickTimeVrWarpScene

#endif
