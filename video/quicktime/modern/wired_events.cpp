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

#include "video/quicktime/modern/wired_events.h"

#include "common/keyboard.h"
#include "common/util.h"

#include "video/quicktime/modern/controller_actions.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/sprite_world.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired.h"
#include "video/quicktime/modern/wired_system.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The action code under which the engine keeps the state of the pointer. No action has it: the
// engine never looks for a handler of a code that is not in the ranges of the actions of the
// release, so the handler is there to be found and never to run.
const int32 kPointerStateCode = 8000;

// What the hit test of a track is asked: the pixels of the images, whether the sprite is shown or
// not, with the point in the coordinates of the movie
const uint32 kPointHitFlags = kSpriteHitImage | kSpriteHitInvisible | kSpriteHitInDisplayCoordinates;

const OSType kActionsCharacteristic = MKTAG('a', 'c', 't', 'n');

// What a track answers to a key event from 4.1.2 on: that it does not take the event, and (5.02)
// that it took it for itself and the key is not to be passed on
const ComponentResult kEventNotHandled = -12345;
const ComponentResult kEventDontPass = -2129;

// The bit of the modifiers of a key that says the button of the mouse is up
const uint32 kButtonUpModifier = 0x0080;

// The character of the keys that ScummVM names and whose ASCII value is not what the Mac keyboard
// gives, and the key code of those keys
struct KeyCode {
	Common::KeyCode key;
	byte character;
	byte code;
};

const KeyCode kKeyCodes[] = {
	{Common::KEYCODE_RETURN, kKeyReturn, 0x24},
	{Common::KEYCODE_KP_ENTER, kKeyEnter, 0x4C},
	{Common::KEYCODE_SPACE, kKeySpace, 0x31},
	{Common::KEYCODE_ESCAPE, kKeyEscape, 0x35},
	{Common::KEYCODE_LEFT, kKeyLeft, 0x7B},
	{Common::KEYCODE_RIGHT, kKeyRight, 0x7C},
	{Common::KEYCODE_DOWN, kKeyDown, 0x7D},
	{Common::KEYCODE_UP, kKeyUp, 0x7E},
	{Common::KEYCODE_PERIOD, kKeyPeriod, 0x2F}
};

// The modifier bits of the events of the host, in the bits that the actions read
uint32 modifiersOf(uint32 flags) {
	uint32 bits = 0;
	if (flags & Common::KBD_SHIFT)
		bits |= kModifierShift;

	if (flags & Common::KBD_ALT)
		bits |= kModifierOption;

	if (flags & Common::KBD_CTRL)
		bits |= kModifierCommand;

	if (flags & Common::KBD_META)
		bits |= kModifierControl;

	return bits;
}

/**
 * What the controller of a movie keeps of the pointer for the wired actions: which object of which
 * track the pointer is over, and which one a click started on, so that the objects are told that
 * the pointer entered them and left them, moved over them and let go of them.
 *
 * It is made by the engine when the first event of the pointer comes and goes with the engine.
 */
class WiredPointer : public WiredActionHandler {
public:
	explicit WiredPointer(WiredEngine &engine) : _engine(engine), _pointerKnown(false), _modifiers(0), _buttonDown(false), _forwarding(false),
			_activeTrack(nullptr), _activeObject(0), _hitTrack(nullptr), _hitObject(0) {}

	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override { return kNoErr; }

	bool mouseDown(const WiredEvent &event);
	bool mouseUp(const WiredEvent &event);
	bool pointerAt(const WiredEvent &event);
	bool keyDown(const WiredEvent &event);
	void poll();

private:
	WiredEvent makeEvent(OSType type, const Common::Point &where) const;
	bool isTrack(const ModernTrack *track) const;
	bool isActionTrack(const ModernTrack *track) const;
	bool hasActionTracks() const;
	ModernTrack *findTopmostHit(const Common::Point &where, int32 &objectId) const;
	bool pointInMovie(const Common::Point &where) const;
	ComponentResult deliver(ModernTrack *track, int32 objectId, const WiredEvent &event);
	bool release();
	void forwardPoint(const Common::Point &where);
	void forwardPointRelease30(const Common::Point &where);
	void forwardPointRelease412(const Common::Point &where);
	void forwardPointRelease502(const Common::Point &where);

