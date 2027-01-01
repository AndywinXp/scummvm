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
#include "video/quicktime/vr/cubic.h"

// The view of a cube against the original engine: the node is entered as the media of the original
// enters it, and random calls of the view are made again from a seed; the original gave the chain
// of what the view answered, and what limits and view it kept, for every sequence.
class QuickTimeVrCubicViewTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrCubicTest::Generator Generator;

	struct Template {
		double panMin;
		double panMax;
		double tiltMin;
		double tiltMax;
		double fovMin;
		double fovMax;
		double defaultPan;
		double defaultTilt;
		double defaultFov;
		int constraintMask;
		double constraints[3][2];
	};

	static const Template &templateAt(uint index) {
		static const Template kTemplates[5] = {
			{0, 360, -90, 90, 5, 120, 0, 0, 90, 0, {{0, 0}, {0, 0}, {0, 0}}},
			{20, 200, -30, 60, 10, 90, 100, 10, 40, 0, {{0, 0}, {0, 0}, {0, 0}}},
			{-90, 90, -45, 45, 5, 60, 0, 0, 30, 0, {{0, 0}, {0, 0}, {0, 0}}},
			{0, 360, -60, 60, 5, 120, 0, 0, 60, 7, {{30, 300}, {-20, 20}, {10, 60}}},
			{0, 180, -90, 90, 5, 100, 90, 0, 50, 0, {{0, 0}, {0, 0}, {0, 0}}}
		};

		return kTemplates[index];
	}

	static float pick(Generator &generator, double low, double high) {
		return (float)(low + (high - low) * (double)(generator.next() % 100001) / 100000.0);
	}

	// The conversion of a release that folds the factor into one constant.
	static float folded(double degrees) {
		return (float)(degrees * 0.017453292519943334);
	}

	static void fill(const Template &node, QuickTimeVr::PanoramaSample &sample) {
		sample.cubic = true;
		sample.panoramaType = MKTAG('c', 'u', 'b', 'e');
		sample.minPan = folded(node.panMin);
		sample.maxPan = folded(node.panMax);
		sample.minTilt = folded(node.tiltMin);
		sample.maxTilt = folded(node.tiltMax);
		sample.minFieldOfView = folded(node.fovMin);
		sample.maxFieldOfView = folded(node.fovMax);
		sample.defaultPan = folded(node.defaultPan);
		sample.defaultTilt = folded(node.defaultTilt);
		sample.defaultFieldOfView = folded(node.defaultFov);
		sample.constraintMask = (uint8)node.constraintMask;
		for (int i = 0; i < 3; i++) {
			sample.constraintMin[i] = folded(node.constraints[i][0]);
			sample.constraintMax[i] = folded(node.constraints[i][1]);
		}
	}

	static uint64 record(const QuickTimeVr::CubicView &view, int result, uint64 chain) {
		using QuickTimeVrCubicTest::bitsOf;

		float panMin;
		float panMax;
		float tiltMin;
		float tiltMax;
		float fovMin;
		float fovMax;

		view.getConstraints(QuickTimeVr::kViewPan, panMin, panMax);
		view.getConstraints(QuickTimeVr::kViewTilt, tiltMin, tiltMax);
		view.getConstraints(QuickTimeVr::kViewFieldOfView, fovMin, fovMax);

		QuickTimeVr::ViewState state = view.viewState();
		uint32 words[14] = {(uint32)result, bitsOf(state.pan), bitsOf(state.tilt), bitsOf(state.fieldOfView), bitsOf(panMin), bitsOf(panMax), bitsOf(tiltMin),
		                    bitsOf(tiltMax), bitsOf(fovMin), bitsOf(fovMax), view.constraintStatus(), 0, 0, 0};

		return QuickTimeVrCubicTest::hashBytes((const byte *)words, sizeof(words), chain);
	}

public:
	void testCallsAreTheOnesOfTheOriginal() {
		static const int sizes[][2] = {{160, 120}, {320, 240}, {640, 480}, {100, 300}, {512, 512}, {64, 64}, {7, 5}, {1000, 20}};
		QuickTime::Version version = QuickTime::kVersion5_02;

		for (uint sequence = 0; sequence < ARRAYSIZE(QuickTimeVrCubicRefs::kViewChains); sequence++) {
			Generator generator(1 + (uint32)sequence * 104729u);

			generator.next();
			generator.next();
			generator.next();

			const Template &node = templateAt(generator.next() % 5);
			int size = generator.next() % 8;
			QuickTimeVr::NodeData data;

			fill(node, data.panorama);

			QuickTimeVr::CubicView view(version, data);
			uint64 chain = 0xcbf29ce484222325ull;

			view.setViewSize(sizes[size][0], sizes[size][1]);
			chain = record(view, 0, chain);
			for (int step = 0; step < 20; step++) {
				int op = generator.next() % 6;
				int result = 0;

				switch (op) {
				case 0:
					result = view.setPan(pick(generator, -8.0, 8.0)) != QuickTimeVr::kErrNone;
					break;

				case 1:
					result = view.setTilt(pick(generator, -2.0, 2.0)) != QuickTimeVr::kErrNone;
					break;

				case 2:
					result = view.setFieldOfView(pick(generator, 0.0, 3.2)) != QuickTimeVr::kErrNone;
					break;

				case 3: {
					int kind = generator.next() % 3;
					float low = pick(generator, -6.3, 3.0);
					float high = low + pick(generator, 0.1, 7.0);

					if (kind == 1) {
						low = pick(generator, -1.7, 0.2);
						high = pick(generator, -0.2, 1.7);
					} else if (kind == 2) {
						low = pick(generator, 0.0, 0.5);
						high = pick(generator, 0.3, 3.5);
					}

					view.setConstraints(kind == 0 ? QuickTimeVr::kViewPan : (kind == 1 ? QuickTimeVr::kViewTilt : QuickTimeVr::kViewFieldOfView), low, high);
					break;
				}

				case 4: {
					int width = 1 + (int)(generator.next() % 700);
					int height = 1 + (int)(generator.next() % 500);

					view.setViewSize(width, height);
					break;
				}

				default:
					view.resetToDefaults();
					break;
				}

				chain = record(view, result, chain);
			}

			TS_ASSERT_EQUALS(chain, QuickTimeVrCubicRefs::kViewChains[sequence]);
		}
	}
};
