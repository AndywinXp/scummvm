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

#include "video/quicktime/modern/sprite.h"

#include "common/endian.h"
#include "common/system.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/sprite_format.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

using namespace QuickTime;
using namespace SpriteFormat;

namespace {

// The atoms of an event atom and of the actions that a behavior adds
const OSType kTagImageList = MKTAG('i', 'n', 'd', 'x');     // The actions of the event for one image of the sprite
const OSType kTagOtherImages = MKTAG('o', 't', 'h', 'r');   // The actions of the event for any other image
const OSType kTagBehaviorImages = MKTAG('i', 'm', 'a', 'g');
const OSType kTagBehaviorCursors = MKTAG('c', 'r', 's', 'r');
const OSType kTagBehaviorStrings = MKTAG('s', 's', 't', 'r');
const OSType kTagAction = MKTAG('a', 'c', 't', 'n');
const OSType kTagWhich = MKTAG('w', 'h', 'i', 'c');
const OSType kTagParameter = MKTAG('p', 'a', 'r', 'm');
const OSType kTagListEvent = MKTAG('l', 'i', 's', 't');

// The number of an action of the sprites that a behavior adds, and the atom that holds a string
// of the sprite track as the parameter of an action
const int32 kActionSetImage = 3073;
const int32 kActionSetCursor = 2054;
const int32 kActionSetStatusText = 6153;
const OSType kTagStringReference = 0xC07;

// A behavior has a value for each of the four states of the mouse, and -1 for none
const uint kMouseStates = 4;
const uint32 kNoBehaviorValue = 0xFFFFFFFF;

// The status text goes to the status line and the flags of the text say that it is the string of the track
const uint32 kStatusTextFlags = 2;

// How many lists of actions stay valid: an action can send another event that has a list too
const uint kEventListsKept = 16;

void putBE32(byte *at, uint32 value) {
	WRITE_BE_UINT32(at, value);
}

// The four values of an atom that holds them, for the four states of the mouse
ComponentResult readBehaviorValues(const AtomContainer &atoms, AtomContainer::Atom behavior, OSType type, uint32 values[kMouseStates]) {
	const AtomContainer::Atom atom = atoms.findChild(behavior, type, 1);
	if (!atom)
		return kNoErr;

	if (atoms.countChildren(atom, 0))
		return kAtomErrNotLeaf;

	byte raw[kMouseStates * 4];
	if (atoms.copyData(atom, raw, sizeof(raw)) != (int)sizeof(raw))
		return kParamErr;

	for (uint i = 0; i < kMouseStates; i++)
		values[i] = READ_BE_UINT32(raw + i * 4);

	return kNoErr;
}

} // End of anonymous namespace

void SpriteMediaHandler::setWiredSink(WiredEventSink *sink) {
	_wiredSink = sink;
}

// The ticks of the clock of the runtime, which the idle events of the track are counted in
uint32 SpriteMediaHandler::eventTicks() const {
	Clock *clock = host().options().timeSource;
	const uint32 millis = clock ? clock->millis() : g_system->getMillis();
	return (uint32)((uint64)millis * 60 / 1000);
}

// The movie gives a sink only to the handlers of its own tracks, whose host is the track
ModernTrack &SpriteMediaHandler::wiredTrack() const {
	return static_cast<ModernTrack &>(host());
}

void SpriteMediaHandler::queueEvent(int32 objectId, OSType type) {
	if (!_wiredSink)
		return;

	WiredQueuedEvent queued;
	queued.event.type = type;
	queued.objectId = objectId;
	_events.push_back(queued);
}

void SpriteMediaHandler::callSink(const WiredQueuedEvent &action) {
	if (_wiredSink)
		_wiredSink->deliver(wiredTrack(), action.objectId, action.event);
}

void SpriteMediaHandler::sendEvent(int32 objectId, OSType type) {
	WiredQueuedEvent action;
	action.event.type = type;
	action.objectId = objectId;
	callSink(action);
}

