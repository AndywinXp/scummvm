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

#include "gk3/anim/anim_sequence.h"
#include "gk3/interface/animated_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AnimatedControl::AnimatedControl(int dynamicCtor) : Control(dynamicCtor), _sequence(nullptr), _useBlitFx(false), _currentFrame(0), _nextUpdate(0) {
}

AnimatedControl::~AnimatedControl() {
	delete _sequence;
}

AnimatedControl *AnimatedControl::createInstance() {
	return new AnimatedControl(0);
}

void AnimatedControl::serializeFieldsCallback(AnimatedControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimatedControl::serializeFields(Persist *persist, int version) {
	const BlitFx defaultBlitFx;
	const bool defaultFalse = false;
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;

	persist->persistInstanceReference("mSequence", (void **)&_sequence, ClassInfo::findByName("AnimSequence"));
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistBool(persist, "mUseBlitFx", &_useBlitFx, &defaultFalse);
	Persist::persistValue(persist, "mCurrentFrame", &_currentFrame, &defaultZero);
	Persist::persistValue(persist, "mNextUpdate", &_nextUpdate, &defaultZeroUnsigned);
}

void AnimatedControl::setSequenceAt(const Point *position, AnimSequence *sequence) {
	_currentFrame = 0;
	_nextUpdate = 0;

	AnimSequence *copy = sequence->clone();
	if (_sequence != copy)
		delete _sequence;

	_sequence = copy;

	Rect rect(position->x, position->y, position->x + 1, position->y + 1);

	setRect(&rect);
	applyFrameSize();
}

bool AnimatedControl::isPixelOpaque(const Point *point) {
	if (!_visible)
		return false;

	if (!_sequence) {
		warning("AnimatedControl::isPixelOpaque(): there is no sequence");
		return false;
	}

	Point local(point->x - _rect.left, point->y - _rect.top);
	return _sequence->hitTest(&local, _currentFrame);
}

void AnimatedControl::draw(int surface, const RectList *clip) {
	if (_visible && _sequence) {
		if (intersectsClip(clip)) {
			Point origin(_rect.left, _rect.top);
			const BlitFx *fx = nullptr;

			if (_useBlitFx)
				fx = &_blitFx;

			_sequence->draw(surface, &origin, clip, _currentFrame, fx);
		}
	}
}

void AnimatedControl::update(uint32 now) {
	if (_visible && _sequence && _nextUpdate <= now) {
		if (_sequence->getFrameRate() == 0) {
			warning("AnimatedControl::update(): the frame rate is zero");
			return;
		}

		uint32 next = _nextUpdate + 1000 / _sequence->getFrameRate();
		if (next < now)
			next = now;

		_nextUpdate = next;

		if (_sequence->getFrameCount() > 1) {
			_currentFrame++;
			if (_currentFrame >= _sequence->getFrameCount())
				_currentFrame = 0;

			applyFrameSize();
		}
	}
}

void AnimatedControl::applyFrameSize() {
	Point size;

	_sequence->getCelSize(&size, _currentFrame);
	setSize(&size);
	invalidate();
}

} // End of namespace Gk3
