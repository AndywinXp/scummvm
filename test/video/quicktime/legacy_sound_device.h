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

#include "video/quicktime/legacy/sound_device.h"

class QuickTimeLegacySoundDeviceTestSuite : public CxxTest::TestSuite {
	struct RateRow {
		uint32 sampleRate16;
		uint32 rate;
		int32 ratio;
		uint32 device16;
	};

	// the answers of the original for the device that the library models (the output rate of
	// release 2.12)
	static const RateRow *rows(uint &count) {
		static const RateRow kRows[] = {
			{729236943u, 11025, 16623013, 722534400u},
			{1458473887u, 22050, 16623013, 1445068800u},
			{2890137600u, 44100, 16777216, 2890137600u},
			{524288000u, 11025, 23121100, 722534400u},
			{1083703296u, 11025, 11185825, 722534400u},
			{1083768832u, 22050, 22370297, 1445068800u},
			{2167537664u, 22050, 11185148, 1445068800u},
			{2167603200u, 44100, 22369621, 2890137600u},
			{3145728000u, 44100, 15414067, 2890137600u},
			{4259840000u, 44100, 11382695, 2890137600u}
		};
		count = ARRAYSIZE(kRows);
		return kRows;
	}

	struct Change {
		uint32 now;
		int32 position;
		int32 written;
		int32 rate;
	};

	// the device plays 22050 frames a second, then 21500 from second 20, then 22400 from second 60;
	// a piece of 3968 frames is queued every 180 ms
	static int32 deviceSpeed(uint32 milliseconds) {
		if (milliseconds < 20000)
			return 22050;
		return milliseconds < 60000 ? 21500 : 22400;
	}

	static const Change *changes(uint &count) {
		static const Change kChanges[] = {
			{26780, 958538, 7936, 21997}, {27860, 1004978, 7936, 21969}, {28940, 1051418, 7936, 21943}, {30020, 1097858, 7936, 21924},
			{31100, 1144298, 7936, 21902}, {32180, 1190738, 7936, 21883}, {33260, 1237178, 7936, 21864}, {34340, 1283618, 7936, 21848},
			{35420, 1330058, 7936, 21837}, {36500, 1376498, 7936, 21822}, {37580, 1422938, 7936, 21809}, {38660, 1469378, 7936, 21796},
			{39740, 1515818, 7936, 21785}, {41000, 1569998, 7936, 21777}, {42260, 1624178, 7936, 21764}, {43520, 1678358, 7936, 21753},
			{44780, 1732538, 7936, 21742}, {46040, 1786718, 7936, 21732}, {47300, 1840898, 7936, 21728}, {48560, 1895078, 7936, 21719},
			{49820, 1949258, 7936, 21710}, {51080, 2003438, 7936, 21703}, {52340, 2057618, 7936, 21695}, {53780, 2119538, 7936, 21691},
			{55220, 2181458, 7936, 21684}, {56660, 2243378, 7936, 21677}, {58100, 2305298, 7936, 21670}, {59540, 2367218, 7936, 21668},
			{60980, 2429138, 7936, 21661}, {62420, 2491058, 7936, 21656}, {63860, 2552978, 7936, 21651}, {65480, 2623504, 7936, 21657},
			{67100, 2696080, 7936, 21507}, {68720, 2768656, 7936, 21555}, {70340, 2841232, 7936, 21600}, {71960, 2913808, 7936, 21645},
			{73760, 2994448, 7936, 21686}, {75560, 3075088, 7936, 21724}, {77360, 3155728, 7936, 21758}, {81500, 3341200, 7936, 21826},
			{83300, 3421840, 7936, 21852}, {85100, 3502480, 7936, 21875}, {87080, 3591184, 7936, 21900}, {89060, 3679888, 7936, 21923},
			{91040, 3768592, 7936, 21941}, {93020, 3857296, 7936, 21961}, {95000, 3946000, 7936, 21979}, {96980, 4034704, 7936, 21994},
			{98960, 4123408, 7936, 22453}, {100940, 4212112, 7936, 22455}, {102920, 4300816, 7936, 22446}, {106880, 4478224, 7936, 22445},
			{108680, 4558864, 7936, 22439}, {113540, 4776592, 7936, 22434}, {119480, 5042704, 7936, 22430}
		};
		count = ARRAYSIZE(kChanges);
		return kChanges;
	}

public:
	void test_the_output_rate_is_rounded_with_the_thresholds_of_the_original() {
		TS_ASSERT_EQUALS(QuickTimeLegacy::roundOutputRate(5512), 11025u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::roundOutputRate(11127), 11025u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::roundOutputRate(16536), 11025u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::roundOutputRate(16537), 22050u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::roundOutputRate(33074), 22050u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::roundOutputRate(33075), 44100u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::roundOutputRate(48000), 44100u);
	}