// A sample with a frame event was taken: it is sent now, or queued from 4.1.2, or kept while the
// movie is scrubbed
void SpriteMediaHandler::frameLoaded() {
	if (_deferFrameEvents) {
		_pendingFrameSample = _displayedSample;
		return;
	}

	if (host().version() >= kVersion4_12)
		queueEvent(0, kWiredEventFrame);
	else
		sendEvent(0, kWiredEventFrame);
}

void SpriteMediaHandler::setPlayHints(uint32 hints, uint32 mask) {
	GenericMediaHandler::setPlayHints(hints, mask);

	// A scrubbed movie keeps the frame event of the sample that it ends on
	const bool defer = (playHints() & kHintScrubMode) != 0;
	if (_deferFrameEvents == defer)
		return;

	_deferFrameEvents = defer;
	if (defer)
		return;

	if (_pendingFrameSample >= 0 && _displayedSample == _pendingFrameSample) {
		if (host().version() >= kVersion4_12)
			queueEvent(0, kWiredEventFrame);
		else
			sendEvent(0, kWiredEventFrame);
	}

	_pendingFrameSample = -1;
}

// The idle event: every time the period of the track has passed it goes to every sprite, at once
// in 3.0, and from 4.1.2 as one queued event that is given to every sprite when the movie runs
// the idle actions
void SpriteMediaHandler::idleEvents(uint32 flags, uint32 &result) {
	const bool queues = host().version() >= kVersion4_12;
	const bool childMovie = queues && (flags & kTaskFlagChildMovie);

	if (_wiredSink && _properties.idleFrequency != -1 && !childMovie && !_dispatchingIdle) {
		const uint32 now = eventTicks();

		_dispatchingIdle = true;
		if (queues) {
			if (now >= _nextIdleTick) {
				queueEvent(0, kWiredEventIdle);
				_nextIdleTick = eventTicks() + (uint32)_properties.idleFrequency;
			}
		} else if (_nextIdleTick <= now) {
			Common::Array<int32> ids;
			for (uint i = 0; i < _records.size(); i++)
				ids.push_back(_records[i].id);

			for (uint i = 0; i < ids.size(); i++)
				sendEvent(ids[i], kWiredEventIdle);

			_nextIdleTick = eventTicks() + (uint32)_properties.idleFrequency;
		}

		_dispatchingIdle = false;
	}

	if (queues && !_events.empty() && !childMovie)
		result |= kResultActions;
}

// Give the queued events to the sink. An idle event goes to every sprite of the track; in 4.1.2 the
// sprites that a second idle event of the same run reaches are the ones after the last of the first,
// which there are none of, so it goes to no sprite.
ComponentResult SpriteMediaHandler::doIdleActions() {
	const bool allSprites = host().version() >= kVersion5_02;
	uint delivered = 0;

	if (_events.empty())
		return kNoErr;

	// The events that the actions queue while this runs are lost with the rest
	const uint count = _events.size();
	for (uint i = 0; i < count; i++) {
		WiredQueuedEvent action = _events[i];

		if (action.event.type != kWiredEventIdle) {
			callSink(action);
			continue;
		}

		for (uint sprite = 0; sprite < spriteCount(); sprite++) {
			if (allSprites) {
				action.objectId = spriteIdAt(sprite);
			} else {
				action.objectId = delivered < spriteCount() ? spriteIdAt(delivered) : 0;
				delivered++;
			}

			callSink(action);
		}
	}

	_events.clear();
	return kNoErr;
}