	WiredEngine &_engine;
	bool _pointerKnown;
	Common::Point _pointer;         // Where the pointer was last, in the coordinates of the movie.
	uint32 _modifiers;              // The modifiers at the last event of the host.
	bool _buttonDown;
	bool _forwarding;               // The objects are being told where the pointer is: the actions that run do not tell them again.
	Common::Point _current;         // Where the pointer was when the objects were last told of it.
	ModernTrack *_activeTrack;      // The object that the pointer is over.
	int32 _activeObject;
	ModernTrack *_hitTrack;         // The object that a click started on and that has not been let go of.
	int32 _hitObject;
};

// The pointer state of an engine, made when it is first needed
WiredPointer &pointerOf(WiredEngine &engine) {
	WiredActionHandler *found = engine.findActionHandler(kPointerStateCode);
	if (found)
		return *static_cast<WiredPointer *>(found);

	WiredPointer *made = new WiredPointer(engine);
	engine.adoptActionHandler(made);
	engine.registerActions(kPointerStateCode, kPointerStateCode, made);
	return *made;
}

// The record of an event of the pointer: 5.02 puts the modifiers in it
WiredEvent WiredPointer::makeEvent(OSType type, const Common::Point &where) const {
	WiredEvent event;
	event.type = type;
	event.where = where;

	if (_engine.movie().runtime().version() >= kVersion5_02) {
		event.version = 2;
		event.param[1] = _modifiers;
	}

	return event;
}

// A track that the movie has: the state keeps tracks that the movie may have taken away
bool WiredPointer::isTrack(const ModernTrack *track) const {
	if (!track)
		return false;

	const ModernMovie &movie = _engine.movie();
	for (uint i = 0; i < movie.trackCount(); i++) {
		if (movie.trackAt(i) == track)
			return true;
	}

	return false;
}

// A track that is enabled and has actions
bool WiredPointer::isActionTrack(const ModernTrack *track) const {
	return track->enabled() && track->handler() && track->handler()->hasCharacteristic(kActionsCharacteristic);
}

bool WiredPointer::hasActionTracks() const {
	const ModernMovie &movie = _engine.movie();
	for (uint i = 0; i < movie.trackCount(); i++) {
		if (isActionTrack(movie.trackAt(i)))
			return true;
	}

	return false;
}

ComponentResult WiredPointer::deliver(ModernTrack *track, int32 objectId, const WiredEvent &event) {
	if (!isTrack(track))
		return kNoErr;

	return _engine.deliver(*track, objectId, event);
}

// Whether a track is the picture of a panorama, which has the click before the tracks do
static bool isPanoramaTrack(const ModernTrack *track) {
	return track->mediaType() == MKTAG('p', 'a', 'n', 'o') || track->mediaType() == MKTAG('S', 'T', 'p', 'n');
}

// The track in front that has an object at the point, and the object: the tracks that show in the
// movie are asked from the front to the back, those whose display region has the point.
//
// The view of a panorama has the click before the tracks do: in 3.0 it takes every click on its picture, from
// 4.1.2 on it takes the ones that no track in front of it takes, and the tracks behind it are never asked.
ModernTrack *WiredPointer::findTopmostHit(const Common::Point &where, int32 &objectId) const {
	ModernMovie &movie = _engine.movie();
	objectId = 0;

	if (movie.runtime().version() < kVersion4_12) {
		for (uint i = movie.activeTrackCount(); i > 0; i--) {
			const ModernTrack *track = movie.activeTrack(i - 1);

			if (isPanoramaTrack(track) && track->displayRegion().contains(where.x, where.y))
				return nullptr;
		}
	}

	for (uint i = movie.activeTrackCount(); i > 0; i--) {
		ModernTrack *track = movie.activeTrack(i - 1);
		if (!track->displayRegion().contains(where.x, where.y))
			continue;

		if (isPanoramaTrack(track))
			return nullptr;

		MediaHandler *handler = track->handler();
		if (!handler)
			continue;

		int32 hit = 0;
		if (handler->hitTestTarget(where, kPointHitFlags, hit) && hit) {
			objectId = hit;
			return track;
		}
	}

	return nullptr;
}

