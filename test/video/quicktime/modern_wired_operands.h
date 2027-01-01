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

// The operands that give the expressions of wired actions their numbers: a constant, an expression,
// the pointer, the keys and chance. The expected numbers are worked out from what the movie stores
// and from the generator of random numbers of the toolbox, whose first numbers are 16807, 15089,
// -21287, 3114, -18558, -9528, -28968 and 2558.

class QuickTimeModernWiredOperandsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredTest::Actions Actions;
	typedef QuickTimeModernWiredTest::Movie Movie;
	typedef QuickTimeModernWiredTest::Atom Atom;

	enum Result {
		kOk = 0,
		kParamErr = -50
	};

	enum {
		kVersions = 3
	};

	static QuickTime::Version version(uint index) {
		static const QuickTime::Version versions[kVersions] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return versions[index];
	}

	static bool usable(Movie &m, QuickTime::Version v) {
		if (v >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
			TS_WARN("the movies are not resolved: the operands of QuickTime 4 and 5 are not tried");
			return false;
		}

		return true;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_general_operands_are_registered_with_the_engine() {
		Movie m(QuickTime::kVersion4_12);
		TS_ASSERT(m.engine->findOperandProvider(1) != nullptr);
		TS_ASSERT(m.engine->findOperandProvider(2) != nullptr);
		TS_ASSERT(m.engine->findOperandProvider(5120) != nullptr);
		TS_ASSERT(m.engine->findOperandProvider(5123) != nullptr);
		// the other operands belong to other providers
		TS_ASSERT(m.engine->findOperandProvider(3079) == nullptr);
	}

	void test_a_constant_is_the_float_that_its_data_holds() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			Atom first = a.expressionOfConstant(0, 1.5f);
			Atom second = a.expressionOfConstant(0, -2.25f);
			Atom third = a.expressionOfConstant(0, 0.0f);
			QuickTimeModern::WiredContext c = m.context();

			float value = 7;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), first, value), kOk);
			TS_ASSERT_EQUALS(value, 1.5f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), second, value), kOk);
			TS_ASSERT_EQUALS(value, -2.25f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), third, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
		}
	}

	void test_a_constant_of_another_size_is_refused() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			Atom expr = a.expression(0);
			a.operand(expr, 2, QuickTimeModernWiredTest::bytesBE16(1));
			QuickTimeModern::WiredContext c = m.context();

			float value = 7;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kParamErr);
		}
	}

	// The sequence of the generator of the toolbox for the range 1 to 6 is 2, 6, 6, 1, 5, 5, 5, 3: the
	// 16 bits of each number, taken as unsigned, modulo 6, plus 1
	void test_the_random_operand_follows_the_generator_of_the_toolbox() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			Atom expr = a.expression(0);
			Atom random = a.operand(expr, 5123);
			a.parameterShort(random, 1);
			a.parameterShort(random, 6);
			QuickTimeModern::WiredContext c = m.context();

			const float expected[8] = {2, 6, 6, 1, 5, 5, 5, 3};
			for (int n = 0; n < 8; n++) {
				float value = 0;
				TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
				TS_ASSERT_EQUALS(value, expected[n]);
			}
		}
	}

	void test_the_limits_of_the_random_operand_are_put_in_order() {
		Movie m(QuickTime::kVersion3_0);
		Actions a;
		Atom expr = a.expression(0);
		Atom random = a.operand(expr, 5123);
		// 3 and -3 are -3 and 3: seven numbers, from -3
		a.parameterShort(random, 3);
		a.parameterShort(random, 0xFFFD);
		Atom fixed = a.expression(0);
		Atom same = a.operand(fixed, 5123);
		a.parameterShort(same, 5);
		a.parameterShort(same, 5);
		QuickTimeModern::WiredContext c = m.context();

		const float expected[8] = {-3, 1, -1, 3, -2, -2, -3, 0};
		for (int n = 0; n < 8; n++) {
			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT_EQUALS(value, expected[n]);
		}

		// a range of one number is that number, whatever the generator says
		float value = 0;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), fixed, value), kOk);
		TS_ASSERT_EQUALS(value, 5.0f);
	}

	void test_the_random_operand_needs_its_two_limits() {
		Movie m(QuickTime::kVersion3_0);
		Actions a;
		Atom expr = a.expression(0);
		Atom random = a.operand(expr, 5123);
		a.parameterShort(random, 1);
		QuickTimeModern::WiredContext c = m.context();

		float value = 0;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kParamErr);
	}

	void test_every_movie_has_its_own_generator() {
		Movie first(QuickTime::kVersion3_0);
		Movie second(QuickTime::kVersion3_0);
		Actions a;
		Atom expr = a.expression(0);
		Atom random = a.operand(expr, 5123);
		a.parameterShort(random, 1);
		a.parameterShort(random, 6);

		QuickTimeModern::WiredContext c1 = first.context();
		QuickTimeModern::WiredContext c2 = second.context();
		float value = 0;
		TS_ASSERT_EQUALS(c1.evaluate(first.list(a), expr, value), kOk);
		TS_ASSERT_EQUALS(value, 2.0f);
		TS_ASSERT_EQUALS(c1.evaluate(first.list(a), expr, value), kOk);
		TS_ASSERT_EQUALS(value, 6.0f);
		TS_ASSERT_EQUALS(c2.evaluate(second.list(a), expr, value), kOk);
		TS_ASSERT_EQUALS(value, 2.0f);
	}

	void test_the_pointer_operands_give_the_place_of_the_event_in_the_coordinates_of_the_track() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			Atom horizontal = a.expression(0);
			a.operand(horizontal, 5120);
			Atom vertical = a.expression(0);
			a.operand(vertical, 5121);

			QuickTimeModern::WiredEvent event;
			event.type = QuickTimeModern::kWiredEventClick;
			event.where = Common::Point(30, 40);
			QuickTimeModern::WiredContext c = m.context(&event);

			QuickTimeModern::WiredAtom found = 0;
			if (!c.resolveTrack(m.list(a), 0, &found)) {
				TS_WARN("the tracks are not resolved: the pointer is not tried");
				continue;
			}

			// the track of the movie is not moved: the place is the one of the event
			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), horizontal, value), kOk);
			TS_ASSERT_EQUALS(value, 30.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), vertical, value), kOk);
			TS_ASSERT_EQUALS(value, 40.0f);
		}
	}

	void test_the_pointer_operands_refuse_a_track_that_is_not_there() {
		Movie m(QuickTime::kVersion3_0);
		m.target.track = nullptr;
		Actions a;
		Atom expr = a.expression(0);
		a.operand(expr, 5120);
		QuickTimeModern::WiredContext c = m.context();

		float value = 0;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), -2030);
	}

	void test_a_key_without_a_modifier_or_a_character_is_down_always() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			Atom nothing = a.expression(0);
			Atom none = a.operand(nothing, 5122);
			a.parameterShort(none, 0);
			a.parameterByte(none, 0);
			// the command key, which the host does not hold
			Atom command = a.expression(0);
			Atom withModifier = a.operand(command, 5122);
			a.parameterShort(withModifier, 0x0100);
			a.parameterByte(withModifier, 0);
			// a character: the host does not say which keys are down
			Atom character = a.expression(0);
			Atom withCharacter = a.operand(character, 5122);
			a.parameterShort(withCharacter, 0);
			a.parameterByte(withCharacter, 'a');
			// a key with no parameters
			Atom broken = a.expression(0);
			a.operand(broken, 5122);
			QuickTimeModern::WiredContext c = m.context();

			float value = 7;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), nothing, value), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), command, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), character, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), broken, value), kParamErr);
		}
	}
};