ComponentResult SpriteMediaHandler::actionsForEvent(const WiredEvent &event, int32 objectId, WiredActionList &list, bool &notHandled) {
	list = WiredActionList();
	notHandled = false;

	const Version version = host().version();
	const AtomContainer *source = nullptr;
	AtomContainer::Atom atom = 0;
	SpriteRecord *record = nullptr;
	const SpriteRecord *handlerRecord = nullptr;
	bool hasBehavior = false;

	if (event.type == kWiredEventFrame) {
		// The sample that changes the sprites has the frame event, or else the key sample
		if (_hasDelta)
			atom = _delta.findChild(0, kTagFrameEvent, 1);

		if (atom) {
			source = &_delta;
		} else {
			atom = _key.findChild(0, kTagFrameEvent, 1);
			source = atom ? &_key : nullptr;
		}
	} else if (version >= kVersion5_02 && event.type == kTagListEvent) {
		if (_hasDelta)
			atom = _delta.findChildById(0, kTagEvent, (int32)event.type);

		if (atom) {
			source = &_delta;
		} else {
			atom = _key.findChildById(0, kTagEvent, (int32)event.type);
			source = atom ? &_key : nullptr;
		}
	} else {
		record = findRecord(objectId);
		if (!record)
			return kNoErr;

		if (version >= kVersion4_12 && record->actionHandlerId) {
			handlerRecord = findRecord(record->actionHandlerId);
			if (!handlerRecord)
				return kNoErr;
		} else {
			handlerRecord = record;
		}

		// The atom of the event in the sprite atom of the sample that changes the sprites, or else
		// in the one of the key sample; it may hold the actions for the image that the sprite
		// shows, or for the other images
		AtomContainer::Atom parent = _hasDelta ? _delta.findChildById(0, kTagSprite, handlerRecord->id) : 0;
		if (parent)
			atom = _delta.findChildById(parent, kTagEvent, (int32)event.type);

		if (atom) {
			source = &_delta;
		} else {
			parent = _key.findChildById(0, kTagSprite, handlerRecord->id);
			if (parent)
				atom = _key.findChildById(parent, kTagEvent, (int32)event.type);

			source = atom ? &_key : nullptr;
		}

		if (atom) {
			AtomContainer::Atom image = source->findChildById(atom, kTagImageList, record->imageIndex);
			if (!image)
				image = source->findChild(atom, kTagOtherImages, 1);

			if (image)
				atom = image;
		}

		if (version >= kVersion4_12) {
			if (event.type == kWiredEventClickEnd) {
				_clickedSpriteId = 0;
			} else if (event.type == kWiredEventClick) {
				_clickedSpriteId = record->id;
				if (version >= kVersion5_02)
					_mouseCaptureSpriteId = record->id;
			}

			// A sprite with a behavior has it unless the event is a key (5.02); while another
			// sprite is being clicked a sprite has no actions
			if (handlerRecord->hasBehavior && (version < kVersion5_02 || event.type != kWiredEventKey)) {
				hasBehavior = true;
				if (_clickedSpriteId && _clickedSpriteId != record->id)
					return kNoErr;
			}
		}
	}

	if (!source && !hasBehavior)
		return kNoErr;

	Common::SharedPtr<AtomContainer> actions(new AtomContainer());
	if (source) {
		const ComponentResult error = source->copyAtom(atom, *actions);
		if (error != kNoErr)
			return error;
	} else {
		actions->create();
	}

	_eventLists.push_back(actions);
	if (_eventLists.size() > kEventListsKept)
		_eventLists.remove_at(0);

	list.container = actions.get();
	list.parent = actions->firstChild(0);

	if (hasBehavior)
		return addBehaviorActions(*actions, list.parent, *record, *handlerRecord, event);

	return kNoErr;
}

// A list of actions gets the action that a change of the sprite asks for, first in the list
ComponentResult SpriteMediaHandler::addActionAtom(AtomContainer &actions, AtomContainer::Atom parent, int32 action, uint32 value) {
	AtomContainer::Atom actionAtom = 0;
	ComponentResult result = actions.insertChild(parent, kTagAction, 0, 1, nullptr, 0, &actionAtom);
	if (result != kNoErr)
		return result;

	byte number[4];
	putBE32(number, (uint32)action);
	result = actions.insertChild(actionAtom, kTagWhich, 1, 1, number, sizeof(number));
	if (result != kNoErr)
		return result;

	switch (action) {
	case kActionSetCursor:
		putBE32(number, value);
		return actions.insertChild(actionAtom, kTagParameter, 0, 1, number, sizeof(number));

	case kActionSetImage: {
		byte index[2];
		WRITE_BE_UINT16(index, (uint16)value);
		return actions.insertChild(actionAtom, kTagParameter, 0, 1, index, sizeof(index));
	}

	case kActionSetStatusText: {
		// The first parameter refers to a string of the track, the second says where it goes
		AtomContainer::Atom parameterAtom = 0;
		AtomContainer::Atom stringAtom = 0;
		result = actions.insertChild(actionAtom, kTagParameter, 0, 1, nullptr, 0, &parameterAtom);
		if (result != kNoErr)
			return result;

		result = actions.insertChild(parameterAtom, kTagStringReference, 1, 1, nullptr, 0, &stringAtom);
		if (result != kNoErr)
			return result;

		putBE32(number, value);
		result = actions.insertChild(stringAtom, kTagParameter, 0, 1, number, sizeof(number));
		if (result != kNoErr)
			return result;

		putBE32(number, kStatusTextFlags);
		return actions.insertChild(actionAtom, kTagParameter, 0, 2, number, sizeof(number));
	}

	default:
		return result;
	}
}