// The point is in the movie when it is in the display region of a track that shows something
bool WiredPointer::pointInMovie(const Common::Point &where) const {
	ModernMovie &movie = _engine.movie();
	for (uint i = 0; i < movie.activeTrackCount(); i++) {
		const ModernTrack *track = movie.activeTrack(i);
		if (track->width() && track->height() && track->displayRegion().contains(where.x, where.y))
			return true;
	}

	return false;
}

// The button went down: the object under the pointer is clicked, unless the pointer is not over one
bool WiredPointer::mouseDown(const WiredEvent &event) {
	_pointerKnown = true;
	_pointer = event.where;
	_modifiers = event.param[1];
	_buttonDown = true;

	// A click that was not ended ends now
	if (_hitObject)
		release();

	if (!hasActionTracks() || !pointInMovie(event.where))
		return false;

	int32 objectId = 0;
	ModernTrack *track = findTopmostHit(event.where, objectId);
	if (!track)
		return false;

	// From 5.02 an object that takes the keys gets the focus of the keyboard when it is clicked, whether or not the
	// click is taken
	bool focused = false;
	if (_engine.movie().runtime().version() >= kVersion5_02) {
		WiredSystemActions *system = wiredSystemActions(_engine);
		if (system && system->acceptsKeyFocus(track, objectId)) {
			system->setKeyFocusTarget(track, objectId);
			focused = true;
		}
	}

	_current = event.where;
	if (deliver(track, objectId, makeEvent(kWiredEventClick, event.where)) != kNoErr)
		return focused;

	_hitTrack = track;
	_hitObject = objectId;
	return true;
}

// The button went up. From 4.1.2 the click ends where the button went up; in 3.0 where the pointer
// was when the objects were last told of it.
bool WiredPointer::mouseUp(const WiredEvent &event) {
	_pointerKnown = true;
	_pointer = event.where;
	_modifiers = event.param[1];
	_buttonDown = false;

	if (_engine.movie().runtime().version() >= kVersion4_12)
		_current = event.where;

	return release();
}

// The click that started on an object ends: the object is told, and told again that it was
// triggered when the pointer is still over it
bool WiredPointer::release() {
	if (!_hitObject)
		return false;

	ModernTrack *track = _hitTrack;
	const int32 objectId = _hitObject;
	if (!isTrack(track)) {
		_hitObject = 0;
		return false;
	}

	deliver(track, objectId, makeEvent(kWiredEventClickEnd, _current));
	if (track->handler() && track->handler()->hitTestObject(objectId, _current, kPointHitFlags))
		deliver(track, objectId, makeEvent(kWiredEventClickEndTrigger, _current));

	_hitObject = 0;
	return true;
}

// The pointer is at a place: the objects are told that it entered or left them, and from 4.1.2 that
// it moved over one
bool WiredPointer::pointerAt(const WiredEvent &event) {
	_pointerKnown = true;
	_pointer = event.where;
	_modifiers = event.param[1];

	if (_forwarding || !hasActionTracks())
		return false;

	_forwarding = true;
	forwardPoint(event.where);
	_forwarding = false;
	return _activeObject != 0;
}

void WiredPointer::forwardPoint(const Common::Point &where) {
	const Version version = _engine.movie().runtime().version();

	if (version >= kVersion5_02)
		forwardPointRelease502(where);
	else if (version >= kVersion4_12)
		forwardPointRelease412(where);
	else
		forwardPointRelease30(where);
}

