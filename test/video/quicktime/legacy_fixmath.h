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

#include "test/video/quicktime/legacy_timemath_reference.h"
#include "video/quicktime/legacy/fixmath.h"

// The arithmetic of the legacy releases. The tables are answers of the real functions of the
// original engines (run by a separate tool); the reference file timemath_fixmath.tsv in
// QUICKTIME_REFERENCE_DIR holds many thousands more, and the tests that read it pass at once
// without it.
class QuickTimeLegacyFixMathTestSuite : public CxxTest::TestSuite {
	struct Binary {
		int32 a;
		int32 b;
		int32 expected;
	};

	struct Ternary {
		int32 a;
		int32 b;
		int32 c;
		int32 expected;
	};

	struct Rate {
		int32 timeScale;
		int32 rate;
		int32 unitsPerMillisecond;
		int32 millisecondsPerUnit;
	};

	static QuickTimeLegacy::FixMath mathOf(QuickTime::Version version) {
		return QuickTimeLegacy::FixMath(version);
	}

public:
	void test_products_of_two_16_16_numbers_round_half_up() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
	static const Binary kRounded[] = {
		{131072, 196608, 393216},
		{-98304, 131072, -196608},
		{1, 32768, 1},
		{-1, 32768, 0},
		{3, 16384, 1},
		{32768, 1, 1},
		{2147483647, 2147483647, -65536},
		{(int32)0x80000000, -1, 32768},
		{305419896, -305419896, -1725701621},
	};
		for (uint i = 0; i < ARRAYSIZE(kRounded); i++)
			TS_ASSERT_EQUALS(math.fixedMulRounded(kRounded[i].a, kRounded[i].b), kRounded[i].expected);
	}

	void test_products_of_a_16_16_and_a_2_30_number_round_half_up() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
	static const Binary kWithFixed30[] = {
		{65536, 1073741824, 65536},
		{-65536, 1073741824, -65536},
		{131072, 536870912, 65536},
		{1, 536870912, 1},
		{-1, 536870912, 0},
		{3, 536870912, 2},
		{2147483647, 1073741824, 2147483647},
		{65536, 65537, 4},
	};
		for (uint i = 0; i < ARRAYSIZE(kWithFixed30); i++)
			TS_ASSERT_EQUALS(math.fixedMul30(kWithFixed30[i].a, kWithFixed30[i].b), kWithFixed30[i].expected);
	}

	void test_the_time_products_are_cut_toward_zero() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
	static const Binary kCutToZero[] = {
		{131072, 196608, 393216},
		{-98304, 131072, -196608},
		{1, 32768, 0},
		{-1, 32768, 0},
		{3, 16384, 0},
		{-2, 16384, 0},
		{65537, 65536, 65537},
		{-65536, 65537, -65537},
		{2147483647, 2147483647, -65536},
		{(int32)0x80000000, (int32)0x80000000, 0},
	};
		for (uint i = 0; i < ARRAYSIZE(kCutToZero); i++)
			TS_ASSERT_EQUALS(math.fixedMul(kCutToZero[i].a, kCutToZero[i].b), kCutToZero[i].expected);
	}

	void test_the_safe_division_rounds_a_positive_quotient_up_and_saturates() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
	static const Ternary kSafe[] = {
		{1000, 600, 65536, 39322},
		{1000, 600, 131072, 78644},
		{1000, 600, 32768, 19661},
		{1000, 600, -65536, -39321},
		{1000, 1, 1, 1},
		{1000, 1, -1, 1},
		{1000, 2147483647, 2147483647, 1},
		{1000, 2147483647, -65536, -1},
		{-1000, 0, 0, 1},
		{-1000, 0, -1, -1},
		{1, 1, 2, 2},
		{1, 1, -2, -2},
	};
		for (uint i = 0; i < ARRAYSIZE(kSafe); i++)
			TS_ASSERT_EQUALS(math.safeMulDiv(kSafe[i].a, kSafe[i].b, kSafe[i].c), kSafe[i].expected);
	}

	void test_the_safe_division_does_not_fault_where_the_original_does() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);

		// a zero divisor, and a quotient of more than 32 bits that the guard of the original lets
		// through
		TS_ASSERT_EQUALS(math.safeMulDiv(0, 1, 1), 1);
		TS_ASSERT_EQUALS(math.safeMulDiv(0, 1, -1), -1);
		TS_ASSERT_EQUALS(math.safeMulDiv(1, 0x7FFFFFFF, 2), 1);
		TS_ASSERT_EQUALS(math.safeMulDiv(2, 0x7FFFFFFF, 2), 0x7FFFFFFF);
	}

	void test_the_factors_of_a_rate() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
	static const Rate kRates[] = {
		{600, 65536, 39322, 109227},
		{600, 131072, 78644, 54614},
		{600, 32768, 19661, 218454},
		{600, -65536, -39321, -109226},
		{1000, 65536, 65536, 65536},
		{1000, 131072, 131072, 32768},
		{1000, 32768, 32768, 131072},
		{1000, -65536, -65536, -65536},
	};
		for (uint i = 0; i < ARRAYSIZE(kRates); i++) {
			TS_ASSERT_EQUALS(math.safeMulDiv(1000, kRates[i].timeScale, kRates[i].rate), kRates[i].unitsPerMillisecond);
			TS_ASSERT_EQUALS(math.timeScaleFactor(1000, kRates[i].timeScale, kRates[i].rate), kRates[i].millisecondsPerUnit);
		}
	}

	void test_the_factor_between_time_scales() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
	static const Ternary kFactors[] = {
		{600, 30, 65536, 1310720},
		{600, 30, 131072, 655360},
		{600, 600, 65536, 65536},
		{600, 600, 131072, 32768},
		{600, 1000, 65536, 39322},
		{1000, 30, 65536, 2184534},
		{1000, 30, 131072, 1092267},
	};
		for (uint i = 0; i < ARRAYSIZE(kFactors); i++)
			TS_ASSERT_EQUALS(math.timeScaleFactor(kFactors[i].a, kFactors[i].b, kFactors[i].c), kFactors[i].expected);
	}

	void test_integers_to_fixed_point() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);
	static const Binary kFromInt16[] = {
		{1, 1, 65536},
		{1, 2, 32768},
		{1, 3, 21845},
		{1, 65536, 1},
		{1, 22050, 2},
		{1, 44100, 1},
	};
		for (uint i = 0; i < ARRAYSIZE(kFromInt16); i++)
			TS_ASSERT_EQUALS(math.fromInt16(kFromInt16[i].a, kFromInt16[i].b), kFromInt16[i].expected);
	static const Binary kFromInt8_24[] = {
		{1, 1, 16777216},
		{1, 2, 8388608},
		{1, 3, 5592405},
		{1, 65536, 256},
		{1, 22050, 760},
		{1, 44100, 380},
	};
		for (uint i = 0; i < ARRAYSIZE(kFromInt8_24); i++)
			TS_ASSERT_EQUALS(math.fromInt8_24(kFromInt8_24[i].a, kFromInt8_24[i].b), kFromInt8_24[i].expected);
	}

	void test_integers_to_fixed_point_do_not_fault_where_the_original_does() {
		QuickTimeLegacy::FixMath math = mathOf(QuickTime::kVersion2_12);

		// a zero divisor, and a quotient that needs more than 32 bits
		TS_ASSERT_EQUALS((uint32)math.fromInt16(1, 0), 0xFFFFFFFFu);
		TS_ASSERT_EQUALS((uint32)math.fromInt16(0x10000, 1), 0xFFFFFFFFu);
		TS_ASSERT_EQUALS((uint32)math.fromInt8_24(1, 0), 0xFFFFFFFFu);
		TS_ASSERT_EQUALS((uint32)math.fromInt8_24(0x100, 1), 0xFFFFFFFFu);
		TS_ASSERT_EQUALS((uint32)math.fromInt16(0xFFFF, 1), 0xFFFF0000u);
	}

	void test_the_rounding_of_a_product_with_a_division_follows_the_release() {
		QuickTimeLegacy::FixMath old = mathOf(QuickTime::kVersion1_1);
		QuickTimeLegacy::FixMath current = mathOf(QuickTime::kVersion2_12);
		QuickTimeLegacy::FixMath middle = mathOf(QuickTime::kVersion2_01);
		TS_ASSERT(!old.mulDivRounds());
		TS_ASSERT(middle.mulDivRounds());
		TS_ASSERT(current.mulDivRounds());
	static const Ternary kTruncating[] = {
		{7, 1, 2, 3},
		{7, -1, 2, -4},
		{7, 1, 3, 2},
		{7, -1, 3, -3},
		{7, 7, 7, 7},
		{100, 1, 3, 33},
		{100, 1, 7, 14},
	};
	static const Ternary kRounding[] = {
		{7, 1, 2, 4},
		{7, -1, 2, -5},
		{7, 1, 3, 2},
		{7, -1, 3, -3},
		{7, 7, 7, 7},
		{100, 1, 3, 33},
		{100, 1, 7, 14},
	};
		for (uint i = 0; i < ARRAYSIZE(kTruncating); i++)
			TS_ASSERT_EQUALS(old.mulDiv(kTruncating[i].a, kTruncating[i].b, kTruncating[i].c), kTruncating[i].expected);

		for (uint i = 0; i < ARRAYSIZE(kRounding); i++) {
			TS_ASSERT_EQUALS(current.mulDiv(kRounding[i].a, kRounding[i].b, kRounding[i].c), kRounding[i].expected);
			TS_ASSERT_EQUALS(middle.mulDiv(kRounding[i].a, kRounding[i].b, kRounding[i].c), kRounding[i].expected);
		}

		// a zero divisor and an overflow answer the smallest number in every release
		TS_ASSERT_EQUALS(old.mulDiv(5, 5, 0), (int32)0x80000000);
		TS_ASSERT_EQUALS(current.mulDiv(0x7FFFFFFF, 0x7FFFFFFF, 1), (int32)0x80000000);
	}

	void test_the_reference_file_of_the_fixed_point_functions() {
		QuickTimeLegacyReference::System system;
		QuickTimeLegacyReference::Table table;
		if (!table.open("timemath_fixmath.tsv"))
			return;

		QuickTimeLegacy::FixMath truncating = mathOf(QuickTime::kVersion1_1);
		QuickTimeLegacy::FixMath rounding = mathOf(QuickTime::kVersion2_12);
		uint checked = 0;
		while (table.next()) {
			if (table.is(0, "m16")) {
				TS_ASSERT_EQUALS(rounding.fixedMulRounded(table.number32(1), table.number32(2)), table.number32(3));
			} else if (table.is(0, "m30")) {
				TS_ASSERT_EQUALS(rounding.fixedMul30(table.number32(1), table.number32(2)), table.number32(3));
			} else if (table.is(0, "fmul")) {
				TS_ASSERT_EQUALS(rounding.fixedMul(table.number32(1), table.number32(2)), table.number32(3));
			} else if (table.is(0, "smd")) {
				TS_ASSERT_EQUALS(rounding.safeMulDiv(table.number32(1), table.number32(2), table.number32(3)), table.number32(4));
			} else if (table.is(0, "rate")) {
				TS_ASSERT_EQUALS(rounding.safeMulDiv(1000, table.number32(1), table.number32(2)), table.number32(3));
				TS_ASSERT_EQUALS(rounding.timeScaleFactor(1000, (uint32)table.number32(1), (uint32)table.number32(2)), table.number32(4));
			} else if (table.is(0, "tsf")) {
				TS_ASSERT_EQUALS(rounding.timeScaleFactor(table.number32(1), (uint32)table.number32(2), (uint32)table.number32(3)), table.number32(4));
			} else if (table.is(0, "fi16")) {
				TS_ASSERT_EQUALS((uint32)rounding.fromInt16((uint32)table.number(1), (uint32)table.number(2)), (uint32)table.number(3));
			} else if (table.is(0, "fi824")) {
				TS_ASSERT_EQUALS((uint32)rounding.fromInt8_24((uint32)table.number(1), (uint32)table.number(2)), (uint32)table.number(3));
			} else if (table.is(0, "md_trunc")) {
				TS_ASSERT_EQUALS(truncating.mulDiv(table.number32(1), table.number32(2), table.number32(3)), table.number32(4));
			} else if (table.is(0, "md_round")) {
				TS_ASSERT_EQUALS(rounding.mulDiv(table.number32(1), table.number32(2), table.number32(3)), table.number32(4));
			} else {
				TS_FAIL("unknown row of the fixed point reference file");
				return;
			}

			checked++;
		}

		TS_ASSERT(checked > 0);
	}
};
