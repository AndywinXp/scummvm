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

#include "common/endian.h"
#include "common/events.h"
#include "common/keyboard.h"
#include "common/system.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_params.h"

namespace QuickTimeModern {

namespace {

using QuickTime::AtomContainer;
using QuickTime::ComponentResult;

const QuickTime::OSType kTagExpression = MKTAG('e', 'x', 'p', 'r');

// The codes of the operands that the provider below answers
enum Operand {
	kOperandExpression = 1,
	kOperandConstant = 2,
	kOperandMouseHorizontal = 5120,
	kOperandMouseVertical = 5121,
	kOperandKeyIsDown = 5122,
	kOperandRandom = 5123
};

// The modifiers of a key and the state of the button, as the operand asks for them
enum Modifier {
	kModifierButton = 0x0080,
	kModifierCommand = 0x0100,
	kModifierShift = 0x0200,
	kModifierAlphaLock = 0x0400,
	kModifierOption = 0x0800,
	kModifierControl = 0x1000
};

bool isPointEvent(const WiredEvent &event) {
	switch (event.type) {
	case kWiredEventClick:
	case kWiredEventClickEnd:
	case kWiredEventClickEndTrigger:
	case kWiredEventEnter:
	case kWiredEventExit:
	case kWiredEventMove:
		return true;
	default:
		return false;
	}
}

// Where the pointer is, in the coordinates of the picture of the movie: the place of the event that
// runs the actions when it has one, otherwise the place that the host says
Common::Point pointerPosition(WiredContext &context) {
	const WiredEvent *event = context.event();
	if (event && isPointEvent(*event))
		return event->where;

	if (g_system && g_system->getEventManager())
		return g_system->getEventManager()->getMousePos();

	return Common::Point();
}

// The modifiers that are held down and the button, in the bits of the operand
uint16 currentModifiers() {
	if (!g_system || !g_system->getEventManager())
		return 0;

	const int state = g_system->getEventManager()->getModifierState();
	const bool control = (state & Common::KBD_CTRL) != 0;
	const bool alt = (state & Common::KBD_ALT) != 0;
	uint16 modifiers = 0;

	if (control && alt)
		modifiers |= kModifierOption;
	else if (control)
		modifiers |= kModifierCommand;
	else if (alt)
		modifiers |= kModifierControl;

	if (state & Common::KBD_SHIFT)
		modifiers |= kModifierShift;

	if (state & Common::KBD_CAPS)
		modifiers |= kModifierAlphaLock;

	if (g_system->getEventManager()->getButtonState() & 1)
		modifiers |= kModifierButton;

	return modifiers;
}

// The provider of the operands that do not belong to a movie, a track or a sprite: an expression, a
// constant, the pointer, the keys and a random number
class GeneralOperands : public WiredOperandProvider {
public:
	GeneralOperands() : _randomSeed(1) {}

	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		switch (operand) {
		case kOperandExpression:
			return evaluateExpression(context, actions, valueAtom, value);
		case kOperandConstant:
			return evaluateConstant(actions, valueAtom, value);
		case kOperandMouseHorizontal:
		case kOperandMouseVertical:
			return evaluateMouse(context, operand, actions, valueAtom, value);
		case kOperandKeyIsDown:
			return evaluateKeyIsDown(context, actions, valueAtom, value);
		case kOperandRandom:
			return evaluateRandom(context, actions, valueAtom, value);
		default:
			return QuickTime::kNoErr;
		}
	}

private:
	uint32 _randomSeed;

	ComponentResult evaluateExpression(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		// The value of the expression inside the operand
		WiredAtom expression = actions.container ? actions.container->findChild(valueAtom, kTagExpression, 1) : 0;
		return context.evaluate(actions, expression, value);
	}

