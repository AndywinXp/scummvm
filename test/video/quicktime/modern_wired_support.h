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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_WIRED_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_WIRED_SUPPORT_H

// What the tests of the wired actions of the movie share: a way to build the atoms of a list of actions,
// a handler that writes down the actions it is given, a media handler that has actions to send, and a
// host that writes down what it is asked.

#include "common/array.h"
#include "common/endian.h"
#include "common/str.h"

#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModernWiredTest {

using QuickTimeModern::WiredActionList;
using QuickTimeModern::WiredAtom;
using QuickTimeModern::WiredTarget;

typedef QuickTimeModernMovieTest::Bytes Bytes;

const QuickTime::OSType kEvent = MKTAG('e', 'v', 'n', 't');
const QuickTime::OSType kAction = MKTAG('a', 'c', 't', 'n');
const QuickTime::OSType kWhich = MKTAG('w', 'h', 'i', 'c');
const QuickTime::OSType kParm = MKTAG('p', 'a', 'r', 'm');
const QuickTime::OSType kFlag = MKTAG('f', 'l', 'a', 'g');
const QuickTime::OSType kTarget = MKTAG('t', 'a', 'r', 'g');
const QuickTime::OSType kExpression = MKTAG('e', 'x', 'p', 'r');
const QuickTime::OSType kOperand = MKTAG('o', 'p', 'r', 'n');
const QuickTime::OSType kClick = MKTAG('c', 'l', 'i', 'k');

inline Bytes be16(uint32 value) {
	Bytes bytes;
	bytes.push_back((byte)(value >> 8));
	bytes.push_back((byte)value);
	return bytes;
}

inline Bytes be32(uint32 value) {
	Bytes bytes = be16(value >> 16);
	Bytes low = be16(value);
	bytes.push_back(low[0]);
	bytes.push_back(low[1]);
	return bytes;
}

inline Bytes beFloat(float value) {
	uint32 bits;
	memcpy(&bits, &value, sizeof(bits));
	return be32(bits);
}

inline Bytes pascal(const char *text) {
	Bytes bytes;
	bytes.push_back((byte)strlen(text));
	for (const char *c = text; *c; c++)
		bytes.push_back((byte)*c);

	return bytes;
}

inline Bytes cstring(const char *text) {
	Bytes bytes;
	for (const char *c = text; *c; c++)
		bytes.push_back((byte)*c);

	bytes.push_back(0);
	return bytes;
}

/**
 * An atom container that holds one event with the actions that a test adds to it: the action atoms
 * hold the code, the parameters and the targets as the samples of a track do.
 */
struct ActionListBuilder {
	QuickTime::AtomContainer container;
	WiredAtom event;

	ActionListBuilder() : event(0) {
		container.create();
		container.insertChild(0, kEvent, (int32)kClick, 0, nullptr, 0, &event);
	}

	WiredActionList list() const {
		WiredActionList list;
		list.container = &container;
		list.parent = event;
		return list;
	}

	WiredAtom node(WiredAtom parent, QuickTime::OSType type, int32 id = 0) {
		WiredAtom atom = 0;
		container.insertChild(parent, type, id, 0, nullptr, 0, &atom);
		return atom;
	}

	WiredAtom leaf(WiredAtom parent, QuickTime::OSType type, int32 id, const Bytes &data) {
		WiredAtom atom = 0;
		container.insertChild(parent, type, id, 0, data.data(), data.size(), &atom);
		return atom;
	}

	/** An action of an event, in a list of the actions, or in the root of a container. */
	WiredAtom action(int32 code) { return action(event, code); }

	WiredAtom action(WiredAtom parent, int32 code) {
		const WiredAtom atom = node(parent, kAction);
		leaf(atom, kWhich, 1, be32((uint32)code));
		return atom;
	}

	WiredAtom parameter(WiredAtom action, int index, const Bytes &data) { return leaf(action, kParm, index, data); }

	/** The flags of a parameter: delta 2, wrap 4, toggle 8. */
	void flags(WiredAtom action, int index, uint32 value) { leaf(action, kFlag, index, be32(value)); }

	/** An expression that is a constant, under a parent. */
	WiredAtom constant(WiredAtom parent, float value) {
		const WiredAtom expression = node(parent, kExpression, 1);
		const WiredAtom operand = node(expression, kOperand, 1);
		leaf(operand, 2, 1, beFloat(value));
		return expression;
	}

