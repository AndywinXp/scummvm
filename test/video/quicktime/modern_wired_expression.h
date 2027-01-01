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

// The expressions of wired actions: the seventeen operators, the way an expression is read from its
// atoms, the operands that a release does not know, and the lists of tests of the actions "case" and
// "while". The numbers are worked out by hand from what each operator is for.

class QuickTimeModernWiredExpressionTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredTest::Actions Actions;
	typedef QuickTimeModernWiredTest::Movie Movie;
	typedef QuickTimeModernWiredTest::Atom Atom;
	typedef QuickTimeModernWiredTest::FixedOperand FixedOperand;
	typedef QuickTimeModernWiredTest::CountingAction CountingAction;

	enum Result {
		kOk = 0,
		kInvalidMedia = -2008
	};

	enum {
		kVersions = 3
	};

	static QuickTime::Version version(uint index) {
		static const QuickTime::Version versions[kVersions] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return versions[index];
	}

	static float notANumber() {
		const uint32 bits = 0x7FC00000u;
		float value;
		memcpy(&value, &bits, sizeof(value));
		return value;
	}

	static bool isNotANumber(float value) {
		return value != value;
	}

	// The value of the expression of an operator over two constants
	static float applied(QuickTime::Version v, const char *op, float left, float right) {
		return QuickTimeModern::wiredApplyOperator(v, QuickTimeModern::wiredOperatorForId(QuickTimeModernWiredTest::tag(op)), left, right);
	}

	// The list of one test, with the amount that its action adds to the counter
	Atom testWithAction(Actions &a, Atom parent, float condition, int amount) {
		Atom test = a.add(parent, "test", 0);
		a.expressionOfConstant(test, condition);
		Atom list = a.add(test, "list", 0);
		Atom action = a.action(59991, list);
		a.parameterShort(action, (uint32)amount);
		return test;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The operators

	void test_the_operators_of_arithmetic() {
		for (uint i = 0; i < kVersions; i++) {
			const QuickTime::Version v = version(i);
			TS_ASSERT_EQUALS(applied(v, "add ", 2, 3), 5.0f);
			TS_ASSERT_EQUALS(applied(v, "sub ", 2, 3), -1.0f);
			TS_ASSERT_EQUALS(applied(v, "mult", 2, 3), 6.0f);
			TS_ASSERT_EQUALS(applied(v, "div ", 7, 2), 3.5f);
			TS_ASSERT_EQUALS(applied(v, "neg ", 3, 99), -3.0f);
			TS_ASSERT_EQUALS(applied(v, "neg ", -2, 0), 2.0f);
			TS_ASSERT_EQUALS(applied(v, "abs ", -3, 0), 3.0f);
			TS_ASSERT_EQUALS(applied(v, "abs ", 4, 0), 4.0f);
		}
	}

	void test_a_division_by_0_is_0() {
		for (uint i = 0; i < kVersions; i++) {
			const QuickTime::Version v = version(i);
			TS_ASSERT_EQUALS(applied(v, "div ", 7, 0), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "div ", 7, -0.0f), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "div ", 0, 0), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "div ", -9, 4), -2.25f);
		}
	}

	void test_the_integer_operators_cut_the_numbers_and_never_divide_by_0() {
		for (uint i = 0; i < kVersions; i++) {
			const QuickTime::Version v = version(i);
			TS_ASSERT_EQUALS(applied(v, "mod ", 7, 3), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "mod ", -7, 3), -1.0f);
			TS_ASSERT_EQUALS(applied(v, "mod ", 7, -3), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "mod ", 7, 0), 0.0f);
			// 0.9 is cut to 0
			TS_ASSERT_EQUALS(applied(v, "mod ", 7, 0.9f), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "mod ", 7.9f, 3.9f), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "idiv", 7, 2), 3.0f);
			TS_ASSERT_EQUALS(applied(v, "idiv", -7, 2), -3.0f);
			TS_ASSERT_EQUALS(applied(v, "idiv", 7, 0), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "idiv", 7.9f, 2.9f), 3.0f);
			// 1e10 is 0x2540BE400, of which the low 32 bits, 0x540BE400 = 1410065408, are divided
			TS_ASSERT_EQUALS(applied(v, "idiv", 1e10f, 3), 470021792.0f);
		}
	}

	void test_the_operators_of_logic() {
		for (uint i = 0; i < kVersions; i++) {
			const QuickTime::Version v = version(i);
			TS_ASSERT_EQUALS(applied(v, "or  ", 0, 0), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "or  ", 0, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "or  ", -3, 0), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "and ", 1, 0), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "and ", 1, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "and ", 0, 2), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "not ", 0, 0), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "not ", 5, 0), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "not ", -0.0f, 0), 1.0f);
		}
	}

	// The names of the operators of the original say the other way round what they do: the operator
	// "<" is true when its left operand is less than its right one.
	void test_the_operators_of_comparison_compare_left_with_right() {
		for (uint i = 0; i < kVersions; i++) {
			const QuickTime::Version v = version(i);
			TS_ASSERT_EQUALS(applied(v, "<   ", 1, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "<   ", 2, 1), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "<   ", 2, 2), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "<=  ", 2, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "<=  ", 3, 2), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "<=  ", 1, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, ">   ", 3, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, ">   ", 2, 3), 0.0f);
			TS_ASSERT_EQUALS(applied(v, ">   ", 2, 2), 0.0f);
			TS_ASSERT_EQUALS(applied(v, ">=  ", 2, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, ">=  ", 2, 3), 0.0f);
			TS_ASSERT_EQUALS(applied(v, ">=  ", 3, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "=   ", 2, 2), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "=   ", 2, 3), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "!=  ", 2, 3), 1.0f);
			TS_ASSERT_EQUALS(applied(v, "!=  ", 2, 2), 0.0f);
		}
	}

	void test_a_number_that_is_not_one_is_compared_as_the_processor_of_the_original_does() {
		const float nan = notANumber();

		// QuickTime 4 and 5: "less" is "not greater or equal", which is also true when one of them is not a number
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion4_12, "<   ", nan, 1), 1.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion4_12, "<   ", 1, nan), 1.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion5_02, "<   ", nan, 1), 1.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion3_0, "<   ", nan, 1), 0.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion3_0, "<   ", 1, nan), 0.0f);

		// "not equal" is "less or greater" in 4 and 5, and true for a number that is not one in 3.0
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion4_12, "!=  ", nan, 1), 0.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion5_02, "!=  ", 1, nan), 0.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion3_0, "!=  ", nan, 1), 1.0f);

		// the rest does not look at the processor flags
		for (uint i = 0; i < kVersions; i++) {
			const QuickTime::Version v = version(i);
			TS_ASSERT_EQUALS(applied(v, "=   ", nan, nan), 0.0f);
			TS_ASSERT_EQUALS(applied(v, "<=  ", nan, 1), 0.0f);
			TS_ASSERT_EQUALS(applied(v, ">   ", nan, 1), 0.0f);
			TS_ASSERT_EQUALS(applied(v, ">=  ", 1, nan), 0.0f);
			TS_ASSERT(isNotANumber(applied(v, "abs ", nan, 0)));
			TS_ASSERT(isNotANumber(applied(v, "neg ", nan, 0)));
		}

		// a number that is not one counts as 0 for the logic of QuickTime 4 and 5, and as non-zero in 3.0
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion4_12, "and ", nan, 1), 0.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion3_0, "and ", nan, 1), 1.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion5_02, "or  ", nan, 0), 0.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion3_0, "or  ", nan, 0), 1.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion4_12, "not ", nan, 0), 1.0f);
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion3_0, "not ", nan, 0), 0.0f);

		// and the division by a number that is not one is 0 in 4 and 5 only
		TS_ASSERT_EQUALS(applied(QuickTime::kVersion4_12, "div ", 5, nan), 0.0f);
		TS_ASSERT(isNotANumber(applied(QuickTime::kVersion3_0, "div ", 5, nan)));
	}

	void test_the_ids_of_the_operators() {
		using QuickTimeModern::wiredOperatorForId;
		const char *known[17] = {"!=  ", "<   ", "<=  ", "=   ", ">   ", ">=  ", "abs ", "add ", "and ", "div ", "idiv", "mod ", "mult", "neg ", "not ", "or  ", "sub "};
		for (int i = 0; i < 17; i++)
			TS_ASSERT(wiredOperatorForId(QuickTimeModernWiredTest::tag(known[i])) != QuickTimeModern::kWiredOperatorNone);

		TS_ASSERT_EQUALS(wiredOperatorForId(QuickTimeModernWiredTest::tag("xor ")), QuickTimeModern::kWiredOperatorNone);
		TS_ASSERT_EQUALS(wiredOperatorForId(QuickTimeModernWiredTest::tag("add")), QuickTimeModern::kWiredOperatorNone);
		TS_ASSERT_EQUALS(wiredOperatorForId(0), QuickTimeModern::kWiredOperatorNone);
	}

	// The expressions

	void test_an_expression_of_one_operand_is_the_operand() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom expr = a.expressionOfConstant(0, 2.5f);
			QuickTimeModern::WiredContext c = m.context();

			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT_EQUALS(value, 2.5f);

			QuickTimeModern::WiredValue full;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, full), kOk);
			TS_ASSERT_EQUALS(full.number, 2.5f);
			TS_ASSERT(!full.isText);
		}
	}

	void test_the_operands_of_an_operator_are_combined_from_the_left() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			// 1 + 2 + 3
			Atom sum = a.expression(0);
			Atom add = a.operation(sum, "add ");
			a.constantOperand(add, 1);
			a.constantOperand(add, 2);
			a.constantOperand(add, 3);
			// (10 - 3) - 2
			Atom difference = a.expression(0);
			Atom sub = a.operation(difference, "sub ");
			a.constantOperand(sub, 10);
			a.constantOperand(sub, 3);
			a.constantOperand(sub, 2);
			// (100 / 5) / 2
			Atom quotient = a.expression(0);
			Atom div = a.operation(quotient, "div ");
			a.constantOperand(div, 100);
			a.constantOperand(div, 5);
			a.constantOperand(div, 2);
			// 8 / 0 / 2
			Atom zero = a.expression(0);
			Atom divZero = a.operation(zero, "div ");
			a.constantOperand(divZero, 8);
			a.constantOperand(divZero, 0);
			a.constantOperand(divZero, 2);
			QuickTimeModern::WiredContext c = m.context();

			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), sum, value), kOk);
			TS_ASSERT_EQUALS(value, 6.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), difference, value), kOk);
			TS_ASSERT_EQUALS(value, 5.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), quotient, value), kOk);
			TS_ASSERT_EQUALS(value, 10.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), zero, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
		}
	}

	void test_an_operator_with_one_operand_uses_it_as_the_left_one_and_0_as_the_right_one() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom negation = a.expression(0);
			a.constantOperand(a.operation(negation, "neg "), 4);
			Atom negated = a.expression(0);
			a.constantOperand(a.operation(negated, "not "), 0);
			// x + 0 and x - 0
			Atom added = a.expression(0);
			a.constantOperand(a.operation(added, "add "), 7);
			// x < 0
			Atom less = a.expression(0);
			a.constantOperand(a.operation(less, "<   "), -1);
			QuickTimeModern::WiredContext c = m.context();

			float value = 9;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), negation, value), kOk);
			TS_ASSERT_EQUALS(value, -4.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), negated, value), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), added, value), kOk);
			TS_ASSERT_EQUALS(value, 7.0f);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), less, value), kOk);
			TS_ASSERT_EQUALS(value, 1.0f);
		}
	}

	void test_an_expression_is_made_of_operands_that_are_expressions() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			// 1 + (2 * 5)
			Atom outer = a.expression(0);
			Atom add = a.operation(outer, "add ");
			a.constantOperand(add, 1);
			Atom operand = a.operand(add, 1);
			Atom inner = a.expression(operand);
			Atom mult = a.operation(inner, "mult");
			a.constantOperand(mult, 2);
			a.constantOperand(mult, 5);
			QuickTimeModern::WiredContext c = m.context();

			float value = 0;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), outer, value), kOk);
			TS_ASSERT_EQUALS(value, 11.0f);
		}
	}

	void test_only_the_first_operator_counts_and_it_counts_once_for_each_operator() {
		Movie m(QuickTime::kVersion3_0);
		Actions a;
		Atom expr = a.expression(0);
		Atom add = a.operation(expr, "add ");
		a.constantOperand(add, 1);
		a.constantOperand(add, 2);
		Atom mult = a.operation(expr, "mult");
		a.constantOperand(mult, 5);
		a.constantOperand(mult, 5);
		QuickTimeModern::WiredContext c = m.context();

		float value = 0;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
		TS_ASSERT_EQUALS(value, 3.0f);
	}

	void test_what_cannot_be_an_expression_is_refused() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			Actions a;
			QuickTimeModern::WiredContext c = m.context();
			float value = 5;

			// an atom that is not an expression
			Atom notExpression = a.add(0, "parm", 0);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), notExpression, value), kInvalidMedia);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), 0, value), kInvalidMedia);

			// an operator that nobody knows
			Atom unknown = a.expression(0);
			a.constantOperand(a.operation(unknown, "xor "), 1);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), unknown, value), kInvalidMedia);

			// an expression with nothing in it is 0
			Atom empty = a.expression(0);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), empty, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);

			// an operator without operands is 0
			Atom hollow = a.expression(0);
			a.operation(hollow, "add ");
			value = 5;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), hollow, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
		}
	}

	void test_an_operand_that_the_release_does_not_have_is_0() {
		// the code 19 was added in QuickTime 4 and the code 26 in QuickTime 5
		const int32 codes[2] = {19, 26};
		const QuickTime::Version firstRelease[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint code = 0; code < 2; code++) {
			for (uint i = 0; i < kVersions; i++) {
				Movie m(version(i));
				if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
					TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
					continue;
				}

				FixedOperand *provider = new FixedOperand();
				provider->answer.number = 9.0f;
				m.engine->adoptOperandProvider(provider);
				m.engine->registerOperands(codes[code], codes[code], provider);

				Actions a;
				Atom expr = a.expression(0);
				a.operand(expr, codes[code]);
				QuickTimeModern::WiredContext c = m.context();

				float value = 3;
				TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
				if (version(i) >= firstRelease[code]) {
					TS_ASSERT_EQUALS(value, 9.0f);
					TS_ASSERT_EQUALS(provider->asked, 1);
				} else {
					TS_ASSERT_EQUALS(value, 0.0f);
					TS_ASSERT_EQUALS(provider->asked, 0);
				}
			}
		}
	}

	void test_an_operand_that_nobody_provides_is_0() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			Actions a;
			Atom expr = a.expression(0);
			a.operand(expr, 5000);
			Atom second = a.expression(0);
			// 4103 is an action of QuickTime VR and no operand
			a.operand(second, 4103);
			QuickTimeModern::WiredContext c = m.context();

			float value = 4;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), expr, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
			value = 4;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), second, value), kOk);
			TS_ASSERT_EQUALS(value, 0.0f);
		}
	}

	void test_the_error_of_an_operand_is_the_error_of_the_expression() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			FixedOperand *provider = new FixedOperand();
			provider->result = -2101;
			m.engine->adoptOperandProvider(provider);
			m.engine->registerOperands(3079, 3079, provider);

			Actions a;
			Atom single = a.expression(0);
			a.operand(single, 3079);
			Atom sum = a.expression(0);
			Atom add = a.operation(sum, "add ");
			a.constantOperand(add, 1);
			a.operand(add, 3079);
			QuickTimeModern::WiredContext c = m.context();

			float value = 4;
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), single, value), -2101);
			TS_ASSERT_EQUALS(c.evaluate(m.list(a), sum, value), -2101);
			TS_ASSERT_EQUALS(provider->asked, 2);
		}
	}

	void test_a_text_is_kept_only_for_the_expression_of_one_operand_in_quicktime_5() {
		Movie m(QuickTime::kVersion5_02);
		if (!m.resolvesMovies()) {
			TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
			return;
		}

		FixedOperand *text = new FixedOperand();
		text->answer.isText = true;
		text->answer.text = "seven";
		text->answer.number = 7.0f;
		m.engine->adoptOperandProvider(text);
		m.engine->registerOperands(10240, 10243, text);

		Actions a;
		Atom single = a.expression(0);
		a.operand(single, 10243);
		Atom sum = a.expression(0);
		Atom add = a.operation(sum, "add ");
		a.constantOperand(add, 1);
		a.operand(add, 10243);
		QuickTimeModern::WiredContext c = m.context();

		QuickTimeModern::WiredValue value;
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), single, value), kOk);
		TS_ASSERT(value.isText);
		TS_ASSERT_EQUALS(value.text, "seven");
		TS_ASSERT_EQUALS(value.number, 7.0f);

		// in an operator the text is the number that it makes
		TS_ASSERT_EQUALS(c.evaluate(m.list(a), sum, value), kOk);
		TS_ASSERT(!value.isText);
		TS_ASSERT_EQUALS(value.number, 8.0f);

		// the other releases do not have the code
		Movie four(QuickTime::kVersion4_12);
		QuickTimeModern::WiredContext c4 = four.context();
		if (four.resolvesMovies()) {
			TS_ASSERT_EQUALS(c4.evaluate(four.list(a), single, value), kOk);
			TS_ASSERT(!value.isText);
			TS_ASSERT_EQUALS(value.number, 0.0f);
		}
	}

	// The tests of the actions "case" and "while"

	void test_the_case_action_runs_the_list_of_the_first_test_that_is_not_0() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			if (!m.runsActions()) {
				TS_WARN("the engine does not run actions yet: the lists of tests are not tried");
				continue;
			}

			CountingAction *counter = new CountingAction();
			m.engine->adoptActionHandler(counter);
			m.engine->registerActions(59991, 59991, counter);

			Actions a;
			Atom action = a.action(6144);
			testWithAction(a, action, 0, 1);
			Atom second = testWithAction(a, action, 2, 10);
			// a second action in the list of the second test
			Atom secondList = a.container.findChild(second, QuickTimeModernWiredTest::tag("list"), 1);
			Atom more = a.action(59991, secondList);
			a.parameterShort(more, 100);
			testWithAction(a, action, 1, 1000);
			QuickTimeModern::WiredContext c = m.context();

			TS_ASSERT_EQUALS(QuickTimeModern::wiredEvaluateTestList(c, m.list(a), action), kOk);
			// the two actions of the second list, and nothing of the third
			TS_ASSERT_EQUALS(counter->count, 2);
			TS_ASSERT_EQUALS(counter->sum, 110);
		}
	}

	void test_the_case_action_runs_nothing_when_no_test_is_true_and_refuses_an_action_without_tests() {
		Movie m(QuickTime::kVersion3_0);
		if (!m.runsActions()) {
			TS_WARN("the engine does not run actions yet: the lists of tests are not tried");
			return;
		}

		CountingAction *counter = new CountingAction();
		m.engine->adoptActionHandler(counter);
		m.engine->registerActions(59991, 59991, counter);

		Actions a;
		Atom action = a.action(6144);
		testWithAction(a, action, 0, 1);
		testWithAction(a, action, 0, 2);
		// a test that has an expression and no list is passed by, and one with a list and no expression too
		Atom noList = a.add(action, "test", 0);
		a.expressionOfConstant(noList, 1);
		Atom noExpression = a.add(action, "test", 0);
		Atom list = a.add(noExpression, "list", 0);
		Atom inList = a.action(59991, list);
		a.parameterShort(inList, 5);
		Atom empty = a.action(6144);
		QuickTimeModern::WiredContext c = m.context();

		TS_ASSERT_EQUALS(QuickTimeModern::wiredEvaluateTestList(c, m.list(a), action), kOk);
		TS_ASSERT_EQUALS(counter->count, 0);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredEvaluateTestList(c, m.list(a), empty), kInvalidMedia);
	}

	void test_a_test_of_a_number_that_is_not_one_runs_in_quicktime_3_only() {
		const float nan = notANumber();
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			if (!m.runsActions()) {
				TS_WARN("the engine does not run actions yet: the lists of tests are not tried");
				continue;
			}

			CountingAction *counter = new CountingAction();
			m.engine->adoptActionHandler(counter);
			m.engine->registerActions(59991, 59991, counter);

			Actions a;
			Atom action = a.action(6144);
			testWithAction(a, action, nan, 1);
			QuickTimeModern::WiredContext c = m.context();

			TS_ASSERT_EQUALS(QuickTimeModern::wiredEvaluateTestList(c, m.list(a), action), kOk);
			TS_ASSERT_EQUALS(counter->count, version(i) < QuickTime::kVersion4_12 ? 1 : 0);
		}
	}

	// The list of a "while" runs as long as the expression is not 0; this one counts a variable that the
	// action adds 1 to
	class AddToVariable : public QuickTimeModern::WiredActionHandler {
	public:
		explicit AddToVariable(FixedOperand *variable) : _variable(variable), runs(0) {}

		QuickTime::ComponentResult execute(QuickTimeModern::WiredContext &context, int32 command, const QuickTimeModern::WiredActionList &actions, QuickTimeModern::WiredAtom action) override {
			runs++;
			_variable->answer.number += 1.0f;
			return 0;
		}

		int runs;

	private:
		FixedOperand *_variable;
	};

	void test_the_while_action_runs_its_list_until_the_expression_is_0() {
		for (uint i = 0; i < kVersions; i++) {
			Movie m(version(i));
			if (version(i) >= QuickTime::kVersion4_12 && !m.resolvesMovies()) {
				TS_WARN("the movies are not resolved: the expressions of QuickTime 4 and 5 are not tried");
				continue;
			}

			if (!m.runsActions()) {
				TS_WARN("the engine does not run actions yet: the lists of tests are not tried");
				continue;
			}

			FixedOperand *variable = new FixedOperand();
			m.engine->adoptOperandProvider(variable);
			m.engine->registerOperands(3079, 3079, variable);
			AddToVariable *add = new AddToVariable(variable);
			m.engine->adoptActionHandler(add);
			m.engine->registerActions(59992, 59992, add);

			Actions a;
			Atom action = a.action(6145);
			Atom test = a.add(action, "test", 0);
			// the variable is less than 3
			Atom expr = a.expression(test);
			Atom less = a.operation(expr, "<   ");
			a.operand(less, 3079);
			a.constantOperand(less, 3);
			Atom list = a.add(test, "list", 0);
			a.action(59992, list);
			QuickTimeModern::WiredContext c = m.context();

			TS_ASSERT_EQUALS(QuickTimeModern::wiredRunConditional(c, m.list(a), action), kOk);
			TS_ASSERT_EQUALS(add->runs, 3);
			TS_ASSERT_EQUALS(variable->answer.number, 3.0f);

			// the test is false at once the second time
			TS_ASSERT_EQUALS(QuickTimeModern::wiredRunConditional(c, m.list(a), action), kOk);
			TS_ASSERT_EQUALS(add->runs, 3);
		}
	}

	void test_the_while_action_has_no_limit_to_the_number_of_runs() {
		Movie m(QuickTime::kVersion4_12);
		if (!m.resolvesMovies() || !m.runsActions()) {
			TS_WARN("the engine does not run actions yet: the lists of tests are not tried");
			return;
		}

		FixedOperand *variable = new FixedOperand();
		m.engine->adoptOperandProvider(variable);
		m.engine->registerOperands(3079, 3079, variable);
		AddToVariable *add = new AddToVariable(variable);
		m.engine->adoptActionHandler(add);
		m.engine->registerActions(59992, 59992, add);

		// the variable is less than 250000: the list runs that many times
		Actions a;
		Atom action = a.action(6145);
		Atom test = a.add(action, "test", 0);
		Atom expr = a.expression(test);
		Atom less = a.operation(expr, "<   ");
		a.operand(less, 3079);
		a.constantOperand(less, 250000);
		Atom list = a.add(test, "list", 0);
		a.action(59992, list);
		QuickTimeModern::WiredContext c = m.context();

		TS_ASSERT_EQUALS(QuickTimeModern::wiredRunConditional(c, m.list(a), action), kOk);
		TS_ASSERT_EQUALS(add->runs, 250000);
	}

	void test_the_while_action_needs_a_test_and_passes_by_one_without_expression_or_list() {
		Movie m(QuickTime::kVersion3_0);
		Actions a;
		Atom none = a.action(6145);
		Atom incomplete = a.action(6145);
		Atom test = a.add(incomplete, "test", 0);
		a.add(test, "list", 0);
		QuickTimeModern::WiredContext c = m.context();

		TS_ASSERT_EQUALS(QuickTimeModern::wiredRunConditional(c, m.list(a), none), kInvalidMedia);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRunConditional(c, m.list(a), incomplete), kOk);
	}

	void test_the_list_of_a_test_runs_its_actions_in_order() {
		Movie m(QuickTime::kVersion3_0);
		if (!m.runsActions()) {
			TS_WARN("the engine does not run actions yet: the lists of tests are not tried");
			return;
		}

		CountingAction *counter = new CountingAction();
		m.engine->adoptActionHandler(counter);
		m.engine->registerActions(59991, 59991, counter);

		Actions a;
		Atom list = a.add(0, "list", 0);
		for (uint32 amount = 1; amount <= 3; amount++) {
			Atom action = a.action(59991, list);
			a.parameterShort(action, amount);
		}

		// something that is not an action is passed by
		a.add(list, "why ", 1);
		QuickTimeModern::WiredContext c = m.context();
		QuickTimeModern::wiredRunChildActions(c, m.list(a), list);
		TS_ASSERT_EQUALS(counter->count, 3);
		TS_ASSERT_EQUALS(counter->sum, 6);
	}
};
