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

#ifndef TEST_VIDEO_QUICKTIME_VR_WARP_STRIP_H
#define TEST_VIDEO_QUICKTIME_VR_WARP_STRIP_H

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/ptr.h"
#include "graphics/managed_surface.h"

#include "test/video/quicktime/vr_warp_scene.h"
#include "video/quicktime/vr/warp.h"

// The strip of a canvas that the warp of the later releases counts the pan in turns of, when the
// canvas is too wide to be kept whole: the picture must read the columns of the canvas that the
// same view reads without a strip, to within the rounding of the pan, and a strip that does not
// divide the canvas, or is not wider than the picture, is not used. The canvases hold the number of
// their column in the pixel, so that a picture says which columns it was read from. The pictures of
// a real panorama that needs a strip, against the original, are in vr_pictures.h.
class QuickTimeVrWarpStripTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrWarpScene::Scene Scene;

	// The canvas: every row has the column number in the first two bytes of a pixel, and the first
	// four columns again after the last one
	static void patternCanvas(Common::Array<byte> &canvas, const Scene &scene) {
		canvas.resize((uint)scene.rows * (uint)scene.rowBytes);
		memset(canvas.data(), 0, canvas.size());

		for (int row = 0; row < scene.rows; row++) {
			byte *line = canvas.data() + (uint)row * (uint)scene.rowBytes;

			for (int x = 0; x < scene.extentX + 4; x++) {
				const int column = x % scene.extentX;

				line[x * 4] = (byte)(column & 0xFF);
				line[x * 4 + 1] = (byte)(column >> 8);
				line[x * 4 + 3] = 0xFF;
			}
		}
	}

	// The packet of a view of a scene, with the first visible column worked out from the view: the
	// picture begins at the middle of it less the half of the width that it shows
	static void makePacket(QuickTimeVr::PanoWarpPacket &packet, const Scene &scene, const byte *canvas, int strip) {
		packet.canvas = canvas;
		packet.canvasRowBytes = scene.rowBytes;
		packet.canvasKind = QuickTimeVr::kPixelBgra32;
		packet.canvasExtentX = scene.extentX;
		packet.canvasExtentY = scene.extentY;
		packet.imageWidth = scene.imageWidth;
		packet.imageHeight = scene.imageHeight;
		packet.imagingQuality = scene.quality;
		packet.projectionKind = scene.projectionKind;
		packet.fullCircle = scene.fullCircle != 0;
		packet.panPixelsPerTwoPi = scene.panPixelsPerTwoPi;
		packet.projectionHeight = scene.projectionHeight;
		packet.zoom = scene.zoom;
		packet.halfTiltRange = scene.halfTiltRange;
		packet.tiltCenter = scene.tiltCenter;
		packet.panRangeMin = scene.panRangeMin;
		packet.panRangeMax = scene.panRangeMax;
		packet.tanHalfTiltRange = scene.tanHalfTiltRange;
		packet.verticalScale = scene.verticalScale;
		packet.horizontalScale = scene.horizontalScale;
		packet.verticalOffset = scene.verticalOffset;
		packet.pan = scene.pan;
		packet.tilt = scene.tilt;
		packet.halfFieldOfView = scene.halfFieldOfView;
		packet.focalLength = scene.focalLength;
		packet.halfHorizontalFieldOfView = scene.halfHorizontalFieldOfView;
		packet.tanTop = scene.tanTop;
		packet.tanBottom = scene.tanBottom;
		packet.visibleHalfWidth = scene.visibleHalfWidth;
		packet.panPixel = scene.panPixel;
		packet.stripExtentX = strip;

		// Where the middle of the picture is in the canvas, counted from its first column, and the
		// column that the picture starts at
		double distance = (double)scene.panRangeMax - (double)scene.pan;

		if (scene.fullCircle)
			distance -= 1.0 / (double)scene.horizontalScale;

		const double middle = distance * (double)scene.horizontalScale;
		int first = (int)floor(middle - (double)scene.visibleHalfWidth - 2.0);

		if (first < 0)
			first += scene.extentX;

		packet.panLimitPixels = first;
	}

	// The column that a pixel of the picture was read from
	static int columnOf(const Graphics::ManagedSurface &picture, int x, int y) {
		const byte *pixel = (const byte *)picture.getBasePtr(x, y);
		return pixel[0] | (pixel[1] << 8);
	}

	// The widest strip that divides the width of the canvas and holds the picture with some columns
	// to spare, or 0
	static int stripOf(const Scene &scene) {
		for (int turns = 2; turns <= scene.extentX; turns++) {
			if (scene.extentX % turns != 0)
				continue;

			const int width = scene.extentX / turns;

			if ((double)scene.visibleHalfWidth * 2.0 + 8.0 <= (double)width)
				return width;
		}

		return 0;
	}

	static bool nearColumns(int a, int b, int width) {
		int difference = a > b ? a - b : b - a;
		return difference <= 1 || width - difference <= 1;
	}

