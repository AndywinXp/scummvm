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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_WIRED_BUILDER_H
#define TEST_VIDEO_QUICKTIME_MODERN_WIRED_BUILDER_H

// What the tests of the parameters, the expressions and the operands of wired actions share: a
// container that is written atom by atom, and a movie with the engine of wired actions.

#include "common/array.h"
#include "common/endian.h"

#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/modern/wired.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_params.h"

namespace QuickTimeModernWiredTest {

typedef QuickTime::AtomContainer::Atom Atom;
typedef Common::Array<byte> Bytes;

inline Bytes bytesBE16(uint32 value) {
	Bytes bytes;
	bytes.push_back((byte)(value >> 8));
	bytes.push_back((byte)value);
	return bytes;
}

inline Bytes bytesBE32(uint32 value) {
	Bytes bytes = bytesBE16(value >> 16);
	bytes.push_back((byte)(value >> 8));
	bytes.push_back((byte)value);
	return bytes;
}

inline Bytes bytesFloat(float value) {
	uint32 bits;
	memcpy(&bits, &value, sizeof(bits));
	return bytesBE32(bits);
}

inline Bytes bytesOf(const char *text) {
	Bytes bytes;
	for (; *text; text++)
		bytes.push_back((byte)*text);

	return bytes;
}

inline Bytes join(const Bytes &first, const Bytes &second) {
	Bytes bytes = first;
	for (uint i = 0; i < second.size(); i++)
		bytes.push_back(second[i]);

	return bytes;
}

inline uint32 tag(const char *four) {
	return MKTAG(four[0], four[1], four[2], four[3]);
}

/**
 * The container that holds a list of actions, written the way a movie writes it: an `actn` atom for
 * each action, with the atoms `whic`, `parm`, `flag`, `minv` and `maxv` in it.
 */
class Actions {
public:
	Actions() {
		container.create();
	}

	Atom add(Atom parent, uint32 type, int32 id, const Bytes &data = Bytes()) {
		Atom atom = 0;
		TS_ASSERT_EQUALS(container.insertChild(parent, type, id, 0, data.empty() ? nullptr : data.data(), data.size(), &atom), 0);
		return atom;
	}

	Atom add(Atom parent, const char *type, int32 id, const Bytes &data = Bytes()) {
		return add(parent, tag(type), id, data);
	}

	/** An action with the code, in the atom `parent` (the root for none). */
	Atom action(int32 code, Atom parent = 0) {
		Atom atom = add(parent, "actn", 0);
		add(atom, "whic", 1, bytesBE32((uint32)code));
		return atom;
	}

	/** A parameter with data, which is the next one of the action. */
	Atom parameter(Atom action, const Bytes &data) {
		return add(action, "parm", 0, data);
	}

	Atom parameterByte(Atom action, uint32 value) {
		Bytes data;
		data.push_back((byte)value);
		return parameter(action, data);
	}

	Atom parameterShort(Atom action, uint32 value) {
		return parameter(action, bytesBE16(value));
	}

	Atom parameterLong(Atom action, uint32 value) {
		return parameter(action, bytesBE32(value));
	}

	Atom parameterFloat(Atom action, float value) {
		return parameter(action, bytesFloat(value));
	}

	/** A parameter with no data, to hold what is in it (an expression). */
	Atom parameterHolder(Atom action) {
		return add(action, "parm", 0);
	}

	void flags(Atom action, int32 index, uint32 value) {
		add(action, "flag", index, bytesBE32(value));
	}

	void minimum(Atom action, int32 index, const Bytes &data) {
		add(action, "minv", index, data);
	}

	void maximum(Atom action, int32 index, const Bytes &data) {
		add(action, "maxv", index, data);
	}

	// Expressions

	/** The atom `expr` with an operator, which takes the operands that are added to it. */
	Atom expression(Atom parent) {
		return add(parent, "expr", 0);
	}

	/** An operator `oper`, whose id is its four characters. */
	Atom operation(Atom expression, const char *op) {
		return add(expression, "oper", (int32)tag(op));
	}

