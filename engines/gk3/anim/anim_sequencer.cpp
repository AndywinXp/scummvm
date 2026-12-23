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
#include "gk3/anim/anim_sequencer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AnimSequencer::AnimSequencer() : BroadcastTarget(), _sequence(nullptr), _currentFrame(0), _nextUpdate(0) {
}

AnimSequencer::AnimSequencer(int dynamicCtor) : BroadcastTarget(dynamicCtor), _sequence(nullptr), _currentFrame(0), _nextUpdate(0) {
}

AnimSequencer::~AnimSequencer() {
	delete _sequence;
}

void AnimSequencer::serializeFieldsCallback(AnimSequencer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimSequencer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;

	persist->persistInstanceReference("mSequence", (void **)&_sequence, ClassInfo::findByName("AnimSequence"));
	Persist::persistValue(persist, "mCurrentFrame", &_currentFrame, &defaultZero);
	Persist::persistValue(persist, "mNextUpdate", &_nextUpdate, &defaultZeroUnsigned);
}

void AnimSequencer::update(uint32 now) {
	if (_sequence && _nextUpdate <= now) {
		if (_sequence->getFrameRate() == 0) {
			warning("AnimSequencer::update(): the frame rate is zero");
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
		}
	}
}

void AnimSequencer::setSequence(AnimSequence *sequence) {
	if (_sequence != sequence)
		delete _sequence;

	_sequence = sequence;
	_currentFrame = 0;
	_nextUpdate = 0;
}

} // End of namespace Gk3
