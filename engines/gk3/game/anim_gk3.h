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

#ifndef GK3_GAME_ANIM_GK3_H
#define GK3_GAME_ANIM_GK3_H

#include "common/scummsys.h"

#include "gk3/game/anim_base.h"

namespace Gk3 {

class AnimGk3 : public AnimBase {
public:
	explicit AnimGk3(const char *name);
	AnimGk3(void *unused, const char *name);
	~AnimGk3() override;

	const char *getTypeName() override;
	void addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) override;

protected:
	AnimGk3(const char *name, int factoryId, int allowedEventMask, const char *extension);
	AnimGk3(void *unused, const char *name, int factoryId, int allowedEventMask, const char *extension);
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_GK3_H
