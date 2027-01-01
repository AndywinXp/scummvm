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

#include "common/util.h"

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/runtime.h"

// The display depths of the six releases: which ones a runtime is made for, and that a movie that
// plays through the player of QuickTime VR still gives a picture at the depths below 8 bits.
class QuickTimeRuntimeDepthsTestSuite : public CxxTest::TestSuite {
	static const QuickTime::Version *releases() {
		static const QuickTime::Version kReleases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12,
				QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return kReleases;
	}

	static const uint *depths() {
		static const uint kDepths[] = {1, 2, 4, 8, 15, 16, 24, 32};
		return kDepths;
	}

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void testEveryReleaseWorksAtEveryDepth() {
		for (uint r = 0; r < 6; r++) {
			for (uint d = 0; d < 8; d++) {
				TS_ASSERT(QuickTime::Runtime::supportsDepth(releases()[r], depths()[d]));

				QuickTime::Options options;
				options.display = QuickTime::DisplayModel::forDepth(depths()[d]);
				QuickTime::Runtime *runtime = QuickTime::Runtime::create(releases()[r], options);
				TS_ASSERT(runtime != nullptr);
				TS_ASSERT_EQUALS(runtime ? runtime->version() : QuickTime::kVersion1_1, runtime ? releases()[r] : QuickTime::kVersion1_1);
				delete runtime;
			}
		}
	}

	void testNoOtherDepthIsSupported() {
		static const uint kOthers[] = {0, 3, 5, 7, 12, 17, 31, 33, 48, 64};

		for (uint r = 0; r < 6; r++) {
			for (uint d = 0; d < ARRAYSIZE(kOthers); d++) {
				TS_ASSERT(!QuickTime::Runtime::supportsDepth(releases()[r], kOthers[d]));

				QuickTime::Options options;
				options.display.depth = (uint8)kOthers[d];
				TS_ASSERT(QuickTime::Runtime::create(releases()[r], options) == nullptr);
			}
		}
	}

	void testNoDepthIsSupportedForAReleaseThatDoesNotExist() {
		TS_ASSERT(!QuickTime::Runtime::supportsDepth((QuickTime::Version)0, 32));
		TS_ASSERT(!QuickTime::Runtime::supportsDepth((QuickTime::Version)250, 8));
		TS_ASSERT(!QuickTime::Runtime::supportsDepth((QuickTime::Version)999, 24));
	}

	// The panorama of the first format is drawn at 1, 2 and 4 bits too: the player makes a true
	// colour picture and the display reduces it to its colours
	void testAPanoramaOfQuickTime212IsDrawnAtTheLowDepths() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty())
			return;

		static const uint kLow[] = {1, 2, 4, 8};

		for (uint d = 0; d < ARRAYSIZE(kLow); d++) {
			QuickTimeVrGlueTest::Rig rig(QuickTime::kVersion2_12, kLow[d]);
			QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", "qt2.12_qtvr32/QTVR/CORRIDOR.MOV");
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			TS_ASSERT_EQUALS(picture->w, 320);
			TS_ASSERT_EQUALS(picture->h, 240);
			TS_ASSERT(picture->getPixels() != nullptr);
			TS_ASSERT_EQUALS(picture->format.bytesPerPixel, 1);
			TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*picture) > (1u << kLow[d]) / 4);
		}
	}

private:
	QuickTimeVrGlueTest::GlueWorld *_world;
};
