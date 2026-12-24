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

#include "gk3/dev/report_system.h"
#include "gk3/game/trigger.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kRadiansToDegrees = 57.295776f;

Position::Position() : Subject(), _heading(2147483648.0f) {
	ClassInfo::registerObject("Position", this);

	_position.x = 2147483648.0f;
	_position.y = 0.0f;
	_position.z = 0.0f;
}

Position::Position(const PositionSpec &spec) : Subject() {
	ClassInfo::registerObject("Position", this);

	_position.x = spec.position.x;
	_position.y = spec.position.y;
	_position.z = spec.position.z;
	_heading = spec.heading;
	_camera = spec.camera;
}

Position::Position(int dynamicCtor) : Subject(dynamicCtor), _heading(0.0f) {
	ClassInfo::registerObject("Position", this);

	_position.x = 0.0f;
	_position.y = 0.0f;
	_position.z = 0.0f;
}

Position::~Position() {
	ClassInfo::unregisterObject("Position", this);
}

void *Position::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Position", kInstanceKindHeap);
}

void Position::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *Position::initClassInfo() {
	const char *const parents[] = {Subject::getRegisteredName()};

	return new ClassInfo("Position", 1, 56, 500, reinterpret_cast<CreateInstanceFunction>(&Position::createInstance), reinterpret_cast<PersistCallbackFunction>(&Position::serializeFieldsCallback), nullptr, 1, parents);
}

Position *Position::createInstance() {
	return new Position(0);
}

void Position::serializeFieldsCallback(Position *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Position::serializeFields(Persist *persist, int version) {
	const float defaultZeroFloat = 0.0f;

	Persist::persistVec3(persist, "mPosition", &_position, &Vec3::zero);
	Persist::persistValue(persist, "mHeading", &_heading, &defaultZeroFloat);
	Persist::persistString(persist, "mCamera", &_camera);
}

Common::String Position::toString() const {
	Common::String result = Common::String::format("pos={%.2f, %.2f, %.2f}, heading=%.2f", _position.x, _position.y, _position.z, _heading * 57.295776f);

	if (!_camera.empty())
		result += Common::String::format(", camera=%s", _camera.c_str());

	return result;
}

void Position::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *camera = _camera.empty() ? "<none>" : _camera.c_str();

	scope.print("heading: %f\nposition: x = %f, y = %f, z = %f\nassociated camera: %s\n", _heading * kRadiansToDegrees, _position.x, _position.y, _position.z, camera);
}

void Position::dumpBrief(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *camera = _camera.empty() ? "<none>" : _camera.c_str();

	scope.print("h=%.2f, pos=(%.2f,%.2f,%.2f), cam=%s", _heading * kRadiansToDegrees, _position.x, _position.y, _position.z, camera);
}

PositionSpec::PositionSpec() {
	position = Vec3::huge;
	heading = 0.0f;
}

bool PositionSpec::persist(Persist *persist, const char *name) {
	const float defaultZeroFloat = 0.0f;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "label", &label);

	if (!Persist::persistVec3(persist, "pos", &position, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "heading", &heading, &defaultZeroFloat))
		result = false;

	if (!Persist::persistString(persist, "camera", &camera))
		result = false;

	persist->endObject();
	return result;
}

bool PositionSpec::operator==(const PositionSpec &other) const {
	return label.compareToIgnoreCase(other.label) == 0;
}

RegionColl::RegionColl() {
	ClassInfo::registerObject("RegionColl", this);
}

RegionColl::RegionColl(int dynamicCtor) {
	ClassInfo::registerObject("RegionColl", this);
}

RegionColl::~RegionColl() {
	ClassInfo::unregisterObject("RegionColl", this);
}

void *RegionColl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "RegionColl", kInstanceKindHeap);
}

void RegionColl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *RegionColl::initClassInfo() {
	return new ClassInfo("RegionColl", 1, 16, 500, reinterpret_cast<CreateInstanceFunction>(&RegionColl::createInstance), reinterpret_cast<PersistCallbackFunction>(&RegionColl::serializeFieldsCallback), nullptr, 0, nullptr);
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

RegionSpec::RegionSpec() {
	rect = Vec4::invalid;
}

bool RegionSpec::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = Persist::persistString(persist, "label", &label);

	if (!Persist::persistVec4(persist, "rect", &rect, &Vec4::zero))
		result = false;

	persist->endObject();
	return result;
}

bool RegionSpec::operator==(const RegionSpec &other) const {
	return label.compareToIgnoreCase(other.label) == 0;
}

} // End of namespace Gk3
