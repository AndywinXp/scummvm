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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/anim_hi.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

AnimHi::AnimHi() {
	reset();
}

void AnimHi::reset() {
	headingAdjust = 0.0f;
	headingModelAdjust = 0.0f;
	model = nullptr;
	referencePointGroupIndex = 0;
	referencePointVertexIndex = 0;
	headingModelUsed = false;
	headingModel = nullptr;
	headingModelReferencePoint = 0;
	headingModelReferencePoint2 = 1;
	curWalkAnimModelList.clear();
	startWalkFrame0Pos = Vec3::zero;
	startWalkFrame0Dir = 0.0f;
}

bool AnimHi::persist(Persist *persist, const char *name) {
	void *const defaultModelRefNone = nullptr;
	const float defaultZeroFloat = 0.0f;
	const int32 defaultZeroInt = 0;
	const bool defaultBoolFalse = false;

	persist->beginObject(name);

	bool result = persist->persistModelRefText("mModel", (void **)&model, &defaultModelRefNone);

	if (!Persist::persistValue(persist, "mReferencePointGroupIndex", &referencePointGroupIndex))
		result = false;

	if (!Persist::persistValue(persist, "mReferencePointVertexIndex", &referencePointVertexIndex))
		result = false;

	if (!Persist::persistValue(persist, "mHeadingAdjust", &headingAdjust, &defaultZeroFloat))
		result = false;

	if (!Persist::persistBool(persist, "mHeadingModelUsed", &headingModelUsed, &defaultBoolFalse))
		result = false;

	if (!persist->persistModelRefText("mHeadingModel", (void **)&headingModel, &defaultModelRefNone))
		result = false;

	if (!Persist::persistValue(persist, "mHeadingModelReferencePoint", &headingModelReferencePoint, &defaultZeroInt))
		result = false;

	if (!Persist::persistValue(persist, "mHeadingModelReferencePoint2", &headingModelReferencePoint2, &defaultZeroInt))
		result = false;

	if (!Persist::persistValue(persist, "mHeadingModelAdjust", &headingModelAdjust, &defaultZeroFloat))
		result = false;

	{
		PersistScope scope(persist, "mCurWalkAnimModelList", 3);
		int32 count = (int32)curWalkAnimModelList.size();
		Common::String countKey = scope.getName() + "-count";
		bool listResult = Persist::persistInt(persist, countKey.c_str(), &count, &count);

		if (count < 0) {
			warning("AnimHi::persist(): negative count %d", count);
			count = 0;
		}

		curWalkAnimModelList.resize(count, nullptr);

		if (count && !persist->persistModelRefRange((void **)&curWalkAnimModelList[0], (void **)&curWalkAnimModelList[0] + count, &scope))
			listResult = false;

		if (!listResult)
			result = false;
	}

	if (!Persist::persistVec3(persist, "mStartWalkFrame0Pos", &startWalkFrame0Pos, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "mStartWalkFrame0Dir", &startWalkFrame0Dir, &defaultZeroFloat))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
