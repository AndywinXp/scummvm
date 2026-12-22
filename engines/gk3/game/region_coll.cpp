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

#include "gk3/game/region_coll.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

RegionColl::RegionColl() {
}

RegionColl::RegionColl(int dynamicCtor) {
}

RegionColl::~RegionColl() {
}

RegionColl *RegionColl::createInstance() {
	return new RegionColl(0);
}

void RegionColl::serializeFieldsCallback(RegionColl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void RegionColl::serializeFields(Persist *persist, int version) {
	persist->persistMapStringVec4("mRegions", &_regions, 1);
}

void RegionColl::setRegion(const char *name, const Vec4 *rect) {
	_regions[name] = *rect;
}

Vec4 *RegionColl::getRegion(const char *name) {
	Common::StableMap<Common::String, Vec4, StringLessNoCase>::iterator found = _regions.find(name);
	if (found == _regions.end())
		return nullptr;

	return &found->second;
}

} // End of namespace Gk3