	// The four bytes of the atom are the number
	ComponentResult evaluateConstant(const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		const AtomContainer *container = actions.container;
		if (!container)
			return QuickTime::kAtomErrInvalidAtom;

		uint32 size = 0;
		const WiredAtom target = valueAtom ? valueAtom : AtomContainer::kRoot;
		if (container->countChildren(target, 0))
			return QuickTime::kAtomErrNotLeaf;

		const byte *data = container->dataOf(target, size);
		if (!data)
			return QuickTime::kAtomErrInvalidAtom;

		if (size != 4)
			return kParamErr;

		const uint32 bits = READ_BE_UINT32(data);
		memcpy(&value.number, &bits, sizeof(bits));
		return QuickTime::kNoErr;
	}

	// The position of the pointer in the coordinates of the track that the operand is for
	ComponentResult evaluateMouse(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernTrack *track = context.resolveTrack(actions, valueAtom);
		if (!track)
			return kTrackNotInMovie;

		QuickTime::Matrix inverse;
		QuickTime::matrixInverse(track->displayMatrix(), inverse);

		// A point is moved as the toolbox moves one: as 16.16 numbers, and then rounded
		const Common::Point where = pointerPosition(context);
		QuickTime::Fixed point[2] = {(QuickTime::Fixed)((uint32)(int32)where.x << 16), (QuickTime::Fixed)((uint32)(int32)where.y << 16)};
		QuickTime::transformPoints(inverse, point, 1);

		value.number = (float)QuickTime::fixRound(point[operand == kOperandMouseHorizontal ? 0 : 1]);
		return QuickTime::kNoErr;
	}

	// 1 when the modifiers that the operand names are held and the key too. The host does not tell
	// which keys are down, so a key that is named is never found down.
	ComponentResult evaluateKeyIsDown(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		WiredParameters parameters(context, actions, valueAtom);
		int16 required = 0;
		byte character = 0;

		ComponentResult result = parameters.readShort(1, required);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readByte(2, character);
		if (result != QuickTime::kNoErr)
			return result;

		bool modifiersMatch = true;
		bool characterMatches = true;
		if (required)
			modifiersMatch = (currentModifiers() & (uint16)required) != 0;

		if (character)
			characterMatches = false;

		value.number = modifiersMatch && characterMatches ? 1.0f : 0.0f;
		return QuickTime::kNoErr;
	}

	// The generator of the toolbox: the numbers 16807 times the one before, modulo 2^31 - 1, with 1 to
	// start with; the answer is the low 16 bits and never -32768
	int16 nextRandom() {
		const uint32 seed = _randomSeed;
		const uint32 low = (uint16)(16807u * seed);
		const uint32 high = ((2u * (16807u * (seed >> 16) + ((16807u * (uint16)seed) >> 16))) >> 16) + ((((16807u * seed) >> 16) & 0x7FFFu) << 16);
		const int32 reduced = (int32)(high + low - 0x7FFFFFFFu);

		_randomSeed = (uint32)reduced;
		if (reduced < 0)
			_randomSeed = high + low;

		const int16 result = (int16)(_randomSeed & 0xFFFFu);
		return result == (int16)0x8000 ? 0 : result;
	}

	ComponentResult evaluateRandom(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		WiredParameters parameters(context, actions, valueAtom);
		int16 minimum = 0;
		int16 maximum = 0;

		ComponentResult result = parameters.readShort(1, minimum);
		if (result != QuickTime::kNoErr)
			return result;

		result = parameters.readShort(2, maximum);
		if (result != QuickTime::kNoErr)
			return result;

		if (minimum > maximum)
			SWAP(minimum, maximum);

		const int32 modulus = (int32)maximum - (int32)minimum + 1;
		value.number = (float)((int32)minimum + (int32)(uint16)nextRandom() % modulus);
		return QuickTime::kNoErr;
	}
};

} // End of anonymous namespace

void createWiredGeneralOperands(WiredEngine &engine) {
	GeneralOperands *operands = new GeneralOperands();
	engine.adoptOperandProvider(operands);
	engine.registerOperands(kOperandExpression, kOperandConstant, operands);
	engine.registerOperands(kOperandMouseHorizontal, kOperandRandom, operands);
}

} // End of namespace QuickTimeModern
