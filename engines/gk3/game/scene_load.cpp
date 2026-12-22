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

#include "gk3/game/scene_load.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

SceneLoad::SceneLoad() {
	location = 0;
	firstFrame = 0;
	lastFrame = 0;
}

SceneLoad::SceneLoad(int dynamicCtor) {
	location = 0;
	firstFrame = 0;
	lastFrame = 0;
}

SceneLoad::~SceneLoad() {
}

SceneLoad *SceneLoad::createInstance() {
	return new SceneLoad(0);
}

void SceneLoad::serializeFieldsCallback(SceneLoad *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SceneLoad::serializeFields(Persist *persist, int version) {
	const int defaultLocation = 0;
	const uint32 defaultZero = 0;

	persist->persistLocationName("location", &location, &defaultLocation);
	Persist::persistValue(persist, "firstFrame", &firstFrame, &defaultZero);
	Persist::persistValue(persist, "lastFrame", &lastFrame, &defaultZero);
}

} // End of namespace Gk3
