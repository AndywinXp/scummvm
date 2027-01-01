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
#include "test/video/quicktime/modern_timebase_script.h"
#include "test/video/quicktime/modern_timebase_support.h"
#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/edits.h"
#include "video/quicktime/modern/timebase.h"

// The arithmetic and the time bases against the answers of the original QuickTime engine: the files
// hold what it answered for the same inputs and the same calls, played with a clock that only moves
// when the script says so (the generators and the tool that produced them are not part of ScummVM).
// A test passes at once when QUICKTIME_MTIME_REFS is not set.
class QuickTimeModernTimeBaseReferenceTestSuite : public CxxTest::TestSuite {
	// The rows that did not match, to say which ones when the count is not 0
	struct Mismatches {
		uint count;
		Common::String first;

		Mismatches() : count(0) {}

		void add(const char *kind, const Common::String &row, const Common::String &got) {
			if (count++ < 6)
				first += Common::String::format("\n  %s: row '%s' answered '%s'", kind, row.c_str(), got.c_str());
		}
	};

	static Common::String numbers(const QuickTimeModernTimeReference::Table &table, uint count) {
		Common::String row;
		for (uint i = 0; i < count; i++)
			row += Common::String::format(i ? " %s" : "%s", table.text(i).c_str());

		return row;
	}

public:
	void test_the_arithmetic_of_the_time_bases_answers_like_the_original() {
		using namespace QuickTimeModern;
		QuickTimeModernTimeReference::System system;
		QuickTimeModernTimeReference::Table table;
		if (!table.open("mtime_arith.tsv"))
			return;

		Mismatches scale, scaleBig, product, wide, truncated, fixMul, fixDiv, clamp;
		uint rows = 0;
		while (table.next()) {
			rows++;
			const Common::String kind = table.text(0);
			Common::String got;
			bool same = true;
			if (kind == "cts" || kind == "ctsx") {
				const int64 answer = convertTimeScale(table.number(1), table.number32(2), table.number32(3));
				same = answer == table.number(4);
				got = Common::String::format("%lld", (long long)answer);
				if (!same)
					(kind == "cts" ? scale : scaleBig).add(kind.c_str(), numbers(table, 5), got);
			} else if (kind == "mdtv") {
				const int64 answer = mulDivTimeValue(table.number(1), table.number32(2));
				same = answer == table.number(3);
				got = Common::String::format("%lld", (long long)answer);
				if (!same)
					product.add(kind.c_str(), numbers(table, 4), got);
			} else if (kind == "wscale") {
				const int64 answer = wideScale(table.number(1), table.number32(2), table.number32(3));
				same = answer == table.number(4);
				got = Common::String::format("%lld", (long long)answer);
				if (!same)
					wide.add(kind.c_str(), numbers(table, 5), got);
			} else if (kind == "cmdt") {
				// CompMulDivTrunc is what scaleByRate does with the divisor 0x10000, and what the
				// time scale conversion is built on
				if (table.number32(3) != 0x10000)
					continue;

				const int64 answer = scaleByRate(table.number(1), table.number32(2));
				same = answer == table.number(4);
				got = Common::String::format("%lld", (long long)answer);
				if (!same)
					truncated.add(kind.c_str(), numbers(table, 5), got);
			} else if (kind == "fixmul") {
				const int32 answer = QuickTime::fixMul(table.number32(1), table.number32(2));
				same = answer == table.number32(3);
				got = Common::String::format("%d", answer);
				if (!same)
					fixMul.add(kind.c_str(), numbers(table, 4), got);
			} else if (kind == "fixdiv") {
				const int32 answer = QuickTime::fixDiv(table.number32(1), table.number32(2));
				same = answer == table.number32(3);
				got = Common::String::format("%d", answer);
				if (!same)
					fixDiv.add(kind.c_str(), numbers(table, 4), got);
			} else if (kind == "clamp") {
				const int32 answer = clampTime(table.number(1));
				same = answer == table.number32(2);
				got = Common::String::format("%d", answer);
				if (!same)
					clamp.add(kind.c_str(), numbers(table, 3), got);
			}
		}

		TS_ASSERT(rows > 40000);
		TSM_ASSERT_EQUALS(("time scale conversions that differ:" + scale.first).c_str(), scale.count, 0u);
		TSM_ASSERT_EQUALS(("conversions past 64 bits that differ:" + scaleBig.first).c_str(), scaleBig.count, 0u);
		TSM_ASSERT_EQUALS(("products with a rate that differ:" + product.first).c_str(), product.count, 0u);
		TSM_ASSERT_EQUALS(("wide scalings that differ:" + wide.first).c_str(), wide.count, 0u);
		TSM_ASSERT_EQUALS(("cut products that differ:" + truncated.first).c_str(), truncated.count, 0u);
		TSM_ASSERT_EQUALS(("FixMul that differ:" + fixMul.first).c_str(), fixMul.count, 0u);
		TSM_ASSERT_EQUALS(("ratios that differ:" + fixDiv.first).c_str(), fixDiv.count, 0u);
		TSM_ASSERT_EQUALS(("narrowed times that differ:" + clamp.first).c_str(), clamp.count, 0u);
	}

