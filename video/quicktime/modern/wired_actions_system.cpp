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

#include "video/quicktime/modern/wired_system.h"

#include "common/endian.h"
#include "common/compression/deflate.h"

#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_internal.h"

namespace QuickTimeModern {

using namespace QuickTime;

// The actions that run lists of actions (Case, While, a list that is kept compressed), send an event to
// a sprite or to a track, say something to the host (open a URL, show a line, show the status), and
// the two that decide where the keys go.

namespace {

const OSType kParameterAtom = MKTAG('p', 'a', 'r', 'm');
const OSType kExpressionAtom = MKTAG('e', 'x', 'p', 'r');
const OSType kTestAtom = MKTAG('t', 'e', 's', 't');
const OSType kListAtom = MKTAG('l', 'i', 's', 't');
const OSType kActionAtom = MKTAG('a', 'c', 't', 'n');
const OSType kTargetAtom = MKTAG('t', 'a', 'r', 'g');
const OSType kZlibCompression = MKTAG('z', 'l', 'i', 'b');
const OSType kKeyFocusCharacteristic = MKTAG('k', 'e', 'y', 'f');

enum SystemAction {
	kWiredCase = 6144,
	kWiredWhile = 6145,
	kWiredGoToUrl = 6146,
	kWiredSendEventToSprite = 6147,
	kWiredDebugText = 6148,
	kWiredStatusText = 6153,
	kWiredSendEventToTrackObject = 6154,
	kWiredCompressedActions = 6159,
	kWiredSetFocus = 6162,
	kWiredDontPassKeyEvent = 6163
};

// The largest list of actions that a compressed one may say it is
const uint32 kMaxExpandedActions = 16 * 1024 * 1024;

// The error of the toolbox for an atom that is not there
const ComponentResult kCannotFindAtom = -2101;

/** What an event record that is kept in an atom holds, which is more from 5.02 on. */
const uint kEventRecordSize = 16;
const uint kEventRecordSize502 = 32;

/** Run the actions that are the children of a list atom. */
void runChildActions(WiredContext &context, const WiredActionList &actions, WiredAtom listAtom) {
	const AtomContainer &container = *actions.container;
	WiredActionList list;
	list.container = &container;
	list.parent = listAtom;

	const uint count = container.countChildren(listAtom, kActionAtom);
	for (uint index = 1; index <= count; index++)
		context.engine().runAction(context, list, container.findChild(listAtom, kActionAtom, index));
}

/** Whether the number that an expression came to makes a test true. */
bool testIsTrue(Version version, float value) {
	if (version >= kVersion4_12)
		return value < 0.0f || value > 0.0f;

	// Before 4.1.2 every number but the zeros is true, a number that is not a number too
	uint32 bits;
	memcpy(&bits, &value, sizeof(bits));
	return (bits & 0x7FFFFFFFu) != 0;
}

/** The text of a Pascal string. */
Common::String textOfPascal(const byte *string) {
	return Common::String((const char *)string + 1, string[0]);
}

/** A float cut to a whole number the way the original does it, a number out of range being 0. */
int32 truncateToInt32(float value) {
	if (!(value > -9223372036854775808.0f && value < 9223372036854775808.0f))
		return 0;

	return (int32)(int64)value;
}

/** A number as the line of text that the debug and status lines show. */
Common::String textOfNumber(Version version, float value) {
	// A number that is whole is written as an integer; the others have three digits after the point
	const double cut = (double)truncateToInt32(value);
	const bool whole = version >= kVersion4_12 ? !(cut < (double)value || cut > (double)value) : cut == (double)value;

	if (whole)
		return Common::String::format("%d", (int)(int32)wiredRoundFloat(value));

	return Common::String::format("%5.3f", (double)value);
}

/**
 * Read the event record that a parameter holds: the type, the point and the flags, and from 5.02 the
 * payload and three more numbers.
 */
ComponentResult readEventRecord(WiredContext &context, const WiredActionList &actions, WiredParameters &parameters, uint index, WiredEvent &event) {
	const AtomContainer &container = *actions.container;
	const Version version = context.movie().runtime().version();
	const WiredAtom parameter = parameters.parameterAtom(index);
	if (!parameter)
		return kParamErr;

	// An expression cannot give a record
	const WiredAtom expression = container.findChild(parameter, kExpressionAtom, 1);
	if (expression) {
		float ignored = 0;
		const ComponentResult result = context.evaluate(actions, expression, ignored);
		return result != kNoErr ? result : (ComponentResult)kInvalidMedia;
	}

	byte image[kEventRecordSize502];
	memset(image, 0, sizeof(image));
	if (version >= kVersion5_02) {
		if (container.copyData(parameter, image, sizeof(image), true) < 0)
			return kParamErr;
	} else if (container.copyData(parameter, image, kEventRecordSize) < 0) {
		return kParamErr;
	}

	event = WiredEvent();
	event.version = (int32)READ_BE_UINT32(image);
	event.type = READ_BE_UINT32(image + 4);
	event.where.y = (int16)READ_BE_UINT16(image + 8);
	event.where.x = (int16)READ_BE_UINT16(image + 10);
	event.flags = READ_BE_UINT32(image + 12);

	// What follows the point is kept as the bytes are in the atom
	if (version >= kVersion5_02 && event.version >= 2) {
		event.payload = READ_LE_UINT32(image + 16);
		for (uint i = 0; i < 3; i++)
			event.param[i] = READ_LE_UINT32(image + 20 + i * 4);
	}

	return kNoErr;
}

/**
 * The target that the first parameter of an action holds: the atom of the target itself, and the
 * atom that holds it.
 */
ComponentResult readTargetParameter(WiredContext &context, const WiredActionList &actions, WiredParameters &parameters, WiredAtom &holder, WiredAtom &target) {
	const AtomContainer &container = *actions.container;
	holder = parameters.parameterAtom(1);
	target = 0;
	if (!holder)
		return kParamErr;

	// The target is the atom that the parameter holds, which an expression cannot give
	const WiredAtom expression = container.findChild(holder, kExpressionAtom, 1);
	if (expression) {
		float ignored = 0;
		const ComponentResult result = context.evaluate(actions, expression, ignored);
		return result != kNoErr ? result : (ComponentResult)kInvalidMedia;
	}

	target = container.firstChild(holder);
	return target ? (ComponentResult)kNoErr : kCannotFindAtom;
}

/** Take a list of actions out of the data of an atom that says how it is compressed. */
bool expandActions(const AtomContainer &container, WiredAtom atom, AtomContainer &expanded) {
	uint32 size = 0;
	const byte *data = container.dataOf(atom, size);
	if (!data || size < 8)
		return false;

	// The data starts with the way the actions were compressed and how long they are once they are not
	const OSType compression = READ_BE_UINT32(data);
	unsigned long expandedSize = READ_BE_UINT32(data + 4);
	if (compression != kZlibCompression || expandedSize > kMaxExpandedActions)
		return false;

	Common::Array<byte> bytes;
	bytes.resize(expandedSize);
	if (!Common::inflateZlib(bytes.data(), &expandedSize, data + 8, size - 8))
		return false;

	return expanded.load(bytes.data(), expandedSize);
}

} // End of anonymous namespace

WiredSystemActions::WiredSystemActions(ModernMovie &movie) : _movie(movie), _focusTrack(nullptr), _focusObject(0), _dontPassKeyEvent(false) {
}

ComponentResult WiredSystemActions::execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) {
	switch (command) {
	case kWiredCase:
		return runTests(context, actions, action);
	case kWiredWhile:
		return runLoop(context, actions, action);
	case kWiredGoToUrl:
		return openUrl(context, actions, action);
	case kWiredSendEventToSprite:
	case kWiredSendEventToTrackObject:
		return sendEvent(context, command, actions, action);
	case kWiredDebugText:
		return showDebugText(context, actions, action);
	case kWiredStatusText:
		return showStatusText(context, actions, action);
	case kWiredCompressedActions:
		return runCompressedActions(context, actions, action);
	case kWiredSetFocus:
		return setFocusTarget(context, actions, action);
	case kWiredDontPassKeyEvent:
		_dontPassKeyEvent = true;
		return kNoErr;
	default:
		// Channels, handlers, scripts, messages to the application and components are not carried out
		return kWiredUnimplemented;
	}
}

