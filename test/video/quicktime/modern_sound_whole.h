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

#include "common/md5.h"
#include "common/memstream.h"
#include "common/stream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_support.h"

// The sound of a whole movie against what the original gave its sound hardware for the same movie,
// for the three releases.
//
// The original plays the movie in real time and its device is handed the sound as it plays: a
// silence is not handed anything, so what is compared is the content, the frames that are left when
// the stretches of 64 frames or more that are zero in both channels are taken out, from the first
// frame that is not silent to the last. The original does not play a movie the same way every time:
// it starts a few milliseconds after the movie does, by an amount that changes from run to run, and
// in 4.1.2 and 5.02 it sometimes keeps the sound that was prepared before the start and cuts it,
// and sometimes prepares it again at the first task. A row of the references is one way that the
// original played a movie (the number of runs that gave it is in the row), with the start that the
// library has to be given to play it the same way: the milliseconds of the first task and how many
// times the movie is prepared.
//
// QUICKTIME_SOUND_WHOLE names the folder with whole_300.tsv, whole_412.tsv and whole_502.tsv
// (movie, start, duration, status, runs, frames, md5, anchor, delay, prepares, cuts, note). The
// movie of a row is in the folder named by QUICKTIME_TEST_MOVIES, QUICKTIME_ORIGINAL_MOVIES or
// QUICKTIME_REAL_MOVIES, chosen by the first part of the name of the row, and the hand made movies
// (synth/) are built here. A row whose movie is not there is skipped, and without the folder of
// references the tests pass at once.
//
// A row of status `equal` has to give the content of the original. A row of status `differs` is a
// movie that does not: its note says why, and the test fails when the library comes to play it like
// the original, so that the note is looked at again.

namespace QuickTimeModernSoundWholeTest {

typedef QuickTimeModernSoundTest::Bytes Bytes;
typedef QuickTimeTestAtoms::EditSpec EditSpec;

// The least run of frames that are zero in both channels that is not content
const uint kSilenceRun = 64;

// The frames of the window that finds where the content of the original starts in ours
const uint kAnchorFrames = 32;

struct Cut {
	uint32 position;  // In the content of the original.
	uint32 size;      // The frames of ours that the original lacks there.
};

struct Row {
	Common::String movie;
	int32 start;
	uint32 duration;
	bool equal;
	uint32 runs;
	uint32 frames;
	Common::String md5;
	Common::String anchor;
	uint32 delay;
	int prepares;
	Common::Array<Cut> cuts;
	Common::String note;

	Row() : start(0), duration(0), equal(true), runs(0), frames(0), delay(0), prepares(1) {}
};

inline void split(const Common::String &text, char separator, Common::Array<Common::String> &parts) {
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

inline bool readRows(const Common::String &path, Common::Array<Row> &rows) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return false;

	Common::Array<Common::String> lines;
	split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);
	for (uint i = 0; i < lines.size(); i++) {
		if (lines[i].empty() || lines[i][0] == '#')
			continue;

		Common::Array<Common::String> f;
		split(lines[i], '\t', f);
		if (f.size() < 12)
			continue;

		Row row;
		row.movie = f[0];
		row.start = atoi(f[1].c_str());
		row.duration = (uint32)atoi(f[2].c_str());
		row.equal = f[3] == "equal";
		row.runs = (uint32)atoi(f[4].c_str());
		row.frames = (uint32)atoi(f[5].c_str());
		row.md5 = f[6];
		row.anchor = f[7];
		row.delay = (uint32)atoi(f[8].c_str());
		row.prepares = atoi(f[9].c_str());
		row.note = f[11];
		if (f[10] != "-") {
			Common::Array<Common::String> cuts;
			split(f[10], ';', cuts);
			for (uint c = 0; c < cuts.size(); c++) {
				Common::Array<Common::String> pair;
				split(cuts[c], ':', pair);
				if (pair.size() == 2) {
					Cut cut;
					cut.position = (uint32)atoi(pair[0].c_str());
					cut.size = (uint32)atoi(pair[1].c_str());
					row.cuts.push_back(cut);
				}
			}
		}

		rows.push_back(row);
	}