public:
	void testAStripReadsTheColumnsOfTheWholeCanvas() {
		const QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::WarpEngine> warp(QuickTimeVr::createWarpEngine(version >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(version >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(version >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), version));
		TS_ASSERT(warp.get() != nullptr);

		if (!warp)
			return;

		uint scenes = 0;
		uint pixels = 0;
		uint equal = 0;

		for (uint32 seed = 1; seed < 4000 && scenes < 60; seed++) {
			Scene scene;

			if (!QuickTimeVrWarpScene::makeScene(scene, seed, QuickTimeVrWarpScene::kLayoutBgra32, 0x100, false) || scene.destWidth < 8 || scene.destHeight < 8)
				continue;

			const int strip = stripOf(scene);

			if (strip == 0 || strip >= scene.extentX)
				continue;

			Common::Array<byte> canvas;
			patternCanvas(canvas, scene);

			const Graphics::PixelFormat format(4, 8, 8, 8, 8, 24, 16, 8, 0);
			Graphics::ManagedSurface whole(scene.destWidth, scene.destHeight, format);
			Graphics::ManagedSurface cut(scene.destWidth, scene.destHeight, format);
			QuickTimeVr::PanoWarpPacket packet;

			makePacket(packet, scene, canvas.data(), 0);
			TS_ASSERT(warp->render(packet, whole, Common::Rect(scene.destWidth, scene.destHeight)));
			makePacket(packet, scene, canvas.data(), strip);
			TS_ASSERT(warp->render(packet, cut, Common::Rect(scene.destWidth, scene.destHeight)));
			scenes++;

			for (int y = 0; y < scene.destHeight; y++) {
				for (int x = 0; x < scene.destWidth; x++) {
					const int a = columnOf(whole, x, y);
					const int b = columnOf(cut, x, y);

					pixels++;
					equal += a == b ? 1 : 0;
					TSM_ASSERT(Common::String::format("seed %u, column %d, row %d: the canvas gave %d, the strip %d", (uint)seed, x, y, a, b).c_str(),
					           nearColumns(a, b, scene.extentX));
				}
			}
		}

		TS_ASSERT(scenes >= 20);

		// Most pixels read the same column: the rounding of the pan moves a few of them by one
		TS_ASSERT(equal * 100 >= pixels * 97);
	}

	// A strip that does not divide the canvas, or that is not wider than the picture, is left out:
	// the picture is the one of the whole canvas
	void testAStripThatDoesNotFitIsNotUsed() {
		const QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::WarpEngine> warp(QuickTimeVr::createWarpEngine(version >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(version >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(version >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), version));
		TS_ASSERT(warp.get() != nullptr);

		if (!warp)
			return;

		uint checked = 0;

		for (uint32 seed = 1; seed < 4000 && checked < 10; seed++) {
			Scene scene;

			if (!QuickTimeVrWarpScene::makeScene(scene, seed, QuickTimeVrWarpScene::kLayoutBgra32, 0x100, false) || scene.destWidth < 8 || scene.destHeight < 8)
				continue;

			const int strip = stripOf(scene);

			if (strip == 0 || strip >= scene.extentX - 1 || scene.extentX % (strip + 1) == 0)
				continue;

			// One column more than a strip that fits, which does not divide the canvas, and a strip
			// that divides it but is narrower than the picture
			int narrow = 0;

			for (int turns = scene.extentX; turns > 1; turns--) {
				if (scene.extentX % turns == 0 && scene.extentX / turns < (int)(scene.visibleHalfWidth * 2.0f))
					narrow = scene.extentX / turns;
			}

			const int strips[2] = {strip + 1, narrow};
			Common::Array<byte> canvas;
			patternCanvas(canvas, scene);

			const Graphics::PixelFormat format(4, 8, 8, 8, 8, 24, 16, 8, 0);
			Graphics::ManagedSurface whole(scene.destWidth, scene.destHeight, format);
			QuickTimeVr::PanoWarpPacket packet;

			makePacket(packet, scene, canvas.data(), 0);
			TS_ASSERT(warp->render(packet, whole, Common::Rect(scene.destWidth, scene.destHeight)));

			for (uint i = 0; i < 2; i++) {
				if (strips[i] <= 0)
					continue;

				Graphics::ManagedSurface other(scene.destWidth, scene.destHeight, format);

				makePacket(packet, scene, canvas.data(), strips[i]);
				TS_ASSERT(warp->render(packet, other, Common::Rect(scene.destWidth, scene.destHeight)));

				for (int y = 0; y < scene.destHeight; y++)
					TS_ASSERT(memcmp(whole.getBasePtr(0, y), other.getBasePtr(0, y), scene.destWidth * 4) == 0);
			}

			checked++;
		}

		TS_ASSERT(checked >= 5);
	}
};

#endif
