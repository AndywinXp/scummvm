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

#ifndef GK3_ANIM_ANIM_SEQUENCER_H
#define GK3_ANIM_ANIM_SEQUENCER_H

#include "common/scummsys.h"

#include "gk3/base/broadcast_target.h"

namespace Gk3 {

class AnimSequence;
class ClassInfo;
class Persist;

class AnimSequencer : public BroadcastTarget {
public:
	AnimSequencer();
	explicit AnimSequencer(int dynamicCtor);
	~AnimSequencer() override;

	void update(uint32 now) override;

	void setSequence(AnimSequence *sequence);
	AnimSequence *getSequence() const { return _sequence; }
	int32 getCurrentFrame() const { return _currentFrame; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimSequencer *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

private:
	AnimSequence *_sequence;
	int32 _currentFrame;
	uint32 _nextUpdate;
};

} // End of namespace Gk3

#endif // GK3_ANIM_ANIM_SEQUENCER_H