// The tracks of the movie in the order they are composed in, the back one first
ModernTrack *WiredSystemActions::nextKeyFocusTrack(const ModernTrack *track) const {
	uint index = 0;
	if (track) {
		bool found = false;
		for (uint i = 0; i < _movie.activeTrackCount() && !found; i++) {
			if (_movie.activeTrack(i) == track) {
				index = i + 1;
				found = true;
			}
		}

		if (!found)
			return nullptr;
	}

	// The search stops after as many steps as the movie has tracks
	for (uint remaining = _movie.trackCount(); remaining > 0 && index < _movie.activeTrackCount(); remaining--, index++) {
		ModernTrack *candidate = _movie.activeTrack(index);
		if (candidate->enabled() && candidate->handler() && candidate->handler()->hasCharacteristic(kKeyFocusCharacteristic))
			return candidate;
	}

	return nullptr;
}

ModernTrack *WiredSystemActions::previousKeyFocusTrack(const ModernTrack *track) const {
	int index = (int)_movie.activeTrackCount() - 1;
	if (track) {
		bool found = false;
		for (uint i = 0; i < _movie.activeTrackCount() && !found; i++) {
			if (_movie.activeTrack(i) == track) {
				index = (int)i - 1;
				found = true;
			}
		}

		if (!found)
			return nullptr;
	}

	for (uint remaining = _movie.trackCount(); remaining > 0 && index >= 0; remaining--, index--) {
		ModernTrack *candidate = _movie.activeTrack((uint)index);
		if (candidate->enabled() && candidate->handler() && candidate->handler()->hasCharacteristic(kKeyFocusCharacteristic))
			return candidate;
	}

	return nullptr;
}

