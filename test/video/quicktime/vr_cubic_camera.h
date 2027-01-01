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

#include "test/video/quicktime/vr_cubic_reference_support.h"
#include "test/video/quicktime/vr_cubic_refs.h"
#include "video/quicktime/vr/cubic_camera.h"

// The camera of a cube against the original engine: random calls of the limits, the view and the
// size are made again from a seed, and the state that the camera keeps after every call is hashed;
// the original gave the chain of those hashes for every sequence.
class QuickTimeVrCubicCameraTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrCubicTest::Generator Generator;

	static float pick(Generator &generator, double low, double high) {
		return (float)(low + (high - low) * (double)(generator.next() % 100001) / 100000.0);
	}

	// The state that the calls can see, as the bits of the floats and the flags.
	static uint64 hashOfState(const QuickTimeVr::CubicCamera &camera, int result, uint64 chain) {
		uint32 state[20];
		bool wrap;
		bool viewWrap;
		float panMin;
		float panMax;
		float tiltMin;
		float tiltMax;
		float fovMin;
		float fovMax;
		float rangePanMin;
		float rangePanMax;
		float rangeTiltMin;
		float rangeTiltMax;

		camera.getPanLimits(wrap, panMin, panMax);
		camera.getTiltLimits(tiltMin, tiltMax);
		camera.getFieldOfViewLimits(fovMin, fovMax);
		camera.getViewLimits(viewWrap, rangePanMin, rangePanMax, rangeTiltMin, rangeTiltMax);
		state[0] = QuickTimeVrCubicTest::bitsOf(camera.pan());
		state[1] = QuickTimeVrCubicTest::bitsOf(camera.tilt());
		state[2] = QuickTimeVrCubicTest::bitsOf(camera.fieldOfView());
		state[3] = QuickTimeVrCubicTest::bitsOf(camera.focalLength());
		state[4] = QuickTimeVrCubicTest::bitsOf(camera.tiltViewMin());
		state[5] = QuickTimeVrCubicTest::bitsOf(camera.tiltViewMax());
		state[6] = QuickTimeVrCubicTest::bitsOf(camera.fieldOfViewMaximum());
		state[7] = QuickTimeVrCubicTest::bitsOf(panMin);
		state[8] = QuickTimeVrCubicTest::bitsOf(panMax);
		state[9] = QuickTimeVrCubicTest::bitsOf(tiltMin);
		state[10] = QuickTimeVrCubicTest::bitsOf(tiltMax);
		state[11] = QuickTimeVrCubicTest::bitsOf(fovMin);
		state[12] = QuickTimeVrCubicTest::bitsOf(fovMax);
		state[13] = QuickTimeVrCubicTest::bitsOf(rangePanMin);
		state[14] = QuickTimeVrCubicTest::bitsOf(rangePanMax);
		state[15] = QuickTimeVrCubicTest::bitsOf(rangeTiltMin);
		state[16] = QuickTimeVrCubicTest::bitsOf(rangeTiltMax);
		state[17] = wrap ? 1 : 0;
		state[18] = viewWrap ? 1 : 0;
		state[19] = QuickTimeVrCubicTest::bitsOf(camera.tanHalfPanSpan());

		uint64 hash = QuickTimeVrCubicTest::hashBytes((const byte *)&result, sizeof(result), 0xcbf29ce484222325ull);

		hash = QuickTimeVrCubicTest::hashBytes((const byte *)state, sizeof(state), hash);
		return QuickTimeVrCubicTest::hashBytes((const byte *)&hash, sizeof(hash), chain);
	}

