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
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_support.h"

// The sound of the movies whose sound track has an input that a modifier track gives the settings
// of the localization of the sound to, against what QuickTime played for them. QuickTime plays them
// as it plays the same sound without the input: the localization has no effect on what comes out.
//
// QUICKTIME_IMAP_REFS names the folder with imap_audio_300.tsv, imap_audio_412.tsv and
// imap_audio_502.tsv: for each movie, the rate of the device and the root mean square of the left
// and of the right channel in windows of 100 ms. The movies of the lines named "imap/" are in the
// folder that QUICKTIME_IMAP_MOVIES names. Without the variables the test passes at once.

class QuickTimeModernImapSoundTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSoundTest::Player Player;

	// How far a window may be from the reference: the sound starts at the time of the first task
	static const int kTolerance = 8;

	static void split(const Common::String &text, char separator, Common::Array<Common::String> &parts) {
		Common::String current;
		for (uint i = 0; i < text.size(); i++) {
			if (text[i] == separator) {
				parts.push_back(current);
				current.clear();
			} else {
				current += text[i];
			}
		}

		parts.push_back(current);
	}

	static void numbers(const Common::String &field, Common::Array<int> &values) {
		Common::Array<Common::String> parts;
		split(field, ' ', parts);

		// The first word names the channel
		for (uint i = 1; i < parts.size(); i++)
			values.push_back(atoi(parts[i].c_str()));
	}

	void check(QuickTime::Version version, const char *refsFile) {
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_REFS");
		const Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_MOVIES");
		if (references.empty() || movies.empty())
			return;

		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + refsFile, bytes))
			return;

		Common::Array<Common::String> lines;
		split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);

		uint compared = 0;
		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> fields;
			split(lines[i], '\t', fields);
			if (lines[i].empty() || lines[i][0] == '#' || fields.size() < 4 || !fields[0].hasPrefix("imap/"))
				continue;

			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(movies + "/" + (fields[0].c_str() + 5), file))
				continue;

			Common::Array<int> left, right;
			numbers(fields[2], left);
			numbers(fields[3], right);

			Player player(version);
			if (!player.open(file)) {
				TS_FAIL((fields[0] + " was not opened").c_str());
				continue;
			}

			player.start();
			Common::Array<int16> pcm = player.run((uint)(left.size() * 100));
			const uint window = (uint)atoi(fields[1].c_str()) / 10;
			TS_ASSERT_EQUALS(player.deviceRate(), (int)atoi(fields[1].c_str()));
			compared++;

			// The first window has the start of the sound, and the last the end of the movie
			for (uint w = 1; w + 1 < left.size() && (w + 1) * window * 2 <= pcm.size(); w++) {
				double l = 0, r = 0;
				for (uint k = 0; k < window; k++) {
					const double a = pcm[(w * window + k) * 2];
					const double b = pcm[(w * window + k) * 2 + 1];
					l += a * a;
					r += b * b;
				}

				const int ownLeft = (int)sqrt(l / window);
				const int ownRight = (int)sqrt(r / window);
				if (abs(ownLeft - left[w]) > kTolerance || abs(ownRight - right[w]) > kTolerance) {
					TS_FAIL(Common::String::format("%s, window %u: %d and %d, expected %d and %d", fields[0].c_str(), w, ownLeft, ownRight, left[w],
						right[w]).c_str());
					break;
				}
			}
		}

		TS_ASSERT(compared > 0u);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_sound_of_3_0_with_a_localization_is_the_one_of_the_original() {
		check(QuickTime::kVersion3_0, "imap_audio_300.tsv");
	}

	void test_the_sound_of_4_1_2_with_a_localization_is_the_one_of_the_original() {
		check(QuickTime::kVersion4_12, "imap_audio_412.tsv");
	}

	void test_the_sound_of_5_02_with_a_localization_is_the_one_of_the_original() {
		check(QuickTime::kVersion5_02, "imap_audio_502.tsv");
	}
};
