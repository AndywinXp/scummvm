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
#include "common/str.h"

#include "test/video/quicktime/vr_cubic_reference_support.h"
#include "test/video/quicktime/vr_cubic_refs.h"

// The pictures of a cube against the original engine. QuickTimeVrCubicRefs holds, for the cameras
// that Generator makes from a seed, the view that the engine kept and a hash of the picture it
// drew, for every layout of the pixels and every way of taking them from a face. The faces are
// noise that depends on the face and the pixel only, so a pixel that is taken from a wrong place
// changes the hash.
class QuickTimeVrCubicReferenceTestSuite : public CxxTest::TestSuite {
public:
	void testPicturesAreTheOnesOfTheOriginal() {
		using namespace QuickTimeVrCubicRefs;
		using namespace QuickTimeVrCubicTest;

		for (uint b = 0; b < ARRAYSIZE(kBlocks); b++) {
			const Block &block = kBlocks[b];
			const Geometry &geometry = kGeometries[block.geometry];
			QuickTimeVr::PixelKind kind = kindOfCode(block.format);

			// The layouts whose kernel of the highest quality is of another width are not drawn as
			// the original drew them.
			bool differs = block.sampling == 2 && (kind == QuickTimeVr::kPixelRgb555Be || kind == QuickTimeVr::kPixelRgb24);
			Cube cube(kind, geometry.width, geometry.height, geometry.face, geometry.face);
			Generator generator(geometry.seed);

			for (int n = 0; n < geometry.count; n++) {
				double panDegrees = (double)(generator.next() % 36000) / 100.0;
				double tiltDegrees = (double)((int)(generator.next() % 17000) - 8500) / 100.0;
				double fovDegrees = 10.0 + (double)(generator.next() % 11000) / 100.0;
				Common::Array<byte> picture;

				cube.camera().setView(radians(panDegrees), radians(tiltDegrees), radians(fovDegrees));
				if (block.geometry == 0 && block.sampling == 0 && block.format == 0x42475241u) {
					const uint32 *expected = kViews0[n];

					TS_ASSERT_EQUALS(QuickTimeVrCubicTest::bitsOf(cube.camera().pan()), expected[0]);
					TS_ASSERT_EQUALS(QuickTimeVrCubicTest::bitsOf(cube.camera().tilt()), expected[1]);
					TS_ASSERT_EQUALS(QuickTimeVrCubicTest::bitsOf(cube.camera().fieldOfView()), expected[2]);
				}

				bool drawn = cube.draw((QuickTimeVr::CubicSampling)block.sampling, picture);

				bool expectDrawn = !(block.sampling == 2 && kind == QuickTimeVr::kPixelArgb32);

				TS_ASSERT_EQUALS(drawn, expectDrawn);

				if (differs)
					continue;

				uint64 hash = hashBytes(picture.data(), picture.size(), 0xcbf29ce484222325ull);

				if (hash != block.hashes[n]) {
					Common::String message = Common::String::format("format %08x geometry %d sampling %d case %d: %016llx, expected %016llx", block.format,
					                                                block.geometry, block.sampling, n, (unsigned long long)hash,
					                                                (unsigned long long)block.hashes[n]);

					TS_FAIL(message.c_str());
				}
			}
		}
	}

	void testExtendedPicturesAreTheOnesOfTheOriginal() {
		using namespace QuickTimeVrCubicRefs;
		using namespace QuickTimeVrCubicTest;

		for (uint b = 0; b < ARRAYSIZE(kExtendedBlocks); b++) {
			const ExtendedBlock &block = kExtendedBlocks[b];
			const ExtendedGeometry &geometry = kExtendedGeometries[block.geometry];
			QuickTimeVr::PixelKind kind = kindOfCode(block.format);
			bool differs = block.sampling == 2 && (kind == QuickTimeVr::kPixelRgb555Be || kind == QuickTimeVr::kPixelRgb24);
			Cube cube(kind, geometry.viewWidth, geometry.viewHeight, geometry.faceWidth, geometry.faceHeight);
			Generator generator(geometry.seed);

			for (int n = 0; n < geometry.count; n++) {
				double panDegrees = (double)((int)(generator.next() % 144001) - 72000) / 100.0;
				double tiltDegrees = (double)((int)(generator.next() % 18001) - 9000) / 100.0;
				double fovDegrees = 1.0 + (double)(generator.next() % 17000) / 100.0;
				Common::Array<byte> picture;

				if (geometry.orientations) {
					for (int face = 0; face < 6; face++) {
						QuickTimeVr::CubicFace orientation;

						orientation.w = pick(generator, -1.0, 1.0);
						orientation.x = pick(generator, -1.0, 1.0);
						orientation.y = pick(generator, -1.0, 1.0);
						orientation.z = pick(generator, -1.0, 1.0);
						orientation.centerX = pick(generator, -0.3, 0.3);
						orientation.centerY = pick(generator, -0.3, 0.3);
						orientation.aspect = pick(generator, 0.5, 2.0);
						orientation.skew = pick(generator, -0.2, 0.2);
						cube.setOrientation(face, orientation);
					}
				}

				cube.camera().setView(radians(panDegrees), radians(tiltDegrees), radians(fovDegrees));
				TS_ASSERT_EQUALS(QuickTimeVrCubicTest::bitsOf(cube.camera().pan()), kExtendedViews[block.geometry][n][0]);
				TS_ASSERT_EQUALS(QuickTimeVrCubicTest::bitsOf(cube.camera().tilt()), kExtendedViews[block.geometry][n][1]);
				TS_ASSERT_EQUALS(QuickTimeVrCubicTest::bitsOf(cube.camera().fieldOfView()), kExtendedViews[block.geometry][n][2]);

				bool drawn = cube.draw((QuickTimeVr::CubicSampling)block.sampling, picture);
				bool expectDrawn = !(block.sampling == 2 && kind == QuickTimeVr::kPixelArgb32);

				TS_ASSERT_EQUALS(drawn, expectDrawn);
				if (differs)
					continue;

				uint64 hash = hashBytes(picture.data(), picture.size(), 0xcbf29ce484222325ull);

				if (hash != block.hashes[n]) {
					Common::String message = Common::String::format("format %08x geometry %d sampling %d case %d: %016llx, expected %016llx", block.format,
					                                                block.geometry, block.sampling, n, (unsigned long long)hash,
					                                                (unsigned long long)block.hashes[n]);

					TS_FAIL(message.c_str());
				}
			}
		}
	}

private:
	static float pick(QuickTimeVrCubicTest::Generator &generator, double low, double high) {
		return (float)(low + (high - low) * (double)(generator.next() % 100001) / 100000.0);
	}

};
