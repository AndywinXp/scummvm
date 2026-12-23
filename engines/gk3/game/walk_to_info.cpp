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

#include "gk3/game/walk_to_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kWalkToInfoDefaultPosAccuracy = 4.0f;
static const float kWalkToInfoUnsetHeading = 2147483648.0f;

WalkToInfo::WalkToInfo() {
	destPos = Vec3::zero;
	destPosAccuracy = kWalkToInfoDefaultPosAccuracy;
	destHeading = kWalkToInfoUnsetHeading;
	destHeadingAccuracy = kWalkToInfoUnsetHeading;
	startIdle = 1;
	skipToView = 1;
	autoScriptWalk = 1;
	userWalk = 0;
	destPosMustBeExact = 0;
	usePathEndAsDestHeading = 0;
	stopType = 0;
	keepHandsOff = 0;
	modelName[0] = 0;
	modelPos = Vec3::zero;
	modelHeading = 0.0f;
	region = Vec4::zero;
}

bool WalkToInfo::persist(Persist *persist, const char *name) {
	const float defaultZeroFloat = 0.0f;
	const uint32 defaultZeroUnsigned = 0;

	persist->beginObject(name);

	bool result = Persist::persistVec3(persist, "mDestPos", &destPos);

	if (!Persist::persistValue(persist, "mDestPosAccuracy", &destPosAccuracy))
		result = false;

	if (!Persist::persistValue(persist, "mDestHeading", &destHeading))
		result = false;

	if (!Persist::persistValue(persist, "mDestHeadingAccuracy", &destHeadingAccuracy))
		result = false;

	if (!Persist::persistValue(persist, "mbStartIdle", &startIdle))
		result = false;

	if (!Persist::persistValue(persist, "mbSkipToView", &skipToView))
		result = false;

	if (!Persist::persistValue(persist, "mbAutoScrWalk", &autoScriptWalk))
		result = false;

	if (!Persist::persistValue(persist, "mbUserWalk", &userWalk))
		result = false;

	if (!Persist::persistValue(persist, "mDestPosMustBeExact", &destPosMustBeExact, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mUsePathEndAsDestHeading", &usePathEndAsDestHeading, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mStopType", &stopType, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mKeepHandsOff", &keepHandsOff, &defaultZeroUnsigned))
		result = false;

	if (!persist->persistCharBuffer("mModelName", modelName, 32, false))
		result = false;

	if (!Persist::persistVec3(persist, "mModelPos", &modelPos, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "mModelHeading", &modelHeading, &defaultZeroFloat))
		result = false;

	if (!Persist::persistVec4(persist, "mRegion", &region, &Vec4::zero))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
