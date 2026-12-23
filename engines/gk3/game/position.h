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

#ifndef GK3_GAME_POSITION_H
#define GK3_GAME_POSITION_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/subject.h"
#include "gk3/base/vec3.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class PositionSpec;
class ReportScope;

class Position : public Subject {
public:
	Position();
	explicit Position(const PositionSpec &spec);
	explicit Position(int dynamicCtor);
	~Position() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Position *object, Persist *persist, int version);
	static Position *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

	void dump(const ReportScope *parent) const;
	void dumpBrief(const ReportScope *parent) const;
	Common::String toString() const;

	void setPosition(const Vec3 &position) { _position = position; }
	void setHeading(float heading) { _heading = heading; }
	const Vec3 &getPosition() const { return _position; }
	float getHeading() const { return _heading; }
	const Common::String &getCamera() const { return _camera; }
	void setPlacement(float x, float z, float heading) {
		_position.x = x;
		_position.z = z;
		_heading = heading;
	}

private:
	Vec3 _position;
	float _heading;
	Common::String _camera;
};

} // End of namespace Gk3

#endif // GK3_GAME_POSITION_H