public:
	void testCameraStartsWithTheLimitsOfTheSphere() {
		QuickTimeVr::CubicCamera camera(64, 48);
		bool wrap;
		float low;
		float high;

		TS_ASSERT_EQUALS(camera.width(), 64);
		TS_ASSERT_EQUALS(camera.height(), 48);
		TS_ASSERT_EQUALS(camera.pan(), 0.0f);
		TS_ASSERT_EQUALS(camera.tilt(), 0.0f);
		TS_ASSERT_EQUALS(camera.fieldOfView(), 1.0f);

		// the field of view of the camera is the vertical one, and the focal length makes it fit
		// the height
		TS_ASSERT_DELTA(camera.focalLength(), 23.5 / tan(0.5), 1e-4);

		camera.getPanLimits(wrap, low, high);
		TS_ASSERT(wrap);
		TS_ASSERT_EQUALS(low, 0.0f);
		TS_ASSERT_EQUALS(high, 6.2831855f);
		camera.getTiltLimits(low, high);
		TS_ASSERT_EQUALS(low, -1.5707964f);
		TS_ASSERT_EQUALS(high, 1.5707964f);
		camera.getFieldOfViewLimits(low, high);
		TS_ASSERT_EQUALS(low, 0.017453292f);
		TS_ASSERT_EQUALS(high, 3.0f);

		// the size gives the focal length again
		camera.setSize(100, 100);
		TS_ASSERT_DELTA(camera.focalLength(), 49.5 / tan(0.5), 1e-4);
		TS_ASSERT_EQUALS(camera.width(), 100);
	}

	void testPanGoesRoundAndTiltAndFieldOfViewStop() {
		using namespace QuickTimeVr;

		CubicCamera camera(64, 64);

		// seven radians are 0.7168 past a turn
		TS_ASSERT_EQUALS(camera.setView(7.0f, 0.0f, 0.0f), 0);
		TS_ASSERT_DELTA(camera.pan(), 7.0f - 6.2831855f, 1e-5f);
		TS_ASSERT_EQUALS(camera.fieldOfView(), 1.0f);
		TS_ASSERT_EQUALS(camera.setView(-1.0f, 0.0f, 0.0f), 0);
		TS_ASSERT_DELTA(camera.pan(), 6.2831855f - 1.0f, 1e-5f);

		// the tilt stops at the poles
		TS_ASSERT_EQUALS(camera.setView(0.0f, 2.0f, 1.0f), (int)kConstrainTiltHigh);
		TS_ASSERT_EQUALS(camera.tilt(), 1.5707964f);
		TS_ASSERT_EQUALS(camera.setView(0.0f, -2.0f, 1.0f), (int)kConstrainTiltLow);
		TS_ASSERT_EQUALS(camera.tilt(), -1.5707964f);

		// the field of view stops at its limits, and the focal length follows it
		TS_ASSERT_EQUALS(camera.setView(0.0f, 0.0f, 3.5f), (int)kConstrainFovMax);
		TS_ASSERT_EQUALS(camera.fieldOfView(), 3.0f);
		TS_ASSERT_DELTA(camera.focalLength(), 31.5 / tan(1.5), 1e-4);
		TS_ASSERT_EQUALS(camera.setView(0.0f, 0.0f, 0.001f), (int)kConstrainFovMin);
		TS_ASSERT_EQUALS(camera.fieldOfView(), 0.017453292f);

		// no field of view in the call keeps the one that the camera has
		TS_ASSERT_EQUALS(camera.setView(0.5f, 0.25f, 0.0f), 0);
		TS_ASSERT_EQUALS(camera.fieldOfView(), 0.017453292f);
	}

	// A tilt range is not kept as it is given: the limits of the tilt are the only ones that count.
	void testEveryTiltRangeIsTheWholeSphere() {
		using namespace QuickTimeVr;

		CubicCamera camera(64, 64);
		bool wrap;
		float panMin;
		float panMax;
		float tiltMin;
		float tiltMax;

		camera.setViewLimits(true, 0.0f, 6.2831855f, -0.5f, 0.5f);
		camera.getViewLimits(wrap, panMin, panMax, tiltMin, tiltMax);
		TS_ASSERT(wrap);
		TS_ASSERT_EQUALS(tiltMin, -1.5707964f);
		TS_ASSERT_EQUALS(tiltMax, 1.5707964f);
		camera.getTiltLimits(tiltMin, tiltMax);
		TS_ASSERT_EQUALS(tiltMin, -1.5707964f);

		// without the pan going round the poles are a unit in the last place short
		camera.setViewLimits(false, 1.0f, 3.0f, -0.5f, 0.5f);
		camera.getViewLimits(wrap, panMin, panMax, tiltMin, tiltMax);
		TS_ASSERT(!wrap);
		TS_ASSERT_EQUALS(panMin, 1.0f);
		TS_ASSERT_EQUALS(panMax, 3.0f);
		TS_ASSERT_EQUALS(tiltMin, -1.5707963f);
		TS_ASSERT_EQUALS(tiltMax, 1.5707963f);

		// the limits of the tilt narrow the view, by what the field of view needs
		camera.setViewLimits(true, 0.0f, 6.2831855f, -0.5f, 0.5f);
		camera.setTiltLimits(-0.5f, 0.5f);
		camera.setView(0.0f, 0.0f, 0.5f);
		TS_ASSERT_EQUALS(camera.setView(0.0f, 1.0f, 0.5f), (int)kConstrainTiltHigh);
		TS_ASSERT_DELTA(camera.tilt(), 0.5f - 0.25f, 1e-6f);
		TS_ASSERT_EQUALS(camera.setView(0.0f, -1.0f, 0.5f), (int)kConstrainTiltLow);
		TS_ASSERT_DELTA(camera.tilt(), -0.5f + 0.25f, 1e-6f);
		TS_ASSERT_DELTA(camera.tiltViewMax(), 0.25f, 1e-6f);
		TS_ASSERT_DELTA(camera.tiltViewMin(), -0.25f, 1e-6f);
	}

	// A pan that does not go round keeps the picture inside its range, and the field of view inside
	// the span of the range.
	void testPanThatDoesNotGoRoundIsHeldInsideItsRange() {
		using namespace QuickTimeVr;

		CubicCamera camera(64, 64);

		camera.setViewLimits(false, 1.0f, 2.0f, -0.5f, 0.5f);
		TS_ASSERT_EQUALS(camera.tanHalfPanSpan(), (float)tan(0.5));
		TS_ASSERT(camera.fieldOfViewMaximum() < 3.0f);
		TS_ASSERT(camera.fieldOfViewMaximum() > 0.5f);

		camera.setView(1.5f, 0.0f, 0.5f);
		TS_ASSERT_EQUALS(camera.setView(0.0f, 0.0f, 0.5f), (int)kConstrainPanLow);
		TS_ASSERT(camera.pan() > 1.0f);
		TS_ASSERT_EQUALS(camera.setView(5.0f, 0.0f, 0.5f), (int)kConstrainPanHigh);
		TS_ASSERT(camera.pan() < 2.0f);

		// a field of view that is wider than the pan range lets the view see is cut
		TS_ASSERT_EQUALS(camera.setView(1.5f, 0.0f, 2.9f) & (int)kConstrainFovMax, (int)kConstrainFovMax);
		TS_ASSERT_EQUALS(camera.fieldOfView(), camera.fieldOfViewMaximum());
	}

	void testFacesHaveTheOrientationsOfACube() {
		using namespace QuickTimeVr;

		CubicFace face;

		cubicDefaultFace(0, face);
		TS_ASSERT_EQUALS(face.w, 1.0f);
		TS_ASSERT_EQUALS(face.x, 0.0f);
		TS_ASSERT_EQUALS(face.aspect, 1.0f);
		cubicDefaultFace(1, face);
		TS_ASSERT_EQUALS(face.w, 0.70710677f);
		TS_ASSERT_EQUALS(face.y, -0.70710677f);
		cubicDefaultFace(2, face);
		TS_ASSERT_EQUALS(face.w, 0.0f);
		TS_ASSERT_EQUALS(face.y, 1.0f);
		cubicDefaultFace(5, face);
		TS_ASSERT_EQUALS(face.x, -0.70710677f);

		// the sixth face after the first is the identity again, and then the faces start again
		cubicDefaultFace(6, face);
		TS_ASSERT_EQUALS(face.w, 1.0f);
		TS_ASSERT_EQUALS(face.y, 0.0f);
		cubicDefaultFace(7, face);
		TS_ASSERT_EQUALS(face.w, 0.70710677f);
		TS_ASSERT_EQUALS(face.y, -0.70710677f);
	}

	// The first face is turned by nothing: its matrix takes a pixel to the ray through it, with the
	// middle of the face at the middle of the picture.
	void testMatrixOfAFaceThatIsNotTurned() {
		using namespace QuickTimeVr;

		CubicFace face;
		CubicMatrix matrix;

		cubicFaceMatrix(64, 64, face, matrix);

		static const float expected[9] = {-1.0f / 31.5f, 0.0f, 0.0f, 0.0f, 1.0f / 31.5f, 0.0f, 1.0f, -1.0f, 1.0f};

		for (int i = 0; i < 9; i++)
			TS_ASSERT_DELTA(matrix.m[i], expected[i], 1e-6f);

		// a quaternion that is not of unit length zooms: twice as long is four times the focal
		// length
		face.w = 2.0f;
		cubicFaceMatrix(64, 64, face, matrix);
		TS_ASSERT_DELTA(matrix.m[4], 1.0f / (4.0f * 31.5f), 1e-7f);
	}

	void testPointsAreOnTheFaceBeforeItsLastPixel() {
		using namespace QuickTimeVr;

		CubicMatrix identity;
		float x = 0.0f;
		float y = 0.0f;

		cubicIdentity(identity);
		TS_ASSERT(cubicProjectToFace(identity, 64, 64, 10.5f, 20.25f, x, y));
		TS_ASSERT_EQUALS(x, 10.5f);
		TS_ASSERT_EQUALS(y, 20.25f);
		TS_ASSERT(cubicProjectToFace(identity, 64, 64, 0.0f, 62.5f, x, y));

		// the pixels on the last row and column are not shown by the point, nor are the ones before
		// the first
		TS_ASSERT(!cubicProjectToFace(identity, 64, 64, 63.0f, 5.0f, x, y));
		TS_ASSERT(!cubicProjectToFace(identity, 64, 64, 5.0f, 63.0f, x, y));
		TS_ASSERT(!cubicProjectToFace(identity, 64, 64, -0.25f, 5.0f, x, y));

		// a face behind the eye is not shown
		CubicMatrix behind = identity;

		behind.m[8] = -1.0f;
		TS_ASSERT(!cubicProjectToFace(behind, 64, 64, 10.0f, 10.0f, x, y));

		// a matrix that cannot be inverted shows nothing
		CubicMatrix flat = identity;

		flat.m[4] = 0.0f;
		flat.m[1] = 0.0f;
		TS_ASSERT(!cubicProjectToFace(flat, 64, 64, 10.0f, 10.0f, x, y));
	}

	void testRandomCallsAreTheOnesOfTheOriginal() {
		static const int sizes[][2] = {{160, 120}, {320, 240}, {640, 480}, {100, 300}, {512, 512}, {64, 64}, {7, 5}, {1000, 20}};

		for (uint sequence = 0; sequence < ARRAYSIZE(QuickTimeVrCubicRefs::kCameraChains); sequence++) {
			Generator generator(1 + (uint32)sequence * 7919u);
			int size = generator.next() % 8;
			QuickTimeVr::CubicCamera camera(sizes[size][0], sizes[size][1]);
			uint64 chain = 0xcbf29ce484222325ull;

			for (int step = 0; step < 24; step++) {
				int op = generator.next() % 6;
				int result = 0;

				switch (op) {
				case 0: {
					bool wrap = generator.next() % 2 != 0;
					float panMin = pick(generator, -6.3, 3.0);
					float panMax = panMin + pick(generator, 0.1, 7.0);
					float tiltMin = pick(generator, -1.6, 0.2);
					float tiltMax = pick(generator, -0.2, 1.6);

					result = camera.setViewLimits(wrap, panMin, panMax, tiltMin, tiltMax);
					break;
				}

				case 1: {
					bool wrap = generator.next() % 2 != 0;
					float panMin = pick(generator, -6.3, 3.0);
					float panMax = panMin + pick(generator, 0.1, 7.0);

					camera.setPanLimits(wrap, panMin, panMax);
					break;
				}

				case 2: {
					float tiltMin = pick(generator, -1.7, 0.2);
					float tiltMax = pick(generator, -0.2, 1.7);

					result = camera.setTiltLimits(tiltMin, tiltMax);
					break;
				}

				case 3: {
					float fovMin = pick(generator, 0.0, 0.5);
					float fovMax = pick(generator, 0.3, 3.5);

					camera.setFieldOfViewLimits(fovMin, fovMax);
					break;
				}

				case 4: {
					float pan = pick(generator, -8.0, 8.0);
					float tilt = pick(generator, -2.0, 2.0);
					float fieldOfView = (generator.next() % 8 == 0) ? 0.0f : pick(generator, 0.0, 3.2);

					result = camera.setView(pan, tilt, fieldOfView);
					break;
				}

				default: {
					int width = 1 + (int)(generator.next() % 700);
					int height = 1 + (int)(generator.next() % 500);

					camera.setSize(width, height);
					break;
				}
				}

				chain = hashOfState(camera, result, chain);
			}

			TS_ASSERT_EQUALS(chain, QuickTimeVrCubicRefs::kCameraChains[sequence]);
		}
	}
};
