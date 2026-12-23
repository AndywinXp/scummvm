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

#ifndef GK3_GAME_PATH_WALKER_H
#define GK3_GAME_PATH_WALKER_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/vec2.h"

namespace Gk3 {

class ActorWalker;
class ClassInfo;
class Persist;

class PathWalker {
public:
	PathWalker();
	explicit PathWalker(int dynamicCtor);
	~PathWalker();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PathWalker *object, Persist *persist, int version);
	static PathWalker *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	void resetToStart();
	void setPath(const Common::Array<Vec2> &path);
	void setPosition(const float *position, float heading);
	bool updateHeading();
	bool isNearRemainingPath(const float *position, float radius) const;
	int skipToView(float radius, float *position, float *outHeading, ActorWalker *walker, bool checkVisible);
	uint32 getPointAtDistance(float distance, Vec2 *outPosition, float *outHeading) const;

	const Common::Array<Vec2> &getPathPoints() const { return _pathPoints; }
	Vec2 *getPathEnd() { return _pathPoints.empty() ? nullptr : &_pathPoints[_pathPoints.size() - 1]; }
	float getDesiredHeading() const { return _desiredHeading; }

private:
	Common::Array<Vec2> _pathPoints;
	Vec2 _currPos;
	float _currHeading;
	int32 _currPathPoint;
	Vec2 _currPosOnPath;
	float _currPathHeading;
	float _desiredHeading;
	float _closeEnoughToPoint;
};

} // End of namespace Gk3

#endif // GK3_GAME_PATH_WALKER_H
