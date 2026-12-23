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

#include "gk3/game/laser_data.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

LaserData::LaserData() : beam(0), model(0), beamStart(Vec3::huge), headPos(Vec3::zero), turn(0) {
	for (int i = 0; i < 5; i++)
		heading[i] = 0.0f;
}

bool LaserData::persist(Persist *persist, const char *name) {
	const int defaultModelRef = 0;
	const int defaultZeroInt = 0;
	bool result = true;

	persist->beginObject(name);

	if (!persist->persistModelHandle("beam", &beam, &defaultModelRef))
		result = false;

	if (!persist->persistModelHandle("model", &model, &defaultModelRef))
		result = false;

	if (!Persist::persistVec3(persist, "beamStart", &beamStart, &Vec3::zero))
		result = false;

	if (!Persist::persistVec3(persist, "headPos", &headPos, &Vec3::zero))
		result = false;

	if (!persist->persistFloatRange("heading", heading, heading + 5, 0))
		result = false;

	if (!Persist::persistValue(persist, "turn", &turn, &defaultZeroInt))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
