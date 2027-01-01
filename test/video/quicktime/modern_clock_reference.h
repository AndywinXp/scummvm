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

#include "test/video/quicktime/modern_clock_support.h"
#include "test/video/quicktime/modern_time_reference.h"

// The sound clock against what the original QuickTime engine answered: the file mtime_sound.txt of
// the folder that QUICKTIME_MTIME_REFS names holds scripts of a host clock that moves in whole
// milliseconds, reports of the sound output, resets and readings, and the reading that the original
// gave after each "get". The test plays every script on the sound clock and compares every reading.
// It passes at once when the folder is not set.
class QuickTimeModernClockReferenceTestSuite : public CxxTest::TestSuite {
public:
	void test_the_sound_clock_reads_what_the_original_read_for_every_script() {
		QuickTimeModernTimeReference::System nullSystem;
		QuickTimeModernTimeReference::Lines lines;
		if (!lines.open("mtime_sound.txt"))
			return;

		uint scenarios = 0;
		uint readings = 0;
		uint failed = 0;
		Common::String report;
		uint i = 0;
		while (i < lines.count()) {
			if (!lines.line(i).hasPrefix("@scenario")) {
				i++;
				continue;
			}

			const Common::String name = lines.line(i);
			i++;
			QuickTimeModernClockTest::Clocks clocks;
			bool same = true;
			uint opNumber = 0;
			while (i < lines.count() && !lines.line(i).hasPrefix("@scenario")) {
				if (!lines.line(i).hasPrefix("> ")) {
					i++;
					continue;
				}

				const Common::String op = lines.line(i).substr(2);
				i++;
				Common::String expected;
				if (i < lines.count() && lines.line(i).hasPrefix("=> ")) {
					expected = lines.line(i).substr(3);
					i++;
				}

				opNumber++;
				if (!same)
					continue;

				Common::String answer = play(clocks, op);
				if (!expected.empty())
					readings++;

				if (answer != expected) {
					same = false;
					if (failed < 4)
						report += Common::String::format("\n  %s, call %u '%s': expected '%s', answered '%s'", name.c_str(), opNumber, op.c_str(),
							expected.c_str(), answer.c_str());
				}
			}

			scenarios++;
			failed += same ? 0 : 1;
		}

		TS_ASSERT(scenarios >= 60);
		TS_ASSERT(readings > 1000);
		TSM_ASSERT_EQUALS((Common::String::format("%u of %u scripts differ:", failed, scenarios) + report).c_str(), failed, 0u);
	}

private:
	static int64 number(const Common::String &text, uint &position) {
		while (position < text.size() && text[position] == ' ')
			position++;

		bool negative = false;
		if (position < text.size() && text[position] == '-') {
			negative = true;
			position++;
		}

		uint64 value = 0;
		while (position < text.size() && text[position] >= '0' && text[position] <= '9')
			value = value * 10 + (uint64)(text[position++] - '0');

		return negative ? (int64)((uint64)0 - value) : (int64)value;
	}

	// One line of a script; what it answers, "get" only
	static Common::String play(QuickTimeModernClockTest::Clocks &clocks, const Common::String &op) {
		uint position = 0;
		while (position < op.size() && op[position] != ' ')
			position++;

		const Common::String word = op.substr(0, position);
		if (word == "open") {
			clocks.start();
		} else if (word == "adv") {
			clocks.host().advance(number(op, position));
		} else if (word == "rec") {
			const uint32 frames = (uint32)number(op, position);
			const uint32 rate = (uint32)number(op, position);
			clocks.soundClock().recordOutputProgress(frames, (QuickTime::Fixed)rate);
		} else if (word == "reset") {
			clocks.soundClock().reset();
		} else if (word == "get") {
			return Common::String::format("get %lld", (long long)clocks.read());
		}

		return Common::String();
	}
};