	/** A parameter that is an expression of a constant. */
	WiredAtom constantParameter(WiredAtom action, int index, float value) {
		const WiredAtom atom = node(action, kParm, index);
		constant(atom, value);
		return atom;
	}

	/** The target of an action, to be given children. */
	WiredAtom target(WiredAtom action) { return node(action, kTarget, 1); }
};

/**
 * A handler of actions that writes down what it was asked and answers a number.
 */
class RecordingHandler : public QuickTimeModern::WiredActionHandler {
public:
	RecordingHandler() : answer(0) {}

	QuickTime::ComponentResult execute(QuickTimeModern::WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override {
		commands.push_back(command);
		tracks.push_back(context.eventTarget().track);
		objects.push_back(context.eventTarget().objectId);
		eventTypes.push_back(context.event() ? context.event()->type : 0);
		return answers.contains(command) ? answers[command] : answer;
	}

	// What was written down, for a place that a failing test may not have reached
	int32 commandAt(uint index) const { return index < commands.size() ? commands[index] : -1; }
	QuickTimeModern::ModernTrack *trackAt(uint index) const { return index < tracks.size() ? tracks[index] : nullptr; }
	int32 objectAt(uint index) const { return index < objects.size() ? objects[index] : -1; }
	uint32 eventTypeAt(uint index) const { return index < eventTypes.size() ? eventTypes[index] : 0; }

	QuickTime::ComponentResult answer;
	Common::HashMap<int32, QuickTime::ComponentResult> answers;
	Common::Array<int32> commands;
	Common::Array<QuickTimeModern::ModernTrack *> tracks;
	Common::Array<int32> objects;
	Common::Array<uint32> eventTypes;
};

/**
 * A host that writes down the lines it is given.
 */
class RecordingHost : public QuickTimeModern::WiredHost {
public:
	RecordingHost() : statusFlags(0) {}

	void openUrl(const Common::String &url) override { urls.push_back(url); }
	void statusText(const Common::String &text, uint32 flags) override {
		statuses.push_back(text);
		statusFlags = flags;
	}
	void debugText(const Common::String &text) override { debugLines.push_back(text); }

	static Common::String at(const Common::Array<Common::String> &lines, uint index) { return index < lines.size() ? lines[index] : Common::String("(none)"); }

	Common::Array<Common::String> urls;
	Common::Array<Common::String> statuses;
	Common::Array<Common::String> debugLines;
	uint32 statusFlags;
};

/**
 * A media handler with actions: it keeps the sink that it was given, answers the list of actions that the
 * test says for an event, and says that it has idle actions when the test says so.
 */
class ActionHandler : public QuickTimeModernMovieTest::FakeHandler {
public:
	explicit ActionHandler(QuickTimeModernMovieTest::Environment &env) : FakeHandler(env), sink(nullptr), sinkChanges(0), eventContainer(nullptr), eventAtom(0),
			eventResult(0), eventNotHandled(false), eventObject(0), eventCalls(0), eventCallsWithList(0xFFFFFFFFu), hitObject(0), pending(false), raiseWhileDrawing(false), idleRuns(0) {
		all().push_back(this);
	}

	~ActionHandler() override {
		for (uint i = 0; i < all().size(); i++) {
			if (all()[i] == this) {
				all().remove_at(i);
				break;
			}
		}
	}

	/** The handlers that are alive, in the order they were made. */
	static Common::Array<ActionHandler *> &all() {
		static Common::Array<ActionHandler *> handlers;
		return handlers;
	}

	/** The handler of a track. */
	static ActionHandler *ofTrack(const QuickTimeModern::ModernTrack *track) {
		for (uint i = 0; i < all().size(); i++) {
			if (&all()[i]->host() == static_cast<const QuickTimeModern::MediaHost *>(track))
				return all()[i];
		}

		return nullptr;
	}

	bool hasCharacteristic(QuickTime::OSType characteristic) const override {
		return characteristic == MKTAG('a', 'c', 't', 'n') || characteristic == MKTAG('k', 'e', 'y', 'f') || FakeHandler::hasCharacteristic(characteristic);
	}

	void setWiredSink(QuickTimeModern::WiredEventSink *newSink) override {
		sink = newSink;
		sinkChanges++;
	}

	QuickTime::ComponentResult actionsForEvent(const QuickTimeModern::WiredEvent &event, int32 objectId, WiredActionList &list, bool &notHandled) override {
		lastEvent = event;
		eventObject = objectId;
		eventCalls++;
		notHandled = eventNotHandled;
		if (eventContainer && eventCalls <= eventCallsWithList) {
			list.container = eventContainer;
			list.parent = eventAtom;
		}

		return eventResult;
	}