	// The scripts of the reference files, played on the time bases of each release: every answer
	// and every procedure that ran is written down, so the order in which the callbacks fire is
	// checked as much as the times
	void test_the_scenarios_of_the_original_play_the_same_in_every_release() {
		QuickTimeModernTimeReference::System system;
		static const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		static const char *const files[3] = {"mtime_scenarios_300.txt", "mtime_scenarios_412.txt", "mtime_scenarios_502.txt"};
		static const int numbers[3] = {300, 412, 502};
		for (uint r = 0; r < 3; r++) {
			if (QuickTimeModernTimeReference::onlyRelease() && QuickTimeModernTimeReference::onlyRelease() != numbers[r])
				continue;

			QuickTimeModernTimeReference::Lines lines;
			if (!lines.open(files[r]))
				continue;

			uint scenarios = 0;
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
				const Common::String only = QuickTimeModernTimeReference::onlyScenario();
				const bool skip = !only.empty() && name.find("@scenario " + only + " ") == Common::String::npos;
				QuickTimeModernTimeBaseTest::Fixture fixture(releases[r]);
				fixture.manual()._now = QuickTimeModernTimeBaseTest::Script::start();
				QuickTimeModernTimeBaseTest::Script script(fixture);
				bool same = true;
				uint opNumber = 0;
				while (i < lines.count() && !lines.line(i).hasPrefix("@scenario")) {
					if (!lines.line(i).hasPrefix("> ")) {
						i++;
						continue;
					}

					const Common::String op = lines.line(i).substr(2);
					i++;
					Common::Array<Common::String> expected;
					while (i < lines.count() && lines.line(i).hasPrefix("=> "))
						expected.push_back(lines.line(i++));

					opNumber++;
					if (skip || !same)
						continue;

					Common::Array<Common::String> got;
					script.run(op, got);
					if (!only.empty()) {
						report += Common::String::format("\n    %s", op.c_str());
						for (uint k = 0; k < got.size(); k++)
							report += Common::String::format("\n         port: %s", got[k].c_str());
						for (uint k = 0; k < expected.size(); k++)
							report += Common::String::format("\n     original: %s", expected[k].c_str());
					}

					bool equal = got.size() == expected.size();
					for (uint k = 0; equal && k < got.size(); k++)
						equal = got[k] == expected[k];

					if (!equal) {
						same = false;
						if (failed < QuickTimeModernTimeReference::showLimit()) {
							report += Common::String::format("\n  %s, call %u '%s':", name.c_str(), opNumber, op.c_str());
							for (uint k = 0; k < expected.size(); k++)
								report += "\n    expected " + expected[k];

							for (uint k = 0; k < got.size(); k++)
								report += "\n    answered " + got[k];
						}
					}
				}

				if (skip)
					continue;

				scenarios++;
				failed += same ? 0 : 1;
			}

			TS_ASSERT(scenarios > 100 || !QuickTimeModernTimeReference::onlyScenario().empty());
			TSM_ASSERT_EQUALS((Common::String::format("scenarios of release %d that differ:", (int)releases[r]) + report).c_str(), failed, 0u);
		}
	}
};
