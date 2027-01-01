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

#include "video/quicktime/modern/wired_internal.h"

#include "common/array.h"

#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

// The actions of the movie: its volume, rate, looping, time and selection, and the times that a list of
// actions puts away to come back to. They act through the actions of the controller, as a program that
// controls the movie would, and what the controller answers is not looked at.

namespace {

const OSType kActionTrackCharacteristic = MKTAG('a', 'c', 't', 'n');

enum MovieAction {
	kWiredSetMovieVolume = 1024,
	kWiredSetMovieRate = 1025,
	kWiredSetMovieLooping = 1026,
	kWiredGoToMovieTime = 1027,
	kWiredGoToMovieTimeByName = 1028,
	kWiredGoToBeginning = 1029,
	kWiredGoToEnd = 1030,
	kWiredStepForward = 1031,
	kWiredStepBackward = 1032,
	kWiredSetSelection = 1033,
	kWiredSetSelectionByName = 1034,
	kWiredPlaySelection = 1035,
	kWiredSetLanguage = 1036,
	kWiredMovieChanged = 1037,
	kWiredRestartAtTime = 1038,
	kWiredPushTime = 6149,
	kWiredPushTimeWithLabel = 6150,
	kWiredPopTime = 6151,
	kWiredPopTimeWithLabel = 6152
};

// The greatest volume that the action sets, the full volume of the 8.8 number of the movie
const double kMaximumVolume = 255;

/**
 * Subtract a time from another one, as SubtractTime does: the second is taken to the scale of the
 * first.
 */
void subtractTime(ControllerTime &from, const ControllerTime &taken) {
	int64 value = taken.value;
	if (from.scale && taken.scale && from.scale != taken.scale)
		value = convertTimeScale(taken.value, taken.scale, from.scale);

	from.value -= value;
}

/**
 * Where the chapter with a name starts: in 3.0 the controller is asked for the chapter and its start,
 * later for the time of the chapter by its name.
 *
 * @return whether the movie has the chapter
 */
bool chapterTime(StandardController &controller, bool fromController, const byte *name, ControllerTime &start) {
	if (fromController) {
		const int chapter = controller.findChapter(name);
		if (!chapter)
			return false;

		start = controller.chapterStartTime(chapter);
		return true;
	}

	ControllerChapterTime request;
	request.chapterName = name;
	controller.doAction(kActionGetChapterTime, &request);
	start = request.start;
	return request.start.scale != 0;
}

/** A time that is held in the 32 bits of the original, in the scale of the movie. */
ControllerTime movieTime(const ModernMovie &movie, int32 value) {
	return ControllerTime((int64)(uint32)value, movie.timeScale());
}

/** The rules of a number that the action may change by a step, with the numbers it stays within. */
WiredNumberRules numberRules(int32 flagsMask, double current, double minimum, double maximum) {
	WiredNumberRules rules;
	rules.flagsMask = flagsMask;
	rules.hasCurrent = rules.hasMinimum = rules.hasMaximum = true;
	rules.current = current;
	rules.minimum = minimum;
	rules.maximum = maximum;
	return rules;
}

} // End of anonymous namespace

/**
 * The handler of the actions of the movie and of the time stack.
 *
 * The stack holds the times that PushCurrentTime and PushCurrentTimeWithLabel put away, to be taken
 * back by the two actions that pop. A movie keeps the stack only when it has a track with actions at
 * the time its engine is made, which is what the controller of the original needs to hold the atoms of
 * it.
 */
class WiredMovieActions : public WiredActionHandler {
public:
	explicit WiredMovieActions(ModernMovie &movie);

	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override;

private:
	struct StackEntry {
		TimeValue at;
		bool labeled;
		byte label[256];

		StackEntry() : at(0), labeled(false) { label[0] = 0; }
	};

