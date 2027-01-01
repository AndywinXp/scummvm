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
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_vr.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

enum VrAction {
	kActionSetPanAngle = 4096,
	kActionSetTiltAngle = 4097,
	kActionSetFieldOfView = 4098,
	kActionShowDefaultView = 4099,
	kActionGoToNodeId = 4100,
	kActionEnableHotSpot = 4101,
	kActionShowHotSpots = 4102,
	kActionTranslateObject = 4103
};

// The parameters of the view that the calls of 5.02 take by number
const uint32 kViewParameterCenter = 0x104;
const uint32 kViewParameterHotSpots = 0x200;

// The flags that an angle allows: delta (2) and wrap (4); the centre only allows delta, the hot spots toggle
const int32 kFlagsAngle = 6;
const int32 kFlagsDelta = 2;
const int32 kFlagsToggle = 8;

// An angle is moved from where it is, inside the limits of the node
ComponentResult setAngle(WiredContext &context, QuickTimeVr::Player &player, QuickTimeVr::ViewKind kind, const WiredActionList &actions, WiredAtom action) {
	float current;
	switch (kind) {
	case QuickTimeVr::kViewPan:
		current = player.pan();
		break;
	case QuickTimeVr::kViewTilt:
		current = player.tilt();
		break;
	default:
		current = player.fieldOfView();
		break;
	}

	float minimum = 0.0f;
	float maximum = 0.0f;
	ComponentResult result = player.getLimits(kind, minimum, maximum);
	if (result != QuickTime::kNoErr)
		return result;

	WiredNumberRules rules;
	rules.flagsMask = kFlagsAngle;
	rules.hasCurrent = rules.hasMinimum = rules.hasMaximum = true;
	rules.current = current;
	rules.minimum = minimum;
	rules.maximum = maximum;
	rules.isSigned = false;

	float value = 0.0f;
	WiredParameters parameters(context, actions, action);
	result = parameters.readFloat(1, value, &rules);
	if (result != QuickTime::kNoErr)
		return result;

	// The first release shows the view that an angle gave in the task after the next idle of the controller
	context.movie().holdViewFrame(wiredVersion(context) < QuickTime::kVersion4_12);

	switch (kind) {
	case QuickTimeVr::kViewPan:
		result = player.setPan(value);
		break;
	case QuickTimeVr::kViewTilt:
		result = player.setTilt(value);
		break;
	default:
		result = player.setFieldOfView(value);
		break;
	}

	context.movie().holdViewFrame(false);
	return result;
}

ComponentResult goToNode(WiredContext &context, QuickTimeVr::Player &player, const WiredActionList &actions, WiredAtom action) {
	int32 nodeId = 0;
	WiredParameters parameters(context, actions, action);
	ComponentResult result = parameters.readLong(1, nodeId);
	if (result != QuickTime::kNoErr)
		return result;

	return player.goToNode((uint32)nodeId, 0, nullptr);
}

// 5.02: a hot spot by its id is switched on or off
ComponentResult enableHotSpot(WiredContext &context, QuickTimeVr::Player &player, const WiredActionList &actions, WiredAtom action) {
	int32 hotSpotId = 0;
	byte enable = 0;
	WiredParameters parameters(context, actions, action);
	ComponentResult result = parameters.readLong(1, hotSpotId);
	if (result != QuickTime::kNoErr)
		return result;

	result = parameters.readByte(2, enable);
	if (result != QuickTime::kNoErr)
		return result;

	return player.enableHotSpot(0, (uint32)hotSpotId, enable != 0);
}

// 5.02: whether the hot spots are shown, which the parameter can toggle
ComponentResult showHotSpots(WiredContext &context, QuickTimeVr::Player &player, const WiredActionList &actions, WiredAtom action) {
	float shown = 0.0f;
	float ignored = 0.0f;
	uint32 flagsOut = 0;
	ComponentResult result = player.getViewParameter(kViewParameterHotSpots, 0, shown, ignored, flagsOut);
	if (result != QuickTime::kNoErr)
		return result;

	WiredNumberRules rules;
	rules.flagsMask = kFlagsToggle;
	rules.hasCurrent = true;
	rules.current = shown != 0.0f ? 1.0 : 0.0;
	rules.isSigned = false;

	byte flag = 0;
	WiredParameters parameters(context, actions, action);
	result = parameters.readByte(1, flag, &rules);
	if (result != QuickTime::kNoErr)
		return result;

	return player.setViewParameter(kViewParameterHotSpots, (float)flag, 0.0f, 0);
}