// The behavior of a sprite gives, for the state that the mouse is in, a picture, a cursor and a
// text: the states are 0 outside, 1 inside, 2 inside with the button down and 3 outside with the
// button down, and the event says which one the sprite is in now
ComponentResult SpriteMediaHandler::addBehaviorActions(AtomContainer &actions, AtomContainer::Atom parent, SpriteRecord &record, const SpriteRecord &handlerRecord,
		const WiredEvent &event) {
	uint32 images[kMouseStates] = {kNoBehaviorValue, kNoBehaviorValue, kNoBehaviorValue, kNoBehaviorValue};
	uint32 cursors[kMouseStates] = {kNoBehaviorValue, kNoBehaviorValue, kNoBehaviorValue, kNoBehaviorValue};
	uint32 strings[kMouseStates] = {kNoBehaviorValue, kNoBehaviorValue, kNoBehaviorValue, kNoBehaviorValue};

	const AtomContainer::Atom spriteAtom = _key.findChildById(0, kTagSprite, handlerRecord.id);
	if (!spriteAtom)
		return kNoErr;

	const AtomContainer::Atom behavior = _key.findChild(spriteAtom, kTagBehavior, 1);
	if (!behavior)
		return kNoErr;

	ComponentResult result = readBehaviorValues(_key, behavior, kTagBehaviorImages, images);
	if (result == kNoErr)
		result = readBehaviorValues(_key, behavior, kTagBehaviorCursors, cursors);

	if (result == kNoErr)
		result = readBehaviorValues(_key, behavior, kTagBehaviorStrings, strings);

	if (result != kNoErr)
		return result;

	uint state = 0;
	switch (event.type) {
	case kWiredEventClick:
		record.mouseDown = true;
		state = 2;
		break;

	case kWiredEventClickEnd:
		record.mouseDown = false;
		_clickedSpriteId = 0;
		if (record.mouseInside)
			return kNoErr;

		state = 0;
		break;

	case kWiredEventEnter:
		record.mouseInside = true;
		state = record.mouseDown ? 2 : 1;
		break;

	case kWiredEventExit:
		record.mouseInside = false;
		state = record.mouseDown ? 3 : 0;
		break;

	case kWiredEventClickEndTrigger:
		state = 1;
		break;

	default:
		return kNoErr;
	}

	if (images[state] != kNoBehaviorValue) {
		result = addActionAtom(actions, parent, kActionSetImage, images[state]);
		if (result != kNoErr)
			return result;
	}

	if (cursors[state] != kNoBehaviorValue) {
		result = addActionAtom(actions, parent, kActionSetCursor, cursors[state]);
		if (result != kNoErr)
			return result;
	}

	if (strings[state] != kNoBehaviorValue)
		result = addActionAtom(actions, parent, kActionSetStatusText, strings[state]);

	return result;
}

bool SpriteMediaHandler::hitTestTarget(const Common::Point &where, uint32 flags, int32 &objectId) {
	objectId = 0;
	if (hitTestSprites(where.x, where.y, flags, objectId) != kNoErr)
		objectId = 0;

	return objectId != 0;
}

bool SpriteMediaHandler::hitTestObject(int32 objectId, const Common::Point &where, uint32 flags) {
	bool hit = false;
	if (!objectId || hitTestSprite(objectId, where.x, where.y, flags | kSpriteHitInDisplayCoordinates, hit) != kNoErr)
		return false;

	return hit;
}

} // End of namespace QuickTimeModern
