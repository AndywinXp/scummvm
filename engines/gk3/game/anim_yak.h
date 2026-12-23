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

#ifndef GK3_GAME_ANIM_YAK_H
#define GK3_GAME_ANIM_YAK_H

#include "common/scummsys.h"

#include "gk3/game/anim_base.h"

namespace Gk3 {

class AnimYak : public AnimBase {
public:
	static const int kAllowedEventMask = 0x182BF;

	explicit AnimYak(const char *name);
	AnimYak(void *unused, const char *name);
	~AnimYak() override;

	const char *getTypeName() override;
	void addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) override;

private:
	static bool hasAnimator();
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_YAK_H
