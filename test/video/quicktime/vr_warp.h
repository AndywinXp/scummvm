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

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/endian.h"
#include "graphics/managed_surface.h"

#include "test/video/quicktime/vr_warp_scene.h"
#include "video/quicktime/vr/warp.h"
#include "video/quicktime/vr/warp_column.h"
#include "video/quicktime/vr/warp_kernels.h"
#include "video/quicktime/vr/warp_quad.h"

// The panorama warps: the loops that copy and blend the pixels, the tables of the column warp, the
// choice of the quality, and pictures drawn from canvases whose pixels say where they were read
// from. The pictures against the original engine are in vr_warp_reference.h.
class QuickTimeVrWarpTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrWarpScene::Scene Scene;

	static Graphics::PixelFormat formatOf(int bytes) {
		switch (bytes) {
		case 1:
			return Graphics::PixelFormat::createFormatCLUT8();
		case 2:
			return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		case 3:
			return Graphics::PixelFormat(3, 8, 8, 8, 0, 16, 8, 0, 0);
		default:
			return Graphics::PixelFormat(4, 8, 8, 8, 8, 24, 16, 8, 0);
		}
	}

	static QuickTimeVr::PixelKind kindOf(int layout) {
		using namespace QuickTimeVr;
		static const PixelKind kinds[] = {kPixelIndexed8, kPixelRgb555Be, kPixelRgb555Le, kPixelRgb565Be, kPixelRgb565Le, kPixelRgb24, kPixelBgr24,
		                                  kPixelArgb32, kPixelAbgr32, kPixelBgra32, kPixelRgba32};
		return kinds[layout];
	}

	static void fillPacket(QuickTimeVr::PanoWarpPacket &packet, const Scene &scene, const byte *canvas) {
		packet.canvas = canvas;
		packet.canvasRowBytes = scene.rowBytes;
		packet.canvasKind = kindOf(scene.layout);
		packet.canvasExtentX = scene.extentX;
		packet.canvasExtentY = scene.extentY;
		packet.tileOffsetX = scene.tileOffsetX;
		packet.tileOffsetY = scene.tileOffsetY;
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
		packet.maxTiltForFieldOfView = scene.maxTiltForFieldOfView;
		packet.verticalScale = scene.verticalScale;
		packet.horizontalScale = scene.horizontalScale;
		packet.verticalOffset = scene.verticalOffset;
		packet.panLimitPixels = scene.panLimitPixels;
		packet.pan = scene.pan;
		packet.tilt = scene.tilt;
		packet.halfFieldOfView = scene.halfFieldOfView;
		packet.focalLength = scene.focalLength;
		packet.halfHorizontalFieldOfView = scene.halfHorizontalFieldOfView;
		packet.tanTop = scene.tanTop;
		packet.tanBottom = scene.tanBottom;
		packet.visibleHalfWidth = scene.visibleHalfWidth;
		packet.panPixel = scene.panPixel;
	}

	// A scene of the generator of the tests, the first one that the seeds give for a layout and
	// quality
	static Scene firstScene(int layout, uint32 quality, bool rotated, int projectionKind) {
		Scene scene;
		for (uint32 seed = 1; seed < 100000; seed++) {
			if (!QuickTimeVrWarpScene::makeScene(scene, seed, layout, quality, rotated))
				continue;

			if (scene.projectionKind == projectionKind && scene.destWidth >= 8 && scene.destHeight >= 8)
				return scene;
		}

		TS_FAIL("no scene");
		return scene;
	}

	static int alphaByte(int layout) {
		switch (layout) {
		case QuickTimeVrWarpScene::kLayoutArgb32:
		case QuickTimeVrWarpScene::kLayoutAbgr32:
			return 0;
		case QuickTimeVrWarpScene::kLayoutBgra32:
		case QuickTimeVrWarpScene::kLayoutRgba32:
			return 3;
		default:
			return -1;
		}
	}

	static void fillConstant(Common::Array<byte> &canvas, const Scene &scene, byte value) {
		canvas.resize((uint)scene.rows * (uint)scene.rowBytes);
		memset(&canvas[0], value, canvas.size());
	}

	static bool allBytesEqual(const Graphics::ManagedSurface &surface, int bytes, int width, int height, byte value) {
		for (int y = 0; y < height; y++) {
			const byte *row = (const byte *)surface.getBasePtr(0, y);
			for (int i = 0; i < width * bytes; i++) {
				if (row[i] != value)
					return false;
			}
		}

		return true;
	}