	void test_the_rates_of_the_output_equal_the_original() {
		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTimeLegacy::FixMath math(version);
		uint count = 0;
		const RateRow *table = rows(count);
		for (uint i = 0; i < count; i++) {
			QuickTimeLegacy::OutputRates rates = QuickTimeLegacy::evaluateOutputRates(math, table[i].sampleRate16, true);
			TSM_ASSERT_EQUALS(Common::String::format("row %u: rate", i).c_str(), rates.rate, table[i].rate);
			TSM_ASSERT_EQUALS(Common::String::format("row %u: ratio", i).c_str(), rates.ratio, table[i].ratio);
			TSM_ASSERT_EQUALS(Common::String::format("row %u: 16.16 rate", i).c_str(), (uint32)rates.device16, table[i].device16);

			// the releases before 2.12 do not keep the 16.16 rate
			QuickTimeLegacy::OutputRates old = QuickTimeLegacy::evaluateOutputRates(math, table[i].sampleRate16, false);
			TS_ASSERT_EQUALS(old.rate, table[i].rate);
			TS_ASSERT_EQUALS(old.ratio, table[i].ratio);
			TS_ASSERT_EQUALS(old.device16, 0);
		}
	}

	void test_the_rate_follows_a_device_that_does_not_play_at_the_rate_it_was_opened_at() {
		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTimeLegacy::FixMath math(version);
		QuickTimeLegacy::RateAdjuster adjuster(math);

		const uint32 start = 5000;
		adjuster.start(0, start, 22050);
		TS_ASSERT(adjuster.measuring());

		uint count = 0;
		const Change *expected = changes(count);
		uint next = 0;
		uint32 now = start;
		uint32 previous = start;
		uint32 accumulator = 0;
		int32 frames = 0;
		while (now - start <= 120000) {
			now += 180;
			for (uint32 ms = previous + 1; ms <= now; ms++) {
				accumulator += (uint32)deviceSpeed(ms - start);
				frames += (int32)(accumulator / 1000);
				accumulator %= 1000;
			}
			previous = now;
			adjuster.written(7936);
			bool changed = adjuster.adjust(frames * 2, now, 1);
			if (changed) {
				TS_ASSERT(next < count);
				if (next < count) {
					TS_ASSERT_EQUALS(now, expected[next].now);
					TS_ASSERT_EQUALS(frames * 2, expected[next].position);
					TS_ASSERT_EQUALS(adjuster.rate(), expected[next].rate);
				}
				next++;
			}
		}
		TS_ASSERT_EQUALS(next, count);
		TS_ASSERT_EQUALS(adjuster.adjustments(), count);
	}

	void test_a_device_that_keeps_time_leaves_the_rate_alone() {
		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTimeLegacy::FixMath math(version);
		QuickTimeLegacy::RateAdjuster adjuster(math);
		adjuster.start(0, 1000, 22050);

		for (uint32 now = 1180; now < 60000; now += 180) {
			adjuster.written(7936);
			int32 position = (int32)((uint64)(now - 1000) * 22050 / 1000) * 2;
			TS_ASSERT(!adjuster.adjust(position, now, 1));
		}
		TS_ASSERT_EQUALS(adjuster.rate(), 22050);
		TS_ASSERT_EQUALS(adjuster.adjustments(), 0u);
	}

	void test_nothing_is_adjusted_before_the_measurement_starts_or_after_it_stops() {
		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTimeLegacy::FixMath math(version);
		QuickTimeLegacy::RateAdjuster adjuster(math);
		TS_ASSERT(!adjuster.measuring());
		TS_ASSERT(!adjuster.adjust(0, 100000, 1));

		adjuster.start(0, 0, 22050);
		adjuster.stop();
		TS_ASSERT(!adjuster.adjust(0, 100000, 1));
	}
};
