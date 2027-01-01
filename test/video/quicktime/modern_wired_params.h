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

#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_wired_builder.h"
#include "video/quicktime/modern/wired_numbers.h"

// The parameters of an action: the sixteen kinds of value, and the flags that make a value a change
// of the one that the property has, a wrap around its limits, or the opposite of it. Every expected
// number is worked out here from the rules of the original, not read off the code.

class QuickTimeModernWiredParamsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredTest::Actions Actions;
	typedef QuickTimeModernWiredTest::Movie Movie;
	typedef QuickTimeModernWiredTest::Atom Atom;
	typedef QuickTimeModernWiredTest::Bytes Bytes;
	typedef QuickTimeModern::WiredNumberRules Rules;
	typedef QuickTimeModern::WiredParameters Parameters;

	enum Result {
		kOk = 0,
		kParamErr = -50,
		kInvalidMedia = -2008,
		kNotLeaf = -2102,
		kUnimp = -4
	};

	Rules rules(int32 mask) {
		Rules result;
		result.flagsMask = mask;
		return result;
	}

	Rules rulesWithCurrent(int32 mask, double current) {
		Rules result = rules(mask);
		result.hasCurrent = true;
		result.current = current;
		return result;
	}

	Rules rulesWithLimits(int32 mask, double minimum, double maximum, bool unsignedValue = false) {
		Rules result = rules(mask);
		result.hasMinimum = result.hasMaximum = true;
		result.minimum = minimum;
		result.maximum = maximum;
		result.isSigned = unsignedValue;
		return result;
	}

	// The number that a parameter holds, in the three releases
	enum {
		kVersions = 3
	};

	static QuickTime::Version version(uint index) {
		static const QuickTime::Version versions[kVersions] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return versions[index];
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The numeric helpers

	void test_a_number_is_rounded_with_the_half_moved_away_from_zero() {
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(2.5f), 3);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(-2.5f), -3);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(0.49f), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(-0.49f), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(1.5f), 2);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(-0.0f), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(100000.4f), 100000);
	}

	void test_a_number_becomes_a_fixed_number_that_saturates() {
		// 0.1 * 65536 = 6553.6, which is cut
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDoubleToFixed(1.0), 0x10000);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDoubleToFixed(-1.0), -0x10000);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDoubleToFixed(1.5), 0x18000);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDoubleToFixed(0.1), 6553);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDoubleToFixed(0.5), 0x8000);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDoubleToFixed(0.0), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDoubleToFixed(1e10), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDoubleToFixed(-1e10), (int32)0x80000000u);
	}

	void test_the_delta_and_the_limits_of_a_number() {
		using QuickTimeModern::wiredApplyDeltaClampOrWrap;
		// no flag: the value is cut to the limits
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(15, 0, 0, 0, 10), 10.0);
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(-5, 0, 0, 0, 10), 0.0);
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(7, 0, 0, 0, 10), 7.0);
		// delta: the delta is added to the value
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(7, 2, 2, 0, 10), 9.0);
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(7, 5, 2, 0, 10), 10.0);
		// wrap: 12 in 0..9 is 12 - 10 = 2 and -3 is 9 - (12 - 10) = 7
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(12, 0, 4, 0, 9), 2.0);
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(-3, 0, 4, 0, 9), 7.0);
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(9, 1, 6, 0, 9), 0.0);
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(25, 0, 4, 0, 9), 5.0);
		// inside the limits wrap does nothing
		TS_ASSERT_EQUALS(wiredApplyDeltaClampOrWrap(4, 0, 4, 0, 9), 4.0);
	}

	void test_a_number_that_is_not_a_fixed_number_of_decimals_is_written_with_three() {
		using QuickTimeModern::wiredFormatFloat;
		TS_ASSERT_EQUALS(wiredFormatFloat(3.0f, QuickTime::kVersion3_0), "3.000");
		TS_ASSERT_EQUALS(wiredFormatFloat(3.0f, QuickTime::kVersion4_12), "3");
		TS_ASSERT_EQUALS(wiredFormatFloat(-7.0f, QuickTime::kVersion4_12), "-7");
		TS_ASSERT_EQUALS(wiredFormatFloat(0.0f, QuickTime::kVersion5_02), "0");
		TS_ASSERT_EQUALS(wiredFormatFloat(2.5f, QuickTime::kVersion4_12), "2.500");
		TS_ASSERT_EQUALS(wiredFormatFloat(2.5f, QuickTime::kVersion3_0), "2.500");
		TS_ASSERT_EQUALS(wiredFormatFloat(-0.125f, QuickTime::kVersion5_02), "-0.125");
		TS_ASSERT_EQUALS(wiredFormatFloat(1000000000.0f, QuickTime::kVersion4_12), "1000000000");
		TS_ASSERT_EQUALS(wiredFormatFloat(1000000000.0f, QuickTime::kVersion3_0), "1000000000.000");
	}

	void test_a_float_is_cut_or_wrapped_between_two_limits() {
		using QuickTimeModern::wiredClampOrWrapFloat;
		for (uint i = 0; i < kVersions; i++) {
			float value = 3.5f;
			wiredClampOrWrapFloat(value, 0, 0.0f, 1.0f, version(i));
			TS_ASSERT_EQUALS(value, 1.0f);

			value = -2.0f;
			wiredClampOrWrapFloat(value, 0, 0.0f, 1.0f, version(i));
			TS_ASSERT_EQUALS(value, 0.0f);

			// 1.25 in 0..1 comes back as 0.25, -0.25 as 0.75
			value = 1.25f;
			wiredClampOrWrapFloat(value, 4, 0.0f, 1.0f, version(i));
			TS_ASSERT_EQUALS(value, 0.25f);

			value = -0.25f;
			wiredClampOrWrapFloat(value, 4, 0.0f, 1.0f, version(i));
			TS_ASSERT_EQUALS(value, 0.75f);

			// a range of 0 puts the number on the limit
			value = 5.0f;
			wiredClampOrWrapFloat(value, 4, 2.0f, 2.0f, version(i));
			TS_ASSERT_EQUALS(value, 2.0f);
		}
	}

	void test_a_number_that_is_not_one_is_cut_to_the_lower_limit_from_quicktime_4() {
		float nan = 0.0f;
		const uint32 bits = 0x7FC00000u;
		memcpy(&nan, &bits, sizeof(nan));

		float value = nan;
		QuickTimeModern::wiredClampOrWrapFloat(value, 0, 1.0f, 2.0f, QuickTime::kVersion4_12);
		TS_ASSERT_EQUALS(value, 1.0f);

		// QuickTime 3.0 compares it with the limits, which it is neither above nor under
		value = nan;
		QuickTimeModern::wiredClampOrWrapFloat(value, 0, 1.0f, 2.0f, QuickTime::kVersion3_0);
		TS_ASSERT(value != value);
	}

	// Bytes

	void test_a_byte_is_read_as_it_is_stored() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			a.parameterByte(action, 0xFE);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			byte value = 0;
			TS_ASSERT_EQUALS(p.readByte(1, value), kOk);
			TS_ASSERT_EQUALS(value, 0xFE);
		}
	}

	void test_a_byte_that_an_expression_gives_is_rounded() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom action = a.action(1);
			a.parameterExpression(action, 41.5f);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			byte value = 0;
			TS_ASSERT_EQUALS(p.readByte(1, value), kOk);
			TS_ASSERT_EQUALS(value, 42);
		}
	}

	void test_the_toggle_flag_makes_a_byte_the_opposite_of_the_one_it_has() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		// no parameter: the flag says that the value is the opposite
		a.flags(action, 1, 8);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		byte value = 9;
		Rules zero = rulesWithCurrent(8, 0);
		TS_ASSERT_EQUALS(p.readByte(1, value, &zero), kOk);
		TS_ASSERT_EQUALS(value, 1);

		Rules seven = rulesWithCurrent(8, 7);
		TS_ASSERT_EQUALS(p.readByte(1, value, &seven), kOk);
		TS_ASSERT_EQUALS(value, 0);
	}

	void test_a_flag_that_the_action_does_not_allow_is_ignored() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterByte(action, 5);
		a.flags(action, 1, 8);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		byte value = 0;
		TS_ASSERT_EQUALS(p.readByte(1, value), kOk);
		TS_ASSERT_EQUALS(value, 5);

		Rules mask = rulesWithCurrent(6, 0);
		TS_ASSERT_EQUALS(p.readByte(1, value, &mask), kOk);
		TS_ASSERT_EQUALS(value, 5);
	}

	void test_a_parameter_that_is_missing_or_of_another_size_is_refused() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterShort(action, 5);
		a.flags(action, 2, 3);
		a.add(action, "flag", 3, QuickTimeModernWiredTest::bytesBE16(1));
		a.parameterByte(action, 1);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		byte value = 0;
		// the first parameter has two bytes
		TS_ASSERT_EQUALS(p.readByte(1, value), kParamErr);
		// there is no third one
		TS_ASSERT_EQUALS(p.readByte(3, value), kParamErr);
		// the flag atom of the third one is not four bytes long (and there is no parameter)
		TS_ASSERT_EQUALS(p.readByte(4, value), kParamErr);
		Rules mask = rules(8);
		TS_ASSERT_EQUALS(p.readByte(3, value, &mask), kParamErr);
		// a parameter of the right size is read, whatever its number of atoms before
		TS_ASSERT_EQUALS(p.readByte(2, value), kOk);
		TS_ASSERT_EQUALS(value, 1);
	}

	void test_the_atom_of_a_parameter_is_given() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		Atom first = a.parameterByte(action, 1);
		Atom second = a.parameterByte(action, 2);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		TS_ASSERT_EQUALS(p.parameterAtom(1), first);
		TS_ASSERT_EQUALS(p.parameterAtom(2), second);
		TS_ASSERT_EQUALS(p.parameterAtom(3), 0u);
	}

	// Short numbers

	void test_a_short_is_read_big_endian() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			a.parameterShort(action, 0x1234);
			a.parameterShort(action, 0xFFFE);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			int16 value = 0;
			TS_ASSERT_EQUALS(p.readShort(1, value), kOk);
			TS_ASSERT_EQUALS(value, 0x1234);
			TS_ASSERT_EQUALS(p.readShort(2, value), kOk);
			TS_ASSERT_EQUALS(value, -2);
		}
	}

	void test_a_short_that_an_expression_gives_is_rounded() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom action = a.action(1);
			a.parameterExpression(action, 2.5f);
			a.parameterExpression(action, -3.5f);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			int16 value = 0;
			TS_ASSERT_EQUALS(p.readShort(1, value), kOk);
			TS_ASSERT_EQUALS(value, 3);
			TS_ASSERT_EQUALS(p.readShort(2, value), kOk);
			TS_ASSERT_EQUALS(value, -4);
		}
	}

	void test_a_short_is_kept_between_the_limits_of_the_rules() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterShort(action, 15);
		a.parameterShort(action, 0xFFFB);
		a.parameterShort(action, 7);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Rules limits = rulesWithLimits(0, 0, 10);
		int16 value = 0;
		TS_ASSERT_EQUALS(p.readShort(1, value, &limits), kOk);
		TS_ASSERT_EQUALS(value, 10);
		// -5 is below the lower limit
		TS_ASSERT_EQUALS(p.readShort(2, value, &limits), kOk);
		TS_ASSERT_EQUALS(value, 0);
		TS_ASSERT_EQUALS(p.readShort(3, value, &limits), kOk);
		TS_ASSERT_EQUALS(value, 7);
	}

	void test_the_limits_of_the_movie_take_the_place_of_the_limits_of_the_rules() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterShort(action, 50);
		a.maximum(action, 1, QuickTimeModernWiredTest::bytesBE16(100));
		a.parameterShort(action, 5);
		a.minimum(action, 2, QuickTimeModernWiredTest::bytesBE16(20));
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Rules limits = rulesWithLimits(0, 0, 10);
		int16 value = 0;
		TS_ASSERT_EQUALS(p.readShort(1, value, &limits), kOk);
		TS_ASSERT_EQUALS(value, 50);
		// the lower limit of the movie is 20, which 5 is under
		TS_ASSERT_EQUALS(p.readShort(2, value, &limits), kOk);
		TS_ASSERT_EQUALS(value, 20);

		// a limit that the rules do not name is not read from the movie
		Rules none = rules(0);
		TS_ASSERT_EQUALS(p.readShort(2, value, &none), kOk);
		TS_ASSERT_EQUALS(value, 5);
	}

	void test_the_delta_flag_adds_a_short_to_the_one_it_has() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterShort(action, 3);
		a.flags(action, 1, 2);
		a.parameterShort(action, 8);
		a.flags(action, 2, 2);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Rules delta = rulesWithCurrent(6, 5);
		int16 value = 0;
		TS_ASSERT_EQUALS(p.readShort(1, value, &delta), kOk);
		TS_ASSERT_EQUALS(value, 8);

		// the sum is cut to the limits: 5 + 3 is 8 and 5 + 8 is 13, both above 6
		Rules cut = rulesWithLimits(6, 0, 6);
		cut.hasCurrent = true;
		cut.current = 5;
		TS_ASSERT_EQUALS(p.readShort(1, value, &cut), kOk);
		TS_ASSERT_EQUALS(value, 6);
		TS_ASSERT_EQUALS(p.readShort(2, value, &cut), kOk);
		TS_ASSERT_EQUALS(value, 6);
	}

	void test_the_wrap_flag_brings_a_short_back_from_the_other_end() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterShort(action, 4);
		a.flags(action, 1, 6);
		a.parameterShort(action, 0xFFFC);
		a.flags(action, 2, 6);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		// 8 + 4 = 12 in 0..9 is 2; 1 - 4 = -3 is 7
		Rules wrap = rulesWithLimits(6, 0, 9);
		wrap.hasCurrent = true;
		wrap.current = 8;
		int16 value = 0;
		TS_ASSERT_EQUALS(p.readShort(1, value, &wrap), kOk);
		TS_ASSERT_EQUALS(value, 2);

		wrap.current = 1;
		TS_ASSERT_EQUALS(p.readShort(2, value, &wrap), kOk);
		TS_ASSERT_EQUALS(value, 7);
	}

	void test_the_toggle_flag_makes_a_short_the_opposite() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterShort(action, 9);
		a.flags(action, 1, 8);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		int16 value = 5;
		Rules off = rulesWithCurrent(8, 0);
		TS_ASSERT_EQUALS(p.readShort(1, value, &off), kOk);
		TS_ASSERT_EQUALS(value, 1);
		Rules on = rulesWithCurrent(8, -3);
		TS_ASSERT_EQUALS(p.readShort(1, value, &on), kOk);
		TS_ASSERT_EQUALS(value, 0);
	}

	void test_a_short_is_signed_unless_the_rules_say_that_it_is_not() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		// 0xC350 is 50000, and -15536 as a signed number
		a.parameterShort(action, 0xC350);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		int16 value = 0;
		Rules signedLimits = rulesWithLimits(0, 0, 100);
		TS_ASSERT_EQUALS(p.readShort(1, value, &signedLimits), kOk);
		TS_ASSERT_EQUALS(value, 0);

		// as an unsigned number it is kept below 40000 = 0x9C40
		Rules unsignedLimits = rulesWithLimits(0, 0, 40000, true);
		TS_ASSERT_EQUALS(p.readShort(1, value, &unsignedLimits), kOk);
		TS_ASSERT_EQUALS((uint16)value, 0x9C40);

		Rules unsignedFree = rules(0);
		unsignedFree.isSigned = true;
		TS_ASSERT_EQUALS(p.readShort(1, value, &unsignedFree), kOk);
		TS_ASSERT_EQUALS((uint16)value, 0xC350);
	}

	// Long, fixed and 8.8 fixed numbers

	void test_a_long_is_read_big_endian() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			a.parameterLong(action, 0x00012345);
			a.parameterLong(action, 0xFFFFFF00);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			int32 value = 0;
			TS_ASSERT_EQUALS(p.readLong(1, value), kOk);
			TS_ASSERT_EQUALS(value, 0x12345);
			TS_ASSERT_EQUALS(p.readLong(2, value), kOk);
			TS_ASSERT_EQUALS(value, -256);
			QuickTime::Fixed fixed = 0;
			TS_ASSERT_EQUALS(p.readFixed(1, fixed), kOk);
			TS_ASSERT_EQUALS(fixed, 0x12345);
			int32 eight = 0;
			TS_ASSERT_EQUALS(p.readFixed88(1, eight), kOk);
			TS_ASSERT_EQUALS(eight, 0x12345);
		}
	}

	void test_an_expression_is_made_into_the_kind_of_number_that_was_asked_for() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom action = a.action(1);
			a.parameterExpression(action, 1234.5f);
			a.parameterExpression(action, 1.5f);
			a.parameterExpression(action, 0.1f);
			a.parameterExpression(action, 2.5f);
			a.parameterExpression(action, -1.5f);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			int32 value = 0;
			// the whole number nearest to 1234.5 is 1235
			TS_ASSERT_EQUALS(p.readLong(1, value), kOk);
			TS_ASSERT_EQUALS(value, 1235);
			// a fixed number: 1.5 is 0x18000, and 0.1 times 65536 is 6553.6, which is cut
			TS_ASSERT_EQUALS(p.readFixed(2, value), kOk);
			TS_ASSERT_EQUALS(value, 0x18000);
			TS_ASSERT_EQUALS(p.readFixed(3, value), kOk);
			TS_ASSERT_EQUALS(value, 6553);
			// an 8.8 fixed number: 2.5 times 256, and -1.5 times 256 cut towards zero
			TS_ASSERT_EQUALS(p.readFixed88(4, value), kOk);
			TS_ASSERT_EQUALS(value, 640);
			TS_ASSERT_EQUALS(p.readFixed88(5, value), kOk);
			TS_ASSERT_EQUALS(value, -384);
		}
	}

	void test_a_long_is_kept_between_limits_and_changed_by_the_one_it_has() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterLong(action, 100);
		a.parameterLong(action, 0xFFFFFFF0);
		a.parameterLong(action, 24);
		a.flags(action, 3, 2);
		a.parameterLong(action, 7);
		a.maximum(action, 4, QuickTimeModernWiredTest::bytesBE32(5));
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		int32 value = 0;
		Rules limits = rulesWithLimits(0, -5, 50);
		TS_ASSERT_EQUALS(p.readLong(1, value, &limits), kOk);
		TS_ASSERT_EQUALS(value, 50);
		// -16 is under -5
		TS_ASSERT_EQUALS(p.readLong(2, value, &limits), kOk);
		TS_ASSERT_EQUALS(value, -5);

		Rules delta = rulesWithCurrent(6, 1000);
		TS_ASSERT_EQUALS(p.readLong(3, value, &delta), kOk);
		TS_ASSERT_EQUALS(value, 1024);

		// the limit of the movie is 5
		TS_ASSERT_EQUALS(p.readLong(4, value, &limits), kOk);
		TS_ASSERT_EQUALS(value, 5);
	}

	void test_a_long_that_is_unsigned_is_read_between_0_and_the_greatest_unsigned_number() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterLong(action, 0xFFFFFF00);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Rules unsignedFree = rules(0);
		unsignedFree.isSigned = true;
		int32 value = 0;
		TS_ASSERT_EQUALS(p.readLong(1, value, &unsignedFree), kOk);
		TS_ASSERT_EQUALS((uint32)value, 0xFFFFFF00u);

		// as a signed number it is -256, which a lower limit of 0 lifts
		Rules signedLimit = rulesWithLimits(0, 0, 100);
		TS_ASSERT_EQUALS(p.readLong(1, value, &signedLimit), kOk);
		TS_ASSERT_EQUALS(value, 0);
	}

	void test_the_toggle_flag_makes_a_long_the_opposite() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.flags(action, 1, 8);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		int32 value = 7;
		Rules off = rulesWithCurrent(8, 0);
		TS_ASSERT_EQUALS(p.readLong(1, value, &off), kOk);
		TS_ASSERT_EQUALS(value, 1);
		Rules on = rulesWithCurrent(8, 0x10000);
		TS_ASSERT_EQUALS(p.readFixed(1, value, &on), kOk);
		TS_ASSERT_EQUALS(value, 0);
	}

	// Floats

	void test_a_float_is_read_from_its_bits() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			a.parameterFloat(action, 1.25f);
			a.parameterFloat(action, -0.5f);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			float value = 0;
			TS_ASSERT_EQUALS(p.readFloat(1, value), kOk);
			TS_ASSERT_EQUALS(value, 1.25f);
			TS_ASSERT_EQUALS(p.readFloat(2, value), kOk);
			TS_ASSERT_EQUALS(value, -0.5f);
		}
	}

	void test_a_float_that_an_expression_gives_is_not_rounded() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom action = a.action(1);
			a.parameterExpression(action, -0.75f);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			float value = 0;
			TS_ASSERT_EQUALS(p.readFloat(1, value), kOk);
			TS_ASSERT_EQUALS(value, -0.75f);
		}
	}

	void test_a_float_is_changed_cut_wrapped_and_toggled() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			// delta: 1.5 and 0.25
			a.parameterFloat(action, 0.25f);
			a.flags(action, 1, 2);
			// cut: 3.5 in 0..1
			a.parameterFloat(action, 3.5f);
			// wrap: 1.25 in 0..1 is 0.25
			a.parameterFloat(action, 1.25f);
			a.flags(action, 3, 4);
			// toggle: the parameter is not looked at
			a.parameterFloat(action, 99.0f);
			a.flags(action, 4, 8);
			// the limits of the movie, 2 and 3, for a value of 10
			a.parameterFloat(action, 10.0f);
			a.minimum(action, 5, QuickTimeModernWiredTest::bytesFloat(2.0f));
			a.maximum(action, 5, QuickTimeModernWiredTest::bytesFloat(3.0f));
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			float value = 0;
			Rules delta = rulesWithCurrent(6, 1.5);
			TS_ASSERT_EQUALS(p.readFloat(1, value, &delta), kOk);
			TS_ASSERT_EQUALS(value, 1.75f);

			Rules limits = rulesWithLimits(6, 0.0, 1.0);
			TS_ASSERT_EQUALS(p.readFloat(2, value, &limits), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);

			TS_ASSERT_EQUALS(p.readFloat(3, value, &limits), kOk);
			TS_ASSERT_EQUALS(value, 0.25f);

			Rules off = rulesWithCurrent(8, 0);
			TS_ASSERT_EQUALS(p.readFloat(4, value, &off), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);
			Rules on = rulesWithCurrent(8, 2.0);
			TS_ASSERT_EQUALS(p.readFloat(4, value, &on), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);

			TS_ASSERT_EQUALS(p.readFloat(5, value, &limits), kOk);
			TS_ASSERT_EQUALS(value, 3.0f);
		}
	}

	void test_a_float_limit_needs_both_limits_in_the_rules() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameterFloat(action, 9.0f);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Rules onlyMaximum = rules(0);
		onlyMaximum.hasMaximum = true;
		onlyMaximum.maximum = 3.0;
		float value = 0;
		TS_ASSERT_EQUALS(p.readFloat(1, value, &onlyMaximum), kOk);
		TS_ASSERT_EQUALS(value, 9.0f);
	}

	// Strings

	void test_a_string_with_its_length_is_read_as_it_is() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			Bytes pascal;
			pascal.push_back(3);
			pascal = QuickTimeModernWiredTest::join(pascal, QuickTimeModernWiredTest::bytesOf("abc"));
			a.parameter(action, pascal);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			byte text[256];
			TS_ASSERT_EQUALS(p.readPascalString(1, text), kOk);
			TS_ASSERT_EQUALS(text[0], 3);
			TS_ASSERT(memcmp(text + 1, "abc", 3) == 0);
		}
	}

	void test_a_number_is_written_as_a_string_from_quicktime_4() {
		{
			Movie m(QuickTime::kVersion3_0);
			Actions a;
			Atom action = a.action(1);
			a.parameterExpression(action, 42.0f);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			byte text[256];
			TS_ASSERT_EQUALS(p.readPascalString(1, text), kInvalidMedia);
		}

		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom action = a.action(1);
			a.parameterExpression(action, 42.0f);
			a.parameterExpression(action, 3.5f);
			a.parameterExpression(action, -2.0f);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			byte text[256];
			TS_ASSERT_EQUALS(p.readPascalString(1, text), kOk);
			TS_ASSERT_EQUALS(text[0], 2);
			TS_ASSERT(memcmp(text + 1, "42", 2) == 0);
			TS_ASSERT_EQUALS(p.readPascalString(2, text), kOk);
			TS_ASSERT_EQUALS(text[0], 5);
			TS_ASSERT(memcmp(text + 1, "3.500", 5) == 0);
			TS_ASSERT_EQUALS(p.readPascalString(3, text), kOk);
			TS_ASSERT_EQUALS(text[0], 2);
			TS_ASSERT(memcmp(text + 1, "-2", 2) == 0);
		}
	}

	void test_a_parameter_that_holds_a_variable_is_the_text_of_the_variable() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			QuickTimeModernWiredTest::FixedOperand *variable = new QuickTimeModernWiredTest::FixedOperand();
			m.engine->adoptOperandProvider(variable);
			m.engine->registerOperands(3079, 3079, variable);

			Actions a;
			Atom action = a.action(1);
			// a parameter with the atom of the variable inside it, and one with a number
			Atom holder = a.parameterHolder(action);
			a.add(holder, 0x0C07u, 1);
			Atom second = a.parameterHolder(action);
			a.add(second, 0x0C07u, 1);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			variable->answer.number = 7.0f;
			byte text[256];
			TS_ASSERT_EQUALS(p.readPascalString(1, text), kOk);
			TS_ASSERT_EQUALS(text[0], 1);
			TS_ASSERT_EQUALS(text[1], '7');
			TS_ASSERT_EQUALS(variable->lastOperand, 3079);

			variable->answer.isText = true;
			variable->answer.text = "xyz";
			Common::String string;
			TS_ASSERT_EQUALS(p.readCString(2, string), kOk);
			TS_ASSERT_EQUALS(string, "xyz");

			// what the variable answers is passed on
			variable->result = -2101;
			TS_ASSERT_EQUALS(p.readCString(2, string), -2101);
		}
	}

	void test_a_string_that_ends_with_0_is_the_text_before_it() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			a.parameter(action, QuickTimeModernWiredTest::bytesOf("hello"));
			Bytes terminated = QuickTimeModernWiredTest::bytesOf("world");
			terminated.push_back(0);
			a.parameter(action, terminated);
			a.parameter(action, Bytes());
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			Common::String string;
			TS_ASSERT_EQUALS(p.readCString(1, string), kOk);
			TS_ASSERT_EQUALS(string, "hello");
			TS_ASSERT_EQUALS(p.readCString(2, string), kOk);
			TS_ASSERT_EQUALS(string, "world");
			TS_ASSERT_EQUALS(p.readCString(3, string), kOk);
			TS_ASSERT(string.empty());
		}
	}

	// The bytes of a string as the original keeps them: QuickTime 4.1.2 as they are, QuickTime 5 with a 0 at the end
	void test_the_bytes_of_a_string_end_with_0_in_quicktime_5_only() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			a.parameter(action, QuickTimeModernWiredTest::bytesOf("abcd"));
			Bytes terminated = QuickTimeModernWiredTest::bytesOf("abcd");
			terminated.push_back(0);
			a.parameter(action, terminated);
			a.parameter(action, Bytes());
			QuickTimeModern::WiredContext c = m.context();
			QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

			Bytes bytes;
			const bool five = version(i) >= QuickTime::kVersion5_02;
			TS_ASSERT_EQUALS(reader.readCStringBytes(1, bytes), kOk);
			TS_ASSERT_EQUALS(bytes.size(), five ? 5u : 4u);
			TS_ASSERT_EQUALS(reader.readCStringBytes(2, bytes), kOk);
			TS_ASSERT_EQUALS(bytes.size(), 5u);
			TS_ASSERT_EQUALS(bytes[4], 0);
			TS_ASSERT_EQUALS(reader.readCStringBytes(3, bytes), kOk);
			TS_ASSERT_EQUALS(bytes.size(), five ? 1u : 0u);
		}
	}

	void test_the_bytes_of_a_number_that_an_expression_gives_end_with_0() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom action = a.action(1);
			a.parameterExpression(action, 42.0f);
			QuickTimeModern::WiredContext c = m.context();
			QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

			Bytes bytes;
			TS_ASSERT_EQUALS(reader.readCStringBytes(1, bytes), kOk);
			TS_ASSERT_EQUALS(bytes.size(), 3u);
			TS_ASSERT(bytes.size() == 3 && bytes[0] == '4' && bytes[1] == '2' && bytes[2] == 0);
		}
	}

	void test_quicktime_3_reads_no_string_that_ends_with_0() {
		Movie m(QuickTime::kVersion3_0);
		Actions a;
		Atom action = a.action(1);
		a.parameter(action, QuickTimeModernWiredTest::bytesOf("hello"));
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Common::String string;
		TS_ASSERT_EQUALS(p.readCString(1, string), kParamErr);
	}

	void test_a_number_is_written_into_a_string_from_quicktime_4() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom action = a.action(1);
			a.parameterExpression(action, 3.5f);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			Common::String string;
			TS_ASSERT_EQUALS(p.readCString(1, string), kOk);
			TS_ASSERT_EQUALS(string, "3.500");
		}
	}

	void test_a_text_that_an_expression_gives_is_the_value_in_quicktime_5() {
		Movie m(QuickTime::kVersion5_02);
		if (!m.resolvesMovies()) {
			TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
			return;
		}

		QuickTimeModernWiredTest::FixedOperand *text = new QuickTimeModernWiredTest::FixedOperand();
		text->answer.isText = true;
		text->answer.text = "from a string";
		text->answer.number = 12.0f;
		m.engine->adoptOperandProvider(text);
		m.engine->registerOperands(10240, 10243, text);

		Actions a;
		Atom action = a.action(1);
		Atom holder = a.parameterHolder(action);
		Atom expr = a.expression(holder);
		a.operand(expr, 10243);
		Atom numeric = a.parameterHolder(action);
		Atom numericExpr = a.expression(numeric);
		a.operand(numericExpr, 10243);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Common::String string;
		TS_ASSERT_EQUALS(p.readCString(1, string), kOk);
		TS_ASSERT_EQUALS(string, "from a string");

		byte pascal[256];
		TS_ASSERT_EQUALS(p.readPascalString(1, pascal), kOk);
		TS_ASSERT_EQUALS(pascal[0], 13);
		TS_ASSERT(memcmp(pascal + 1, "from a string", 13) == 0);

		// asked for a number, the same operand is the number that its text makes
		int32 value = 0;
		TS_ASSERT_EQUALS(p.readLong(2, value), kOk);
		TS_ASSERT_EQUALS(value, 12);
	}

	void test_a_variable_of_a_flash_track_is_not_read() {
		Movie m(QuickTime::kVersion5_02);
		Actions a;
		Atom action = a.action(1);
		Atom holder = a.parameterHolder(action);
		a.add(holder, 0x2400u, 1);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Common::String string;
		TS_ASSERT_EQUALS(p.readCString(1, string), kUnimp);

		// before QuickTime 5 an atom that has atoms inside it has no data
		Movie four(QuickTime::kVersion4_12);
		QuickTimeModern::WiredContext c4 = four.context();
		Parameters p4(c4, four.list(a), action);
		TS_ASSERT_EQUALS(p4.readCString(1, string), kNotLeaf);
	}

	// Matrices, graphics modes and the other values

	static Bytes matrixBytes(int32 translateX, int32 translateY) {
		Bytes bytes;
		const int32 values[9] = {0x10000, 0, 0, 0, 0x10000, 0, translateX, translateY, 0x40000000};
		for (int i = 0; i < 9; i++)
			bytes = QuickTimeModernWiredTest::join(bytes, QuickTimeModernWiredTest::bytesBE32((uint32)values[i]));

		return bytes;
	}

	void test_a_matrix_is_read_big_endian() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			a.parameter(action, matrixBytes(0x50000, 0x60000));
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(p.readMatrix(1, matrix), kOk);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0x10000);
			TS_ASSERT_EQUALS(matrix.m[1][1], 0x10000);
			TS_ASSERT_EQUALS(matrix.m[0][1], 0);
			TS_ASSERT_EQUALS(matrix.m[2][0], 0x50000);
			TS_ASSERT_EQUALS(matrix.m[2][1], 0x60000);
			TS_ASSERT_EQUALS(matrix.m[2][2], 0x40000000);
		}
	}

	void test_a_matrix_of_another_size_or_from_an_expression_is_refused() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameter(action, QuickTimeModernWiredTest::bytesBE32(1));
		Atom holder = a.parameterHolder(action);
		a.expressionOfConstant(holder, 1.0f);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		QuickTime::Matrix matrix;
		TS_ASSERT_EQUALS(p.readMatrix(1, matrix), kParamErr);
		if (m.resolvesMovies())
			TS_ASSERT_EQUALS(p.readMatrix(2, matrix), kInvalidMedia);
	}

	void test_a_matrix_is_moved_by_the_one_it_has_and_kept_between_limits() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameter(action, matrixBytes(0x50000, 0x60000));
		a.flags(action, 1, 2);
		QuickTimeModern::WiredContext c = m.context();
		QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

		QuickTime::Matrix current;
		QuickTime::matrixIdentity(current);
		current.m[2][0] = 0xA0000;
		current.m[2][1] = 0x140000;
		QuickTime::Matrix minimum;
		QuickTime::Matrix maximum;
		for (int row = 0; row < 3; row++) {
			for (int column = 0; column < 3; column++) {
				minimum.m[row][column] = (int32)0x80000000u;
				maximum.m[row][column] = 0x7FFFFFFF;
			}
		}

		QuickTimeModern::WiredMatrixRules matrixRules;
		matrixRules.flagsMask = 6;
		matrixRules.current = &current;
		matrixRules.minimum = &minimum;
		matrixRules.maximum = &maximum;

		// two translations: 10 + 5 and 20 + 6
		QuickTime::Matrix matrix;
		TS_ASSERT_EQUALS(reader.readMatrix(1, matrix, &matrixRules), kOk);
		TS_ASSERT_EQUALS(matrix.m[2][0], 0xF0000);
		TS_ASSERT_EQUALS(matrix.m[2][1], 0x1A0000);
		TS_ASSERT_EQUALS(matrix.m[0][0], 0x10000);

		// each number is kept under its limit, here the horizontal translation at 12
		maximum.m[2][0] = 0xC0000;
		TS_ASSERT_EQUALS(reader.readMatrix(1, matrix, &matrixRules), kOk);
		TS_ASSERT_EQUALS(matrix.m[2][0], 0xC0000);
		TS_ASSERT_EQUALS(matrix.m[2][1], 0x1A0000);
	}

	void test_a_graphics_mode_and_its_color() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			Bytes mode = QuickTimeModernWiredTest::bytesBE32(0x40);
			mode = QuickTimeModernWiredTest::join(mode, QuickTimeModernWiredTest::bytesBE16(1));
			mode = QuickTimeModernWiredTest::join(mode, QuickTimeModernWiredTest::bytesBE16(2));
			mode = QuickTimeModernWiredTest::join(mode, QuickTimeModernWiredTest::bytesBE16(0xFFFF));
			a.parameter(action, mode);
			QuickTimeModern::WiredContext c = m.context();
			Parameters p(c, m.list(a), action);

			QuickTimeModern::GraphicsMode value;
			TS_ASSERT_EQUALS(p.readGraphicsMode(1, value), kOk);
			TS_ASSERT_EQUALS(value.mode, 0x40);
			TS_ASSERT_EQUALS(value.opColor[0], 1);
			TS_ASSERT_EQUALS(value.opColor[1], 2);
			TS_ASSERT_EQUALS(value.opColor[2], 0xFFFF);
		}
	}

	void test_the_color_of_a_graphics_mode_is_changed_and_kept_below_a_limit() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		Bytes mode = QuickTimeModernWiredTest::bytesBE32(0x40);
		mode = QuickTimeModernWiredTest::join(mode, QuickTimeModernWiredTest::bytesBE16(1));
		mode = QuickTimeModernWiredTest::join(mode, QuickTimeModernWiredTest::bytesBE16(2));
		mode = QuickTimeModernWiredTest::join(mode, QuickTimeModernWiredTest::bytesBE16(3));
		a.parameter(action, mode);
		a.flags(action, 1, 2);
		QuickTimeModern::WiredContext c = m.context();
		QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

		QuickTimeModern::GraphicsMode current;
		current.opColor[0] = 10;
		current.opColor[1] = 20;
		current.opColor[2] = 30;
		QuickTimeModern::GraphicsMode minimum;
		QuickTimeModern::GraphicsMode maximum;
		maximum.opColor[0] = maximum.opColor[1] = maximum.opColor[2] = 21;

		QuickTimeModern::WiredGraphicsModeRules graphicsRules;
		graphicsRules.flagsMask = 6;
		graphicsRules.current = &current;
		graphicsRules.minimum = &minimum;
		graphicsRules.maximum = &maximum;
		graphicsRules.isSigned = true;

		QuickTimeModern::GraphicsMode value;
		TS_ASSERT_EQUALS(reader.readGraphicsMode(1, value, &graphicsRules), kOk);
		// the mode is the one that the movie states, the numbers are added to the current ones and cut at 21
		TS_ASSERT_EQUALS(value.mode, 0x40);
		TS_ASSERT_EQUALS(value.opColor[0], 11);
		TS_ASSERT_EQUALS(value.opColor[1], 21);
		TS_ASSERT_EQUALS(value.opColor[2], 21);
	}

	void test_a_point_is_two_shorts_with_the_vertical_one_first() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameter(action, QuickTimeModernWiredTest::join(QuickTimeModernWiredTest::bytesBE16(5), QuickTimeModernWiredTest::bytesBE16(0xFFF9)));
		QuickTimeModern::WiredContext c = m.context();
		QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

		Common::Point point;
		TS_ASSERT_EQUALS(reader.readPoint(1, point, nullptr), kOk);
		TS_ASSERT_EQUALS(point.y, 5);
		TS_ASSERT_EQUALS(point.x, -7);

		// the limits cut the two numbers, the horizontal one is -7 under -3
		Common::Point minimum(-3, 0);
		Common::Point maximum(100, 4);
		QuickTimeModern::WiredPointRules pointRules;
		pointRules.minimum = &minimum;
		pointRules.maximum = &maximum;
		TS_ASSERT_EQUALS(reader.readPoint(1, point, &pointRules), kOk);
		TS_ASSERT_EQUALS(point.y, 4);
		TS_ASSERT_EQUALS(point.x, -3);
	}

	void test_an_atom_in_a_parameter_is_copied_into_a_container_of_its_own() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		Atom holder = a.parameterHolder(action);
		Atom target = a.add(holder, "targ", 1);
		a.add(target, "moid", 1, QuickTimeModernWiredTest::bytesBE32(9));
		QuickTimeModern::WiredContext c = m.context();
		QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

		QuickTime::AtomContainer copy;
		TS_ASSERT_EQUALS(reader.readAtom(1, copy), kOk);
		const Atom copied = copy.findChild(0, QuickTimeModernWiredTest::tag("targ"), 1);
		TS_ASSERT(copied != 0);
		const Atom id = copy.findChild(copied, QuickTimeModernWiredTest::tag("moid"), 1);
		TS_ASSERT(id != 0);
		uint32 size = 0;
		const byte *data = copy.dataOf(id, size);
		TS_ASSERT_EQUALS(size, 4u);
		TS_ASSERT_EQUALS(data ? READ_BE_UINT32(data) : 0, 9u);
	}

	void test_an_event_record_is_16_bytes_before_quicktime_5_and_32_after() {
		Bytes record = QuickTimeModernWiredTest::bytesBE32(0);
		record = QuickTimeModernWiredTest::join(record, QuickTimeModernWiredTest::bytesOf("clik"));
		record = QuickTimeModernWiredTest::join(record, QuickTimeModernWiredTest::bytesBE16(10));
		record = QuickTimeModernWiredTest::join(record, QuickTimeModernWiredTest::bytesBE16(20));
		record = QuickTimeModernWiredTest::join(record, QuickTimeModernWiredTest::bytesBE32(3));

		{
			Movie m(QuickTime::kVersion4_12);
			Actions a;
			Atom action = a.action(1);
			a.parameter(action, record);
			QuickTimeModern::WiredContext c = m.context();
			QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

			QuickTimeModern::WiredEvent event;
			TS_ASSERT_EQUALS(reader.readEvent(1, event), kOk);
			TS_ASSERT_EQUALS(event.version, 0);
			TS_ASSERT_EQUALS(event.type, (uint32)QuickTimeModern::kWiredEventClick);
			TS_ASSERT_EQUALS(event.where.y, 10);
			TS_ASSERT_EQUALS(event.where.x, 20);
			TS_ASSERT_EQUALS(event.flags, 3u);
		}

		{
			// QuickTime 5 reads 32 bytes, and fewer are zeros after them; the last 16 are as the processor keeps them
			Movie m(QuickTime::kVersion5_02);
			Actions a;
			Atom action = a.action(1);
			Bytes longRecord = record;
			longRecord[3] = 2;
			const byte tail[16] = {0x44, 0x33, 0x22, 0x11, 5, 0, 0, 0, 6, 0, 0, 0, 7, 0, 0, 0};
			for (int i = 0; i < 16; i++)
				longRecord.push_back(tail[i]);

			a.parameter(action, longRecord);
			Bytes shortRecord = record;
			a.parameter(action, shortRecord);
			QuickTimeModern::WiredContext c = m.context();
			QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

			QuickTimeModern::WiredEvent event;
			TS_ASSERT_EQUALS(reader.readEvent(1, event), kOk);
			TS_ASSERT_EQUALS(event.version, 2);
			TS_ASSERT_EQUALS(event.payload, 0x11223344u);
			TS_ASSERT_EQUALS(event.param[0], 5u);
			TS_ASSERT_EQUALS(event.param[1], 6u);
			TS_ASSERT_EQUALS(event.param[2], 7u);

			// 16 bytes are accepted and the rest is 0
			TS_ASSERT_EQUALS(reader.readEvent(2, event), kOk);
			TS_ASSERT_EQUALS(event.version, 0);
			TS_ASSERT_EQUALS(event.payload, 0u);
			TS_ASSERT_EQUALS(event.param[2], 0u);
		}
	}

	void test_five_numbers_are_read_from_quicktime_4() {
		Bytes longs;
		for (uint32 i = 1; i <= 5; i++)
			longs = QuickTimeModernWiredTest::join(longs, QuickTimeModernWiredTest::bytesBE32(i * 0x01010101u));

		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			Atom action = a.action(1);
			a.parameter(action, longs);
			QuickTimeModern::WiredContext c = m.context();
			QuickTimeModern::WiredParameterReader reader(c, m.list(a), action);

			uint32 values[5] = {0, 0, 0, 0, 0};
			if (version(i) < QuickTime::kVersion4_12) {
				TS_ASSERT_EQUALS(reader.readFiveLongs(1, values), kParamErr);
			} else {
				TS_ASSERT_EQUALS(reader.readFiveLongs(1, values), kOk);
				TS_ASSERT_EQUALS(values[0], 0x01010101u);
				TS_ASSERT_EQUALS(values[4], 0x05050505u);
			}
		}
	}

	void test_the_bytes_of_a_parameter_and_its_region() {
		Movie m(QuickTime::kVersion4_12);
		Actions a;
		Atom action = a.action(1);
		a.parameter(action, QuickTimeModernWiredTest::bytesOf("raw!"));
		// a rectangular region: size 10, then top 1, left 2, bottom 5, right 8
		Bytes region = QuickTimeModernWiredTest::bytesBE16(10);
		region = QuickTimeModernWiredTest::join(region, QuickTimeModernWiredTest::bytesBE16(1));
		region = QuickTimeModernWiredTest::join(region, QuickTimeModernWiredTest::bytesBE16(2));
		region = QuickTimeModernWiredTest::join(region, QuickTimeModernWiredTest::bytesBE16(5));
		region = QuickTimeModernWiredTest::join(region, QuickTimeModernWiredTest::bytesBE16(8));
		a.parameter(action, region);
		QuickTimeModern::WiredContext c = m.context();
		Parameters p(c, m.list(a), action);

		Common::Array<byte> bytes;
		TS_ASSERT_EQUALS(p.readBytes(1, bytes), kOk);
		TS_ASSERT_EQUALS(bytes.size(), 4u);
		TS_ASSERT(bytes.size() == 4 && memcmp(bytes.data(), "raw!", 4) == 0);

		QuickTime::Region value;
		TS_ASSERT_EQUALS(p.readRegion(2, value), kOk);
		TS_ASSERT(value.isRect());
		Common::Rect bounds = value.bounds();
		TS_ASSERT_EQUALS(bounds.left, 2);
		TS_ASSERT_EQUALS(bounds.top, 1);
		TS_ASSERT_EQUALS(bounds.right, 8);
		TS_ASSERT_EQUALS(bounds.bottom, 5);
	}

	void test_no_container_gives_no_parameter() {
		Movie m(QuickTime::kVersion4_12);
		QuickTimeModern::WiredContext c = m.context();
		QuickTimeModern::WiredActionList none;
		Parameters p(c, none, 0);

		byte value = 0;
		TS_ASSERT_EQUALS(p.readByte(1, value), kParamErr);
		TS_ASSERT_EQUALS(p.parameterAtom(1), 0u);
	}
};