	ComponentResult setVolume(StandardController &controller, WiredParameters &parameters);
	ComponentResult setRate(StandardController &controller, WiredParameters &parameters);
	ComponentResult setLooping(StandardController &controller, WiredParameters &parameters);
	ComponentResult goToTime(StandardController &controller, WiredParameters &parameters);
	ComponentResult goToTimeByName(StandardController &controller, WiredParameters &parameters);
	ComponentResult goToEnd(StandardController &controller, bool end);
	ComponentResult setSelection(StandardController &controller, WiredParameters &parameters);
	ComponentResult setSelectionByName(StandardController &controller, WiredParameters &parameters);
	ComponentResult playSelection(StandardController &controller, WiredParameters &parameters);
	ComponentResult setLanguage(WiredParameters &parameters);
	ComponentResult restartAtTime(StandardController &controller, WiredParameters &parameters);
	ComponentResult pushTime(WiredParameters &parameters, bool withLabel);
	ComponentResult popTime(StandardController &controller);
	ComponentResult popTimeWithLabel(StandardController &controller, WiredParameters &parameters);

	void goTo(StandardController &controller, TimeValue at);

	ModernMovie &_movie;
	bool _hasActionTracks;
	Common::Array<StackEntry> _stack;
};

WiredMovieActions::WiredMovieActions(ModernMovie &movie) : _movie(movie), _hasActionTracks(false) {
	for (uint i = 0; i < movie.trackCount() && !_hasActionTracks; i++) {
		const ModernTrack *track = movie.trackAt(i);
		_hasActionTracks = track->enabled() && track->handler() && track->handler()->hasCharacteristic(kActionTrackCharacteristic);
	}
}

ComponentResult WiredMovieActions::execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) {
	const Version version = _movie.runtime().version();

	// From 4.1.2 the action says which movie it is for; only the movie of the engine is there
	if (version >= kVersion4_12) {
		ModernMovie *target = nullptr;
		if (context.resolveMovie(actions, action, target) != kNoErr || !target)
			return kInvalidMovie;
	}

	StandardController &controller = context.controller();
	WiredParameters parameters(context, actions, action);

	switch (command) {
	case kWiredSetMovieVolume:
		return setVolume(controller, parameters);
	case kWiredSetMovieRate:
		return setRate(controller, parameters);
	case kWiredSetMovieLooping:
		return setLooping(controller, parameters);
	case kWiredGoToMovieTime:
		return goToTime(controller, parameters);
	case kWiredGoToMovieTimeByName:
		return goToTimeByName(controller, parameters);
	case kWiredGoToBeginning:
	case kWiredGoToEnd:
		return goToEnd(controller, command == kWiredGoToEnd);
	case kWiredStepForward:
		controller.doAction(kActionStep, (intptr)1);
		return kNoErr;
	case kWiredStepBackward:
		controller.doAction(kActionStep, (intptr)-1);
		return kNoErr;
	case kWiredSetSelection:
		return setSelection(controller, parameters);
	case kWiredSetSelectionByName:
		return setSelectionByName(controller, parameters);
	case kWiredPlaySelection:
		return playSelection(controller, parameters);
	case kWiredSetLanguage:
		return setLanguage(parameters);
	case kWiredMovieChanged:
		controller.movieChanged();

		// The movie of the action is the one that changed, and from 4.1.2 the controller is told that it was edited
		if (version >= kVersion4_12)
			controller.doAction(kActionMovieEdited, (intptr)0);

		return kNoErr;
	case kWiredRestartAtTime:
		return version >= kVersion4_12 ? restartAtTime(controller, parameters) : (ComponentResult)kParamErr;
	case kWiredPushTime:
	case kWiredPushTimeWithLabel:
		return pushTime(parameters, command == kWiredPushTimeWithLabel);
	case kWiredPopTime:
		return popTime(controller);
	case kWiredPopTimeWithLabel:
		return popTimeWithLabel(controller, parameters);
	default:
		return kParamErr;
	}
}

ComponentResult WiredMovieActions::setVolume(StandardController &controller, WiredParameters &parameters) {
	WiredNumberRules rules = numberRules(6, (uint16)_movie.volume(), 0, kMaximumVolume);

	int16 volume = 0;
	const ComponentResult result = parameters.readShort(1, volume, &rules);
	if (result != kNoErr)
		return result;

	controller.doAction(kActionSetVolume, (intptr)volume);
	return kNoErr;
}