void WiredSystemActions::advanceKeyFocus(ModernTrack *&track, int32 &objectId, bool backwards) const {
	// A handler that cannot say which object comes next leaves the object as it was
	track->handler()->navigateKeyFocus(backwards, objectId);
	while (!objectId) {
		track = backwards ? previousKeyFocusTrack(track) : nextKeyFocusTrack(track);
		if (!track)
			break;

		track->handler()->navigateKeyFocus(backwards, objectId);
	}
}

bool WiredSystemActions::setKeyFocusTarget(ModernTrack *track, int32 objectId) {
	if (_focusTrack == track && _focusObject == objectId)
		return false;

	if (_focusTrack && _focusObject) {
		if (_focusTrack->handler())
			_focusTrack->handler()->setKeyFocus(_focusObject, false);

		_focusTrack = nullptr;
		_focusObject = 0;
	}

	if (!objectId || !track || !track->handler())
		return false;

	if (track->handler()->setKeyFocus(objectId, true) != kNoErr)
		return false;

	_focusTrack = track;
	_focusObject = objectId;
	return true;
}

bool WiredSystemActions::acceptsKeyFocus(ModernTrack *track, int32 objectId) const {
	if (!track || !objectId || !track->handler())
		return false;

	byte accepted = 0;
	return track->handler()->keyFocusAccepted(objectId, accepted) == kNoErr && accepted;
}

bool WiredSystemActions::moveKeyFocus(bool backwards) {
	ModernTrack *track = _focusTrack;
	int32 objectId = _focusObject;

	if (!track)
		track = backwards ? previousKeyFocusTrack(nullptr) : nextKeyFocusTrack(nullptr);

	if (!track)
		return false;

	advanceKeyFocus(track, objectId, backwards);
	return setKeyFocusTarget(track, objectId);
}

void WiredSystemActions::dropKeyFocus() {
	if (_focusTrack && _focusObject && _focusTrack->handler())
		_focusTrack->handler()->setKeyFocus(_focusObject, false);

	_focusTrack = nullptr;
	_focusObject = 0;
}

ComponentResult WiredSystemActions::runTests(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	const AtomContainer &container = *actions.container;
	const Version version = _movie.runtime().version();

	const WiredAtom tests = container.findChild(action, kParameterAtom, 1);
	if (!tests)
		return kInvalidMedia;

	const uint count = container.countChildren(tests, kTestAtom);
	if (!count)
		return kInvalidMedia;

	// The first test that is true has its list of actions run, and no other
	for (uint index = 1; index <= count; index++) {
		const WiredAtom test = container.findChild(tests, kTestAtom, index);
		const WiredAtom expression = container.findChild(test, kExpressionAtom, 1);
		const WiredAtom list = container.findChild(test, kListAtom, 1);
		if (!test || !expression || !list)
			continue;

		float value = 0;
		const ComponentResult result = context.evaluate(actions, expression, value);
		if (result != kNoErr)
			return result;

		if (testIsTrue(version, value)) {
			runChildActions(context, actions, list);
			break;
		}
	}

	return kNoErr;
}