	return true;
}

inline int hexValue(char c) {
	return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0;
}

// The frames of a window as 16 bit numbers: little endian, two numbers a frame, in hexadecimal
inline Common::Array<int16> anchorOf(const Common::String &hex) {
	Common::Array<int16> out;
	for (uint i = 0; i + 3 < hex.size(); i += 4) {
		const uint low = (uint)(hexValue(hex[i]) << 4 | hexValue(hex[i + 1]));
		const uint high = (uint)(hexValue(hex[i + 2]) << 4 | hexValue(hex[i + 3]));
		out.push_back((int16)(uint16)(low | high << 8));
	}

	return out;
}

// Take out the runs of frames that are zero in both channels, kSilenceRun frames or longer
inline Common::Array<int16> squeeze(const Common::Array<int16> &pcm) {
	Common::Array<int16> out;
	const uint frames = pcm.size() / 2;
	uint i = 0;
	while (i < frames) {
		if (pcm[2 * i] != 0 || pcm[2 * i + 1] != 0) {
			out.push_back(pcm[2 * i]);
			out.push_back(pcm[2 * i + 1]);
			i++;
			continue;
		}

		uint end = i;
		while (end < frames && pcm[2 * end] == 0 && pcm[2 * end + 1] == 0)
			end++;

		if (end - i < kSilenceRun) {
			for (uint k = i; k < end; k++) {
				out.push_back(0);
				out.push_back(0);
			}
		}

		i = end;
	}

	return out;
}

// Where a window of frames is in the content: the first frame at which all of them are there, or -1
inline int findWindow(const Common::Array<int16> &content, const Common::Array<int16> &window) {
	if (window.empty() || content.size() < window.size())
		return -1;

	for (uint i = 0; i + window.size() <= content.size(); i += 2) {
		if (content[i] != window[0] || content[i + 1] != window[1])
			continue;

		bool same = true;
		for (uint k = 2; k < window.size() && same; k++)
			same = content[i + k] == window[k];

		if (same)
			return (int)(i / 2);
	}

	return -1;
}

inline Common::String md5Of(const int16 *samples, uint count) {
	return QuickTimeModernSoundTest::md5OfSamples(samples, count);
}

// The sound of a movie: the content of what the library plays from the first frame that the window
// finds, with the cuts of the original taken out, as many frames as the row says. An empty array
// when the window is not in what the library plays.
inline Common::Array<int16> contentOf(const Common::Array<int16> &played, const Row &row) {
	Common::Array<int16> content = squeeze(played);
	const Common::Array<int16> window = anchorOf(row.anchor);
	const int origin = findWindow(content, window);
	Common::Array<int16> out;
	if (origin < 0)
		return out;

	// the cuts are counted in the content of the original, which has them out
	uint from = (uint)origin;
	uint copied = 0;
	for (uint c = 0; c <= row.cuts.size(); c++) {
		const uint until = c < row.cuts.size() ? row.cuts[c].position : row.frames;
		for (; copied < until && from < content.size() / 2; copied++, from++) {
			out.push_back(content[2 * from]);
			out.push_back(content[2 * from + 1]);
		}

		if (c < row.cuts.size())
			from += row.cuts[c].size;
	}

	return out;
}

