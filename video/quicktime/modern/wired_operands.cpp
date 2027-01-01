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
#include "video/quicktime/component.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_numbers.h"
#include "video/quicktime/modern/wired_operands.h"
#include "video/quicktime/modern/wired_params.h"
#include "video/quicktime/modern/wired_system.h"

namespace QuickTimeModern {

namespace {

using QuickTime::AtomContainer;
using QuickTime::ComponentResult;

const QuickTime::OSType kTagExpression = MKTAG('e', 'x', 'p', 'r');
const QuickTime::OSType kKeyFocusCharacteristic = MKTAG('k', 'e', 'y', 'f');

// The codes of the operands that the provider below answers
enum Operand {
	kOperandExpression = 1,
	kOperandConstant = 2,
	kOperandConnectionSpeed = 6,
	kOperandRegistered = 19,
	kOperandPlatform = 20,
	kOperandQuickTimeVersion = 21,
	kOperandComponentVersion = 22,
	kOperandHandlerRefCon = 23,
	kOperandTicks = 24,
	kOperandMaxLoadedTime = 25,
	kOperandEventParameter = 26,
	kOperandFreeMemory = 27,
	kOperandNetworkStatus = 28,
	kOperandVersionRegistered = 29,
	kOperandSystemVersion = 30,
	kOperandMouseHorizontal = 5120,
	kOperandMouseVertical = 5121,
	kOperandKeyIsDown = 5122,
	kOperandRandom = 5123,
	kOperandCanHaveFocus = 5124,
	kOperandHasFocus = 5125
};

// The host cannot be asked for what the original asks the system, so the operands that depend on it answer
// what a plain installation answers
const float kConnectionSpeed412 = 2800.0f;     // the speed that the registry of the original holds before anyone sets it
const float kConnectionSpeed502 = 5600.0f;
const float kPlatformWindows = 2.0f;
const float kNetworkStatusNoComponent = -2.0f;  // the answer of the original when it has no network component
const float kFreeMemory = 1073741824.0f;
const int32 kSystemVersionWindowsNT51 = 0x20000 | (5 << 8) | 1;

// The ticks of the original are sixtieths of a second
uint32 ticksOf(uint32 millis) {
	return 3u * (millis / 5u) / 10u;
}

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
	explicit GeneralOperands(uint32 openedAtTicks) : _randomSeed(1), _openedAtTicks(openedAtTicks) {}

	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		switch (operand) {
		case kOperandExpression:
			return evaluateExpression(context, actions, valueAtom, value);
		case kOperandConstant:
			return evaluateConstant(actions, valueAtom, value);
		case kOperandConnectionSpeed:
			value.number = wiredVersion(context) >= QuickTime::kVersion5_02 ? kConnectionSpeed502 : kConnectionSpeed412;
			return QuickTime::kNoErr;
		case kOperandRegistered:
			// Nobody has registered this player
			value.number = 0.0f;
			return QuickTime::kNoErr;
		case kOperandPlatform:
			value.number = kPlatformWindows;
			return QuickTime::kNoErr;
		case kOperandQuickTimeVersion:
			// 4.12 for QuickTime 4.1.2, 5.02 for QuickTime 5.0.2
			value.number = (float)((double)(int)wiredVersion(context) * 0.01);
			return QuickTime::kNoErr;
		case kOperandComponentVersion:
			return evaluateComponentVersion(context, actions, valueAtom, value);
		case kOperandHandlerRefCon:
			// The object that the actions run for
			value.number = (float)(int32)context.eventTarget().objectId;
			return QuickTime::kNoErr;
		case kOperandTicks:
			value.number = (float)((ticksOf(clockOfMovie(context.movie())) - _openedAtTicks) & 0xFFFFFFu);
			return QuickTime::kNoErr;
		case kOperandMaxLoadedTime:
			return evaluateMaxLoadedTime(context, actions, valueAtom, value);
		case kOperandEventParameter:
			return evaluateEventParameter(context, actions, valueAtom, value);
		case kOperandFreeMemory:
			value.number = kFreeMemory;
			return QuickTime::kNoErr;
		case kOperandNetworkStatus:
			value.number = kNetworkStatusNoComponent;
			return QuickTime::kNoErr;
		case kOperandVersionRegistered:
			return evaluateVersionRegistered(context, actions, valueAtom, value);
		case kOperandSystemVersion:
			value.number = (float)kSystemVersionWindowsNT51;
			return QuickTime::kNoErr;
		case kOperandMouseHorizontal:
		case kOperandMouseVertical:
			return evaluateMouse(context, operand, actions, valueAtom, value);
		case kOperandKeyIsDown:
			return evaluateKeyIsDown(context, actions, valueAtom, value);
		case kOperandRandom:
			return evaluateRandom(context, actions, valueAtom, value);
		case kOperandCanHaveFocus:
		case kOperandHasFocus:
			return evaluateFocus(context, operand, actions, valueAtom, value);
		default:
			return QuickTime::kNoErr;
		}
	}

	static uint32 clockOfMovie(ModernMovie &movie) {
		return movie.runtime().timeSource().millis();
	}

private:
	uint32 _randomSeed;
	uint32 _openedAtTicks;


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