ComponentResult WiredSystemActions::runLoop(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	const AtomContainer &container = *actions.container;
	const Version version = _movie.runtime().version();

	const WiredAtom parameter = container.findChild(action, kParameterAtom, 1);
	if (!parameter)
		return kInvalidMedia;

	const WiredAtom test = container.findChild(parameter, kTestAtom, 1);
	if (!test || !container.countChildren(parameter, kTestAtom))
		return kInvalidMedia;

	const WiredAtom expression = container.findChild(test, kExpressionAtom, 1);
	const WiredAtom list = container.findChild(test, kListAtom, 1);
	if (!expression || !list)
		return kNoErr;

	// The list is run for as long as the expression is true, with no limit to the number of runs
	for (;;) {
		float value = 0;
		const ComponentResult result = context.evaluate(actions, expression, value);
		if (result != kNoErr)
			return result;

		if (!testIsTrue(version, value))
			break;

		runChildActions(context, actions, list);
	}

	return kNoErr;
}

ComponentResult WiredSystemActions::openUrl(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	const Version version = _movie.runtime().version();
	WiredParameters parameters(context, actions, action);

	Common::String url;
	if (version >= kVersion4_12) {
		const ComponentResult result = parameters.readCString(1, url);
		if (result != kNoErr)
			return result;
	} else {
		// The address is the bytes that the parameter holds up to the first zero
		Common::Array<byte> bytes;
		const ComponentResult result = parameters.readBytes(1, bytes);
		if (result != kNoErr)
			return result;

		for (uint i = 0; i < bytes.size() && bytes[i]; i++)
			url += (char)bytes[i];
	}

	// From 5.02 the action may name another movie, whose controller opens the address
	if (version >= kVersion5_02) {
		const WiredAtom targetAtom = actions.container->findChild(action, kTargetAtom, 1);
		if (targetAtom && resolveWiredMovieTarget(context, actions, action, targetAtom).external)
			return kNoErr;
	}

	// The address goes to the controller of the movie as the text of a link: the controller goes to a chapter for a name
	// after a '#' and hands the rest to the host
	context.controller().doAction(kActionLinkToURL, &url);
	return kNoErr;
}

ComponentResult WiredSystemActions::sendEvent(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) {
	const Version version = _movie.runtime().version();
	WiredParameters parameters(context, actions, action);

	// The first parameter holds the target; the track is found first and then the sprite
	WiredAtom holder = 0;
	WiredAtom targetAtom = 0;
	ComponentResult result = readTargetParameter(context, actions, parameters, holder, targetAtom);
	if (result != kNoErr)
		return result;

	const AtomContainer &container = *actions.container;
	ModernTrack *track = nullptr;
	WiredAtom resolved = 0;
	if (version < kVersion4_12) {
		track = context.resolveTrack(actions, holder, &resolved);
	} else if (container.typeOf(targetAtom) == kTargetAtom) {
		track = context.resolveTrack(actions, targetAtom, &resolved);
	} else {
		// An atom that is not a target leaves the track and the sprite of the event
		track = context.eventTarget().track;
	}

	if (!track)
		return kTrackNotInMovie;

	// The event of a track object is for the track itself: the sprite is looked for only when it is a sprite's
	int32 objectId = 0;
	if (command == kWiredSendEventToSprite || version < kVersion4_12) {
		objectId = context.resolveObjectId(actions, resolved, track);
		if (!objectId)
			return kParamErr;
	}

	WiredEvent event;
	result = readEventRecord(context, actions, parameters, 2, event);
	if (result != kNoErr)
		return result;

	return context.engine().deliver(*track, objectId, event);
}

