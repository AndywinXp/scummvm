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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/stream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_support.h"

// The sound of the AVI files of the corpus against what the original QuickTime engine gave its
// sound hardware for them: the PCM of the stream from its first frame that is not silence, for 1
// and 2.5 seconds. QUICKTIME_AVI_REFS names the folder with pcm_avi_412.tsv and pcm_avi_502.tsv
// (movie, frames, md5, runs that gave it): every PCM that four runs of the original gave. The
// original starts the sound a few milliseconds after the movie, by an amount that changes from run
// to run, and in these releases it sometimes keeps the sound prepared before the start and cuts it
// and sometimes prepares it again at the first task, so a movie matches when one of the starts that
// the library can make gives the PCM of a run. Without QUICKTIME_TEST_MOVIES and the folder of
// references the tests pass at once.
//
// What the library does not reproduce, and the test lists as known: the u-law file is at 8000 Hz,
// which the original converts to the rate of the device with a filter that the sound tests of the
// movies of the corpus list as a difference too. The two ADPCM files are in the list as well; the
// library decodes both formats. The file of raw 24 bit video is not here because the original stops
// in the middle of the run, so that it gives no PCM.
class QuickTimeModernAviSoundTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSoundTest::Player Player;

	struct Row {
		Common::String movie;
		uint32 frames;
		Common::String md5;
	};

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

	static bool readRows(const Common::String &path, Common::Array<Row> &rows) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::Array<Common::String> lines;
		split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);
		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> fields;
			split(lines[i], '\t', fields);
			if (lines[i].empty() || lines[i][0] == '#' || fields.size() < 3)
				continue;

			Row row;
			row.movie = fields[0];
			row.frames = (uint32)atoi(fields[1].c_str());
			row.md5 = fields[2];
			rows.push_back(row);
		}

		return true;
	}

	// The PCM of a movie that the library plays when the first task comes late by a number of
	// milliseconds: from the first frame that is not silent
	static bool play(QuickTime::Version version, const Common::Array<byte> &file, uint32 delay, int prepares, uint ms, Common::Array<int16> &pcm) {
		Player player(version);
		if (!player.open(file))
			return false;

		for (uint i = 0; i < player.movie->trackCount(); i++) {
			if (player.movie->trackAt(i)->media().info().type != MKTAG('s', 'o', 'u', 'n'))
				player.movie->trackAt(i)->setEnabled(false);
		}

		player.start(player.movie->preferredRate(), prepares);
		pcm = player.run(ms, delay);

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

	static void compare(QuickTime::Version version, const char *refsFile, const char *const *known, uint knownCount, Common::String &report, uint &compared,
			uint &matched) {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_AVI_REFS");
		if (corpus.empty() || refs.empty())
			return;

		Common::Array<Row> rows;
		if (!readRows(refs + "/" + refsFile, rows))
			return;

		Common::Array<Common::String> movies;
		for (uint i = 0; i < rows.size(); i++) {
			bool seen = false;
			for (uint j = 0; j < movies.size(); j++)
				seen = seen || movies[j] == rows[i].movie;

			if (!seen)
				movies.push_back(rows[i].movie);
		}

		for (uint m = 0; m < movies.size(); m++) {
			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + movies[m], file))
				continue;

			uint32 longest = 0;
			for (uint i = 0; i < rows.size(); i++) {
				if (rows[i].movie == movies[m] && rows[i].frames > longest)
					longest = rows[i].frames;
			}

			compared++;
			bool any = false;
			for (uint32 attempt = 0; attempt < 24 && !any; attempt++) {
				Common::Array<int16> pcm;
				if (!play(version, file, attempt / 2, 1 + (int)(attempt % 2), (uint)((uint64)longest * 1000 / 44100) + 300, pcm))
					break;

				for (uint i = 0; i < rows.size(); i++) {
					if (rows[i].movie == movies[m] && pcm.size() >= 2 * rows[i].frames &&
							QuickTimeModernSoundTest::md5OfSamples(pcm.data(), rows[i].frames * 2) == rows[i].md5)
						any = true;
				}
			}

			if (any) {
				matched++;
				continue;
			}

			bool isKnown = false;
			for (uint j = 0; j < knownCount; j++)
				isKnown = isKnown || movies[m] == known[j];

			report += "  " + movies[m] + (isKnown ? " (known)\n" : "\n");
			if (!isKnown)
				TS_FAIL((Common::String("release ") + (version == QuickTime::kVersion4_12 ? "4.1.2" : "5.02") + ": " + movies[m] +
					" does not match the sound of the original").c_str());
		}
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_sound_of_the_avi_files_of_4_1_2_is_the_pcm_of_the_original() {
		static const char *const known[] = {"avi/audio_adpcm_ima_wav.avi", "avi/audio_adpcm_ms.avi", "avi/audio_ulaw.avi"};
		Common::String report;
		uint compared = 0, matched = 0;
		compare(QuickTime::kVersion4_12, "pcm_avi_412.tsv", known, ARRAYSIZE(known), report, compared, matched);
		if (compared)
			TS_WARN(Common::String::format("4.1.2: %u of %u AVI files give the PCM of the original; the others:\n%s", matched, compared,
				report.c_str()).c_str());
	}

	void test_the_sound_of_the_avi_files_of_5_02_is_the_pcm_of_the_original() {
		static const char *const known[] = {"avi/audio_adpcm_ima_wav.avi", "avi/audio_adpcm_ms.avi", "avi/audio_ulaw.avi"};
		Common::String report;
		uint compared = 0, matched = 0;
		compare(QuickTime::kVersion5_02, "pcm_avi_502.tsv", known, ARRAYSIZE(known), report, compared, matched);
		if (compared)
			TS_WARN(Common::String::format("5.02: %u of %u AVI files give the PCM of the original; the others:\n%s", matched, compared,
				report.c_str()).c_str());
	}
};
