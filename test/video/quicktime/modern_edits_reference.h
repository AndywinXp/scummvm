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

#include "test/video/quicktime/modern_time_reference.h"
#include "video/quicktime/modern/edits.h"

// The edit lists against what the original QuickTime engine answered: the file mtime_edits.txt of
// the folder that QUICKTIME_MTIME_REFS names has, for each track of a set of movies, the time
// scales, the duration of the header and the edits that the file holds, and for many movie times
// the media time and the edit rate that the original gave. The test builds the map of every track
// from what the file holds and compares every answer. It passes at once when the folder is not set.
class QuickTimeModernEditsReferenceTestSuite : public CxxTest::TestSuite {
public:
	void test_the_edit_maps_answer_like_the_original_for_every_track() {
		QuickTimeModernTimeReference::System system;
		QuickTimeModernTimeReference::Lines lines;
		if (!lines.open("mtime_edits.txt"))
			return;

		uint tracks = 0;
		uint questions = 0;
		uint failed = 0;
		Common::String report;
		QuickTime::TimeScale movieScale = 0;
		Common::String movie;
		uint i = 0;
		while (i < lines.count()) {
			const Common::String &line = lines.line(i);
			if (line.hasPrefix("@movie ") && !line.hasPrefix("@movieinfo")) {
				movie = line.substr(7);
				const int space = movie.findLastOf(' ');
				movieScale = (QuickTime::TimeScale)atoi(movie.c_str() + space + 1);
				movie = movie.substr(0, space);
				i++;
				continue;
			}

			if (!line.hasPrefix("@track ")) {
				i++;
				continue;
			}

			// @track index mediaScale S mediaDuration D header H elst E engineDuration X
			const Common::Array<Common::String> head = words(line);
			const QuickTime::TimeScale mediaScale = (QuickTime::TimeScale)atoi(head[3].c_str());
			const QuickTime::TimeValue mediaDuration = (QuickTime::TimeValue)strtoul(head[5].c_str(), nullptr, 10);
			const QuickTime::TimeValue header = (QuickTime::TimeValue)strtoul(head[7].c_str(), nullptr, 10);
			const bool hasList = head[9] == "1";
			const QuickTime::TimeValue engineDuration = (QuickTime::TimeValue)strtoul(head[11].c_str(), nullptr, 10);
			i++;

			Common::Array<QuickTime::EditEntry> entries;
			while (i < lines.count() && lines.line(i).hasPrefix("edit ")) {
				const Common::Array<Common::String> w = words(lines.line(i));
				QuickTime::EditEntry entry;
				entry.duration = (uint32)strtoul(w[1].c_str(), nullptr, 10);
				entry.mediaTime = (int32)strtol(w[2].c_str(), nullptr, 10);
				entry.rate = (QuickTime::Fixed)strtol(w[3].c_str(), nullptr, 10);
				entries.push_back(entry);
				i++;
			}

			QuickTimeModern::EditMap map;
			map.build(entries, hasList, header, movieScale, mediaScale, mediaDuration);
			tracks++;
			bool same = true;
			const Common::String where = Common::String::format("%s track %s", movie.c_str(), head[1].c_str());
			if (map.duration() != engineDuration) {
				same = false;
				if (failed < 6)
					report += Common::String::format("\n  %s: duration %d, the original has %d", where.c_str(), (int)map.duration(), (int)engineDuration);
			}

			while (i < lines.count() && (lines.line(i).hasPrefix("q ") || lines.line(i).hasPrefix("#"))) {
				if (lines.line(i)[0] == 'q') {
					const Common::Array<Common::String> w = words(lines.line(i));
					const QuickTime::TimeValue when = (QuickTime::TimeValue)strtol(w[1].c_str(), nullptr, 10);
					const QuickTime::TimeValue media = (QuickTime::TimeValue)strtol(w[2].c_str(), nullptr, 10);
					const QuickTime::Fixed rate = (QuickTime::Fixed)strtol(w[3].c_str(), nullptr, 10);
					questions++;
					if (map.mediaTimeAt(when) != media || map.rateAt(when) != rate) {
						if (failed < 6)
							report += Common::String::format("\n  %s at %d: media time %d, rate %d; the original has %d, %d", where.c_str(), (int)when,
								(int)map.mediaTimeAt(when), (int)map.rateAt(when), (int)media, (int)rate);

						same = false;
					}
				}

				i++;
			}

			failed += same ? 0 : 1;
		}

		TS_ASSERT(tracks > 100);
		TS_ASSERT(questions > 4000);
		TSM_ASSERT_EQUALS((Common::String::format("%u of %u tracks differ:", failed, tracks) + report).c_str(), failed, 0u);
	}

private:
	static Common::Array<Common::String> words(const Common::String &line) {
		Common::Array<Common::String> result;
		Common::String word;
		for (uint i = 0; i <= line.size(); i++) {
			if (i == line.size() || line[i] == ' ') {
				if (!word.empty())
					result.push_back(word);

				word.clear();
			} else {
				word += line[i];
			}
		}

		return result;
	}
};
