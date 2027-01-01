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

#include "common/stream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_support.h"

// The sound of the movies of the corpus against what the original gave its sound hardware for them,
// for the three releases: the PCM of the stream from its first frame that is not silence, for the
// number of frames that the recorded PCM has.
//
// The original does not play a movie the same way every time. It starts a few milliseconds after
// the movie does, and by how many depends on the run; and in 4.1.2 and 5.02 it sometimes keeps the
// sound that was prepared before the start and cuts it, and sometimes prepares it again at the
// first task. A movie therefore matches when one of the starts that the library can make (the first
// task late by 0 to 11 milliseconds, the preparation kept or made again) gives the PCM of a
// reference.
//
// Two kinds of references are read. QUICKTIME_REFERENCE_DIR names the folder with pcm_300.tsv,
// pcm_412.tsv and pcm_502.tsv (movie, release, start, milliseconds, rate, channels, bits, frames,
// md5, status): the PCM that the original gave most often. QUICKTIME_MSOUND_REFS names a folder
// with refs_300.tsv, refs_412.tsv and refs_502.tsv (movie, frames, md5, runs): every PCM that six
// runs of the original gave. Without QUICKTIME_TEST_MOVIES and a folder of references the tests
// pass at once.
//
// What the library does not reproduce, and the test reports for the movies that match no reference:
//  - audio/snd_mace6_extracted.mov in 4.1.2 and 5.02: its track has variable compression, which the
//    sound handler does not play;
//  - the movies of 8 kHz that 4.1.2 and 5.02 convert to 44100 Hz: the filter of the original reads
//    one frame past the end of every block of sound that it is given, where it finds 0, and the
//    blocks of the original do not end where those of the library do; a few frames of some 50000
//    differ by 1 for that;
//  - an edit of rate 0 (a frozen picture): the sound of the original stays on one value, the first
//    frame of the edit, to the end of the movie, where the library is silent for the length of the
//    edit and then goes on;
//  - a track of many short edits: the original cuts the start of an entry that it was late to start
//    (55 ms of the third edit of the movie of the corpus), which depends on when its tasks ran; the
//    library plays the edits on the timeline of the movie.

class QuickTimeModernSoundReferenceTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSoundTest::Player Player;

	struct Row {
		Common::String movie;
		uint32 frames;
		Common::String md5;
		Common::String status;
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

	static bool readLines(const Common::String &path, Common::Array<Common::Array<Common::String> > &rows) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::Array<Common::String> lines;
		split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);
		for (uint i = 0; i < lines.size(); i++) {
			if (lines[i].empty() || lines[i][0] == '#')
				continue;

			Common::Array<Common::String> fields;
			split(lines[i], '\t', fields);
			rows.push_back(fields);
		}

		return true;
	}

	static const char *releaseSuffix(QuickTime::Version version) {
		return version == QuickTime::kVersion3_0 ? "300" : version == QuickTime::kVersion4_12 ? "412" : "502";
	}

	// The PCM of a movie that the library plays when the first task comes late by a number of
	// milliseconds: from the first frame that is not silent, for as many frames as the longest
	// reference asks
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

		// the frames of silence before the first sound are not part of the recorded PCM; a PCM that
		// is all silence is left as it is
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

	static Common::String md5Of(const Common::Array<int16> &pcm, uint32 frames) {
		return QuickTimeModernSoundTest::md5OfSamples(pcm.data(), frames * 2);
	}

	// Compare the movies of the lists of references; answers the movies that no start reproduced
	// and how many movies there are
	static void compare(QuickTime::Version version, const char *pcmFile, const char *refsFile, Common::Array<Common::String> &missed, uint &compared) {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR");
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MSOUND_REFS");

		// movie -> the frames asked and the hashes that are accepted for them
		Common::Array<Row> rows;
		Common::Array<Common::Array<Common::String> > lines;
		if (!references.empty() && readLines(references + "/" + pcmFile, lines)) {
			for (uint i = 0; i < lines.size(); i++) {
				if (lines[i].size() < 10 || lines[i][2] != "0")
					continue;

				Row row;
				row.movie = lines[i][0];
				row.frames = (uint32)atoi(lines[i][7].c_str());
				row.md5 = lines[i][8];
				row.status = lines[i][9];
				if (row.status == "unstable" || row.md5 == "-")
					continue;

				rows.push_back(row);
			}
		}

		lines.clear();
		if (!refs.empty() && readLines(refs + "/" + refsFile, lines)) {
			for (uint i = 0; i < lines.size(); i++) {
				if (lines[i].size() < 3)
					continue;

				Row row;
				row.movie = lines[i][0];
				row.frames = (uint32)atoi(lines[i][1].c_str());
				row.md5 = lines[i][2];
				row.status = "run";
				rows.push_back(row);
			}
		}

		Common::Array<Common::String> movies;
		for (uint i = 0; i < rows.size(); i++) {
			bool known = false;
			for (uint j = 0; j < movies.size(); j++)
				known = known || movies[j] == rows[i].movie;

			if (!known)
				movies.push_back(rows[i].movie);
		}

		const int deviceRate = version == QuickTime::kVersion3_0 ? 22050 : 44100;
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
				if (!play(version, file, attempt / 2, 1 + (int)(attempt % 2), (uint)((uint64)longest * 1000 / (uint)deviceRate) + 300, pcm))
					break;

				for (uint i = 0; i < rows.size(); i++) {
					if (rows[i].movie != movies[m])
						continue;

					if (pcm.size() >= 2 * rows[i].frames && md5Of(pcm, rows[i].frames) == rows[i].md5)
						any = true;
				}
			}

			if (!any)
				missed.push_back(movies[m]);
		}
	}

	// Every movie has to match a reference but the ones that are known not to, and only with both
	// kinds of references, because the first kind alone holds the one way that the original played
	// a movie most often and some movies played another way as often.
	void check(QuickTime::Version version, const char *pcmFile, const char *refsFile, const char *const *knownMisses, uint knownCount) {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		Common::Array<Common::String> missed;
		uint compared = 0;
		compare(version, pcmFile, refsFile, missed, compared);
		if (compared == 0)
			return;

		Common::String report;
		const bool complete = !QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR").empty() &&
			!QuickTimeAtomsFiles::environmentValue("QUICKTIME_MSOUND_REFS").empty();
		for (uint i = 0; i < missed.size(); i++) {
			bool known = false;
			for (uint j = 0; j < knownCount; j++)
				known = known || missed[i] == knownMisses[j];

			report += "  " + missed[i] + (known ? " (known)\n" : "\n");
			if (complete && !known)
				TS_FAIL((Common::String(releaseSuffix(version)) + ": " + missed[i] + " does not match the original").c_str());
		}

		TS_WARN(Common::String::format("release %s: %u of %u movies are the PCM of the original; the others:\n%s", releaseSuffix(version),
			compared - missed.size(), compared, report.c_str()).c_str());
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_pcm_of_3_0_is_the_one_of_the_original() {
		static const char *const knownMisses[] = {"structure/edit_many_segments.mov", "structure/edit_rate_zero_freeze.mov"};
		check(QuickTime::kVersion3_0, "pcm_300.tsv", "refs_300.tsv", knownMisses, ARRAYSIZE(knownMisses));
	}

	void test_the_pcm_of_4_1_2_is_the_one_of_the_original() {
		static const char *const knownMisses[] = {"audio/snd_alaw_mono_8k.mov", "audio/snd_mace6_extracted.mov", "audio/snd_ulaw_mono_8k.mov",
			"real_content/real_smc_alaw_8k.mov", "structure/edit_many_segments.mov", "structure/edit_rate_zero_freeze.mov"};
		check(QuickTime::kVersion4_12, "pcm_412.tsv", "refs_412.tsv", knownMisses, ARRAYSIZE(knownMisses));
	}

	void test_the_pcm_of_5_02_is_the_one_of_the_original() {
		static const char *const knownMisses[] = {"audio/snd_alaw_mono_8k.mov", "audio/snd_mace6_extracted.mov", "audio/snd_ulaw_mono_8k.mov",
			"real_content/real_smc_alaw_8k.mov", "structure/edit_many_segments.mov", "structure/edit_rate_zero_freeze.mov"};
		check(QuickTime::kVersion5_02, "pcm_502.tsv", "refs_502.tsv", knownMisses, ARRAYSIZE(knownMisses));
	}
};