// 5.02: the centre of the view of an object that is zoomed, two numbers that may be deltas
ComponentResult translateObject(WiredContext &context, QuickTimeVr::Player &player, const WiredActionList &actions, WiredAtom action) {
	float currentX = 0.0f;
	float currentY = 0.0f;
	uint32 flagsOut = 0;
	ComponentResult result = player.getViewParameter(kViewParameterCenter, 0, currentX, currentY, flagsOut);
	if (result != QuickTime::kNoErr)
		return result;

	WiredParameters parameters(context, actions, action);
	WiredNumberRules rules;
	rules.flagsMask = kFlagsDelta;
	rules.hasCurrent = true;
	rules.isSigned = false;

	float centerX = 0.0f;
	float centerY = 0.0f;
	rules.current = currentX;
	result = parameters.readFloat(1, centerX, &rules);
	if (result != QuickTime::kNoErr)
		return result;

	rules.current = currentY;
	result = parameters.readFloat(2, centerY, &rules);
	if (result != QuickTime::kNoErr)
		return result;

	return player.setViewParameter(kViewParameterCenter, centerX, centerY, 0);
}

// The provider of the actions 4096 to 4103
class VrActions : public WiredActionHandler {
public:
	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override {
		QuickTimeVr::Player *player = nullptr;
		ComponentResult result = wiredVrPlayer(context, actions, action, player);
		if (result != QuickTime::kNoErr)
			return result;

		return wiredRunVrAction(context, *player, command, actions, action);
	}
};

} // End of anonymous namespace

ComponentResult wiredVrPlayer(WiredContext &context, const WiredActionList &actions, WiredAtom atom, QuickTimeVr::Player *&player) {
	player = nullptr;

	if (!context.resolveTrack(actions, atom))
		return kTrackNotInMovie;

	player = context.movie().vr();
	return player ? QuickTime::kNoErr : kWiredNoVrInstance;
}

ComponentResult wiredRunVrAction(WiredContext &context, QuickTimeVr::Player &player, int32 command, const WiredActionList &actions, WiredAtom action) {
	const bool hasNewActions = wiredVersion(context) >= QuickTime::kVersion5_02;

	switch (command) {
	case kActionSetPanAngle:
		return setAngle(context, player, QuickTimeVr::kViewPan, actions, action);
	case kActionSetTiltAngle:
		return setAngle(context, player, QuickTimeVr::kViewTilt, actions, action);
	case kActionSetFieldOfView:
		return setAngle(context, player, QuickTimeVr::kViewFieldOfView, actions, action);
	case kActionShowDefaultView: {
		const ComponentResult shown = player.showDefaultView();

		// The first release tells the controller to update at once: the movie is tasked, and an object shows its new view
		if (wiredVersion(context) < QuickTime::kVersion4_12 && player.nodeType(player.nodeId()) == QuickTimeVr::kNodeObject)
			context.movie().taskMovie(0);

		return shown;
	}
	case kActionGoToNodeId:
		return goToNode(context, player, actions, action);
	case kActionEnableHotSpot:
		return hasNewActions ? enableHotSpot(context, player, actions, action) : kParamErr;
	case kActionShowHotSpots:
		return hasNewActions ? showHotSpots(context, player, actions, action) : kParamErr;
	case kActionTranslateObject:
		return hasNewActions ? translateObject(context, player, actions, action) : kParamErr;
	default:
		break;
	}

	return kParamErr;
}

bool wiredRunNodeScript(WiredEngine &engine, ModernTrack *worldTrack, const QuickTime::AtomContainer &info, QuickTime::OSType type, uint32 hotSpotId) {
	if (info.isEmpty())
		return false;

	QuickTime::AtomContainer::Atom eventAtom = 0;
	if (hotSpotId != 0) {
		const QuickTime::AtomContainer::Atom list = info.findChildById(0, MKTAG('h', 's', 'p', 'a'), 1);
		const QuickTime::AtomContainer::Atom hotSpot = list ? info.findChildById(list, MKTAG('h', 'o', 't', 's'), (int32)hotSpotId) : 0;
		eventAtom = hotSpot ? info.findChildById(hotSpot, MKTAG('e', 'v', 'n', 't'), (int32)type) : 0;
	} else {
		eventAtom = info.findChildById(0, type, 1);
	}

	if (!eventAtom)
		return false;

	// The actions may take the view to another node, which replaces the information that they came from, so
	// they run from a copy of their atom
	QuickTime::AtomContainer script;
	if (info.copyAtom(eventAtom, script) != QuickTime::kNoErr)
		return false;

	WiredActionList actions;
	actions.container = &script;
	actions.parent = hotSpotId != 0 ? script.findChildById(0, MKTAG('e', 'v', 'n', 't'), (int32)type) : script.findChildById(0, type, 1);

	WiredTarget target;
	target.track = worldTrack;
	target.objectId = (int32)hotSpotId;
	engine.runActions(actions, target, nullptr);
	return true;
}

void createWiredVrActions(WiredEngine &engine) {
	VrActions *actions = new VrActions();
	engine.adoptActionHandler(actions);
	engine.registerActions(kActionSetPanAngle, kActionTranslateObject, actions);
}

} // End of namespace QuickTimeModern
