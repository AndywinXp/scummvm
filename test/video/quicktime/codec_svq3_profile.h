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

// The first header of a runner decides what common/forbidden.h allows, and codec_svq3_corpus.h
// reads environment variables.
#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/component/legacy_manager.h"

/**
 * Tests how Sorenson Video 3 is listed among the built-in codecs: it belongs to QuickTime 5 and to
 * no earlier release.
 */
class QuickTimeCodecSvq3ProfileTestSuite : public CxxTest::TestSuite {
public:
	void test_the_profile_is_listed() {
		const QuickTime::CodecProfile *profile = QuickTime::findBuiltinProfile(MKTAG('S', 'V', 'Q', '3'));
		TS_ASSERT(profile != nullptr);
		if (!profile)
			return;

		TS_ASSERT_EQUALS(Common::String(profile->name), "Sorenson Video 3");
		TS_ASSERT(profile->alwaysRaw);
		TS_ASSERT_EQUALS(profile->wantedPixelSize, 32);
		TS_ASSERT(profile->releaseMask & QuickTime::kProfileWrapped);
		TS_ASSERT_EQUALS(profile->nativeFormat, Graphics::PixelFormat::createFormatARGB32());
	}

	void test_the_profile_is_for_one_release_only() {
		const QuickTime::CodecProfile *profile = QuickTime::findBuiltinProfile(MKTAG('S', 'V', 'Q', '3'));
		TS_ASSERT(profile != nullptr);
		if (!profile)
			return;

		// the releases before QuickTime 5 are numbered 0 to 2 in the table, and this codec comes
		// after all of them
		TS_ASSERT(profile->minVersion > 2);
		TS_ASSERT_EQUALS(profile->minVersion, profile->maxVersion);
	}

	void test_the_older_codecs_are_still_found() {
		static const char kTags[][5] = {"cvid", "rpza", "rle ", "smc ", "raw "};
		for (uint i = 0; i < ARRAYSIZE(kTags); i++) {
			const QuickTime::CodecProfile *profile = QuickTime::findBuiltinProfile(MKTAG(kTags[i][0], kTags[i][1], kTags[i][2], kTags[i][3]));
			TS_ASSERT(profile != nullptr);
			if (profile)
				TS_ASSERT(profile->maxVersion <= 2);
		}
	}

	void test_the_earlier_releases_do_not_get_it() {
		static const QuickTime::Version kVersions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (uint i = 0; i < ARRAYSIZE(kVersions); i++) {
			const QuickTime::Version version = kVersions[i];
			QuickTimeLegacy::ComponentManager manager(version);
			TS_ASSERT_EQUALS(QuickTime::registerBuiltinCodecs(manager, kVersions[i]), 5u);
			TS_ASSERT_EQUALS(manager.count(QuickTime::ComponentDescription(MKTAG('d', 'c', 'm', 'p'), MKTAG('S', 'V', 'Q', '3'), 0)), 0u);
		}
	}

	void test_the_list_of_the_legacy_engine_is_not_used_by_quicktime_5() {
		const QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeLegacy::ComponentManager manager(version);
		TS_ASSERT_EQUALS(QuickTime::registerBuiltinCodecs(manager, QuickTime::kVersion5_02), 0u);
		TS_ASSERT_EQUALS(manager.count(QuickTime::ComponentDescription(MKTAG('d', 'c', 'm', 'p'), MKTAG('S', 'V', 'Q', '3'), 0)), 0u);
	}
};
