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

#include "video/quicktime/modern/errors.h"

#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_numbers.h"

namespace QuickTimeModern {

namespace {

using QuickTime::AtomContainer;
using QuickTime::ComponentResult;

const QuickTime::OSType kTagExpression = MKTAG('e', 'x', 'p', 'r');
const QuickTime::OSType kTagOperator = MKTAG('o', 'p', 'e', 'r');
const QuickTime::OSType kTagOperand = MKTAG('o', 'p', 'r', 'n');
const QuickTime::OSType kTagAction = MKTAG('a', 'c', 't', 'n');
const QuickTime::OSType kTagTest = MKTAG('t', 'e', 's', 't');
const QuickTime::OSType kTagList = MKTAG('l', 'i', 's', 't');

union FloatBits {
	float value;
	uint32 bits;
};

// The part of a number that is not its sign
uint32 magnitudeBits(float value) {
	FloatBits raw;
	raw.value = value;
	return raw.bits & 0x7FFFFFFFu;
}

// Whether a number is not 0. QuickTime 4 and later ask the flags of a compare with 0, which also
// say "equal" for a number that is not one: it counts as 0.
bool isNonZero(QuickTime::Version version, float value) {
	if (version >= QuickTime::kVersion4_12)
		return value < 0.0f || value > 0.0f;

	return magnitudeBits(value) != 0;
}

// The operands of the expression that a single operand stands for
ComponentResult evaluateOperand(WiredContext &context, const WiredActionList &actions, WiredAtom operandAtom, WiredValue &value) {
	value = WiredValue();

	const AtomContainer *container = actions.container;
	if (!container)
		return QuickTime::kAtomErrInvalidAtom;

	// The first atom inside the operand is the operand: its type is the code
	const WiredAtom valueAtom = container->firstChild(operandAtom);
	const int32 operand = (int32)container->typeOf(valueAtom);
	const QuickTime::Version version = wiredVersion(context);

	if (version >= QuickTime::kVersion4_12) {
		// The movie that the operand is for must exist, also for a constant
		ModernMovie *target = nullptr;
		context.resolveMovie(actions, valueAtom, target);
		if (!target)
			return kInvalidMovie;
	}

	// A code that the release does not know, or that nobody provides, is 0
	if (!wiredOperandExists(version, operand))
		return QuickTime::kNoErr;

	WiredOperandProvider *provider = context.engine().findOperandProvider(operand);
	if (!provider)
		return QuickTime::kNoErr;

	return provider->evaluate(context, operand, actions, valueAtom, value);
}

float resultOf(const WiredValue &value) {
	return value.number;
}

ComponentResult evaluateExpression(WiredContext &context, const WiredActionList &actions, WiredAtom expression, WiredValue &out) {
	const AtomContainer *container = actions.container;
	if (!container)
		return QuickTime::kAtomErrInvalidAtom;

	const QuickTime::Version version = wiredVersion(context);
	if (container->typeOf(expression) != kTagExpression)
		return kInvalidMedia;

	const WiredAtom first = container->firstChild(expression);
	const QuickTime::OSType firstType = container->typeOf(first);
	WiredValue result;

	if (firstType != kTagOperator) {
		// One operand: its value is the value of the expression, with a text from QuickTime 5.02
		if (firstType == kTagOperand) {
			WiredValue operand;
			ComponentResult error = evaluateOperand(context, actions, first, operand);
			if (error != QuickTime::kNoErr)
				return error;

			if (version >= QuickTime::kVersion5_02)
				result = operand;
			else
				result.number = resultOf(operand);
		}

		out = result;
		return QuickTime::kNoErr;
	}

	const uint operatorCount = container->countChildren(expression, kTagOperator);
	if (!operatorCount)
		return kInvalidMedia;

	// Each round looks at the first operator, as the original does
	float value = 0.0f;
	for (uint round = 0; round < operatorCount; round++) {
		int32 id = 0;
		const WiredAtom operatorAtom = container->findChild(expression, kTagOperator, 1, &id);
		if (!operatorAtom)
			continue;

		const WiredOperator op = wiredOperatorForId((uint32)id);
		if (op == kWiredOperatorNone)
			return kInvalidMedia;

		const uint operandCount = container->countChildren(operatorAtom, kTagOperand);
		if (!operandCount)
			continue;

		WiredValue operand;
		ComponentResult error = evaluateOperand(context, actions, container->findChild(operatorAtom, kTagOperand, 1), operand);
		if (error != QuickTime::kNoErr)
			return error;

		float running = resultOf(operand);
		if (operandCount == 1) {
			value = wiredApplyOperator(version, op, running, 0.0f);
			continue;
		}

		for (uint index = 2; index <= operandCount; index++) {
			error = evaluateOperand(context, actions, container->findChild(operatorAtom, kTagOperand, index), operand);
			if (error != QuickTime::kNoErr)
				return error;

			running = wiredApplyOperator(version, op, running, resultOf(operand));
			value = running;
		}
	}

	result.number = value;
	out = result;
	return QuickTime::kNoErr;
}

} // End of anonymous namespace

QuickTime::Version wiredVersion(WiredContext &context) {
	return context.movie().runtime().capabilities().version();
}

WiredOperator wiredOperatorForId(uint32 id) {
	switch (id) {
	case MKTAG('!', '=', ' ', ' '):
		return kWiredOperatorNotEqual;
	case MKTAG('<', ' ', ' ', ' '):
		return kWiredOperatorLess;
	case MKTAG('<', '=', ' ', ' '):
		return kWiredOperatorLessOrEqual;
	case MKTAG('=', ' ', ' ', ' '):
		return kWiredOperatorEqual;
	case MKTAG('>', ' ', ' ', ' '):
		return kWiredOperatorGreater;
	case MKTAG('>', '=', ' ', ' '):
		return kWiredOperatorGreaterOrEqual;
	case MKTAG('a', 'b', 's', ' '):
		return kWiredOperatorAbsolute;
	case MKTAG('a', 'd', 'd', ' '):
		return kWiredOperatorAdd;
	case MKTAG('a', 'n', 'd', ' '):
		return kWiredOperatorAnd;
	case MKTAG('d', 'i', 'v', ' '):
		return kWiredOperatorDivide;
	case MKTAG('i', 'd', 'i', 'v'):
		return kWiredOperatorIntegerDivide;
	case MKTAG('m', 'o', 'd', ' '):
		return kWiredOperatorModulo;
	case MKTAG('m', 'u', 'l', 't'):
		return kWiredOperatorMultiply;
	case MKTAG('n', 'e', 'g', ' '):
		return kWiredOperatorNegate;
	case MKTAG('n', 'o', 't', ' '):
		return kWiredOperatorNot;
	case MKTAG('o', 'r', ' ', ' '):
		return kWiredOperatorOr;
	case MKTAG('s', 'u', 'b', ' '):
		return kWiredOperatorSubtract;
	default:
		return kWiredOperatorNone;
	}
}

float wiredApplyOperator(QuickTime::Version version, WiredOperator op, float left, float right) {
	const bool modern = version >= QuickTime::kVersion4_12;

	switch (op) {
	case kWiredOperatorAdd:
		return right + left;

	case kWiredOperatorSubtract:
		return left - right;

	case kWiredOperatorMultiply:
		return right * left;

	case kWiredOperatorDivide:
		// QuickTime 4 compares the divisor with 0 with the flags that also say "equal" for a number
		// that is not one; QuickTime 3.0 looks at the bits
		if (modern ? !(right < 0.0f || right > 0.0f) : magnitudeBits(right) == 0)
			return 0.0f;

		return left / right;

	case kWiredOperatorOr:
		return isNonZero(version, left) || isNonZero(version, right) ? 1.0f : 0.0f;

	case kWiredOperatorAnd:
		return isNonZero(version, left) && isNonZero(version, right) ? 1.0f : 0.0f;

	case kWiredOperatorNot:
		return isNonZero(version, left) ? 0.0f : 1.0f;

	case kWiredOperatorLess:
		// A number that is not one is less than everything from QuickTime 4 on
		if (modern)
			return !(left >= right) ? 1.0f : 0.0f;

		return (double)right > (double)left ? 1.0f : 0.0f;

	case kWiredOperatorLessOrEqual:
		return (double)right >= (double)left ? 1.0f : 0.0f;

	case kWiredOperatorEqual:
		return right == left ? 1.0f : 0.0f;

	case kWiredOperatorNotEqual:
		// A number that is not one is not "not equal" from QuickTime 4 on
		if (modern)
			return left < right || left > right ? 1.0f : 0.0f;

		return right != left ? 1.0f : 0.0f;

	case kWiredOperatorGreater:
		return (double)right < (double)left ? 1.0f : 0.0f;

	case kWiredOperatorGreaterOrEqual:
		return (double)right <= (double)left ? 1.0f : 0.0f;

	case kWiredOperatorModulo:
	case kWiredOperatorIntegerDivide: {
		const int32 dividend = (int32)wiredTruncateToInt64((double)left);
		const int32 divisor = (int32)wiredTruncateToInt64((double)right);

		// The smallest integer over -1 does not fit: it is not answered by the original either
		if (!divisor || (divisor == -1 && dividend == (int32)0x80000000u))
			return 0.0f;

		return (float)(op == kWiredOperatorModulo ? dividend % divisor : dividend / divisor);
	}

	case kWiredOperatorAbsolute: {
		if (modern)
			return !(left >= 0.0f) ? -left : left;

		FloatBits raw;
		raw.value = left;
		return raw.bits <= 0x80000000u ? left : -left;
	}

	case kWiredOperatorNegate:
		return -left;

	default:
		return 0.0f;
	}
}

bool wiredOperandExists(QuickTime::Version version, int32 operand) {
	if (version >= QuickTime::kVersion5_02) {
		return (operand >= 1 && operand <= 30) || (operand >= 1024 && operand <= 1037) || (operand >= 2048 && operand <= 2059) ||
			(operand >= 3072 && operand <= 3095) || (operand >= 4096 && operand <= 4102) || (operand >= 5120 && operand <= 5125) ||
			(operand >= 6144 && operand <= 6154) || (operand >= 7168 && operand <= 7171) || (operand >= 8192 && operand <= 8201) ||
			operand == 9216 || (operand >= 10240 && operand <= 10243);
	}

	if (operand >= 1024 && operand <= 1028)
		return true;

	if ((operand >= 2048 && operand <= 2053) || (operand >= 3072 && operand <= 3093) || (operand >= 4096 && operand <= 4099) || (operand >= 5120 && operand <= 5123))
		return true;

	// The operands of the movie and of the system were added in QuickTime 4
	return operand >= 1 && operand <= (version >= QuickTime::kVersion4_12 ? 25 : 2);
}

void wiredRunChildActions(WiredContext &context, const WiredActionList &actions, WiredAtom list) {
	const AtomContainer *container = actions.container;
	if (!container)
		return;

	WiredActionList children;
	children.container = container;
	children.parent = list;

	const uint count = container->countChildren(list, kTagAction);
	for (uint index = 1; index <= count; index++)
		context.engine().runAction(context, children, container->findChild(list, kTagAction, index));
}

ComponentResult WiredContext::evaluate(const WiredActionList &actions, WiredAtom expression, WiredValue &value) {
	value = WiredValue();
	WiredValue result;
	ComponentResult error = evaluateExpression(*this, actions, expression, result);
	if (error == QuickTime::kNoErr)
		value = result;

	return error;
}

ComponentResult WiredContext::evaluate(const WiredActionList &actions, WiredAtom expression, float &value) {
	value = 0.0f;
	WiredValue result;
	ComponentResult error = evaluateExpression(*this, actions, expression, result);
	if (error == QuickTime::kNoErr)
		value = result.number;

	return error;
}

ComponentResult wiredEvaluateTestList(WiredContext &context, const WiredActionList &actions, WiredAtom testList) {
	const AtomContainer *container = actions.container;
	const uint count = container ? container->countChildren(testList, kTagTest) : 0;
	if (!count)
		return kInvalidMedia;

	const QuickTime::Version version = wiredVersion(context);
	bool matched = false;
	for (uint index = 1; index <= count && !matched; index++) {
		const WiredAtom test = container->findChild(testList, kTagTest, index);
		if (!test)
			continue;

		const WiredAtom expression = container->findChild(test, kTagExpression, 1);
		const WiredAtom list = container->findChild(test, kTagList, 1);
		if (!expression || !list)
			continue;

		float value = 0.0f;
		ComponentResult result = context.evaluate(actions, expression, value);
		if (result != QuickTime::kNoErr)
			return result;

		if (isNonZero(version, value)) {
			wiredRunChildActions(context, actions, list);
			matched = true;
		}
	}

	return QuickTime::kNoErr;
}

ComponentResult wiredRunConditional(WiredContext &context, const WiredActionList &actions, WiredAtom parent) {
	const AtomContainer *container = actions.container;
	const WiredAtom test = container ? container->findChild(parent, kTagTest, 1) : 0;
	if (!test)
		return kInvalidMedia;

	const WiredAtom expression = container->findChild(test, kTagExpression, 1);
	const WiredAtom list = container->findChild(test, kTagList, 1);
	if (!expression || !list)
		return QuickTime::kNoErr;

	const QuickTime::Version version = wiredVersion(context);
	for (;;) {
		float value = 0.0f;
		ComponentResult result = context.evaluate(actions, expression, value);
		if (result != QuickTime::kNoErr)
			return result;

		if (!isNonZero(version, value))
			break;

		wiredRunChildActions(context, actions, list);
	}

	return QuickTime::kNoErr;
}

} // End of namespace QuickTimeModern