	/** An operand `oprn` of a code, with the data of the atom of that code. */
	Atom operand(Atom parent, int32 code, const Bytes &data = Bytes()) {
		Atom operand = add(parent, "oprn", 0);
		return add(operand, (uint32)code, 1, data);
	}

	Atom constantOperand(Atom parent, float value) {
		return operand(parent, 2, bytesFloat(value));
	}

	/** An expression that is made of one operand. */
	Atom expressionOfConstant(Atom parent, float value) {
		Atom expr = expression(parent);
		constantOperand(expr, value);
		return expr;
	}

	/** The parameter of an action that holds the expression, with the constant as the only operand. */
	Atom parameterExpression(Atom action, float value) {
		Atom holder = parameterHolder(action);
		expressionOfConstant(holder, value);
		return holder;
	}

	QuickTime::AtomContainer container;
};

/** The operand that a test answers with a number or a text, and counts the questions. */
class FixedOperand : public QuickTimeModern::WiredOperandProvider {
public:
	FixedOperand() : asked(0), result(0) {}

	QuickTime::ComponentResult evaluate(QuickTimeModern::WiredContext &context, int32 operand, const QuickTimeModern::WiredActionList &actions, QuickTimeModern::WiredAtom valueAtom, QuickTimeModern::WiredValue &value) override {
		asked++;
		lastOperand = operand;
		value = answer;
		return result;
	}

	int asked;
	int32 lastOperand;
	QuickTimeModern::WiredValue answer;
	QuickTime::ComponentResult result;
};

/** The action that a test counts: it adds its parameter 1, a short, to the counter. */
class CountingAction : public QuickTimeModern::WiredActionHandler {
public:
	CountingAction() : count(0), sum(0) {}

	QuickTime::ComponentResult execute(QuickTimeModern::WiredContext &context, int32 command, const QuickTimeModern::WiredActionList &actions, QuickTimeModern::WiredAtom action) override {
		count++;
		int16 amount = 1;
		QuickTimeModern::WiredParameters parameters(context, actions, action);
		parameters.readShort(1, amount);
		sum += amount;
		return 0;
	}

	int count;
	int sum;
};

/** A movie with the engine of the wired actions, in a release. */
class Movie {
public:
	explicit Movie(QuickTime::Version version) : rig(version), movie(nullptr), engine(nullptr) {
		movie = rig.openOne();
		movie->enableWiredActions(true);
		engine = movie->wired();
		target.track = movie->trackAt(0);
	}

	QuickTimeModern::WiredContext context(const QuickTimeModern::WiredEvent *event = nullptr) {
		return QuickTimeModern::WiredContext(*engine, event, target);
	}

	QuickTimeModern::WiredActionList list(const Actions &actions, Atom parent = 0) {
		QuickTimeModern::WiredActionList result;
		result.container = &actions.container;
		result.parent = parent;
		return result;
	}

	/**
	 * Whether the targets of the engine are written: until the engine of the actions of the movie is,
	 * the movie cannot be resolved, and the operands of QuickTime 4 and later cannot be answered.
	 */
	bool resolvesMovies() {
		Actions actions;
		QuickTimeModern::WiredContext c = context();
		QuickTimeModern::ModernMovie *found = nullptr;
		return c.resolveMovie(list(actions), 0, found) == 0 && found != nullptr;
	}

	/** Whether the engine runs the actions that its handlers are registered for. */
	bool runsActions() {
		CountingAction *probe = new CountingAction();
		engine->adoptActionHandler(probe);
		engine->registerActions(59990, 59990, probe);

		Actions actions;
		Atom action = actions.action(59990);
		QuickTimeModern::WiredContext c = context();
		engine->runAction(c, list(actions), action);
		return probe->count == 1;
	}

	QuickTimeModernMovieTest::Rig rig;
	QuickTimeModern::ModernMovie *movie;
	QuickTimeModern::WiredEngine *engine;
	QuickTimeModern::WiredTarget target;
};

} // End of namespace QuickTimeModernWiredTest

#endif
