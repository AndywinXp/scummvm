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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_EXPRESSION_H
#define VIDEO_QUICKTIME_MODERN_WIRED_EXPRESSION_H

#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

// The expressions of wired actions: the operators that combine numbers, and the lists of tests that
// the actions "case" and "while" run.

/** The operators of an `oper` atom; its id is the four characters of the operator. */
enum WiredOperator {
	kWiredOperatorNone,
	kWiredOperatorAdd,                  // 'add '
	kWiredOperatorSubtract,             // 'sub '
	kWiredOperatorMultiply,             // 'mult'
	kWiredOperatorDivide,               // 'div ': a divisor of 0 gives 0
	kWiredOperatorOr,                   // 'or  '
	kWiredOperatorAnd,                  // 'and '
	kWiredOperatorNot,                  // 'not '
	kWiredOperatorLess,                 // '<   '
	kWiredOperatorLessOrEqual,          // '<=  '
	kWiredOperatorEqual,                // '=   '
	kWiredOperatorNotEqual,             // '!=  '
	kWiredOperatorGreater,              // '>   '
	kWiredOperatorGreaterOrEqual,       // '>=  '
	kWiredOperatorModulo,               // 'mod ': integers, a divisor of 0 gives 0
	kWiredOperatorIntegerDivide,        // 'idiv': integers, a divisor of 0 gives 0
	kWiredOperatorAbsolute,             // 'abs '
	kWiredOperatorNegate                // 'neg '
};

/** The operator of an id, kWiredOperatorNone for an id that is not one. */
WiredOperator wiredOperatorForId(uint32 id);

/**
 * What an operator makes of two numbers; the operators that take one use the left. QuickTime 4 and
 * later answer the tests of numbers that are not numbers the way the processor flags say.
 */
float wiredApplyOperator(QuickTime::Version version, WiredOperator op, float left, float right);

/** The release of the movie that the context runs in. */
QuickTime::Version wiredVersion(WiredContext &context);

/**
 * Whether a release has an operand: the codes that it does not know are answered by 0 and no error.
 */
bool wiredOperandExists(QuickTime::Version version, int32 operand);

/**
 * Run the actions in the `actn` children of a list atom, one after the other (what a list of actions
 * of a test does). The results of the actions are not looked at.
 */
void wiredRunChildActions(WiredContext &context, const WiredActionList &actions, WiredAtom list);

/**
 * The action "case": the `test` atoms of the atom are looked at in order and the list of the first
 * one whose expression is not 0 runs; the others do not.
 *
 * @param testList  The atom of the action, whose children are the `test` atoms, each with an `expr`
 *                  and a `list` atom.
 * @return 0, kInvalidMedia for an atom that has no `test` atom, or the error of an expression
 */
QuickTime::ComponentResult wiredEvaluateTestList(WiredContext &context, const WiredActionList &actions, WiredAtom testList);

/**
 * The action "while": the list of the first `test` atom runs as long as its expression is not 0.
 * The loop has no limit, as in the original.
 */
QuickTime::ComponentResult wiredRunConditional(WiredContext &context, const WiredActionList &actions, WiredAtom parent);

} // End of namespace QuickTimeModern

#endif
