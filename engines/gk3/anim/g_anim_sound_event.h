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

#ifndef GK3_ANIM_G_ANIM_SOUND_EVENT_H
#define GK3_ANIM_G_ANIM_SOUND_EVENT_H

#include "common/scummsys.h"

#include "gk3/anim/g_anim_events_x.h"
#include "gk3/base/vec3.h"

namespace Gk3 {

class GAnimSoundEvent : public GAnimEventsX {
public:
	GAnimSoundEvent(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void pause() override;
	void resume() override;

	virtual void stopSound(bool immediate);

	const char *getSoundName() const { return _soundName; }
	int getSoundHandle() const { return _soundHandle; }

private:
	char _soundName[31];
	uint8 _soundNameLength;
	int _channelType;
	int _soundHandle;
	int _volume;
	bool _positional;
	Vec3 _position;
	int _model;
	float _minDistance;
	float _maxDistance;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_SOUND_EVENT_H
