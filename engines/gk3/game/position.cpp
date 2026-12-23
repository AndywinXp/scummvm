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

#include "gk3/game/position.h"
#include "gk3/game/position_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Position::Position() : Subject(), _heading(2147483648.0f) {
	_position.x = 2147483648.0f;
	_position.y = 0.0f;
	_position.z = 0.0f;
}

Position::Position(const PositionSpec &spec) : Subject() {
	_position.x = spec.position.x;
	_position.y = spec.position.y;
	_position.z = spec.position.z;
	_heading = spec.heading;
	_camera = spec.camera;
}

Position::Position(int dynamicCtor) : Subject(dynamicCtor), _heading(0.0f) {
	_position.x = 0.0f;
	_position.y = 0.0f;
	_position.z = 0.0f;
}

Position::~Position() {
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

} // End of namespace Gk3
