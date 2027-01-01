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
#include "common/stream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_support.h"

// A movie whose sound track has variable compression: its samples are groups of 170 packets of
// MACE 6:1 and the sample tables give the duration of each group in frames. The original QuickTime
// plays it from 4.1.2 and not in 3.0. The PCM that the original gave its sound hardware for the
// corpus movie audio/snd_mace6_extracted.mov (the MD5 of the frames from the first one that is not
// silence, 44100 and 114615 frames, the same in every run of the original) is compared with what
// the library plays; the movie is read from the folder of QUICKTIME_TEST_MOVIES, and the tests pass
// at once without it.

class QuickTimeModernSoundVariableCompressionTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSoundTest::Player Player;

	static const char *kMovie() { return "audio/snd_mace6_extracted.mov"; }
	static const char *kFirstSecond() { return "9b5ce9221cc589138ad7850a968be5c5"; }
	static const char *kWholeSound() { return "777ca20be87e1d841f36a7e2bca293c0"; }

	// What the library plays when the first task comes late by a number of milliseconds, from the
	// first frame that is not silent
	static bool play(QuickTime::Version version, const Common::Array<byte> &file, uint32 delay, int prepares, Common::Array<int16> &pcm) {
		Player player(version);
		if (!player.open(file))
			return false;

		player.start(player.movie->preferredRate(), prepares);
		pcm = player.run(3500, delay);
		uint first = 0;
		while (first * 2 + 1 < pcm.size() && pcm[first * 2] == 0 && pcm[first * 2 + 1] == 0)
			first++;

		if (first > 0 && first * 2 + 1 < pcm.size()) {
			Common::Array<int16> cut;
			for (uint i = first * 2; i < pcm.size(); i++)
				cut.push_back(pcm[i]);

			pcm = cut;
		}

		return true;
	}

	static bool playsLikeTheOriginal(QuickTime::Version version, const Common::Array<byte> &file) {
		for (uint32 attempt = 0; attempt < 24; attempt++) {
			Common::Array<int16> pcm;
			if (!play(version, file, attempt / 2, 1 + (int)(attempt % 2), pcm))
				return false;

			if (pcm.size() >= 2 * 114615 && QuickTimeModernSoundTest::md5OfSamples(pcm.data(), 2 * 44100) == kFirstSecond() &&
					QuickTimeModernSoundTest::md5OfSamples(pcm.data(), 2 * 114615) == kWholeSound())
				return true;
		}

		return false;
	}

	static bool readMovie(Common::Array<byte> &file) {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		return !corpus.empty() && QuickTimeAtomsFiles::readWholeFile(corpus + "/" + kMovie(), file);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_sound_of_4_1_2_is_the_one_of_the_original() {
		Common::Array<byte> file;
		if (!readMovie(file))
			return;

		TS_ASSERT(playsLikeTheOriginal(QuickTime::kVersion4_12, file));
	}

	void test_the_sound_of_5_02_is_the_one_of_the_original() {
		Common::Array<byte> file;
		if (!readMovie(file))
			return;

		TS_ASSERT(playsLikeTheOriginal(QuickTime::kVersion5_02, file));
	}

	void test_3_0_does_not_play_the_sound() {
		Common::Array<byte> file;
		if (!readMovie(file))
			return;

		Common::Array<int16> pcm;
		TS_ASSERT(play(QuickTime::kVersion3_0, file, 0, 1, pcm));
		for (uint i = 0; i < pcm.size(); i++) {
			if (pcm[i] != 0) {
				TS_FAIL("a sample is not silent");
				break;
			}
		}
	}
};
