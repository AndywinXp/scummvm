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

#include "video/quicktime/modern/edits.h"

// The calls of the toolbox that move a track and cut it, as the edit list of a track answers them: the offset, a stretch taken
// out, a stretch given another duration and media put in.

class QuickTimeModernEditsEditTestSuite : public CxxTest::TestSuite {
public:
	void test_media_put_into_a_track_moves_what_follows_it() {
		Common::Array<QuickTime::EditEntry> entries;
		entries.push_back(entryOf(100, 0));
		entries.push_back(entryOf(100, 300));
		QuickTimeModern::EditMap edits = makeEdits(entries, 200, 1000);

		// Inside the track: the edit that it is in is cut and the media goes between the halves
		TS_ASSERT(edits.insertMedia(50, 500, 40, 0x10000));
		TS_ASSERT_EQUALS(edits.duration(), 240);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(49), 49);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(50), 500);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(90), 50);

		// After the end of the track: an empty edit reaches the time
		TS_ASSERT(edits.insertMedia(300, 10, 20, 0x10000));
		TS_ASSERT_EQUALS(edits.duration(), 320);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(260), -1);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(300), 10);
	}

	// The edits of a track: the calls that move it and cut it
	static QuickTimeModern::EditMap makeEdits(const Common::Array<QuickTime::EditEntry> &entries, uint32 duration, uint32 mediaDuration = 0) {
		QuickTimeModern::EditMap edits;
		edits.build(entries, true, (QuickTime::TimeValue)duration, 600, 600, (QuickTime::TimeValue)(mediaDuration ? mediaDuration : duration));
		return edits;
	}

	static QuickTime::EditEntry entryOf(uint32 duration, int32 mediaTime, QuickTime::Fixed rate = 0x10000) {
		QuickTime::EditEntry entry;
		entry.duration = duration;
		entry.mediaTime = mediaTime;
		entry.rate = rate;
		return entry;
	}

	void test_the_offset_of_a_track_is_its_empty_edit_at_the_front() {
		Common::Array<QuickTime::EditEntry> entries;
		entries.push_back(entryOf(100, -1));
		entries.push_back(entryOf(200, 0));
		QuickTimeModern::EditMap edits = makeEdits(entries, 300);
		TS_ASSERT_EQUALS(edits.offset(), 100);

		TS_ASSERT(edits.setOffset(50, false));
		TS_ASSERT_EQUALS(edits.offset(), 50);
		TS_ASSERT_EQUALS(edits.duration(), 250);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(50), 0);

		TS_ASSERT(edits.setOffset(0, false));
		TS_ASSERT_EQUALS(edits.offset(), 0);
		TS_ASSERT_EQUALS(edits.duration(), 200);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(0), 0);
	}

	void test_a_track_that_has_no_empty_edit_gets_one_to_move_it() {
		Common::Array<QuickTime::EditEntry> entries;
		entries.push_back(entryOf(200, 0));
		QuickTimeModern::EditMap edits = makeEdits(entries, 200);
		TS_ASSERT_EQUALS(edits.offset(), 0);
		TS_ASSERT(edits.setOffset(120, false));
		TS_ASSERT_EQUALS(edits.offset(), 120);
		TS_ASSERT_EQUALS(edits.duration(), 320);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(119), -1);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(120), 0);

		// The same offset is no change from 4.1.2
		TS_ASSERT(!edits.setOffset(120, false));
	}

	void test_a_stretch_of_the_track_is_taken_out_and_what_follows_moves_up() {
		Common::Array<QuickTime::EditEntry> entries;
		entries.push_back(entryOf(300, 0));
		QuickTimeModern::EditMap edits = makeEdits(entries, 300);
		TS_ASSERT(edits.deleteSegment(100, 100));
		TS_ASSERT_EQUALS(edits.duration(), 200);
		TS_ASSERT_EQUALS(edits.count(), 2u);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(50), 50);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(150), 250);

		// The end of the track: nothing is left after it
		TS_ASSERT(edits.deleteSegment(150, 500));
		TS_ASSERT_EQUALS(edits.duration(), 150);
	}

	void test_a_stretch_of_the_track_is_scaled_by_the_rate_of_its_edits() {
		Common::Array<QuickTime::EditEntry> entries;
		entries.push_back(entryOf(300, 0));
		QuickTimeModern::EditMap edits = makeEdits(entries, 300);
		TS_ASSERT(edits.scaleSegment(0, 300, 600));
		TS_ASSERT_EQUALS(edits.duration(), 600);
		TS_ASSERT_EQUALS(edits.count(), 1u);
		TS_ASSERT_EQUALS(edits.rateAt(10), 0x8000);
		TS_ASSERT(!edits.scaleSegment(0, 600, 600));
	}
};
