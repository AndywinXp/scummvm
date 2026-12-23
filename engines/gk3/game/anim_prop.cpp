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

#include "gk3/game/anim_prop.h"

namespace Gk3 {

AnimProp::AnimProp(const ModelSpec *spec, int scene, bool isActor) : ModelObject(spec, scene, isActor) {
}

AnimProp::AnimProp(int dynamicCtor) : ModelObject(dynamicCtor) {
}

AnimProp::~AnimProp() {
}

void AnimProp::play() {
}

void AnimProp::onSlot3() {
}

int AnimProp::update(int time) {
	return 0;
}

int AnimProp::returnThree() {
	return 3;
}

float *AnimProp::returnZeroVector3(float *out) {
	out[0] = 0.0f;
	out[1] = 0.0f;
	out[2] = 0.0f;
	return out;
}

} // End of namespace Gk3