ComponentResult WiredSystemActions::showDebugText(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	const Version version = _movie.runtime().version();
	WiredParameters parameters(context, actions, action);

	Common::String text;
	if (version >= kVersion5_02) {
		byte line[256];
		const ComponentResult result = parameters.readPascalString(1, line);
		if (result != kNoErr)
			return result;

		text = textOfPascal(line);
	} else {
		// An expression is shown as the number it comes to
		const AtomContainer &container = *actions.container;
		const WiredAtom parameter = container.findChild(action, kParameterAtom, 1);
		const WiredAtom expression = container.findChild(parameter, kExpressionAtom, 1);
		if (expression) {
			float value = 0;
			const ComponentResult result = context.evaluate(actions, expression, value);
			if (result != kNoErr)
				return result;

			text = textOfNumber(version, value);
		} else {
			byte line[256];
			const ComponentResult result = parameters.readPascalString(1, line);
			if (result != kNoErr)
				return result;

			text = textOfPascal(line);
		}
	}

	WiredHost *host = context.engine().host();
	if (host)
		host->debugText(text);

	return kNoErr;
}

ComponentResult WiredSystemActions::showStatusText(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	WiredParameters parameters(context, actions, action);

	Common::String text;
	ComponentResult result = parameters.readCString(1, text);
	if (result != kNoErr)
		return result;

	int32 flags = 0;
	result = parameters.readLong(2, flags);
	if (result != kNoErr)
		return result;

	WiredHost *host = context.engine().host();
	if (host)
		host->statusText(text, (uint32)flags);

	return kNoErr;
}

ComponentResult WiredSystemActions::runCompressedActions(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	const AtomContainer &container = *actions.container;
	const WiredAtom parameter = container.findChild(action, kParameterAtom, 1);
	if (!parameter)
		return kParamErr;

	// The actions that were kept compressed are run one after the other
	AtomContainer expanded;
	if (expandActions(container, parameter, expanded)) {
		WiredActionList list;
		list.container = &expanded;
		list.parent = 0;

		const uint count = expanded.countChildren(0, kActionAtom);
		for (uint index = 1; index <= count; index++)
			context.engine().runAction(context, list, expanded.findChild(0, kActionAtom, index));
	}

	// The action goes on as the one that runs a script does, and reads what that one needs
	WiredParameters parameters(context, actions, action);
	int32 scriptFlags = 0;
	ComponentResult result = parameters.readLong(1, scriptFlags);
	if (result != kNoErr)
		return result;

	Common::String command;
	result = parameters.readCString(2, command);
	if (result != kNoErr)
		return result;

	Common::String arguments;
	return parameters.readCString(3, arguments);
}

ComponentResult WiredSystemActions::setFocusTarget(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	WiredParameters parameters(context, actions, action);

	WiredAtom holder = 0;
	WiredAtom targetAtom = 0;
	const ComponentResult read = readTargetParameter(context, actions, parameters, holder, targetAtom);
	if (read != kNoErr)
		return read;

	const AtomContainer &container = *actions.container;
	ModernTrack *track = nullptr;
	WiredAtom resolved = 0;
	if (container.typeOf(targetAtom) == kTargetAtom)
		track = context.resolveTrack(actions, targetAtom, &resolved);
	else
		track = context.eventTarget().track;

	if (!track)
		return kTrackNotInMovie;

	// A sprite track puts the keys on a sprite; the other kinds of track have no sprites to name
	int32 objectId = 0;
	if (track->handler() && track->handler()->mediaType() == kSpriteMediaType) {
		objectId = context.resolveObjectId(actions, resolved, track);
		if (!objectId)
			return kParamErr;
	}

	// A track that takes keys and is not the focus yet gets it: on the object that was named, or on the first
	// one that it has
	if ((_focusTrack != track || _focusObject != objectId) && track->handler() && track->handler()->hasCharacteristic(kKeyFocusCharacteristic)) {
		if (!objectId) {
			const ComponentResult result = track->handler()->navigateKeyFocus(false, objectId);
			if (result != kNoErr)
				return result;
		}

		if (objectId)
			setKeyFocusTarget(track, objectId);
	}

	return kNoErr;
}

WiredSystemActions *wiredSystemActions(WiredEngine &engine) {
	// The actions of the engine that are all kept by one handler; Case is the first of them
	return static_cast<WiredSystemActions *>(engine.findActionHandler(kWiredCase));
}

void createWiredSystemActions(WiredEngine &engine) {
	WiredSystemActions *handler = new WiredSystemActions(engine.movie());
	engine.adoptActionHandler(handler);

	// The time stack of 6149 to 6152 belongs to the movie actions
	engine.registerActions(6144, 6148, handler);
	engine.registerActions(6153, 6163, handler);
}

} // End of namespace QuickTimeModern