public:
	// The loops of the column warp read the pixel that the position names, and the half pixel bit
	// says that a blend mixes two.
	void testColumnLoopsCopyTheNearestPixel() {
		const QuickTimeVr::ColumnKernels *kernels = QuickTimeVr::columnKernels(QuickTimeVr::kPixelArgb32);
		TS_ASSERT(kernels != nullptr);
		TS_ASSERT_EQUALS(kernels->bytes, 4);

		byte source[4 * 8];
		for (int i = 0; i < 8; i++)
			WRITE_LE_UINT32(source + 4 * i, 0x01010101u * (uint32)(i + 1));

		// four pixels one step apart, from the middle of the first
		byte out[4 * 4];
		kernels->row(4, source, 0x8000, 0x10000, out, 4);
		for (int i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(READ_LE_UINT32(out + 4 * i), 0x01010101u * (uint32)(i + 1));

		// half a step: a pixel is read twice
		kernels->row(4, source, 0x8000, 0x8000, out, 4);
		const uint32 expected[4] = {1, 2, 2, 3};
		for (int i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(READ_LE_UINT32(out + 4 * i), 0x01010101u * expected[i]);
	}

	void testBlendingLoopMixesAtTheHalfPixel() {
		const QuickTimeVr::ColumnKernels *kernels = QuickTimeVr::columnKernels(QuickTimeVr::kPixelRgba32);
		byte source[4 * 3];
		WRITE_LE_UINT32(source, 0x10203040u);
		WRITE_LE_UINT32(source + 4, 0x30405060u);
		WRITE_LE_UINT32(source + 8, 0x70707070u);

		// the first pixel at the half pixel mixes with the next, the second at a whole pixel does
		// not
		byte out[8];
		kernels->rowBlend(2, source, 0x8000, 0x8000, out, 4);
		TS_ASSERT_EQUALS(READ_LE_UINT32(out), 0x20304050u);
		TS_ASSERT_EQUALS(READ_LE_UINT32(out + 4), 0x30405060u);
	}

	// The mix of two 32-bit pixels keeps the carry of every byte but the first of the word, which
	// loses it.
	void testThirtyTwoBitMixLosesTheCarryOfTheFirstByte() {
		const QuickTimeVr::ColumnKernels *kernels = QuickTimeVr::columnKernels(QuickTimeVr::kPixelBgra32);
		byte a[8];
		WRITE_LE_UINT32(a, 0x00000101u);
		WRITE_LE_UINT32(a + 4, 0x00000101u);
		byte out[4];
		kernels->rowBlend(1, a, 0x8000, 0, out, 4);

		// the second byte is 1, the first which is 1 as well comes out 0
		TS_ASSERT_EQUALS(READ_LE_UINT32(out), 0x00000100u);
	}

	// A 24-bit pixel is written with three bytes, and the last pixel of an averaged row takes its
	// third byte from the second.
	void testTwentyFourBitLoopsWriteExactly() {
		const QuickTimeVr::ColumnKernels *kernels = QuickTimeVr::columnKernels(QuickTimeVr::kPixelRgb24);
		TS_ASSERT_EQUALS(kernels->bytes, 3);

		byte source[3 * 6];
		for (int i = 0; i < 18; i++)
			source[i] = (byte)(10 + i);

		byte out[3 * 3 + 2];
		memset(out, 0xEE, sizeof(out));
		kernels->row(3, source, 0x8000, 0x10000, out, 3);
		for (int i = 0; i < 9; i++)
			TS_ASSERT_EQUALS(out[i], source[i]);

		TS_ASSERT_EQUALS(out[9], 0xEE);
		TS_ASSERT_EQUALS(out[10], 0xEE);

		byte a[6] = {100, 40, 90, 20, 10, 30};
		byte b[6] = {50, 60, 70, 10, 20, 30};
		byte mixed[6];
		kernels->average(2, a, b, mixed);

		// the first pixel is the mean of the bytes
		TS_ASSERT_EQUALS(mixed[0], 75);
		TS_ASSERT_EQUALS(mixed[1], 50);
		TS_ASSERT_EQUALS(mixed[2], 80);

		// the third byte of the last pixel is the mean of the second byte of the first row (10) and
		// the third of the second (30)
		TS_ASSERT_EQUALS(mixed[3], 15);
		TS_ASSERT_EQUALS(mixed[4], 15);
		TS_ASSERT_EQUALS(mixed[5], 20);
	}

	// The two columns of a pair that is drawn at the lowest quality read their pixel at the
	// position of the first.
	void testPairsOfLowQualityShareThePosition() {
		const QuickTimeVr::ColumnKernels *kernels = QuickTimeVr::columnKernels(QuickTimeVr::kPixelRgb565Le);
		byte a[2 * 4];
		byte b[2 * 4];
		for (int i = 0; i < 4; i++) {
			WRITE_LE_UINT16(a + 2 * i, (uint16)(0x100 + i));
			WRITE_LE_UINT16(b + 2 * i, (uint16)(0x200 + i));
		}

		byte out[2 * 2 * 3];
		kernels->pairShared(3, a, b, 0x8000, 0x10000, out, 4);
		for (int row = 0; row < 3; row++) {
			TS_ASSERT_EQUALS(READ_LE_UINT16(out + 4 * row), 0x100 + row);
			TS_ASSERT_EQUALS(READ_LE_UINT16(out + 4 * row + 2), 0x200 + row);
		}

		// each column at its own step
		kernels->pair(3, a, 0x8000, 0x10000, b, 0x8000, 0x8000, out, 4);
		TS_ASSERT_EQUALS(READ_LE_UINT16(out + 4 * 2), 0x102);
		TS_ASSERT_EQUALS(READ_LE_UINT16(out + 4 * 2 + 2), 0x201);
	}

	// The indexed layout is never blended: the loops of every quality draw the two columns at the
	// position of the first.
	void testIndexedPixelsAreNeverBlended() {
		const QuickTimeVr::ColumnKernels *kernels = QuickTimeVr::columnKernels(QuickTimeVr::kPixelIndexed8);
		TS_ASSERT(!kernels->blends);

		const byte a[4] = {1, 2, 3, 4};
		const byte b[4] = {5, 6, 7, 8};
		byte out[8];
		kernels->pairBlend(4, a, 0x8000, 0x10000, b, 0x8000, 0x8000, out, 2);
		for (int i = 0; i < 4; i++) {
			TS_ASSERT_EQUALS(out[2 * i], a[i]);
			TS_ASSERT_EQUALS(out[2 * i + 1], b[i]);
		}
	}

	void testNoColumnLoopsForTheOtherByteOrderOf565() {
		TS_ASSERT(QuickTimeVr::columnKernels(QuickTimeVr::kPixelRgb565Be) == nullptr);
		TS_ASSERT(QuickTimeVr::columnKernels(QuickTimeVr::kPixelNone) == nullptr);
		TS_ASSERT(QuickTimeVr::quadKernels(QuickTimeVr::kPixelRgb565Be) != nullptr);
	}

	// The product of two numbers over 65536, rounded half away from zero, which the tables of the
	// first warp use.
	void testMultiplyDivide() {
		TS_ASSERT_EQUALS(QuickTimeVr::multiplyDivide16(65536, 65536), 65536);
		TS_ASSERT_EQUALS(QuickTimeVr::multiplyDivide16(3, 0x8000), 2);
		TS_ASSERT_EQUALS(QuickTimeVr::multiplyDivide16(-3, 0x8000), -2);
		TS_ASSERT_EQUALS(QuickTimeVr::multiplyDivide16(1, 0x7FFF), 0);
		TS_ASSERT_EQUALS(QuickTimeVr::multiplyDivide16(0x7FFFFFFF, 0x10000), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(QuickTimeVr::multiplyDivide16(0x7FFFFFFF, 0x20000), -1);
	}

	// Mixing four pixels by sixteenths: pixels that are all alike stay as they are for any weights,
	// but for the byte of the alpha channel, which the blend of the second warp does not carry.
	void testFourPixelBlend() {
		const QuickTimeVr::PixelKind kinds[] = {QuickTimeVr::kPixelRgb24, QuickTimeVr::kPixelRgb555Le, QuickTimeVr::kPixelRgb565Le, QuickTimeVr::kPixelRgb555Be,
		                                        QuickTimeVr::kPixelRgb565Be, QuickTimeVr::kPixelArgb32, QuickTimeVr::kPixelBgra32};
		const int alpha[] = {-1, -1, -1, -1, -1, 0, 3};
		for (uint k = 0; k < sizeof(kinds) / sizeof(kinds[0]); k++) {
			const int bytes = QuickTimeVr::quadKernels(kinds[k])->bytes;
			byte pixels[4 * 8];
			byte out[4];
			memset(pixels, 0x10, sizeof(pixels));

			for (int wx = 0; wx < 16; wx += 5) {
				for (int wy = 0; wy < 16; wy += 7) {
					QuickTimeVr::quadKernels(kinds[k])->blend(wx, wy, pixels, 4 * bytes, out);
					for (int i = 0; i < bytes; i++) {
						if (i != alpha[k])
							TS_ASSERT_EQUALS(out[i], 0x10);
					}
				}
			}
		}
	}

	void testFourPixelBlendClearsTheAlphaByte() {
		byte pixels[4 * 8];
		memset(pixels, 0x40, sizeof(pixels));
		byte out[4];
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelBgra32)->blend(5, 9, pixels, 8, out);
		TS_ASSERT_EQUALS(out[3], 0);
		TS_ASSERT_EQUALS(out[0], 0x40);
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelArgb32)->blend(5, 9, pixels, 8, out);
		TS_ASSERT_EQUALS(out[0], 0);
		TS_ASSERT_EQUALS(out[3], 0x40);

		// the average of two pixels keeps it
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelBgra32)->average(pixels, 8, 1, out);
		TS_ASSERT_EQUALS(out[3], 0x40);
	}

	void testFourPixelBlendOfTwentyFourBitPixels() {
		// the pixel and the next one, in the first row; the second row is not read for a weight of
		// zero
		const byte pixels[] = {10, 20, 30, 20, 40, 60, 0, 0, 0, 0, 0, 0};
		byte out[3];
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelRgb24)->blend(8, 0, pixels, 6, out);
		TS_ASSERT_EQUALS(out[0], 15);
		TS_ASSERT_EQUALS(out[1], 30);
		TS_ASSERT_EQUALS(out[2], 45);

		// a quarter of the way: (3 * 10 + 20 + 2) / 4 and so on, rounded
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelRgb24)->blend(4, 0, pixels, 6, out);
		TS_ASSERT_EQUALS(out[0], 13);
		TS_ASSERT_EQUALS(out[1], 25);
		TS_ASSERT_EQUALS(out[2], 38);

		// the quadrants of the half pixel grid: the pixel, with the next, with the one below, with
		// all three
		const byte quad[] = {0, 40, 80, 0, 0, 0, 80, 80, 80, 120, 0, 40};
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelRgb24)->average(quad, 6, 0, out);
		TS_ASSERT_EQUALS(out[1], 40);
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelRgb24)->average(quad, 6, 1, out);
		TS_ASSERT_EQUALS(out[0], 0);
		TS_ASSERT_EQUALS(out[1], 20);
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelRgb24)->average(quad, 6, 2, out);
		TS_ASSERT_EQUALS(out[0], 40);
		QuickTimeVr::quadKernels(QuickTimeVr::kPixelRgb24)->average(quad, 6, 3, out);
		TS_ASSERT_EQUALS(out[0], 50);
	}

	// The columns of a picture without correction are one step apart; the step is the scale of the
	// pan over the width of the picture.
	void testLinearColumnTable() {
		QuickTimeVr::PanoWarpPacket packet;
		packet.projectionKind = 0;
		packet.horizontalScale = 100.0f;
		packet.halfHorizontalFieldOfView = 0.5f;
		Common::Array<int32> scale;
		Common::Array<int32> position;
		QuickTimeVr::ColumnWarp::columnTables(packet, 5, 5, scale, position);

		// 100 / 4 * 0.5 * 131072 + 0.5, cut
		TS_ASSERT_EQUALS(scale.size(), 5u);
		for (int i = 0; i < 5; i++) {
			TS_ASSERT_EQUALS(scale[i], 65536);
			TS_ASSERT_EQUALS(position[i], 1638400 * i);
		}
	}

	// The columns of a picture with correction are the rays: the left half is computed from the
	// angle of each ray, closer together towards the edge as the arc tangent flattens, and the
	// right half is the left one mirrored about its last column.
	void testPerspectiveColumnTable() {
		QuickTimeVr::PanoWarpPacket packet;
		packet.projectionKind = 1;
		packet.horizontalScale = 200.0f;
		packet.halfHorizontalFieldOfView = 0.7f;
		for (int width = 5; width <= 6; width++) {
			Common::Array<int32> scale;
			Common::Array<int32> position;
			QuickTimeVr::ColumnWarp::columnTables(packet, width, 20, scale, position);
			TS_ASSERT_EQUALS(position.size(), (uint)width);

			const int half = (width + 1) / 2;
			for (int i = 0; i < width - half; i++) {
				TS_ASSERT_EQUALS(scale[half + i], scale[half - 1 - i]);
				TS_ASSERT_EQUALS(position[half + i], 2 * position[half - 1] - position[half - 1 - i]);
			}

			// the first column is at the start, and the scale at the edge is that of a ray of 0.7
			// radians: 1 / sqrt(1 + tan(0.7)^2)
			TS_ASSERT(position[0] >= 0 && position[0] < 0x1000);
			TS_ASSERT(scale[0] < 50300 && scale[0] > 50000);
			TS_ASSERT(position[1] - position[0] < position[2] - position[1]);
		}

		// the middle ray of five is at the middle of the field: the scale of one
		Common::Array<int32> scale;
		Common::Array<int32> position;
		QuickTimeVr::ColumnWarp::columnTables(packet, 5, 20, scale, position);
		TS_ASSERT_EQUALS(scale[2], 65536);
	}

	// The rows of a tilted picture are read from the first image at a scale that the tilt gives
	// them.
	void testRowTable() {
		QuickTimeVr::PanoWarpPacket packet;
		packet.projectionKind = 2;
		packet.tilt = 0.4f;
		packet.halfFieldOfView = 0.3f;
		packet.tanTop = (float)tan(0.7);
		packet.tanBottom = (float)tan(0.1);
		Common::Array<int32> table;
		const float scale = QuickTimeVr::ColumnWarp::rowTable(packet, 100, 60, table);
		TS_ASSERT_EQUALS(table.size(), 60u);
		TS_ASSERT(scale > 0.0f && scale < 1.0f);

		// the first row reads the start of the image, and the rows go down it without turning back
		TS_ASSERT(table[0] >= 0 && table[0] < 0x400);
		for (uint i = 1; i < table.size(); i++)
			TS_ASSERT(table[i] >= table[i - 1]);
	}

	// Below which quality the nearest pixel is copied: 0x200 at 4.1.2, one more at 5.02.
	void testLevelsOfTheQuadWarp() {
		const QuickTime::Version v412 = QuickTime::kVersion4_12;
		const QuickTime::Version v502 = QuickTime::kVersion5_02;
		QuickTimeVr::QuadWarp a(v412);
		QuickTimeVr::QuadWarp b(v502);

		const uint32 qualities[] = {0, 0x100, 0x1FF, 0x200, 0x201, 0x2FF, 0x300, 0x3FF};
		const int levels412[] = {0, 0, 0, 1, 1, 1, 2, 2};
		const int levels502[] = {0, 0, 0, 0, 1, 1, 2, 2};
		for (uint i = 0; i < sizeof(qualities) / sizeof(qualities[0]); i++) {
			TS_ASSERT_EQUALS(a.levelOf(qualities[i]), levels412[i]);
			TS_ASSERT_EQUALS(b.levelOf(qualities[i]), levels502[i]);
		}
	}

	// The warp that a release gets: the column one at 3.0, the quad one at the two later ones, none
	// for the first generation
	void testFactoryChoosesTheWarpOfARelease() {
		const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12, QuickTime::kVersion3_0,
		                                       QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		const int expected[] = {-1, -1, -1, QuickTime::kWarpColumn, QuickTime::kWarpQuad, QuickTime::kWarpQuad};
		for (int i = 0; i < 6; i++) {
			const QuickTime::Version version = versions[i];
			Common::ScopedPtr<QuickTimeVr::WarpEngine> engine(QuickTimeVr::createWarpEngine(version >= QuickTime::kVersion4_12 ?
					QuickTime::kWarpQuad :
					(version >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
					(version >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), version));
			if (expected[i] < 0) {
				TS_ASSERT(engine.get() == nullptr);
			} else {
				TS_ASSERT_EQUALS((int)engine->kind(), expected[i]);
			}
		}
	}

	void testWhatTheEnginesRefuse() {
		const QuickTime::Version q30 = QuickTime::kVersion3_0;
		const QuickTime::Version q412 = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::WarpEngine> column(QuickTimeVr::createWarpEngine(q30 >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(q30 >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(q30 >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), q30));
		Common::ScopedPtr<QuickTimeVr::WarpEngine> quad(QuickTimeVr::createWarpEngine(q412 >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(q412 >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(q412 >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), q412));

		Common::Array<byte> canvas;
		const Scene scene = firstScene(QuickTimeVrWarpScene::kLayoutRgb565Be, 0x300, true, 2);
		fillConstant(canvas, scene, 0x20);
		QuickTimeVr::PanoWarpPacket packet;
		fillPacket(packet, scene, &canvas[0]);

		Graphics::ManagedSurface surface;
		surface.create(scene.destWidth, scene.destHeight, formatOf(2));
		const Common::Rect area(0, 0, scene.destWidth, scene.destHeight);

		// the big endian 5-6-5 layout is drawn by the second warp only
		TS_ASSERT(!column->render(packet, surface, area));

		// an area that is not in the surface, a surface of another pixel size, and no canvas
		packet.canvasKind = QuickTimeVr::kPixelRgb565Le;
		TS_ASSERT(!column->render(packet, surface, Common::Rect(0, 0, scene.destWidth + 1, scene.destHeight)));
		Graphics::ManagedSurface wrong;
		wrong.create(scene.destWidth, scene.destHeight, formatOf(4));
		TS_ASSERT(!column->render(packet, wrong, area));
		TS_ASSERT(!quad->render(packet, wrong, area));
		TS_ASSERT(!quad->render(packet, surface, Common::Rect()));
		packet.canvas = nullptr;
		TS_ASSERT(!quad->render(packet, surface, area));
	}

	void testBandUnderTwoRowsDrawsNothing() {
		const QuickTime::Version q412 = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::WarpEngine> quad(QuickTimeVr::createWarpEngine(q412 >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(q412 >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(q412 >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), q412));

		Common::Array<byte> canvas;
		const Scene scene = firstScene(QuickTimeVrWarpScene::kLayoutRgb24, 0x300, false, 1);
		fillConstant(canvas, scene, 0x20);
		QuickTimeVr::PanoWarpPacket packet;
		fillPacket(packet, scene, &canvas[0]);

		Graphics::ManagedSurface surface;
		surface.create(scene.destWidth, scene.destHeight, formatOf(3));
		memset(surface.getBasePtr(0, 0), 0x5A, (size_t)surface.pitch * surface.h);

		TS_ASSERT(quad->render(packet, surface, Common::Rect(0, 0, scene.destWidth, 1)));
		TS_ASSERT(allBytesEqual(surface, 3, scene.destWidth, scene.destHeight, 0x5A));
		TS_ASSERT(quad->render(packet, surface, Common::Rect(0, 0, scene.destWidth, 2)));
		TS_ASSERT(allBytesEqual(surface, 3, scene.destWidth, 2, 0x20));
	}

	// Draw a scene from a canvas of one colour into the middle of a surface that is grey around it:
	// the area has the colour and the rest is as it was. The alpha byte is left out where the blend
	// of the quad warp clears it. Answers what is wrong, or nothing.
	static Common::String drawConstantCanvas(QuickTimeVr::WarpEngine &engine, const Scene &scene, bool alphaCleared) {
		Common::Array<byte> canvas;
		fillConstant(canvas, scene, 0x20);
		QuickTimeVr::PanoWarpPacket packet;
		fillPacket(packet, scene, &canvas[0]);

		Graphics::ManagedSurface surface;
		surface.create(scene.destWidth + 6, scene.destHeight + 4, formatOf(scene.bytes));
		memset(surface.getBasePtr(0, 0), 0x5A, (size_t)surface.pitch * surface.h);
		const Common::Rect area(3, 2, 3 + scene.destWidth, 2 + scene.destHeight);

		if (!engine.render(packet, surface, area))
			return "not drawn";

		for (int y = 0; y < surface.h; y++) {
			const byte *row = (const byte *)surface.getBasePtr(0, y);
			for (int x = 0; x < surface.w; x++) {
				const bool inside = x >= area.left && x < area.right && y >= area.top && y < area.bottom;
				for (int i = 0; i < scene.bytes; i++) {
					if (inside && alphaCleared && i == alphaByte(scene.layout))
						continue;

					if (row[x * scene.bytes + i] != (inside ? 0x20 : 0x5A))
						return Common::String::format("pixel %d,%d byte %d is %02x", x, y, i, row[x * scene.bytes + i]);
				}
			}
		}

		return Common::String();
	}

	// A canvas of one colour gives a picture of that colour, in every layout, at every quality and
	// with every kind of correction, and nothing outside the area is touched.
	void testConstantCanvasGivesConstantPicture() {
		const uint32 qualities[] = {0x100, 0x200, 0x201, 0x300};
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int release = 0; release < 3; release++) {
			const QuickTime::Version version = versions[release];
			Common::ScopedPtr<QuickTimeVr::WarpEngine> engine(QuickTimeVr::createWarpEngine(version >= QuickTime::kVersion4_12 ?
					QuickTime::kWarpQuad :
					(version >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
					(version >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), version));
			const bool rotated = version < QuickTime::kVersion4_12;

			for (int layout = 0; layout < QuickTimeVrWarpScene::kLayoutCount; layout++) {
				if (rotated && layout == QuickTimeVrWarpScene::kLayoutRgb565Be)
					continue;

				for (int q = 0; q < 4; q++) {
					// the first warp mixes the rows of a canvas of a higher quality into a row that
					// it does not always set to the end
					if (rotated && qualities[q] > 0x200)
						continue;

					for (int kind = 0; kind < 3; kind++) {
						const Scene scene = firstScene(layout, qualities[q], rotated, kind);
						const Common::String problem = drawConstantCanvas(*engine, scene, !rotated && qualities[q] >= 0x300);
						const Common::String where = Common::String::format("release %d layout %d quality %x kind %d: %s", release, layout, qualities[q], kind,
						                                                      problem.c_str());
						TSM_ASSERT_EQUALS(where.c_str(), problem.size(), 0u);
					}
				}
			}
		}
	}

	// A canvas whose pixels are numbered by their column shows the picture the pan wraps the canvas
	// for: the columns after the last are the first.
	void testPanWrapsAroundTheSeam() {
		const QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::WarpEngine> engine(QuickTimeVr::createWarpEngine(version >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(version >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(version >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), version));

		const int columns = 40;
		const int rows = 24;
		const int rowBytes = (columns + 4) * 4;
		Common::Array<byte> canvas;
		canvas.resize((uint)rowBytes * rows);
		for (int y = 0; y < rows; y++) {
			for (int x = 0; x < columns + 4; x++)
				WRITE_LE_UINT32(&canvas[y * rowBytes + 4 * x], 0x00010101u * (uint32)(x % columns) + 0x01000000u * (uint32)y);
		}

		// One canvas pixel for every pixel of the picture, which looks at the column 35 first
		QuickTimeVr::PanoWarpPacket packet;
		packet.canvas = &canvas[0];
		packet.canvasRowBytes = rowBytes;
		packet.canvasKind = QuickTimeVr::kPixelBgra32;
		packet.canvasExtentX = columns;
		packet.canvasExtentY = rows;
		packet.imagingQuality = 0x100;
		packet.projectionKind = 0;
		packet.fullCircle = false;
		packet.horizontalScale = 10.0f;
		packet.verticalScale = 10.0f;
		packet.verticalOffset = 11.0f;
		packet.focalLength = 10.0f;
		packet.panRangeMax = 3.95f;
		packet.pan = 0.0f;
		packet.tilt = 0.0f;

		Graphics::ManagedSurface surface;
		surface.create(10, 4, formatOf(4));
		TS_ASSERT(engine->render(packet, surface, Common::Rect(0, 0, 10, 4)));

		const int expected[10] = {35, 36, 37, 38, 39, 0, 1, 2, 3, 4};
		for (int x = 0; x < 10; x++)
			TS_ASSERT_EQUALS(READ_LE_UINT32(surface.getBasePtr(x, 1)) & 0x00FFFFFFu, 0x00010101u * (uint32)expected[x]);

		// and every picture row is a row of the canvas, below the one before, from the tenth
		for (int y = 0; y < 4; y++)
			TS_ASSERT_EQUALS(READ_LE_UINT32(surface.getBasePtr(0, y)) >> 24, (uint32)(10 + y));
	}

	// The two releases of the quad warp draw nearly the same pictures: they differ in the rounding
	// of the set up, by a pixel here and there.
	void testRoundingOfTheReleasesOfTheQuadWarpIsClose() {
		const QuickTime::Version q412 = QuickTime::kVersion4_12;
		const QuickTime::Version q502 = QuickTime::kVersion5_02;
		Common::ScopedPtr<QuickTimeVr::WarpEngine> a(QuickTimeVr::createWarpEngine(q412 >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(q412 >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(q412 >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), q412));
		Common::ScopedPtr<QuickTimeVr::WarpEngine> b(QuickTimeVr::createWarpEngine(q502 >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(q502 >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(q502 >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), q502));

		uint pixels = 0;
		uint different = 0;
		for (uint32 seed = 1; seed < 400; seed++) {
			Scene scene;
			if (!QuickTimeVrWarpScene::makeScene(scene, seed, QuickTimeVrWarpScene::kLayoutBgra32, 0x100, false))
				continue;

			if (scene.destWidth < 40 || scene.destHeight < 40)
				continue;

			Common::Array<byte> canvas;
			canvas.resize((uint)scene.rows * (uint)scene.rowBytes);
			QuickTimeVrWarpScene::fillCanvas(scene, &canvas[0]);
			QuickTimeVr::PanoWarpPacket packet;
			fillPacket(packet, scene, &canvas[0]);

			Graphics::ManagedSurface one;
			Graphics::ManagedSurface two;
			one.create(scene.destWidth, scene.destHeight, formatOf(4));
			two.create(scene.destWidth, scene.destHeight, formatOf(4));
			const Common::Rect area(0, 0, scene.destWidth, scene.destHeight);
			TS_ASSERT(a->render(packet, one, area));
			TS_ASSERT(b->render(packet, two, area));
			for (int y = 0; y < scene.destHeight; y++) {
				for (int x = 0; x < scene.destWidth; x++) {
					pixels++;
					if (READ_LE_UINT32(one.getBasePtr(x, y)) != READ_LE_UINT32(two.getBasePtr(x, y)))
						different++;
				}
			}
		}

		TS_ASSERT(pixels > 10000);
		TS_ASSERT(different * 50 < pixels);
	}
};