// The hand made movies of the references: a track of noise (or IMA4 data) with an edit list, at the
// rate of the sound hardware of the release
inline Bytes noiseMovie(uint32 rate, const Common::Array<EditSpec> &edits, bool ima4) {
	using namespace QuickTimeModernSoundTest;

	SoundSpec spec;
	spec.rate = rate;
	if (!ima4) {
		const uint32 frames = rate * 3;
		spec.format = "twos";
		spec.channels = 1;
		spec.bits = 16;
		spec.frames = frames;
		spec.framesPerChunk = rate / 4;
		spec.chunkBytes = spec.framesPerChunk * 2;
		Bytes noise = lcgBytes(frames * 2, 0x1234 + rate);
		for (uint i = 0; i + 1 < noise.size(); i += 2)
			noise[i] = (byte)(noise[i] & 0x7F);

		spec.data = noise;
		return soundMovie(spec, edits);
	}

	const uint32 packetsPerChunk = (rate / 4) / 64;
	const uint32 frames = (rate * 3) / 64 * 64;
	const uint32 packets = frames / 64;
	spec.format = "ima4";
	spec.channels = 1;
	spec.bits = 16;
	spec.version = 1;
	spec.frames = frames;
	spec.framesPerChunk = packetsPerChunk * 64;
	spec.chunkBytes = packetsPerChunk * 34;
	Bytes noise = lcgBytes(packets * 34, 0x777 + rate);
	for (uint p = 0; p < packets; p++) {
		uint32 header = ((uint32)noise[p * 34] << 8) | noise[p * 34 + 1];
		header = (header & 0xFF80) | ((header & 0x7F) % 89);
		noise[p * 34] = (byte)(header >> 8);
		noise[p * 34 + 1] = (byte)(header & 0xFF);
	}

	spec.data = noise;
	return soundMovie(spec, edits);
}

// The movie of a name that the references give, `empty_start_22050` and the like; empty when there
// is no such movie
inline Bytes synthMovie(const Common::String &name) {
	Common::Array<EditSpec> edits;
	uint32 rate = 0;
	Common::String kind = name;
	if (name.hasSuffix("_22050")) {
		rate = 22050;
		kind = Common::String(name.c_str(), name.size() - 6);
	} else if (name.hasSuffix("_44100")) {
		rate = 44100;
		kind = Common::String(name.c_str(), name.size() - 6);
	} else {
		return Bytes();
	}

	bool ima4 = false;
	if (kind == "empty_start") {
		edits.push_back(EditSpec(300, -1));
		edits.push_back(EditSpec(1200, 0));
	} else if (kind == "empty_start_short") {
		edits.push_back(EditSpec(120, -1));
		edits.push_back(EditSpec(1200, 0));
	} else if (kind == "empty_mid") {
		edits.push_back(EditSpec(600, 0));
		edits.push_back(EditSpec(300, -1));
		edits.push_back(EditSpec(600, (int32)rate));
	} else if (kind == "rate_2") {
		edits.push_back(EditSpec(600, 0, 0x20000));
	} else if (kind == "rate_half") {
		edits.push_back(EditSpec(600, 0, 0x8000));
	} else if (kind == "ends_in_chunk") {
		edits.push_back(EditSpec(440, 0));
	} else if (kind == "two_in_chunk") {
		edits.push_back(EditSpec(60, (int32)(rate / 20)));
		edits.push_back(EditSpec(24, (int32)(rate / 5)));
	} else if (kind == "overlap") {
		edits.push_back(EditSpec(600, 0));
		edits.push_back(EditSpec(600, (int32)(rate / 2)));
	} else if (kind == "rate_mix") {
		edits.push_back(EditSpec(300, 0));
		edits.push_back(EditSpec(600, (int32)(rate / 2), 0x20000));
		edits.push_back(EditSpec(300, (int32)(rate * 2), 0x8000));
	} else if (kind == "swap_halves") {
		edits.push_back(EditSpec(900, (int32)(rate * 3 / 2)));
		edits.push_back(EditSpec(900, 0));
	} else if (kind == "ima4_mid_packet") {
		ima4 = true;
		edits.push_back(EditSpec(600, 100));
		edits.push_back(EditSpec(600, (int32)(rate + 5000)));
	} else if (kind == "ima4_gap") {
		ima4 = true;
		edits.push_back(EditSpec(300, 0));
		edits.push_back(EditSpec(150, -1));
		edits.push_back(EditSpec(600, (int32)(rate / 2 + 64)));
	} else {
		return Bytes();
	}

	return noiseMovie(rate, edits, ima4);
}

