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

#include "video/quicktime/modern/controller.h"

#include "common/textconsole.h"

#include "video/quicktime/modern/movie.h"

namespace QuickTimeModern {

using namespace QuickTime;

void LoopPolicy::setMode(ModernMovie &movie, LoopMode mode) {
	_mode = mode;

	// The handlers prepare across the wrap when they hear of the loop; the time base is not told
	uint32 hints = 0;
	if (mode == kLoopNormal)
		hints = kHintLoop;
	else if (mode == kLoopPalindrome)
		hints = kHintLoop | kHintPalindrome;

	movie.setPlayHints(hints, kHintLoop | kHintPalindrome);

	if (mode == kLoopNone) {
		if (_callBack) {
			movie.timeBase().disposeCallBack(_callBack);
			_callBack = nullptr;
		}

		return;
	}

	if (_callBack)
		_callBack->cancel();
	else
		_callBack = movie.timeBase().newCallBack(kCallBackAtExtremes);

	if (_callBack)
		_callBack->callMeWhen(extremesCallBack, &movie, kTriggerAtStart | kTriggerAtStop, 0, 0);
}

bool LoopPolicy::handleEnd(ModernMovie &movie) {
	if (_mode == kLoopNone || movie.rate() == 0 || !movie.isDone())
		return false;

	return wrap(movie);
}

void LoopPolicy::release(ModernMovie &movie) {
	if (_callBack) {
		movie.timeBase().disposeCallBack(_callBack);
		_callBack = nullptr;
	}
}

void LoopPolicy::extremesCallBack(CallBack *callback, void *refCon) {
	ModernMovie *movie = static_cast<ModernMovie *>(refCon);
	LoopPolicy &policy = movie->loopPolicy();

	policy.wrap(*movie);

	// The callback is disarmed when it fires: it is armed again for the next end
	if (policy._mode != kLoopNone && !callback->isArmed())
		callback->callMeWhen(extremesCallBack, refCon, kTriggerAtStart | kTriggerAtStop, 0, 0);
}

bool LoopPolicy::wrap(ModernMovie &movie) {
	const Fixed rate = movie.rate();
	if (_mode == kLoopNone || rate == 0)
		return false;

	if (_mode == kLoopPalindrome) {
		movie.setRate(-rate);
		return true;
	}

	TimeValue start, end;
	movie.activeSegment(start, end);
	movie.setCurrentTime(rate < 0 ? end : (start < 0 ? 0 : start));
	return true;
}

StandardController::StandardController() : ControllerComponent(0) {
}

ComponentResult StandardController::controllerCall(ComponentInstance *instance, int16 selector, void *params) {
	return kBadComponentSelector;
}

} // End of namespace QuickTimeModern