	bool hitTestTarget(const Common::Point &where, uint32 flags, int32 &objectId) override {
		objectId = hitObject;
		return hitObject != 0;
	}

	bool hitTestObject(int32 objectId, const Common::Point &where, uint32 flags) override { return objectId == hitObject; }

	// The focus of the keyboard: the objects of the track, in order, and what the handler was told about them (the number of
	// the object when it got the focus, its negative when it lost it)
	QuickTime::ComponentResult keyFocusAccepted(int32 objectId, byte &accepted) override {
		accepted = !focusObjects.empty();
		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult setKeyFocus(int32 objectId, bool focused) override {
		focusLog.push_back(focused ? objectId : -objectId);
		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult navigateKeyFocus(bool backwards, int32 &objectId) override {
		const int count = (int)focusObjects.size();
		int index = 0;
		for (int i = 0; i < count; i++) {
			if (focusObjects[i] == objectId)
				index = i + 1;
		}

		if (backwards) {
			objectId = !objectId ? (count ? focusObjects[count - 1] : 0) : (index > 1 ? focusObjects[index - 2] : 0);
		} else {
			objectId = !objectId ? (count ? focusObjects[0] : 0) : (index && index != count ? focusObjects[index] : 0);
		}

		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) override {
		const QuickTime::ComponentResult error = FakeHandler::task(flags, movieTime, result);
		taskFlags.push_back(flags);
		if (pending || (raiseWhileDrawing && !(flags & QuickTimeModern::kTaskNoDraw)))
			result |= QuickTimeModern::kResultActions;

		return error;
	}

	QuickTime::ComponentResult doIdleActions() override {
		idleRuns++;
		pending = false;
		raiseWhileDrawing = false;
		return QuickTime::kNoErr;
	}

	uint32 taskFlagAt(uint index) const { return index < taskFlags.size() ? taskFlags[index] : 0xFFFFFFFFu; }

	QuickTimeModern::WiredEventSink *sink;
	uint sinkChanges;
	const QuickTime::AtomContainer *eventContainer;
	WiredAtom eventAtom;
	QuickTime::ComponentResult eventResult;
	bool eventNotHandled;
	QuickTimeModern::WiredEvent lastEvent;
	int32 eventObject;
	uint eventCalls;
	uint eventCallsWithList;     // The number of calls that answer the list: the later ones answer none.
	int32 hitObject;             // The object that the hit test finds, 0 for none.
	Common::Array<int32> focusObjects;
	Common::Array<int32> focusLog;
	bool pending;
	bool raiseWhileDrawing;
	uint idleRuns;
	Common::Array<uint32> taskFlags;
};

class ActionComponent : public QuickTimeModern::MediaHandlerComponent {
public:
	explicit ActionComponent(QuickTimeModernMovieTest::Environment &env) : _env(env) {}
	QuickTimeModern::MediaHandler *createHandler() override { return new ActionHandler(_env); }

private:
	QuickTimeModernMovieTest::Environment &_env;
};

/**
 * A runtime of a release with a movie of three tracks: two that the fake handlers play and the track
 * 2, whose media is 'wire' and has actions.
 */
struct WiredRig {
	QuickTimeModernMovieTest::Rig rig;
	QuickTimeModern::ModernMovie *movie;

	explicit WiredRig(QuickTime::Version version, bool secondWireTrackIsOff = false) : rig(version), movie(nullptr) {
		QuickTime::ComponentInfo info;
		info.name = "Wired fake media handler";
		rig.runtime().components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('w', 'i', 'r', 'e')), info, new ActionComponent(rig.env),
			QuickTime::kRegisterOwned);

		QuickTimeModernMovieTest::Tracks tracks;
		tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
		tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200, 0, 64, 48, "wire"));
		tracks.push_back(QuickTimeModernMovieTest::fakeTrack(3, 1200));
		if (secondWireTrackIsOff) {
			QuickTimeTestAtoms::TrackSpec off = QuickTimeModernMovieTest::fakeTrack(4, 1200, 0, 64, 48, "wire");
			off.flags = 2;
			tracks.push_back(off);
		}

		movie = rig.open(tracks, 1200);
	}

	QuickTimeModern::ModernTrack *track(uint32 id) { return movie->trackById(id); }
	ActionHandler *handler(uint32 id) { return ActionHandler::ofTrack(track(id)); }
};

} // End of namespace QuickTimeModernWiredTest

#endif
