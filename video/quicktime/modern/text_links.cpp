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

#include "video/quicktime/modern/text.h"

#include "common/endian.h"
#include "common/system.h"
#include "common/util.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_internal.h"

namespace QuickTimeModern {

using namespace QuickTime;

// The links of a text and the events that the wired actions of a text track take: where the links are, which
// actions an event has for a link or for the whole text, the behaviors that change the look of a link when the
// pointer goes over it, and the events that the text makes by itself.

namespace {

// What a track of text keeps among the property atoms of its media
const uint32 kAtomHasActions = 105;
const uint32 kAtomIdleFrequency = 107;
const OSType kAtomKeyEntry = MKTAG('k', 'e', 'd', 't');

const OSType kTagHyperText = MKTAG('w', 't', 'x', 't');
const OSType kTagLink = MKTAG('h', 't', 'x', 't');
const OSType kTagEvent = MKTAG('e', 'v', 'n', 't');
const OSType kTagBehavior = MKTAG('b', 'e', 'h', 'a');
const OSType kTagBehaviorList = MKTAG('b', 's', 't', 'l');
const OSType kTagBehaviorFlags = MKTAG('b', 'f', 'l', 'g');
const OSType kTagStyle = MKTAG('s', 't', 'y', 'l');
const OSType kTagFace = MKTAG('h', 'f', 'a', 'c');
const OSType kTagColor = MKTAG('h', 'c', 'o', 'l');
const OSType kTagFrame = MKTAG('f', 'r', 'a', 'm');
const OSType kTagListEvent = MKTAG('l', 'i', 's', 't');
const OSType kTagAction = MKTAG('a', 'c', 't', 'n');
const OSType kTagWhich = MKTAG('w', 'h', 'i', 'c');
const OSType kTagParameter = MKTAG('p', 'a', 'r', 'm');

// The actions that set the face and the colour of a link
const uint32 kActionSetHyperTextFace = 12306;
const uint32 kActionSetHyperTextColor = 12307;

// The states of a link that a behavior has a style for, as the five numbers of a behavior atom are
enum LinkState {
	kLinkNormal = 0,
	kLinkOutside = 1,
	kLinkInside = 2,
	kLinkPressed = 3,
	kLinkReleased = 4,
	kLinkStates = 5
};

// The flags of the behaviors of the links
const int32 kBehaviorFlagClick = 1;
const int32 kBehaviorFlagRollover = 2;

// A key that is typed while the command key is held is not text
const uint32 kCommandKey = 0x100;

// How many lists of actions stay valid: an action can send another event that has a list too
const uint kEventListsKept = 16;

// The data of an atom as exactly that many bytes
ComponentResult copyExact(const AtomContainer &container, AtomContainer::Atom atom, uint32 size, void *out) {
	if (!atom)
		return kAtomErrInvalidAtom;

	if (container.countChildren(atom, 0))
		return kAtomErrNotLeaf;

	uint32 held = 0;
	const byte *data = container.dataOf(atom, held);
	if (!data)
		return kAtomErrInvalidAtom;

	if (held != size)
		return kParamErr;

	memcpy(out, data, size);
	return kNoErr;
}

// The atoms inside an atom of a container go into an atom of another one, in their order
ComponentResult insertChildren(AtomContainer &target, AtomContainer::Atom targetParent, const AtomContainer &source, AtomContainer::Atom sourceParent) {
	for (AtomContainer::Atom child = source.firstChild(sourceParent); child; child = source.nextSibling(child)) {
		uint32 size = 0;
		const byte *data = source.dataOf(child, size);
		AtomContainer::Atom made = 0;
		ComponentResult result = target.insertChild(targetParent, source.typeOf(child), source.idOf(child), 0, data, data ? size : 0, &made);
		if (result != kNoErr)
			return result;

		result = insertChildren(target, made, source, child);
		if (result != kNoErr)
			return result;
	}

	return kNoErr;
}

// The link that a number names, 0 for none
AtomContainer::Atom findLink(const AtomContainer &hyper, AtomContainer::Atom hyperAtom, int32 number) {
	const int16 index = (int16)number;
	return index > 0 ? hyper.findChild(hyperAtom, kTagLink, (uint)index) : 0;
}

} // End of anonymous namespace

// The track properties of the media: whether the text has actions and takes keys, and how often it makes idle events
void TextMediaHandler::loadTrackProperties() {
	const Common::Array<byte> &bytes = host().trackInfo().media.propertyAtoms;
	AtomContainer atoms;
	if (bytes.empty() || !atoms.load(bytes.data(), bytes.size()))
		return;

	const AtomContainer::Atom hasActionsAtom = atoms.findChild(0, kAtomHasActions, 1);
	if (hasActionsAtom) {
		byte hasActions = 0;
		atoms.copyData(hasActionsAtom, &hasActions, 1);
		_hasActions = hasActions != 0;

		byte keyEntries = 0;
		const AtomContainer::Atom keyEntryAtom = atoms.findChild(0, kAtomKeyEntry, 1);
		if (keyEntryAtom)
			atoms.copyData(keyEntryAtom, &keyEntries, 1);

		_keyEntryEnabled = hasActions && keyEntries;
	}

	byte raw[4];
	const AtomContainer::Atom idleAtom = atoms.findChild(0, kAtomIdleFrequency, 1);
	if (idleAtom && atoms.copyData(idleAtom, raw, 4) == 4)
		_idleFrequency = (int32)READ_BE_UINT32(raw);
}

// The ticks of the clock of the runtime, which the idle events of the text are counted in
uint32 TextMediaHandler::eventTicks() const {
	Clock *clock = host().options().timeSource;
	const uint32 millis = clock ? clock->millis() : g_system->getMillis();
	return (uint32)((uint64)millis * 60 / 1000);
}

// Change the period of the idle events; the period that is going on keeps its start, and a period that is over by the
// new length ends at once
void TextMediaHandler::setIdleFrequency(uint32 frequency, uint32 now) {
	const uint32 oldFrequency = (uint32)_idleFrequency;
	if (frequency == oldFrequency)
		return;

	const uint32 periodStart = _nextIdleTime ? _nextIdleTime - oldFrequency : 0;
	if (frequency == 0xFFFFFFFFu || now - periodStart >= frequency) {
		_idleFrequency = (int32)frequency;
		_nextIdleTime = 0;
		return;
	}

	_idleFrequency = (int32)frequency;
	_nextIdleTime = periodStart + frequency;
}

void TextMediaHandler::setWiredSink(WiredEventSink *sink) {
	_wiredSink = sink;
}

// An event of the text goes into the queue that the movie runs when it runs the idle actions; without a sink nobody is
// told
void TextMediaHandler::queueEvent(OSType type) {
	if (!_wiredSink)
		return;

	WiredEvent event;
	event.type = type;
	_pendingEvents.push_back(event);
}

// The events that a task makes by itself after the drawing: the idle event, and the wish for the idle actions when some
// event is waiting
void TextMediaHandler::idleEvents(uint32 &result) {
	if (_wiredSink && _idleFrequency != -1 && !_inIdleEvent) {
		_inIdleEvent = true;
		if (eventTicks() >= _nextIdleTime) {
			queueEvent(kWiredEventIdle);
			_nextIdleTime = (uint32)_idleFrequency + eventTicks();
		}

		_inIdleEvent = false;
	}

	if (!_pendingEvents.empty()) {
		setCapabilities(kHandlerWantsTime, kHandlerWantsTime);
		result |= kResultActions;
	}
}

// The events that were queued go to the sink, as events of the whole text. The events that the actions queue while they
// run are lost with the queue.
ComponentResult TextMediaHandler::doIdleActions() {
	if (!_pendingEvents.empty()) {
		const Common::Array<WiredEvent> events = _pendingEvents;
		if (_wiredSink) {
			ModernTrack &track = static_cast<ModernTrack &>(host());
			for (uint i = 0; i < events.size(); i++)
				_wiredSink->deliver(track, kTextWholeTrackObject, events[i]);
		}

		_pendingEvents.clear();
	}

	return kNoErr;
}

// The hypertext of the sample as a container, which the links and their events are read from
bool TextMediaHandler::loadHyperText(AtomContainer &container) const {
	return !_sample.hyperText.empty() && container.load(_sample.hyperText.data(), _sample.hyperText.size());
}

// A point of the movie in the coordinates of the track: through the inverse of the matrix of the display
bool TextMediaHandler::trackPoint(const Common::Point &where, Common::Point &local) const {
	Matrix inverse;
	if (!matrixInverse(host().displayMatrix(), inverse))
		return false;

	Fixed point[2] = {(Fixed)((uint32)(int32)where.x << 16), (Fixed)((uint32)(int32)where.y << 16)};
	transformPoints(inverse, point, 1);
	local.x = (int16)fixRound(point[0]);
	local.y = (int16)fixRound(point[1]);
	return true;
}

// A point of the track in the coordinates of the text. The scroll of the text moves it (5.02 takes it off the point, 4.1.2
// adds it to the horizontal one).
Common::Point TextMediaHandler::textPoint(const Common::Point &point) const {
	const int16 scrollHorizontal = (int16)_state.scrollHorizontal;
	const int16 scrollVertical = (int16)_state.scrollVertical;
	const bool fromFiveOh = host().version() >= kVersion5_02;
	return Common::Point((int16)(fromFiveOh ? point.x - scrollHorizontal : point.x + scrollHorizontal) - _state.textBounds.left,
		(int16)(point.y - scrollVertical) - _state.textBounds.top);
}

// The link whose area has a point of the track, counted from 1; 0 for none
int TextMediaHandler::linkAtTrackPoint(const Common::Point &point) const {
	const Common::Point local = textPoint(point);
	for (uint i = 0; i < _sample.links.size(); i++) {
		Common::Array<Common::Rect> rects;
		linkRects(i, rects);
		for (uint r = 0; r < rects.size(); r++) {
			if (rects[r].contains(local))
				return (int)i + 1;
		}
	}

	return 0;
}

// Which object of the text is at a point: a link, or from 5.02 the whole text when it has actions that take clicks or
// actions of its own
bool TextMediaHandler::hitTestTarget(const Common::Point &where, uint32 flags, int32 &objectId) {
	objectId = 0;
	const Version version = host().version();
	if (version < kVersion4_12)
		return false;

	Common::Point local;
	if (!_sample.hyperText.empty() && trackPoint(where, local))
		objectId = linkAtTrackPoint(local);

	if (version >= kVersion5_02 && !objectId && _hasActions && ((_editState & 1) || !_sample.eventActions.empty()))
		objectId = kTextWholeTrackObject;

	return objectId != 0;
}

ComponentResult TextMediaHandler::keyFocusAccepted(int32 objectId, byte &accepted) {
	if (host().version() < kVersion5_02)
		return kBadComponentSelector;

	accepted = _hasActions && (_editState & 1);
	return kNoErr;
}

ComponentResult TextMediaHandler::setKeyFocus(int32 objectId, bool focused) {
	if (host().version() < kVersion5_02)
		return kBadComponentSelector;

	activateEditor(focused);
	invalidate();
	return kNoErr;
}

// The whole text is the only object: it follows nothing, and what follows it is nothing
ComponentResult TextMediaHandler::navigateKeyFocus(bool backwards, int32 &objectId) {
	if (host().version() < kVersion5_02)
		return kBadComponentSelector;

	objectId = objectId != kTextWholeTrackObject ? kTextWholeTrackObject : 0;
	return kNoErr;
}

// Whether a point is on an object of the text: the whole text is its track in the movie, a link is its areas
bool TextMediaHandler::hitTestObject(int32 objectId, const Common::Point &where, uint32 flags) {
	const Version version = host().version();
	if (version < kVersion4_12)
		return false;

	if (version >= kVersion5_02 && objectId == kTextWholeTrackObject) {
		Common::Rect bounds = trackRect();
		transformRect(host().displayMatrix(), bounds);
		return bounds.contains(where);
	}

	// A link that is not among the areas of the text is not there
	int32 areaCount = 0;
	for (uint i = 0; i < _sample.links.size(); i++) {
		Common::Array<Common::Rect> rects;
		linkRects(i, rects);
		areaCount += rects.size();
	}

	Common::Point local;
	if (objectId < 1 || objectId > areaCount || !trackPoint(where, local))
		return false;

	const Common::Point inText = textPoint(local);
	Common::Array<Common::Rect> rects;
	linkRects(objectId - 1, rects);
	for (uint r = 0; r < rects.size(); r++) {
		if (rects[r].contains(inText))
			return true;
	}

	return false;
}

// A list of actions that a container holds is kept for a while: the caller borrows it, and an action can send another event
void TextMediaHandler::keepList(AtomContainer *made, WiredActionList &list) {
	_eventLists.push_back(Common::SharedPtr<AtomContainer>(made));
	if (_eventLists.size() > kEventListsKept)
		_eventLists.remove_at(0);

	list.container = made;
}

ComponentResult TextMediaHandler::actionsForEvent(const WiredEvent &event, int32 objectId, WiredActionList &list, bool &notHandled) {
	list = WiredActionList();
	notHandled = false;

	const Version version = host().version();
	if (version >= kVersion5_02)
		return actionsForEvent502(event, objectId, list);

	if (version >= kVersion4_12)
		return actionsForEvent412(event, objectId, list);

	return kNoErr;
}

// The actions that an atom of a container holds, copied into a list of their own
ComponentResult TextMediaHandler::copyEventActions(const AtomContainer &source, AtomContainer::Atom atom, WiredActionList &list) {
	AtomContainer *made = new AtomContainer();
	const ComponentResult result = source.copyAtom(atom, *made);
	if (result != kNoErr) {
		delete made;
		return result;
	}

	keepList(made, list);
	list.parent = made->firstChild(0);
	return kNoErr;
}

// 4.1.2: an event of a link has the actions that the link holds for it
ComponentResult TextMediaHandler::actionsForEvent412(const WiredEvent &event, int32 objectId, WiredActionList &list) {
	AtomContainer hyper;
	if (!loadHyperText(hyper))
		return kNoErr;

	const AtomContainer::Atom link = findLink(hyper, hyper.findChild(0, kTagHyperText, 1), objectId);
	const AtomContainer::Atom eventAtom = hyper.findChildById(link, kTagEvent, (int32)event.type);
	if (!eventAtom)
		return kNoErr;

	return copyEventActions(hyper, eventAtom, list);
}

// 5.02: the events of the text as a whole come from the atoms of the sample, the events of the links from its hypertext,
// and the behaviors of the links add the actions that change their look
ComponentResult TextMediaHandler::actionsForEvent502(const WiredEvent &event, int32 objectId, WiredActionList &list) {
	ComponentResult result = kNoErr;
	const OSType type = event.type;

	if (type == kTagFrame) {
		if (_hasActions && !_sample.frameLoadedActions.empty()) {
			AtomContainer frames;
			if (frames.load(_sample.frameLoadedActions.data(), _sample.frameLoadedActions.size())) {
				const AtomContainer::Atom atom = frames.findChildById(0, kTagFrame, 1);
				if (atom) {
					result = copyEventActions(frames, atom, list);
					if (result != kNoErr)
						return result;
				}
			}
		}

		if (_hasLinkBehaviors) {
			// The actions of the behaviors go in the root of the list, beside the atom that holds the actions of the event
			if (list.container)
				return insertChildren(*_eventLists.back(), 0, _linkBehaviorActions, 0);

			AtomContainer *made = new AtomContainer();
			_linkBehaviorActions.clone(*made);
			keepList(made, list);
		}

		return result;
	}

	bool handled = false;
	if (_hasActions && (type == kWiredEventKey || type == kTagListEvent || objectId == kTextWholeTrackObject || !objectId)) {
		if (type != kTagListEvent && (_editState & 1)) {
			if (type == kWiredEventClick) {
				clickAt(event.where);
				handled = true;
			} else if (type == kWiredEventKey && !((uint16)event.param[1] & kCommandKey)) {
				handled = typeKey((int16)(int8)(uint8)event.param[0]);
			}
		}

		AtomContainer events;
		if (!_sample.eventActions.empty() && events.load(_sample.eventActions.data(), _sample.eventActions.size())) {
			const AtomContainer::Atom atom = events.findChildById(0, kTagEvent, (int32)type);
			if (atom) {
				result = copyEventActions(events, atom, list);
				if (result != kNoErr)
					return result;
			}
		}

		return handled ? kWiredEventDontPass : result;
	}

	// The other events are the ones of the links
	if (type != kWiredEventEnter && type != kWiredEventClickEnd && type != kWiredEventClick && type != kWiredEventExit && type != kWiredEventClickEndTrigger)
		return kNoErr;

	AtomContainer hyper;
	if (!loadHyperText(hyper))
		return kNoErr;

	const AtomContainer::Atom hyperAtom = hyper.findChild(0, kTagHyperText, 1);
	const AtomContainer::Atom link = findLink(hyper, hyperAtom, objectId);
	const AtomContainer::Atom eventAtom = hyper.findChildById(link, kTagEvent, (int32)type);
	if (eventAtom) {
		result = copyEventActions(hyper, eventAtom, list);
		if (result != kNoErr)
			return result;
	}

	if (!_hasLinkBehaviors)
		return result;

	const int16 linkIndex = (int16)objectId;
	if (type == kWiredEventClickEnd)
		_clickedLink = 0;
	else if (type == kWiredEventClick)
		_clickedLink = linkIndex;

	if (_clickedLink && _clickedLink != linkIndex)
		return result;

	if (!hyper.findChild(link, kTagBehavior, 1))
		return result;

	if (!list.container) {
		AtomContainer *made = new AtomContainer();
		made->create();
		keepList(made, list);
	}

	return addLinkBehaviorActions(hyper, linkIndex, *_eventLists.back(), list.parent, event);
}

// The actions that set the face of a link and its colour to the style of the list of styles, put first in a list of
// actions. The number of the link is written as the original writes it, in the byte order of the computer that it runs on.
ComponentResult TextMediaHandler::addLinkStyleActions(AtomContainer &actions, AtomContainer::Atom parent, const AtomContainer &hyper,
		AtomContainer::Atom behaviorList, int32 linkNumber, int32 styleIndex) {
	byte linkIndex[2];
	WRITE_LE_UINT16(linkIndex, (uint16)linkNumber);

	const AtomContainer::Atom styleAtom = styleIndex > 0 ? hyper.findChild(behaviorList, kTagStyle, (uint)(int16)styleIndex) : 0;
	byte face[4];
	ComponentResult result = copyExact(hyper, hyper.findChild(styleAtom, kTagFace, 1), 4, face);
	if (result != kNoErr)
		return result;

	// The record of the parameter of the colour: the four bytes of a graphics mode that nothing sets, then the colour
	byte color[10];
	memset(color, 0, sizeof(color));
	result = copyExact(hyper, hyper.findChild(styleAtom, kTagColor, 1), 6, color + 4);
	if (result != kNoErr)
		return result;

	byte which[4];
	AtomContainer::Atom action = 0;
	result = actions.insertChild(parent, kTagAction, 0, 1, nullptr, 0, &action);
	if (result != kNoErr)
		return result;

	WRITE_BE_UINT32(which, kActionSetHyperTextFace);
	result = actions.insertChild(action, kTagWhich, 1, 1, which, 4);
	if (result != kNoErr)
		return result;

	result = actions.insertChild(action, kTagParameter, 0, 1, linkIndex, 2);
	if (result != kNoErr)
		return result;

	result = actions.insertChild(action, kTagParameter, 0, 2, face, 4);
	if (result != kNoErr)
		return result;

	result = actions.insertChild(parent, kTagAction, 0, 1, nullptr, 0, &action);
	if (result != kNoErr)
		return result;

	WRITE_BE_UINT32(which, kActionSetHyperTextColor);
	result = actions.insertChild(action, kTagWhich, 1, 1, which, 4);
	if (result != kNoErr)
		return result;

	result = actions.insertChild(action, kTagParameter, 0, 1, linkIndex, 2);
	if (result != kNoErr)
		return result;

	return actions.insertChild(action, kTagParameter, 0, 2, color, sizeof(color));
}

// The link whose behavior was on goes back to the style that its behavior has for the pointer outside: the original reads the
// behavior of the link that the event is for, where it means the one that was on, and puts that style on the link that was on.
ComponentResult TextMediaHandler::switchActiveLink(const AtomContainer &hyper, AtomContainer::Atom behaviorList, AtomContainer &actions,
		AtomContainer::Atom eventAtom, AtomContainer::Atom behaviorAtom) {
	byte raw[kLinkStates * 4];
	const ComponentResult result = copyExact(hyper, behaviorAtom, sizeof(raw), raw);
	if (result != kNoErr)
		return result;

	const int32 outside = (int32)READ_BE_UINT32(raw + kLinkOutside * 4);
	if (outside == -1)
		return result;

	return addLinkStyleActions(actions, eventAtom, hyper, behaviorList, _activeLink, outside);
}

// The behavior of a link for an event of the pointer: the style of the state that the event takes the link to
ComponentResult TextMediaHandler::addLinkBehaviorActions(const AtomContainer &hyper, int32 linkNumber, AtomContainer &actions,
		AtomContainer::Atom eventAtom, const WiredEvent &event) {
	ComponentResult result = kNoErr;
	const AtomContainer::Atom hyperAtom = hyper.findChild(0, kTagHyperText, 1);
	const AtomContainer::Atom behaviorList = hyper.findChild(hyperAtom, kTagBehaviorList, 1);
	if (!behaviorList)
		return result;

	const AtomContainer::Atom behaviorAtom = hyper.findChild(findLink(hyper, hyperAtom, linkNumber), kTagBehavior, 1);

	// The five numbers of a behavior; a behavior that cannot be read has none
	uint32 behavior[kLinkStates];
	behavior[kLinkNormal] = 0;
	for (uint i = kLinkOutside; i < kLinkStates; i++)
		behavior[i] = 0xFFFFFFFFu;

	byte raw[kLinkStates * 4];
	result = copyExact(hyper, behaviorAtom, sizeof(raw), raw);
	if (result == kNoErr) {
		for (uint i = 0; i < kLinkStates; i++)
			behavior[i] = READ_BE_UINT32(raw + i * 4);
	}

	int32 styleIndex;
	switch (event.type) {
	case kWiredEventClickEndTrigger:
		if (_linkBehaviorFlags & kBehaviorFlagClick) {
			if (_activeBehaviorLink && _activeBehaviorLink != linkNumber)
				result = switchActiveLink(hyper, behaviorList, actions, eventAtom, behaviorAtom);

			_activeBehaviorLink = linkNumber;
			_activeLink = linkNumber;
		}

		styleIndex = (int32)behavior[kLinkInside];
		break;
	case kWiredEventExit:
		if (!_linkMouseInside)
			return kNoErr;

		_linkMouseInside = false;
		if (_linkMouseDown) {
			styleIndex = (int32)behavior[kLinkReleased];
			break;
		}

		if ((_linkBehaviorFlags & kBehaviorFlagRollover) || ((_linkBehaviorFlags & kBehaviorFlagClick) && _activeLink == (int16)linkNumber))
			return result;

		styleIndex = (int32)behavior[kLinkOutside];
		break;
	case kWiredEventEnter:
		_linkMouseInside = true;
		if (_linkMouseDown) {
			styleIndex = (int32)behavior[kLinkPressed];
			break;
		}

		if (_linkBehaviorFlags & kBehaviorFlagRollover) {
			if (_activeBehaviorLink && _activeBehaviorLink != linkNumber)
				result = switchActiveLink(hyper, behaviorList, actions, eventAtom, behaviorAtom);

			_activeBehaviorLink = linkNumber;
			_activeLink = linkNumber;
		}

		styleIndex = (int32)behavior[kLinkInside];
		break;
	case kWiredEventClickEnd:
		_linkMouseDown = false;
		if (_linkMouseInside)
			return result;

		styleIndex = (int32)behavior[kLinkOutside];
		break;
	case kWiredEventClick:
		_linkMouseDown = true;
		styleIndex = (int32)behavior[kLinkPressed];
		break;
	default:
		return result;
	}

	if (styleIndex != -1)
		return addLinkStyleActions(actions, eventAtom, hyper, behaviorList, linkNumber, styleIndex);

	return result;
}

// The face or the colour of a link is put in the style of the link in the hypertext (the style is made when the link has none), and
// the links of the sample follow the hypertext. The face is the four bytes that the action gives; the colour is kept as the
// file keeps it.
ComponentResult TextMediaHandler::setHyperTextStyle(int32 property, const TextPropertyData &data) {
	AtomContainer hyper;
	if (!loadHyperText(hyper))
		return kNoErr;

	const bool isFace = property == kTextPropertyHyperTextFace;
	const OSType valueType = isFace ? kTagFace : kTagColor;
	byte value[6];
	uint32 size;
	if (isFace) {
		memcpy(value, data.face, 4);
		size = 4;
	} else {
		WRITE_BE_UINT16(value, data.color.red);
		WRITE_BE_UINT16(value + 2, data.color.green);
		WRITE_BE_UINT16(value + 4, data.color.blue);
		size = 6;
	}

	const AtomContainer::Atom link = findLink(hyper, hyper.findChild(0, kTagHyperText, 1), data.linkIndex);
	AtomContainer::Atom styleAtom = hyper.findChild(link, kTagStyle, 1);
	ComponentResult result = kNoErr;
	if (!styleAtom) {
		result = hyper.insertChild(link, kTagStyle, 0, 1, nullptr, 0, &styleAtom);
		if (result != kNoErr)
			return result;
	}

	const AtomContainer::Atom valueAtom = hyper.findChild(styleAtom, valueType, 1);
	if (valueAtom)
		result = hyper.setData(valueAtom, value, size);
	else
		result = hyper.insertChild(styleAtom, valueType, 0, 1, value, size);

	if (result != kNoErr)
		return result;

	hyper.write(_sample.hyperText);
	parseHyperText(_sample.hyperText, _sample.links);
	return kNoErr;
}

ComponentResult TextMediaHandler::getHyperTextStyle(int32 property, TextPropertyData &data) const {
	AtomContainer hyper;
	if (!loadHyperText(hyper))
		return kAtomErrCannotFind;

	const bool isFace = property == kTextPropertyHyperTextFace;
	const AtomContainer::Atom link = findLink(hyper, hyper.findChild(0, kTagHyperText, 1), data.linkIndex);
	const AtomContainer::Atom styleAtom = link ? hyper.findChild(link, kTagStyle, 1) : 0;
	const AtomContainer::Atom valueAtom = styleAtom ? hyper.findChild(styleAtom, isFace ? kTagFace : kTagColor, 1) : 0;
	if (!valueAtom)
		return kAtomErrCannotFind;

	byte value[6];
	const ComponentResult result = copyExact(hyper, valueAtom, isFace ? 4 : 6, value);
	if (result != kNoErr)
		return result;

	if (isFace)
		memcpy(data.face, value, 4);
	else
		data.color = TextColor(READ_BE_UINT16(value), READ_BE_UINT16(value + 2), READ_BE_UINT16(value + 4));

	return kNoErr;
}

// The characters of the link whose behavior is on, taken from the text; nothing when no behavior is on
ComponentResult TextMediaHandler::getActiveLinkText(TextPropertyData &data) const {
	if (!_hasLinkBehaviors || _activeLink == 0)
		return kNoErr;

	AtomContainer hyper;
	if (!loadHyperText(hyper))
		return kAtomErrCannotFind;

	const AtomContainer::Atom link = findLink(hyper, hyper.findChild(0, kTagHyperText, 1), _activeLink);
	byte raw[4];
	ComponentResult result = copyExact(hyper, hyper.findChild(link, MKTAG('s', 't', 'r', 't'), 1), 4, raw);
	if (result != kNoErr)
		return result;

	const uint32 start = READ_BE_UINT32(raw);
	result = copyExact(hyper, hyper.findChild(link, MKTAG('e', 'n', 'd', ' '), 1), 4, raw);
	if (result != kNoErr)
		return result;

	const int32 length = (int32)(READ_BE_UINT32(raw) - start);
	for (int32 i = 0; i < length && start + i < _sample.text.size(); i++)
		data.bytes.push_back(_sample.text[start + i]);

	return kNoErr;
}

// The actions that put the first style of the behaviors on the links, made when a sample is read. The link that the flags say
// is on at the start becomes the active one.
void TextMediaHandler::loadLinkBehaviors() {
	AtomContainer hyper;
	if (!loadHyperText(hyper))
		return;

	const AtomContainer::Atom hyperAtom = hyper.findChild(0, kTagHyperText, 1);
	const AtomContainer::Atom behaviorList = hyper.findChild(hyperAtom, kTagBehaviorList, 1);
	if (!behaviorList)
		return;

	// The flags are read as the computer that runs the original reads them: the bytes of the atom are not turned around
	int32 flags = 0;
	byte raw[4];
	const AtomContainer::Atom flagsAtom = hyper.findChild(hyperAtom, kTagBehaviorFlags, 1);
	if (flagsAtom && copyExact(hyper, flagsAtom, 4, raw) == kNoErr)
		flags = (int32)READ_LE_UINT32(raw);

	AtomContainer actions;
	actions.create();

	const int32 linkCount = (int16)hyper.countChildren(hyperAtom, kTagLink);
	for (int32 linkNumber = 1; linkNumber <= linkCount; linkNumber++) {
		const AtomContainer::Atom link = findLink(hyper, hyperAtom, linkNumber);
		if (!link)
			continue;

		const AtomContainer::Atom behaviorAtom = hyper.findChild(link, kTagBehavior, 1);
		if (!behaviorAtom)
			continue;

		byte numbers[kLinkStates * 4];
		uint32 behavior[kLinkStates];
		for (uint i = 0; i < kLinkStates; i++)
			behavior[i] = 0xFFFFFFFFu;

		if (copyExact(hyper, behaviorAtom, sizeof(numbers), numbers) == kNoErr) {
			for (uint i = 0; i < kLinkStates; i++)
				behavior[i] = READ_BE_UINT32(numbers + i * 4);
		}

		if ((int32)behavior[kLinkNormal] == -1)
			continue;

		if (addLinkStyleActions(actions, 0, hyper, behaviorList, linkNumber, (int32)behavior[kLinkNormal]) != kNoErr)
			return;

		if (flags & kBehaviorFlagRollover) {
			if (behavior[kLinkNormal] != behavior[kLinkInside])
				continue;
		} else if (!((flags & kBehaviorFlagClick) && behavior[kLinkNormal] == behavior[kLinkInside])) {
			continue;
		}

		_activeBehaviorLink = linkNumber;
		_activeLink = linkNumber;
	}

	_hasLinkBehaviors = true;
	_linkBehaviorFlags = flags;
	actions.clone(_linkBehaviorActions);
}

} // End of namespace QuickTimeModern
