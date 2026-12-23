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

#include "gk3/gk3.h"
#include "gk3/game/anim_gk3.h"

namespace Gk3 {

AnimGk3::AnimGk3(const char *name) : AnimBase(name, 0, -16385, g_engine->getAnimDefaultExtension()) {
}

AnimGk3::AnimGk3(void *unused, const char *name) : AnimBase(unused, name, 0, -16385, g_engine->getAnimDefaultExtension()) {
}

AnimGk3::AnimGk3(const char *name, int factoryId, int allowedEventMask, const char *extension) : AnimBase(name, factoryId, allowedEventMask, extension) {
}

AnimGk3::AnimGk3(void *unused, const char *name, int factoryId, int allowedEventMask, const char *extension) : AnimBase(unused, name, factoryId, allowedEventMask, extension) {
}

AnimGk3::~AnimGk3() {
}

const char *AnimGk3::getTypeName() {
	return "gk3 animation";
}

void AnimGk3::addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) {
	AnimBase::addSound(frame, 1, name, volume, positional, position, model, minDistance, maxDistance);
}

} // End of namespace Gk3