// 3.0: a point in the window that shows the movie is looked for an object; when the object is not
// the one that the pointer was over, that one is told that the pointer left it and the new one that
// it entered it
void WiredPointer::forwardPointRelease30(const Common::Point &where) {
	ModernMovie &movie = _engine.movie();
	ModernTrack *newTrack = nullptr;
	int32 newObject = 0;
	bool same = false;

	if (!(movie.playHints() & kHintInactive) && movie.box().contains(where)) {
		newTrack = findTopmostHit(where, newObject);
		_current = where;

		if (!newObject)
			same = _activeObject == 0;
		else if (_activeObject)
			same = newObject == _activeObject;
	}

	if (same)
		return;

	if (_activeObject) {
		deliver(_activeTrack, _activeObject, makeEvent(kWiredEventExit, where));
		_activeObject = 0;
	}

	if (newObject)
		deliver(newTrack, newObject, makeEvent(kWiredEventEnter, where));

	_activeObject = newObject;
	_activeTrack = newTrack;
}

// 4.1.2 does the same and tells an object that the pointer moved over it when it is at another
// place than the last time
void WiredPointer::forwardPointRelease412(const Common::Point &where) {
	ModernMovie &movie = _engine.movie();
	ModernTrack *newTrack = nullptr;
	int32 newObject = 0;
	bool same = false;
	bool moved = false;

	if (!(movie.playHints() & kHintInactive) && movie.box().contains(where)) {
		newTrack = findTopmostHit(where, newObject);
		moved = where != _current;
		_current = where;

		if (!newObject)
			same = _activeObject == 0;
		else if (_activeObject)
			same = newObject == _activeObject;
	}

	if (!same) {
		if (_activeObject) {
			deliver(_activeTrack, _activeObject, makeEvent(kWiredEventExit, where));
			_activeObject = 0;
		}

		if (newObject)
			deliver(newTrack, newObject, makeEvent(kWiredEventEnter, where));

		_activeObject = newObject;
		_activeTrack = newTrack;
	}

	if (newTrack && moved)
		deliver(newTrack, newObject, makeEvent(kWiredEventMove, where));
}

// 5.02 counts a point that is in the box of the movie, and an object is the same when the track is
// the same too
void WiredPointer::forwardPointRelease502(const Common::Point &where) {
	ModernMovie &movie = _engine.movie();
	ModernTrack *newTrack = nullptr;
	int32 newObject = 0;
	bool same = false;
	bool moved = false;

	if (!(movie.playHints() & kHintInactive) && movie.box().contains(where)) {
		newTrack = findTopmostHit(where, newObject);
		moved = where != _current;
		_current = where;

		if (!newObject)
			same = _activeObject == 0;
		else if (_activeObject)
			same = newObject == _activeObject && newTrack == _activeTrack;
	}

	if (!same) {
		if (_activeObject) {
			deliver(_activeTrack, _activeObject, makeEvent(kWiredEventExit, where));
			_activeObject = 0;
		}

		if (newObject)
			deliver(newTrack, newObject, makeEvent(kWiredEventEnter, where));

		_activeObject = newObject;
		_activeTrack = newTrack;
	}

	if (newTrack && moved)
		deliver(newTrack, newObject, makeEvent(kWiredEventMove, where));
}

void WiredPointer::poll() {
	if (!_pointerKnown)
		return;

	pointerAt(makeEvent(kWiredEventMove, _pointer));
}

