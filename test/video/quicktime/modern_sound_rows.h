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


#ifndef TEST_VIDEO_QUICKTIME_MODERN_SOUND_ROWS_H
#define TEST_VIDEO_QUICKTIME_MODERN_SOUND_ROWS_H

// What the tests of the sound of whole movies share: the rows of a table of movies with what the original
// played of them, and the comparison of what the library plays with a row.
//
// A row of movies.tsv is: movie, release (412 or 502), start in movie time, milliseconds that the
// original played, frames of content, the MD5 of the content, the first 32 frames of it in hexadecimal, the
// status (`equal`, or `differs` for a movie that the library does not play like the original) and a note.
// The content is what the original gave its sound hardware from the first frame that is not silent to the
// last, with the silences of 64 frames or more taken out.

#include "common/array.h"
#include "common/md5.h"
#include "common/str.h"
#include "common/stream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_support.h"

namespace QuickTimeModernSoundRows {

typedef Common::Array<byte> Bytes;

inline Common::String md5Of(const Common::Array<int16> &samples) {
	return QuickTimeModernSoundTest::md5OfSamples(samples.data(), samples.size());
}

struct MovieRow {
	Common::String movie;
	uint release;
	int32 start;
	uint ms;
	uint frames;
	Common::String md5;
	Common::String anchor;
	bool equal;

	MovieRow() : release(0), start(0), ms(0), frames(0), equal(true) {}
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

inline int hexValue(char c) {
	return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0;
}

inline Common::Array<int16> anchorOf(const Common::String &hex) {
	Common::Array<int16> out;
	for (uint i = 0; i + 3 < hex.size(); i += 4) {
		const uint low = (uint)(hexValue(hex[i]) << 4 | hexValue(hex[i + 1]));
		const uint high = (uint)(hexValue(hex[i + 2]) << 4 | hexValue(hex[i + 3]));
		out.push_back((int16)(uint16)(low | high << 8));
	}

	return out;
}

// What the original gives its sound hardware leaves out the silences: the frames that are left when the
// stretches of 64 frames or more that are zero in both channels are taken out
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

		if (end - i < 64) {
			for (uint k = i; k < end; k++) {
				out.push_back(0);
				out.push_back(0);
			}
		}

		i = end;
	}

	return out;
}

// Where a window of frames is in the content, or -1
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

inline QuickTime::Version versionOf(uint release) {
	return release == 300 ? QuickTime::kVersion3_0 : release == 412 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02;
}


// The content that the library plays from the first frame that is not silent, as many frames as the row
// says, and whether it is the one of the original
inline bool playsLikeTheOriginal(const MovieRow &row, const Bytes &file) {
	for (int prepares = 1; prepares <= (row.release == 300 ? 1 : 2); prepares++) {
		for (uint delay = 0; delay < 4; delay++) {
			QuickTimeModernSoundTest::Player player(versionOf(row.release));
			if (!player.open(file) || !player.stream)
				return false;

			if (row.start)
				player.movie->setCurrentTime(row.start);

			player.start(0x10000, prepares);
			const uint ms = row.ms + 700;
			const Common::Array<int16> played = player.run(ms - ms % 20, delay);
			const Common::Array<int16> content = squeeze(played);

			if (row.frames == 0) {
				if (!content.empty())
					return false;

				return true;
			}

			const int origin = findWindow(content, anchorOf(row.anchor));
			if (origin < 0 || content.size() < 2 * (origin + (uint)row.frames))
				continue;

			if (md5Of(Common::Array<int16>(content.data() + 2 * origin, 2 * row.frames)) == row.md5)
				return true;
		}
	}

	return false;
}


// Play every movie of the table of the folder and compare it with its row; what differs is added to the failures
//
// @return how many movies were compared
inline uint compareMovies(const Common::String &folder, Common::Array<Common::String> &failures) {
	Bytes table;
	if (!QuickTimeAtomsFiles::readWholeFile(folder + "/movies.tsv", table))
		return 0;

	Common::Array<Common::String> lines;
	split(Common::String((const char *)table.data(), table.size()), '\n', lines);
	uint compared = 0;
	for (uint i = 0; i < lines.size(); i++) {
		if (lines[i].empty() || lines[i][0] == '#')
			continue;

		Common::Array<Common::String> f;
		split(lines[i], '\t', f);
		if (f.size() < 8)
			continue;

		MovieRow row;
		row.movie = f[0];
		row.release = (uint)atoi(f[1].c_str());
		row.start = atoi(f[2].c_str());
		row.ms = (uint)atoi(f[3].c_str());
		row.frames = (uint)atoi(f[4].c_str());
		row.md5 = f[5];
		row.anchor = f[6];
		row.equal = f[7] == "equal";

		Bytes file;
		if (!QuickTimeAtomsFiles::readWholeFile(folder + "/movies/" + row.movie, file))
			continue;

		compared++;
		const bool same = playsLikeTheOriginal(row, file);
		const Common::String name = Common::String::format("%u: %s from %d", row.release, row.movie.c_str(), row.start);
		if (row.equal && !same)
			failures.push_back(name + " does not play like the original");
		else if (!row.equal && same)
			failures.push_back(name + " plays like the original now: the note of the row is out of date");
	}

	return compared;
}

} // End of namespace QuickTimeModernSoundRows

#endif
