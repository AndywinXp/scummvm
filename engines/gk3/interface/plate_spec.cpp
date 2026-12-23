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

#include "gk3/interface/plate_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

PlateSpec::PlateSpec() : SpecBase(), hidden(false), pos(Point::kInvalidCoordinate, Point::kInvalidCoordinate), cycleType(0), frameCount(1), frameRate(15), startAnim(false) {
}

PlateSpec::PlateSpec(const PlateSpec &other) : SpecBase(other), hidden(other.hidden), pos(other.pos), cycleType(other.cycleType), frameCount(other.frameCount), frameRate(other.frameRate), startAnim(other.startAnim) {
}

PlateSpec &PlateSpec::operator=(const PlateSpec &other) {
	name = other.name;
	alpha = other.alpha;
	noun = other.noun;
	verb = other.verb;
	type = other.type;
	hidden = other.hidden;
	pos = other.pos;
	cycleType = other.cycleType;
	frameCount = other.frameCount;
	frameRate = other.frameRate;
	startAnim = other.startAnim;
	return *this;
}

bool PlateSpec::operator==(const PlateSpec &other) const {
	return nameEquals(&other);
}

Common::String PlateSpec::toString() const {
	return SpecBase::toString("CyclerSpec");
}

bool PlateSpec::persist(Persist *persist, const char *label) {
	persist->beginObject(label);

	bool result = SpecBase::persistFields(persist);

	if (!persistFields(persist))
		result = false;

	persist->endObject();
	return result;
}

bool PlateSpec::persistFields(Persist *persist) {
	const bool defaultFalse = false;
	const int defaultCycleMode = 0;
	const int32 defaultZero = 0;

	bool result = Persist::persistBool(persist, "hidden", &hidden, &defaultFalse);

	if (!Persist::persistPointWithDefault(persist, "pos", &pos.x))
		result = false;

	if (!persist->persistCycleModeText("cycleType", &cycleType, &defaultCycleMode))
		result = false;

	if (!Persist::persistValue(persist, "frameCount", &frameCount, &defaultZero))
		result = false;

	if (!Persist::persistValue(persist, "frameRate", &frameRate, &defaultZero))
		result = false;

	if (!Persist::persistBool(persist, "startAnim", &startAnim, &defaultFalse))
		return false;

	return result;
}

} // End of namespace Gk3