ComponentResult WiredMovieActions::setRate(StandardController &controller, WiredParameters &parameters) {
	const Fixed current = _movie.rate();
	WiredNumberRules rules = numberRules(6, current, INT32_MIN, INT32_MAX);

	Fixed rate = 0;
	const ComponentResult result = parameters.readFixed(1, rate, &rules);
	if (result != kNoErr)
		return result;

	// A movie that plays is given its rate as it is; one that stands is prepared first
	controller.doAction(current || !rate ? kActionPlay : kActionPrerollAndPlay, (intptr)rate);
	return kNoErr;
}

ComponentResult WiredMovieActions::setLooping(StandardController &controller, WiredParameters &parameters) {
	int32 flags = 0;
	const ComponentResult result = parameters.readLong(1, flags);
	if (result != kNoErr)
		return result;

	byte looping = 0;
	byte palindrome = 0;
	controller.doAction(kActionGetLooping, &looping);
	controller.doAction(kActionGetLoopIsPalindrome, &palindrome);

	// The flags are compared as they are masked: the palindrome bit is 2, which a flag that is on is never equal to
	if ((int32)looping != (flags & 1))
		controller.doAction(kActionSetLooping, (intptr)(flags & 1));

	if ((int32)palindrome != (flags & 2))
		controller.doAction(kActionSetLoopIsPalindrome, (intptr)(flags & 2));

	return kNoErr;
}

ComponentResult WiredMovieActions::goToTime(StandardController &controller, WiredParameters &parameters) {
	int32 value = 0;
	const ComponentResult result = parameters.readLong(1, value);
	if (result != kNoErr)
		return result;

	// A movie that plays starts again at the time, from 5.02
	const Fixed rate = _movie.rate();
	if (_movie.runtime().version() >= kVersion5_02 && rate) {
		ControllerRestart restart;
		restart.startTime = value;
		restart.rate = rate;
		controller.doAction(kActionRestartAtTime, &restart);
		return kNoErr;
	}

	ControllerTime to = movieTime(_movie, value);
	controller.doAction(kActionGoToTime, &to);
	return kNoErr;
}

ComponentResult WiredMovieActions::goToTimeByName(StandardController &controller, WiredParameters &parameters) {
	byte name[256];
	const ComponentResult result = parameters.readPascalString(1, name);
	if (result != kNoErr)
		return result;

	// The chapter that the name says, when the movie has it. 3.0 looks in the chapters of the controller itself; from 4.1.2
	// the controller is asked for the time, and answers a time without a scale when the movie has no such chapter
	if (_movie.runtime().version() < kVersion4_12) {
		const int chapter = controller.findChapter(name);
		if (chapter) {
			ControllerTime start = controller.chapterStartTime(chapter);
			controller.doAction(kActionGoToTime, &start);
		}

		return kNoErr;
	}

	ControllerChapterTime chapter;
	chapter.chapterName = name;
	controller.doAction(kActionGetChapterTime, &chapter);
	if (chapter.start.scale)
		controller.doAction(kActionGoToTime, &chapter.start);

	return kNoErr;
}

ComponentResult WiredMovieActions::goToEnd(StandardController &controller, bool end) {
	// The movie stops, then goes to the beginning or to the end
	controller.doAction(kActionPlay, (intptr)0);

	ControllerTime to(end ? _movie.duration() : 0, _movie.timeScale());
	controller.doAction(kActionGoToTime, &to);
	return kNoErr;
}

ComponentResult WiredMovieActions::setSelection(StandardController &controller, WiredParameters &parameters) {
	int32 first = 0;
	int32 last = 0;
	ComponentResult result = parameters.readLong(1, first);
	if (result != kNoErr)
		return result;

	result = parameters.readLong(2, last);
	if (result != kNoErr)
		return result;

	// The selection runs from the first time for as long as the two times are apart
	ControllerTime start = movieTime(_movie, first);
	ControllerTime duration = movieTime(_movie, last);
	subtractTime(duration, start);
	controller.doAction(kActionSetSelectionBegin, &start);
	controller.doAction(kActionSetSelectionDuration, &duration);
	return kNoErr;
}