// A key goes to the tracks that have actions, one after the other until one takes it: from 4.1.2 a
// track that answers that it does not take the event, in 5.02 one that answers that the key is not
// to be passed on. The record of the key is the one of the release: 4.1.2 has the character and the
// modifiers in the place, 5.02 in its parameters.
bool WiredPointer::keyDown(const WiredEvent &event) {
	const Version version = _engine.movie().runtime().version();
	if (version < kVersion4_12 || !hasActionTracks())
		return false;

	const uint32 modifiers = event.param[1] | (_buttonDown ? 0 : kButtonUpModifier);

	WiredEvent key;
	key.type = kWiredEventKey;
	if (version >= kVersion5_02) {
		key.version = 2;
		key.where = _pointer;
		key.param[0] = event.param[0] & 0xFF;
		key.param[1] = modifiers;
		key.param[2] = event.param[2] & 0xFF;
	} else {
		key.where = Common::Point((int16)(event.param[0] & 0xFF), (int16)modifiers);
		key.flags = event.param[2] & 0xFF;
	}

	const ComponentResult taken = version >= kVersion5_02 ? kEventDontPass : kEventNotHandled;
	const ModernMovie &movie = _engine.movie();

	// From 5.02 a track that has the focus of the keyboard gets the keys, and with its object: the other tracks do not
	if (version >= kVersion5_02) {
		WiredSystemActions *system = wiredSystemActions(_engine);
		if (system && system->focusTrack())
			return deliver(system->focusTrack(), system->focusObject(), key) == taken;
	}

	for (uint i = 0; i < movie.trackCount(); i++) {
		ModernTrack *track = movie.trackAt(i);
		if (!isActionTrack(track))
			continue;

		if (deliver(track, 0, key) == taken)
			return true;
	}

	return false;
}

} // End of anonymous namespace

bool WiredEngine::sendPointEvent(const WiredEvent &event) {
	WiredPointer &pointer = pointerOf(*this);

	switch (event.type) {
	case kWiredEventClick:
		return pointer.mouseDown(event);
	case kWiredEventClickEnd:
		return pointer.mouseUp(event);
	case kWiredEventMove:
		return pointer.pointerAt(event);
	default:
		return false;
	}
}

bool WiredEngine::sendKeyEvent(const WiredEvent &event) {
	if (event.type != kWiredEventKey)
		return false;

	return pointerOf(*this).keyDown(event);
}

bool wiredHandleHostEvent(ModernMovie &movie, const Common::Event &event) {
	WiredEngine *engine = movie.wired();
	if (!engine)
		return false;

	WiredEvent wired;
	switch (event.type) {
	case Common::EVENT_LBUTTONDOWN:
		wired.type = kWiredEventClick;
		break;
	case Common::EVENT_LBUTTONUP:
		wired.type = kWiredEventClickEnd;
		break;
	case Common::EVENT_MOUSEMOVE:
		wired.type = kWiredEventMove;
		break;
	case Common::EVENT_KEYDOWN: {
		// The character and the code of the key, and the modifiers
		byte character = (byte)event.kbd.ascii;
		byte code = 0;
		for (uint i = 0; i < ARRAYSIZE(kKeyCodes); i++) {
			if (kKeyCodes[i].key == event.kbd.keycode) {
				character = kKeyCodes[i].character;
				code = kKeyCodes[i].code;
			}
		}

		wired.type = kWiredEventKey;
		wired.param[0] = character;
		wired.param[1] = modifiersOf(event.kbd.flags);
		wired.param[2] = code;
		return engine->sendKeyEvent(wired);
	}
	default:
		return false;
	}

	// The pointer is in the picture; the actions work in the coordinates of the movie
	const Common::Rect box = movie.box();
	wired.where = Common::Point(event.mouse.x + box.left, event.mouse.y + box.top);
	wired.param[1] = modifiersOf(event.kbd.flags);

	// The pointer over an object does not take the move: the controller has it too
	const bool taken = engine->sendPointEvent(wired);
	return taken && wired.type != kWiredEventMove;
}

void wiredPointerIdle(ModernMovie &movie) {
	WiredEngine *engine = movie.wired();
	if (!engine)
		return;

	WiredActionHandler *found = engine->findActionHandler(kPointerStateCode);
	if (found)
		static_cast<WiredPointer *>(found)->poll();
}

} // End of namespace QuickTimeModern
