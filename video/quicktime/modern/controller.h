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

#ifndef VIDEO_QUICKTIME_MODERN_CONTROLLER_H
#define VIDEO_QUICKTIME_MODERN_CONTROLLER_H

#include "video/quicktime/component/typed_components.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

class ModernMovie;

/**
 * The actions of MCDoAction that the standard movie controller of the modern
 * releases takes (Movies.h of the SDK). Only the ones that a host of the
 * movie API can reach are listed; the rest of the 68 actions come with the
 * visible controller.
 */
enum ControllerAction {
	kActionIdle = 1,
	kActionDraw = 2,
	kActionActivate = 3,
	kActionDeactivate = 4,
	kActionMouseDown = 5,
	kActionKey = 6,
	kActionPlay = 8,
	kActionGoToTime = 12,
	kActionSetVolume = 14,
	kActionGetVolume = 15,
	kActionStep = 18,
	kActionSetLooping = 21,
	kActionGetLooping = 22,
	kActionSetLoopIsPalindrome = 23,
	kActionGetLoopIsPalindrome = 24,
	kActionSetGrowBoxBounds = 25,
	kActionControllerSizeChanged = 26,
	kActionSetSelectionBegin = 29,
	kActionSetSelectionDuration = 30,
	kActionSetKeysEnabled = 32,
	kActionSetPlayEveryFrame = 40,
	kActionGetPlayRate = 42
};

/**
 * What the standard controller does to a movie that loops: the looping of a
 * movie is not a call of the toolbox but logic of the controller, which the
 * movie runs by itself until the visible controller takes over.
 *
 * Setting a mode sets the play hints of the movie (loop, 2, and palindrome,
 * 0x200, under the mask 0x202) so that the handlers prepare across the wrap,
 * and keeps a callback of the type callBackAtExtremes on the time base; when
 * the callback fires the policy acts: a loop goes to the start of the active
 * range (the end when the rate is negative) and goes on at the same rate, a
 * palindrome negates the rate. The time base flags are not used. The movie
 * calls handleEnd() after every task as well, for the case where the time ran
 * out between two callbacks.
 */
class LoopPolicy {
public:
	LoopPolicy() : _mode(QuickTime::kLoopNone), _callBack(nullptr) {}

	QuickTime::LoopMode mode() const { return _mode; }

	void setMode(ModernMovie &movie, QuickTime::LoopMode mode);

	/**
	 * Act when the movie ran out of its active range in the direction it plays.
	 *
	 * @return true when the movie was wrapped or turned around
	 */
	bool handleEnd(ModernMovie &movie);

	/**
	 * The movie goes: drop the callback of the time base. Called before the time
	 * base is given back.
	 */
	void release(ModernMovie &movie);

private:
	static void extremesCallBack(CallBack *callback, void *refCon);

	/** Wrap or turn around a movie that plays; the callback is armed again. */
	bool wrap(ModernMovie &movie);

	QuickTime::LoopMode _mode;
	CallBack *_callBack;
};

/**
 * The standard movie controller of the modern releases, {'play', 'std\0',
 * 'appl'}: the logic of the actions, the mouse and the keys, and the bar drawn
 * with the look of the original from the resource pack.
 *
 * It is a component of the movie controller type that wraps a movie; the VR
 * controllers target it and delegate what they do not handle. For now it is
 * only declared, so that the registry and the interface are in place: every
 * call answers a bad selector until the controller is written.
 */
class StandardController : public QuickTime::ControllerComponent {
public:
	StandardController();

protected:
	QuickTime::ComponentResult controllerCall(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;
};

} // End of namespace QuickTimeModern

#endif