ComponentResult WiredMovieActions::setSelectionByName(StandardController &controller, WiredParameters &parameters) {
	const bool fromController = _movie.runtime().version() < kVersion4_12;

	byte startName[256];
	ComponentResult result = parameters.readPascalString(1, startName);
	if (result != kNoErr)
		return result;

	// The times of the two chapters: 3.0 has them from the chapters of the controller, and 4.1.2 asks the controller for them
	ControllerTime startTime;
	if (!chapterTime(controller, fromController, startName, startTime))
		return kNoErr;

	byte endName[256];
	result = parameters.readPascalString(2, endName);
	if (result != kNoErr)
		return result;

	ControllerTime endTime;
	if (!chapterTime(controller, fromController, endName, endTime))
		return kNoErr;

	subtractTime(endTime, startTime);
	controller.doAction(kActionSetSelectionBegin, &startTime);
	controller.doAction(kActionSetSelectionDuration, &endTime);
	return kNoErr;
}

ComponentResult WiredMovieActions::playSelection(StandardController &controller, WiredParameters &parameters) {
	byte current = 0;
	controller.doAction(kActionGetPlaySelection, &current);

	// The flag may be turned over: the rules say what it is now
	WiredNumberRules rules;
	rules.flagsMask = 8;
	rules.hasCurrent = true;
	rules.current = current;

	byte value = 0;
	const ComponentResult result = parameters.readByte(1, value, &rules);
	if (result != kNoErr)
		return result;

	controller.doAction(kActionSetPlaySelection, (intptr)value);
	return kNoErr;
}

ComponentResult WiredMovieActions::setLanguage(WiredParameters &parameters) {
	int32 language = 0;
	const ComponentResult result = parameters.readLong(1, language);
	if (result != kNoErr)
		return result;

	_movie.setLanguage(language);
	return kNoErr;
}

ComponentResult WiredMovieActions::restartAtTime(StandardController &controller, WiredParameters &parameters) {
	ControllerRestart restart;
	ComponentResult result = parameters.readLong(1, restart.startTime);
	if (result != kNoErr)
		return result;

	result = parameters.readFixed(2, restart.rate);
	if (result != kNoErr)
		return result;

	controller.doAction(kActionRestartAtTime, &restart);
	return kNoErr;
}

void WiredMovieActions::goTo(StandardController &controller, TimeValue at) {
	ControllerTime when = movieTime(_movie, at);
	controller.doAction(kActionGoToTime, &when);
}

ComponentResult WiredMovieActions::pushTime(WiredParameters &parameters, bool withLabel) {
	if (!_hasActionTracks)
		return kNoErr;

	StackEntry entry;
	entry.at = _movie.getCurrentTime();

	if (withLabel) {
		const ComponentResult result = parameters.readPascalString(1, entry.label);
		if (result != kNoErr)
			return result;

		entry.labeled = true;
	}

	_stack.push_back(entry);
	return kNoErr;
}

ComponentResult WiredMovieActions::popTime(StandardController &controller) {
	if (!_hasActionTracks || _stack.empty())
		return kNoErr;

	const TimeValue at = _stack.back().at;
	_stack.pop_back();
	goTo(controller, at);
	return kNoErr;
}

ComponentResult WiredMovieActions::popTimeWithLabel(StandardController &controller, WiredParameters &parameters) {
	if (!_hasActionTracks || _stack.empty())
		return kNoErr;

	byte label[256];
	const ComponentResult result = parameters.readPascalString(1, label);
	if (result != kNoErr)
		return result;

	// The last time that was put away with the label; the times put away after it are dropped with it
	const Version version = _movie.runtime().version();
	for (uint index = _stack.size(); index > 0; index--) {
		const StackEntry &entry = _stack[index - 1];
		if (!entry.labeled || !wiredNamesMatch(version, label, entry.label))
			continue;

		const TimeValue at = entry.at;
		_stack.resize(index - 1);
		goTo(controller, at);
		break;
	}

	return kNoErr;
}

void createWiredMovieActions(WiredEngine &engine) {
	WiredMovieActions *handler = new WiredMovieActions(engine.movie());
	engine.adoptActionHandler(handler);
	engine.registerActions(1024, 1038, handler);
	engine.registerActions(6149, 6152, handler);
}

} // End of namespace QuickTimeModern
