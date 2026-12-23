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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim_sequence.h"
#include "gk3/interface/cycler_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CyclerControl::CyclerControl() : Control(), _sequence(nullptr), _notify(), _currentFrame(0), _nextUpdate(0), _cycle(0), _cycling(false), _looping(false), _forwardCycle(true) {
	_notify.setTarget(0);
	_notify.setCode(0);
}

CyclerControl::CyclerControl(int dynamicCtor) : Control(dynamicCtor), _sequence(nullptr), _notify(), _currentFrame(0), _nextUpdate(0), _cycle(0), _cycling(false), _looping(false), _forwardCycle(false) {
	_notify.setTarget(0);
	_notify.setCode(0);
}

CyclerControl::~CyclerControl() {
	delete _sequence;
}

CyclerControl *CyclerControl::createInstance() {
	return new CyclerControl(0);
}

void CyclerControl::serializeFieldsCallback(CyclerControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CyclerControl::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;
	const int defaultCycleMode = 0;
	const bool defaultFalse = false;

	persist->persistInstanceReference("mSequence", (void **)&_sequence, ClassInfo::findByName("AnimSequence"));
	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistValue(persist, "mCurrentFrame", &_currentFrame, &defaultZero);
	Persist::persistValue(persist, "mNextUpdate", &_nextUpdate, &defaultZeroUnsigned);
	persist->persistCycleModeText("mCycle", &_cycle, &defaultCycleMode);
	Persist::persistBool(persist, "mbCycling", &_cycling, &defaultFalse);
	Persist::persistBool(persist, "mbLooping", &_looping, &defaultFalse);
	Persist::persistBool(persist, "mForwardCycle", &_forwardCycle, &defaultFalse);
}

void CyclerControl::setPosition(const Point *position) {
	setOrigin(position);
	updateSize();
}

void CyclerControl::setup(const Point *position, AnimSequence *sequence, int mode) {
	setOrigin(position);
	setSequence(sequence);
	setCycleMode(mode);
	updateSize();
}

bool CyclerControl::isPixelOpaque(const Point *point) {
	if (!_visible)
		return false;

	if (!_sequence) {
		warning("CyclerControl::isPixelOpaque(): there is no sequence");
		return false;
	}

	Point local(point->x - _rect.left, point->y - _rect.top);
	return _sequence->hitTest(&local, _currentFrame);
}

void CyclerControl::acquireResources() {
	if (_sequence)
		_sequence->forceLoad();
}

void CyclerControl::start(const Notify *notify) {
	if (_sequence) {
		int32 count = _sequence->getFrameCount();
		if (count > 1) {
			if (notify) {
				_notify.setTarget(notify->getTarget());
				_notify.setCode(notify->getCode());
			} else {
				_notify.setTarget(0);
				_notify.setCode(0);
			}

			_cycling = true;
			_looping = false;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("CyclerControl::start(): Trying to play %d frame cycler.", count);
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("CyclerControl::start(): No sequence specified to Start().");
	}
}

void CyclerControl::loop() {
	if (_sequence) {
		_notify.setTarget(0);
		_notify.setCode(0);

		int32 count = _sequence->getFrameCount();
		if (count > 1) {
			_cycling = true;
			_looping = true;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("CyclerControl::loop(): Trying to loop a %d frame cycler.", count);
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("CyclerControl::loop(): No sequence specified to Loop().");
	}
}

void CyclerControl::setOrigin(const Point *position) {
	Rect rect(position->x, position->y, position->x + 1, position->y + 1);

	setRect(&rect);
}

void CyclerControl::setSequence(AnimSequence *sequence) {
	_currentFrame = 0;
	_nextUpdate = 0;

	if (!sequence) {
		warning("CyclerControl::setSequence(): the sequence is null");
		return;
	}

	AnimSequence *copy = sequence->clone();

	delete _sequence;
	_sequence = copy;
}

void CyclerControl::setCycleMode(int mode) {
	_cycle = mode;
	_forwardCycle = mode != 1;

	if (mode == 1 && _sequence)
		_currentFrame = _sequence->getFrameCount() - 1;
	else
		_currentFrame = 0;
}

void CyclerControl::draw(int surface, const RectList *clip) {
	if (_visible && _sequence) {
		if (intersectsClip(clip)) {
			Point position(_rect.left, _rect.top);

			_sequence->draw(surface, &position, clip, _currentFrame, nullptr);
		}
	}
}

void CyclerControl::update(uint32 now) {
	if (!_sequence)
		return;

	int32 frames = _sequence->getFrameCount();
	if (frames > 1 && _cycling && _visible && _nextUpdate <= now) {
		int32 steps = 0;

		if (!_currentFrame)
			_nextUpdate = now;

		if (_nextUpdate <= now) {
			int32 frameRate = _sequence->getFrameRate();
			if (frameRate == 0) {
				warning("CyclerControl::update(): the frame rate is zero");
				return;
			}

			do {
				steps++;
				_nextUpdate += 1000 / frameRate;
			} while (_nextUpdate <= now);
		}

		for (int32 step = 0; step < steps; step++) {
			if (_forwardCycle) {
				if (++_currentFrame > frames - 1) {
					if (_cycle == 2) {
						_forwardCycle = false;
						_currentFrame = frames - 2;
					} else if (!_looping) {
						_currentFrame = frames - 1;
						_cycling = false;
						g_engine->postNotify(&_notify);
						break;
					} else {
						_currentFrame = 0;
					}
				}
			} else if (--_currentFrame < 0) {
				if (_cycle == 2) {
					_currentFrame = 1;
					_forwardCycle = true;
				} else {
					_currentFrame = frames - 1;
				}

				if (!_looping) {
					_cycling = false;
					g_engine->postNotify(&_notify);
					break;
				}
			}
		}

		updateSize();
	}
}

void CyclerControl::updateSize() {
	if (_sequence) {
		Point size;

		_sequence->getCelSize(&size, _currentFrame);
		setSize(&size);

		if (_visible)
			invalidate();
	}
}

} // End of namespace Gk3