	// The version of the component that the three four character codes of the operand name, 0 for none
	ComponentResult evaluateComponentVersion(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		WiredParameterReader reader(context, actions, valueAtom);
		QuickTime::OSType codes[3] = {0, 0, 0};

		for (uint i = 0; i < 3; i++) {
			Common::Array<byte> text;
			ComponentResult result = reader.readCStringBytes(i + 1, text);
			if (result != QuickTime::kNoErr)
				return result;

			// A code is four characters and the 0 after them; the bytes are put together as the original does, with the sign of each
			if (text.size() == 5) {
				uint32 code = 0;
				for (uint j = 0, shift = 24; j < 4; j++, shift -= 8)
					code |= (uint32)(int32)(int8)text[j] << shift;

				codes[i] = code;
			}
		}

		uint32 version = 0;
		QuickTime::ComponentManager &components = context.movie().runtime().components();
		QuickTime::ComponentDescription wanted(codes[0], codes[1], codes[2], 0, 0x20000000);
		QuickTime::ComponentID found = components.findNext(0, wanted);
		if (found) {
			QuickTime::ComponentDescription description;
			QuickTime::ComponentInfo info;
			if (components.describe(found, description, info))
				version = info.version;
		}

		value.number = (float)(int32)version;
		return QuickTime::kNoErr;
	}

	// The part of the movie that is loaded: all of it, as the data of the movie is at hand
	ComponentResult evaluateMaxLoadedTime(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernMovie *target = wiredTargetMovie(context, actions, valueAtom);
		value.number = (float)(int32)((uint32)target->duration() & 0xFFFFFFu);
		return QuickTime::kNoErr;
	}

	// A number that the event that runs the actions carries: where it happened, and by the key the modifiers, the
	// character and the code of the key
	ComponentResult evaluateEventParameter(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		WiredParameters parameters(context, actions, valueAtom);
		int16 parameter = 0;

		ComponentResult result = parameters.readShort(1, parameter);
		if (result != QuickTime::kNoErr)
			return result;

		const WiredEvent *event = context.event();
		if (!event)
			return QuickTime::kNoErr;

		// The place is in the picture; the actions see it in the coordinates of the movie
		QuickTime::Matrix inverse;
		QuickTime::matrixInverse(context.movie().matrix(), inverse);
		QuickTime::Fixed point[2] = {(QuickTime::Fixed)((uint32)(int32)event->where.x << 16), (QuickTime::Fixed)((uint32)(int32)event->where.y << 16)};
		QuickTime::transformPoints(inverse, point, 1);
		const int16 horizontal = QuickTime::fixRound(point[0]);
		const int16 vertical = QuickTime::fixRound(point[1]);

		if (isPointEvent(*event)) {
			if (parameter == 1)
				value.number = (float)horizontal;
			else if (parameter == 2)
				value.number = (float)vertical;
			else if (parameter == 3)
				value.number = (float)(int32)event->param[1];
		} else if (event->type == kWiredEventKey) {
			if (parameter == 1)
				value.number = (float)horizontal;
			else if (parameter == 2)
				value.number = (float)vertical;
			else if (parameter == 3)
				value.number = (float)(int32)event->param[1];
			else if (parameter == 4)
				value.number = (float)(int32)event->param[0];
			else if (parameter == 5)
				value.number = (float)(int32)event->param[2];
		}

		return QuickTime::kNoErr;
	}

	// Whether this release is registered, which nobody is
	ComponentResult evaluateVersionRegistered(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		WiredParameters parameters(context, actions, valueAtom);
		int32 version = 0;

		ComponentResult result = parameters.readLong(1, version);
		if (result == QuickTime::kNoErr)
			value.number = 0.0f;

		return result;
	}

	// The tracks of this engine do not take the focus of the keys: a track that is not there is an error
	// Whether a track has the focus of the keyboard, or can have it: it takes keys and has an object that takes them
	ComponentResult evaluateFocus(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		ModernTrack *track = context.resolveTrack(actions, valueAtom);
		if (!track)
			return kTrackNotInMovie;

		value.number = 0.0f;
		if (operand == kOperandHasFocus) {
			WiredSystemActions *system = wiredSystemActions(context.engine());
			value.number = system && system->focusTrack() == track ? 1.0f : 0.0f;
			return QuickTime::kNoErr;
		}

		MediaHandler *handler = track->handler();
		if (handler && handler->hasCharacteristic(kKeyFocusCharacteristic)) {
			byte accepted = 0;
			handler->keyFocusAccepted(0, accepted);
			value.number = (float)accepted;
		}

		return QuickTime::kNoErr;
	}
};

} // End of anonymous namespace

void createWiredGeneralOperands(WiredEngine &engine) {
	GeneralOperands *operands = new GeneralOperands(ticksOf(GeneralOperands::clockOfMovie(engine.movie())));
	engine.adoptOperandProvider(operands);
	engine.registerOperands(kOperandExpression, kOperandConnectionSpeed, operands);
	engine.registerOperands(kOperandRegistered, kOperandSystemVersion, operands);
	engine.registerOperands(kOperandMouseHorizontal, kOperandHasFocus, operands);
	registerWiredTypedOperands(engine);
}

} // End of namespace QuickTimeModern
