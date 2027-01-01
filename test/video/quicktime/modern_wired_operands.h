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
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/wired_operands.h"

// The operands that give the expressions of wired actions their numbers: a constant, an expression,
// the pointer, the keys and chance. The expected numbers are worked out from what the movie stores
// and from the generator of random numbers of the toolbox, whose first numbers are 16807, 15089,
// -21287, 3114, -18558, -9528, -28968 and 2558.

class QuickTimeModernWiredOperandsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredTest::Actions Actions;
	typedef QuickTimeModernWiredTest::Movie Movie;
	typedef QuickTimeModernWiredTest::Atom Atom;
	typedef QuickTimeModernWiredTest::Bytes Bytes;

	enum Result {
		kOk = 0,
		kParamErr = -50,
		kNoTrack = -2030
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
		TS_ASSERT(m.engine->findOperandProvider(3079) != m.engine->findOperandProvider(1));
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

	// The operands of the general group that the host answers

	// The value of the operand with the parameters that a test gives, in a movie of a release; the
	// operands of QuickTime 4 and 5 need the movies to be resolved
	bool operandValue(Movie &m, Actions &a, int32 code, float &value, Atom *operandAtom = nullptr) {
		Atom expr = a.expression(0);
		Atom operand = a.operand(expr, code);
		if (operandAtom)
			*operandAtom = operand;

		QuickTimeModern::WiredContext c = m.context();
		return c.evaluate(m.list(a), expr, value) == kOk;
	}

	void test_the_connection_speed_is_the_one_of_a_registry_that_nobody_changed() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			float value = 0;
			TS_ASSERT(operandValue(m, a, 6, value));
			TS_ASSERT_EQUALS(value, version(i) >= QuickTime::kVersion5_02 ? 5600.0f : 2800.0f);
		}

		// QuickTime 3.0 has no such operand
		Movie three(QuickTime::kVersion3_0);
		Actions a;
		float value = 3;
		TS_ASSERT(operandValue(three, a, 6, value));
		TS_ASSERT_EQUALS(value, 0.0f);
	}

	void test_the_operands_about_the_system_answer_what_a_plain_installation_answers() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			float value = 9;
			// not registered, the platform is Windows (2), the version of the player is 4.12 or 5.02
			TS_ASSERT(operandValue(m, a, 19, value));
			TS_ASSERT_EQUALS(value, 0.0f);
			TS_ASSERT(operandValue(m, a, 20, value));
			TS_ASSERT_EQUALS(value, 2.0f);
			TS_ASSERT(operandValue(m, a, 21, value));
			TS_ASSERT_EQUALS(value, version(i) >= QuickTime::kVersion5_02 ? 5.02f : 4.12f);
		}
	}

	void test_the_operands_that_quicktime_5_added_to_the_system() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		Actions a;
		float value = 0;
		// a gigabyte is free, there is no network component (-2), and the system is Windows NT 5.1
		TS_ASSERT(operandValue(m, a, 27, value));
		TS_ASSERT_EQUALS(value, 1073741824.0f);
		TS_ASSERT(operandValue(m, a, 28, value));
		TS_ASSERT_EQUALS(value, -2.0f);
		TS_ASSERT(operandValue(m, a, 30, value));
		TS_ASSERT_EQUALS(value, (float)(0x20000 + 5 * 256 + 1));

		// QuickTime 4.1.2 does not know them
		Movie four(QuickTime::kVersion4_12);
		if (four.resolvesMovies()) {
			TS_ASSERT(operandValue(four, a, 27, value));
			TS_ASSERT_EQUALS(value, 0.0f);
		}

		// whether a version is registered needs the version, and nobody is registered
		Actions registered;
		Atom expr = registered.expression(0);
		Atom operand = registered.operand(expr, 29);
		QuickTimeModern::WiredContext c = m.context();
		value = 5;
		TS_ASSERT_EQUALS(c.evaluate(m.list(registered), expr, value), kParamErr);
		registered.parameterLong(operand, 0x5000000);
		TS_ASSERT_EQUALS(c.evaluate(m.list(registered), expr, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);
	}

	void test_the_handler_refcon_is_the_object_that_the_actions_run_for() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			m.target.objectId = 7;
			Actions a;
			float value = 0;
			TS_ASSERT(operandValue(m, a, 23, value));
			TS_ASSERT_EQUALS(value, 7.0f);
		}
	}

	void test_the_ticks_are_the_sixtieths_of_a_second_since_the_engine_was_made() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			float value = 9;
			TS_ASSERT(operandValue(m, a, 24, value));
			TS_ASSERT_EQUALS(value, 0.0f);

			// 5000 ms are 300 ticks, and the original counts 3 * (ms / 5) / 10
			m.rig.clock.advance(5000);
			TS_ASSERT(operandValue(m, a, 24, value));
			TS_ASSERT_EQUALS(value, 300.0f);

			// 7 ms more are not a tick yet (6007 / 5 = 1201, times 3 is 3603, a tenth of it is 360), 100 are 6
			m.rig.clock.advance(7);
			TS_ASSERT(operandValue(m, a, 24, value));
			TS_ASSERT_EQUALS(value, 300.0f);
			m.rig.clock.advance(93);
			TS_ASSERT(operandValue(m, a, 24, value));
			TS_ASSERT_EQUALS(value, 306.0f);
		}
	}

	void test_the_part_of_the_movie_that_is_loaded_is_all_of_it() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			float value = 0;
			TS_ASSERT(operandValue(m, a, 25, value));
			TS_ASSERT_EQUALS(value, (float)m.movie->duration());
			TS_ASSERT(m.movie->duration() > 0);
		}
	}

	void test_the_parameters_of_the_event_are_where_it_happened_and_what_it_carries() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		QuickTimeModern::WiredEvent click;
		click.type = QuickTimeModern::kWiredEventClick;
		click.where = Common::Point(30, 40);
		click.param[1] = 7;
		QuickTimeModern::WiredEvent key;
		key.type = QuickTimeModern::kWiredEventKey;
		key.where = Common::Point(5, 6);
		key.param[0] = 65;
		key.param[1] = 0x200;
		key.param[2] = 18;

		const uint32 expectedClick[3] = {30, 40, 7};
		for (uint32 parameter = 1; parameter <= 3; parameter++) {
			Actions a;
			Atom expr = a.expression(0);
			Atom operand = a.operand(expr, 26);
			a.parameterShort(operand, parameter);
			QuickTimeModern::WiredContext c = m.context(&click);
			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT_EQUALS(value, (float)expectedClick[parameter - 1]);
		}

		const float expectedKey[6] = {0, 5, 6, 512, 65, 18};
		for (uint32 parameter = 1; parameter <= 5; parameter++) {
			Actions a;
			Atom expr = a.expression(0);
			Atom operand = a.operand(expr, 26);
			a.parameterShort(operand, parameter);
			QuickTimeModern::WiredContext c = m.context(&key);
			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT_EQUALS(value, expectedKey[parameter]);
		}

		// no event, or a number that the event has none of, is 0
		Actions a;
		Atom expr = a.expression(0);
		Atom operand = a.operand(expr, 26);
		a.parameterShort(operand, 4);
		QuickTimeModern::WiredContext none = m.context();
		float value = 5;
		TS_ASSERT_EQUALS(none.evaluate(m.list(a), expr, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);
		QuickTimeModern::WiredContext clickContext = m.context(&click);
		TS_ASSERT_EQUALS(clickContext.evaluate(m.list(a), expr, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);
	}

	void test_the_place_of_an_event_is_brought_back_through_the_matrix_of_the_movie() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		// the movie is moved by 10 and 20: the point 30, 40 of the picture is 20, 20 of the movie
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		QuickTime::matrixTranslate(matrix, 10 << 16, 20 << 16);
		m.movie->setMatrix(matrix);

		QuickTimeModern::WiredEvent click;
		click.type = QuickTimeModern::kWiredEventClick;
		click.where = Common::Point(30, 40);
		for (uint32 parameter = 1; parameter <= 2; parameter++) {
			Actions a;
			Atom expr = a.expression(0);
			Atom operand = a.operand(expr, 26);
			a.parameterShort(operand, parameter);
			QuickTimeModern::WiredContext c = m.context(&click);
			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT_EQUALS(value, 20.0f);
		}
	}

	void test_the_version_of_a_component_is_the_one_of_the_component_that_the_codes_name() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			QuickTime::ComponentInfo info;
			info.name = "A component of the test";
			info.version = 0x00020003;
			m.rig.runtime().components().registerComponent(QuickTime::ComponentDescription(MKTAG('t', 'e', 's', 't'), MKTAG('v', 'e', 'r', 's'), MKTAG('m', 'a', 'n', 'u')), info,
				new QuickTimeModernMovieTest::FakeComponent(m.rig.env), QuickTime::kRegisterOwned);

			// the codes end with 0, as a string of a movie does; the ones that name nothing answer 0
			Bytes test = QuickTimeModernWiredTest::bytesOf("test");
			test.push_back(0);
			Bytes vers = QuickTimeModernWiredTest::bytesOf("vers");
			vers.push_back(0);
			Bytes manu = QuickTimeModernWiredTest::bytesOf("manu");
			manu.push_back(0);
			Bytes other = QuickTimeModernWiredTest::bytesOf("nope");
			other.push_back(0);

			Actions a;
			Atom found = a.expression(0);
			Atom foundOperand = a.operand(found, 22);
			a.parameter(foundOperand, test);
			a.parameter(foundOperand, vers);
			a.parameter(foundOperand, manu);
			Atom missing = a.expression(0);
			Atom missingOperand = a.operand(missing, 22);
			a.parameter(missingOperand, test);
			a.parameter(missingOperand, other);
			a.parameter(missingOperand, manu);
			QuickTimeModern::WiredContext c = m.context();

			float value = 1;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), found, value), kOk);
			TS_ASSERT_EQUALS(value, (float)0x20003);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), missing, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
		}
	}

	void test_a_code_without_the_0_is_a_code_in_quicktime_5_only() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			QuickTime::ComponentInfo info;
			info.version = 0x00050001;
			m.rig.runtime().components().registerComponent(QuickTime::ComponentDescription(MKTAG('t', 'e', 's', 't'), MKTAG('v', 'e', 'r', 's'), MKTAG('m', 'a', 'n', 'u')), info,
				new QuickTimeModernMovieTest::FakeComponent(m.rig.env), QuickTime::kRegisterOwned);

			Actions a;
			Atom expr = a.expression(0);
			Atom operand = a.operand(expr, 22);
			a.parameter(operand, QuickTimeModernWiredTest::bytesOf("test"));
			a.parameter(operand, QuickTimeModernWiredTest::bytesOf("vers"));
			a.parameter(operand, QuickTimeModernWiredTest::bytesOf("manu"));
			QuickTimeModern::WiredContext c = m.context();

			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			if (version(i) >= QuickTime::kVersion5_02) {
				TS_ASSERT_EQUALS(value, (float)0x50001);
			} else {
				// the strings that are not five bytes long stand for no code, which names any component
				TS_ASSERT(value >= 0.0f);
			}
		}
	}

	void test_the_focus_operands_need_a_track_and_the_tracks_have_no_focus() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		QuickTimeModern::WiredAtom found = 0;
		Actions a;
		QuickTimeModern::WiredContext probe = m.context();
		if (!probe.resolveTrack(m.list(a), 0, &found)) {
			TS_WARN("the tracks are not resolved: the focus is not tried");
			return;
		}

		float value = 3;
		TS_ASSERT(operandValue(m, a, 5124, value));
		TS_ASSERT_EQUALS(value, 0.0f);
		value = 3;
		TS_ASSERT(operandValue(m, a, 5125, value));
		TS_ASSERT_EQUALS(value, 0.0f);

		m.target.track = nullptr;
		Atom expr = a.expression(0);
		a.operand(expr, 5125);
		QuickTimeModern::WiredContext none = m.context();
		TS_ASSERT_EQUALS(none.evaluate(m.list(a), expr, value), kNoTrack);
	}

	// The date and the time

	void test_the_date_operands_are_the_fields_of_the_date() {
		TimeDate date;
		date.tm_sec = 5;
		date.tm_min = 4;
		date.tm_hour = 3;
		date.tm_mday = 25;
		date.tm_mon = 11;
		date.tm_year = 127;
		date.tm_wday = 3;

		// the day, month, year, hours, minutes and seconds, universal and local
		const float expected[6] = {25, 12, 2027, 3, 4, 5};
		for (int32 operand = 7; operand <= 12; operand++) {
			TS_ASSERT_EQUALS(QuickTimeModern::wiredDateOperand(operand, date), expected[operand - 7]);
			TS_ASSERT_EQUALS(QuickTimeModern::wiredDateOperand(operand + 6, date), expected[operand - 7]);
		}

		TS_ASSERT_EQUALS(QuickTimeModern::wiredDateOperand(6, date), 0.0f);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredDateOperand(19, date), 0.0f);
	}

	void test_the_date_operands_are_read_from_the_host() {
		for (uint i = 1; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			float day = 0, month = 0, year = 0, hour = 99, minute = 99, second = 99;
			TS_ASSERT(operandValue(m, a, 13, day));
			TS_ASSERT(operandValue(m, a, 14, month));
			TS_ASSERT(operandValue(m, a, 15, year));
			TS_ASSERT(operandValue(m, a, 16, hour));
			TS_ASSERT(operandValue(m, a, 17, minute));
			TS_ASSERT(operandValue(m, a, 18, second));
			TS_ASSERT(day >= 1 && day <= 31);
			TS_ASSERT(month >= 1 && month <= 12);
			TS_ASSERT(year >= 1970);
			TS_ASSERT(hour >= 0 && hour <= 23);
			TS_ASSERT(minute >= 0 && minute <= 59);
			TS_ASSERT(second >= 0 && second <= 61);

			float universalYear = 0;
			TS_ASSERT(operandValue(m, a, 9, universalYear));
			TS_ASSERT(universalYear >= 1970);
		}

		// QuickTime 3.0 has no such operand
		Movie three(QuickTime::kVersion3_0);
		Actions a;
		float value = 4;
		TS_ASSERT(operandValue(three, a, 15, value));
		TS_ASSERT_EQUALS(value, 0.0f);
	}

	// The operands of the movie

	void test_the_volume_the_rate_and_the_time_of_the_movie() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			Actions a;
			float value = 9;
			TS_ASSERT(operandValue(m, a, 1024, value));
			TS_ASSERT_EQUALS(value, (float)m.movie->volume());
			TS_ASSERT(operandValue(m, a, 1025, value));
			TS_ASSERT_EQUALS(value, 0.0f);
			TS_ASSERT(operandValue(m, a, 1028, value));
			TS_ASSERT_EQUALS(value, 0.0f);

			m.movie->setVolume(77);
			m.movie->setCurrentTime(450);
			m.movie->setRate(0x18000);
			TS_ASSERT(operandValue(m, a, 1024, value));
			TS_ASSERT_EQUALS(value, 77.0f);
			TS_ASSERT(operandValue(m, a, 1025, value));
			TS_ASSERT_EQUALS(value, 1.5f);
			TS_ASSERT(operandValue(m, a, 1028, value));
			TS_ASSERT_EQUALS(value, (float)m.movie->getCurrentTime());
		}
	}

	void test_the_loop_flags_are_the_ones_of_the_controller() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (!usable(m, version(i)))
				continue;

			m.movie->setControllerVisible(true);
			QuickTimeModern::StandardController *controller = m.movie->controller();
			TS_ASSERT(controller != nullptr);
			if (!controller)
				continue;

			Actions a;
			float looping = 5, palindrome = 5;
			TS_ASSERT(operandValue(m, a, 1026, looping));
			TS_ASSERT(operandValue(m, a, 1027, palindrome));
			TS_ASSERT_EQUALS(looping, 0.0f);
			TS_ASSERT_EQUALS(palindrome, 0.0f);

			controller->doAction(QuickTimeModern::kActionSetLooping, (intptr)1);
			controller->doAction(QuickTimeModern::kActionSetLoopIsPalindrome, (intptr)1);
			TS_ASSERT(operandValue(m, a, 1026, looping));
			TS_ASSERT(operandValue(m, a, 1027, palindrome));
			TS_ASSERT_EQUALS(looping, 1.0f);
			TS_ASSERT_EQUALS(palindrome, 1.0f);
		}
	}

	void test_the_operands_that_quicktime_5_added_to_the_movie() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		Actions a;
		float value = 0;
		TS_ASSERT(operandValue(m, a, 1029, value));
		TS_ASSERT_EQUALS(value, (float)m.movie->duration());
		TS_ASSERT(operandValue(m, a, 1030, value));
		TS_ASSERT_EQUALS(value, (float)m.movie->timeScale());
		TS_ASSERT(operandValue(m, a, 1031, value));
		TS_ASSERT_EQUALS(value, (float)(m.movie->box().right - m.movie->box().left));
		TS_ASSERT(operandValue(m, a, 1032, value));
		TS_ASSERT_EQUALS(value, (float)(m.movie->box().bottom - m.movie->box().top));
		// the data of the movie is all there
		TS_ASSERT(operandValue(m, a, 1033, value));
		TS_ASSERT_EQUALS(value, 100000.0f);
		TS_ASSERT(operandValue(m, a, 1034, value));
		TS_ASSERT_EQUALS(value, (float)m.movie->trackCount());
		TS_ASSERT_EQUALS(m.movie->trackCount(), 1u);

		// the movie is active until the controller tells it that it is not
		TS_ASSERT(operandValue(m, a, 1035, value));
		TS_ASSERT_EQUALS(value, 1.0f);
		m.movie->setPlayHints(0x0800, 0x0800);
		TS_ASSERT(operandValue(m, a, 1035, value));
		TS_ASSERT_EQUALS(value, 0.0f);

		// QuickTime 4.1.2 does not have them
		Movie four(QuickTime::kVersion4_12);
		if (four.resolvesMovies()) {
			TS_ASSERT(operandValue(four, a, 1029, value));
			TS_ASSERT_EQUALS(value, 0.0f);
		}
	}

	void test_the_name_and_the_number_of_a_movie_are_in_its_user_data() {
		using namespace QuickTimeTestAtoms;
		Common::Array<QuickTimeTestAtoms::TrackSpec> tracks;
		tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
		Bytes body = QuickTimeModernMovieTest::Rig::header(1200, 0x10000, 0x100);
		body = join(body, trak(tracks[0]));
		// the first item that is not of the movie is passed by, and the case of the letters does not matter
		Bytes userData = atom("plug", QuickTimeModernWiredTest::bytesOf("something=else"));
		userData = join(userData, atom("plug", QuickTimeModernWiredTest::bytesOf("MovieName=A Fine Movie")));
		userData = join(userData, atom("plug", QuickTimeModernWiredTest::bytesOf("movieid=-42abc")));
		body = join(body, atom("udta", userData));
		Bytes file = join(atom("mdat", Writer().zeros(64).data()), atom("moov", body));

		Movie m(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = m.rig.openFile(file);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		TS_ASSERT_EQUALS(QuickTimeModern::wiredMovieName(*movie), "A Fine Movie");
		TS_ASSERT_EQUALS(QuickTimeModern::wiredMovieId(*movie), -42);

		// a movie that has none has no name and the number 0
		TS_ASSERT(QuickTimeModern::wiredMovieName(*m.movie).empty());
		TS_ASSERT_EQUALS(QuickTimeModern::wiredMovieId(*m.movie), 0);
	}

	void test_the_name_of_the_movie_is_a_text_operand() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		Actions a;
		Atom expr = a.expression(0);
		a.operand(expr, 1036);
		QuickTimeModern::WiredContext c = m.context();
		QuickTimeModern::WiredValue value;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
		TS_ASSERT(value.isText);
		TS_ASSERT(value.text.empty());
	}

	// The arithmetic and the strings of QuickTime 5

	void test_the_arithmetic_operands_work_in_double_precision() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		struct Case {
			int32 operand;
			float x, y;
			double expected;
		};

		// sin 0, cos 0, tan 0, the arc tangent of 1 is a quarter of pi, atan2(1, 1) too, 180 degrees are pi radians,
		// pi radians are 180 degrees, the square root of 2.25, e to the 0 and the logarithm of 1
		const Case cases[10] = {
			{8192, 0.0f, 0, 0.0}, {8193, 0.0f, 0, 1.0}, {8194, 0.0f, 0, 0.0}, {8195, 1.0f, 0, 0.78539816339744828},
			{8196, 1.0f, 1.0f, 0.78539816339744828}, {8197, 180.0f, 0, 3.14159274101257}, {8198, 3.14159274f, 0, 180.0},
			{8199, 2.25f, 0, 1.5}, {8200, 0.0f, 0, 1.0}, {8201, 1.0f, 0, 0.0}};
		for (uint i = 0; i < 10; i++) {
			Actions a;
			Atom expr = a.expression(0);
			Atom operand = a.operand(expr, cases[i].operand);
			a.parameterFloat(operand, cases[i].x);
			if (cases[i].operand == 8196)
				a.parameterFloat(operand, cases[i].y);

			QuickTimeModern::WiredContext c = m.context();
			float value = 99;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT_DELTA(value, cases[i].expected, 1e-4);
		}

		// the arc tangent of two numbers needs both
		Actions a;
		Atom expr = a.expression(0);
		Atom operand = a.operand(expr, 8196);
		a.parameterFloat(operand, 1.0f);
		QuickTimeModern::WiredContext c = m.context();
		float value = 0;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kParamErr);
	}

	// The text of a parameter of a string operand, a string of the movie that ends with 0
	static Bytes text(const char *characters) {
		Bytes bytes = QuickTimeModernWiredTest::bytesOf(characters);
		bytes.push_back(0);
		return bytes;
	}

	void test_the_length_and_the_comparison_of_strings() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		Actions a;
		float value = 9;
		Atom operand = 0;
		Atom length = a.expression(0);
		operand = a.operand(length, 10240);
		a.parameter(operand, text("hello"));
		Atom shortLength = a.expression(0);
		operand = a.operand(shortLength, 10240);
		a.parameter(operand, QuickTimeModernWiredTest::bytesOf("abc"));
		Atom empty = a.expression(0);
		operand = a.operand(empty, 10240);
		a.parameter(operand, Bytes());
		QuickTimeModern::WiredContext c = m.context();

		TS_ASSERT_EQUALS(c.evaluate(m.list(a), length, value), kOk);
		TS_ASSERT_EQUALS(value, 5.0f);
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), shortLength, value), kOk);
		TS_ASSERT_EQUALS(value, 3.0f);
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), empty, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);

		struct Case {
			const char *first, *second;
			byte caseSensitive;
			float expected;
		};

		const Case cases[5] = {{"Hello", "hello", 0, 1.0f}, {"Hello", "hello", 1, 0.0f}, {"hello", "hello", 1, 1.0f}, {"hello", "hell", 0, 0.0f}, {"", "", 1, 1.0f}};
		for (uint i = 0; i < 5; i++) {
			Atom expr = a.expression(0);
			operand = a.operand(expr, 10241);
			a.parameter(operand, text(cases[i].first));
			a.parameter(operand, text(cases[i].second));
			a.parameterByte(operand, cases[i].caseSensitive);
			a.parameterByte(operand, 0);

			value = 9;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT_EQUALS(value, cases[i].expected);
		}
	}

	void test_a_part_of_a_string_and_two_strings_put_together() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		struct Part {
			const char *text;
			int32 start, length;
			const char *expected;
		};

		// the first characters are counted from 0; what lies beyond the end is not there
		const Part parts[7] = {{"abcdef", 2, 3, "cde"}, {"abcdef", 0, 6, "abcdef"}, {"abcdef", 4, 10, "ef"}, {"abcdef", 6, 3, ""}, {"abcdef", 7, 3, ""},
			{"abcdef", 1, 0, ""}, {"x12.5y", 1, 4, "12.5"}};
		Actions a;
		QuickTimeModern::WiredContext c = m.context();
		for (uint i = 0; i < 7; i++) {
			Atom expr = a.expression(0);
			Atom operand = a.operand(expr, 10242);
			a.parameter(operand, text(parts[i].text));
			a.parameterLong(operand, (uint32)parts[i].start);
			a.parameterLong(operand, (uint32)parts[i].length);

			QuickTimeModern::WiredValue value;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT(value.isText);
			TS_ASSERT_EQUALS(value.text, parts[i].expected);
			// a text that is a number is a number too: 12.5 for the last one, 0 for the others
			TS_ASSERT_EQUALS(value.number, i == 6 ? 12.5f : 0.0f);
		}

		Atom joined = a.expression(0);
		Atom operand = a.operand(joined, 10243);
		a.parameter(operand, text("foo"));
		a.parameter(operand, text("bar"));
		QuickTimeModern::WiredValue value;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), joined, value), kOk);
		TS_ASSERT(value.isText);
		TS_ASSERT_EQUALS(value.text, "foobar");

		Atom numbers = a.expression(0);
		operand = a.operand(numbers, 10243);
		a.parameter(operand, text("1.5"));
		a.parameter(operand, QuickTimeModernWiredTest::bytesOf("5"));
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), numbers, value), kOk);
		TS_ASSERT_EQUALS(value.text, "1.55");
		TS_ASSERT_EQUALS(value.number, 1.55f);

		// a start or a length before the text is refused
		Atom before = a.expression(0);
		operand = a.operand(before, 10242);
		a.parameter(operand, text("abc"));
		a.parameterLong(operand, 0xFFFFFFFF);
		a.parameterLong(operand, 1);
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), before, value), kParamErr);
	}

	void test_a_string_parameter_can_be_the_text_of_a_string_operand() {
		Movie m(QuickTime::kVersion5_02);
		if (!usable(m, QuickTime::kVersion5_02))
			return;

		// an action whose first parameter is "foo" and "bar" put together
		Actions a;
		Atom action = a.action(1);
		Atom holder = a.parameterHolder(action);
		Atom expr = a.expression(holder);
		Atom operand = a.operand(expr, 10243);
		a.parameter(operand, text("foo"));
		a.parameter(operand, text("bar"));
		QuickTimeModern::WiredContext c = m.context();
		QuickTimeModern::WiredParameters parameters(c, m.list(a), action);

		Common::String string;
		TS_ASSERT_EQUALS(parameters.readCString(1, string), kOk);
		TS_ASSERT_EQUALS(string, "foobar");
		byte pascal[256];
		TS_ASSERT_EQUALS(parameters.readPascalString(1, pascal), kOk);
		TS_ASSERT_EQUALS(pascal[0], 6);
		TS_ASSERT(memcmp(pascal + 1, "foobar", 6) == 0);
	}

	void test_the_arithmetic_and_the_strings_are_not_in_quicktime_4() {
		Movie m(QuickTime::kVersion4_12);
		if (!usable(m, QuickTime::kVersion4_12))
			return;

		Actions a;
		Atom expr = a.expression(0);
		Atom operand = a.operand(expr, 8199);
		a.parameterFloat(operand, 4.0f);
		QuickTimeModern::WiredContext c = m.context();
		float value = 7;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);
	}
};