// The file of a movie of a row, empty when it is not there
inline Bytes fileOf(const Row &row) {
	if (row.movie.hasPrefix("synth/"))
		return synthMovie(Common::String(row.movie.c_str() + 6));

	const char *tags[3] = {"new/", "orig/", "real/"};
	const char *variables[3] = {"QUICKTIME_TEST_MOVIES", "QUICKTIME_ORIGINAL_MOVIES", "QUICKTIME_REAL_MOVIES"};
	for (uint t = 0; t < 3; t++) {
		if (!row.movie.hasPrefix(tags[t]))
			continue;

		const Common::String root = QuickTimeAtomsFiles::environmentValue(variables[t]);
		Bytes bytes;
		if (root.empty() || !QuickTimeAtomsFiles::readWholeFile(root + "/" + Common::String(row.movie.c_str() + strlen(tags[t])), bytes))
			return Bytes();

		return bytes;
	}

	return Bytes();
}

} // End of namespace QuickTimeModernSoundWholeTest

class QuickTimeModernSoundWholeTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSoundTest::Player Player;
	typedef QuickTimeModernSoundWholeTest::Row Row;

	static const char *releaseSuffix(QuickTime::Version version) {
		return version == QuickTime::kVersion3_0 ? "300" : version == QuickTime::kVersion4_12 ? "412" : "502";
	}

	static bool play(QuickTime::Version version, const QuickTimeModernSoundWholeTest::Bytes &file, const Row &row, uint delay, int prepares,
			Common::Array<int16> &pcm) {
		Player player(version);
		if (!player.open(file) || !player.stream)
			return false;

		for (uint i = 0; i < player.movie->trackCount(); i++) {
			if (player.movie->trackAt(i)->media().info().type == MKTAG('v', 'i', 'd', 'e'))
				player.movie->trackAt(i)->setEnabled(false);
		}

		const uint64 duration = (uint64)player.movie->duration() * 1000 / (uint)MAX<QuickTime::TimeScale>(1, player.movie->timeScale());
		const uint ms = row.duration ? row.duration + 700 : (uint)duration + 2500;
		if (row.start)
			player.movie->setCurrentTime(row.start);

		player.start(0x10000, prepares);
		pcm = player.run(ms - ms % 20, delay);
		return true;
	}

	static bool matches(QuickTime::Version version, const Row &row, const QuickTimeModernSoundWholeTest::Bytes &file, uint delay, int prepares) {
		Common::Array<int16> pcm;
		if (!play(version, file, row, delay, prepares, pcm))
			return false;

		const Common::Array<int16> content = QuickTimeModernSoundWholeTest::contentOf(pcm, row);
		if (content.size() < row.frames * 2)
			return false;

		// the content ends at the last frame that is not silent when the original was not cut at a
		// time
		uint frames = content.size() / 2;
		if (!row.duration) {
			while (frames > 0 && content[2 * frames - 2] == 0 && content[2 * frames - 1] == 0)
				frames--;

			if (frames != row.frames)
				return false;
		}

		return QuickTimeModernSoundWholeTest::md5Of(content.data(), row.frames * 2) == row.md5;
	}

	// The starts that the library can make: the first task late by the ticks of the movie, and the
	// movie prepared once or twice
	static bool matchesAnyStart(QuickTime::Version version, const Row &row, const QuickTimeModernSoundWholeTest::Bytes &file) {
		for (int prepares = 1; prepares <= (version == QuickTime::kVersion3_0 ? 1 : 2); prepares++) {
			for (uint delay = 0; delay < 12; delay++) {
				if (matches(version, row, file, delay, prepares))
					return true;
			}
		}

		return false;
	}

	void check(QuickTime::Version version) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SOUND_WHOLE");
		if (folder.empty())
			return;

		Common::Array<Row> rows;
		if (!QuickTimeModernSoundWholeTest::readRows(folder + "/whole_" + releaseSuffix(version) + ".tsv", rows))
			return;

		Common::String report;
		uint compared = 0;
		for (uint i = 0; i < rows.size(); i++) {
			const QuickTimeModernSoundWholeTest::Bytes file = QuickTimeModernSoundWholeTest::fileOf(rows[i]);
			if (file.empty())
				continue;

			compared++;
			if (rows[i].equal) {
				// the start that reproduced the row when it was made
				if (!matches(version, rows[i], file, rows[i].delay, rows[i].prepares)) {
					TS_FAIL((Common::String(releaseSuffix(version)) + ": " + rows[i].movie + " does not play like the original").c_str());
					report += "  " + rows[i].movie + " (does not match)\n";
				}
			} else if (matchesAnyStart(version, rows[i], file)) {
				TS_FAIL((Common::String(releaseSuffix(version)) + ": " + rows[i].movie + " plays like the original now: " + rows[i].note).c_str());
			}
		}

		if (compared)
			TS_WARN(Common::String::format("release %s: %u rows compared\n%s", releaseSuffix(version), compared, report.c_str()).c_str());
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_content_of_the_whole_movies_of_3_0_is_the_one_of_the_original() {
		check(QuickTime::kVersion3_0);
	}

	void test_the_content_of_the_whole_movies_of_4_1_2_is_the_one_of_the_original() {
		check(QuickTime::kVersion4_12);
	}

	void test_the_content_of_the_whole_movies_of_5_02_is_the_one_of_the_original() {
		check(QuickTime::kVersion5_02);
	}

	void test_the_squeeze_takes_out_the_silences_of_64_frames_and_keeps_the_shorter_ones() {
		Common::Array<int16> pcm;
		for (uint i = 0; i < 100; i++) {
			pcm.push_back(0);
			pcm.push_back(0);
		}

		pcm.push_back(5);
		pcm.push_back(0);
		for (uint i = 0; i < 63; i++) {
			pcm.push_back(0);
			pcm.push_back(0);
		}

		pcm.push_back(0);
		pcm.push_back(7);
		for (uint i = 0; i < 64; i++) {
			pcm.push_back(0);
			pcm.push_back(0);
		}

		pcm.push_back(9);
		pcm.push_back(9);

		const Common::Array<int16> out = QuickTimeModernSoundWholeTest::squeeze(pcm);
		// 5, 63 silent frames, 7, then 9
		TS_ASSERT_EQUALS(out.size(), 2u * (1 + 63 + 1 + 1));
		TS_ASSERT_EQUALS(out[0], 5);
		TS_ASSERT_EQUALS(out[2 * 64 + 1], 7);
		TS_ASSERT_EQUALS(out[2 * 65], 9);
	}

	void test_the_cuts_of_a_row_take_frames_of_ours_out() {
		// twenty frames, none of them silent: the left channel counts, the right one is 100 more
		Common::Array<int16> played;
		for (int16 i = 0; i < 20; i++) {
			played.push_back((int16)(i + 1));
			played.push_back((int16)(i + 101));
		}

		// the original starts at the third frame, lacks three frames of ours at its sixth and stops
		// after fourteen frames
		Common::String anchor;
		for (uint i = 2; i < 2 + QuickTimeModernSoundWholeTest::kAnchorFrames && 2 * i + 1 < played.size(); i++) {
			for (uint k = 0; k < 2; k++) {
				const uint16 value = (uint16)played[2 * i + k];
				anchor += Common::String::format("%02x%02x", value & 0xFF, value >> 8);
			}
		}

		Row row;
		row.anchor = anchor;
		row.frames = 14;
		QuickTimeModernSoundWholeTest::Cut cut;
		cut.position = 6;
		cut.size = 3;
		row.cuts.push_back(cut);

		const Common::Array<int16> window = QuickTimeModernSoundWholeTest::anchorOf(row.anchor);
		TS_ASSERT_EQUALS(window.size(), 36u);
		TS_ASSERT_EQUALS(QuickTimeModernSoundWholeTest::findWindow(played, window), 2);

		const Common::Array<int16> out = QuickTimeModernSoundWholeTest::contentOf(played, row);
		TS_ASSERT_EQUALS(out.size(), 28u);
		for (uint i = 0; i < 14 && 2 * i + 1 < out.size(); i++) {
			const uint source = i < 6 ? 2 + i : 2 + i + 3;
			TS_ASSERT_EQUALS(out[2 * i], (int16)(source + 1));
			TS_ASSERT_EQUALS(out[2 * i + 1], (int16)(source + 101));
		}
	}
};
