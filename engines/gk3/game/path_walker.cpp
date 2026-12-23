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
#include "gk3/game/actor_walker.h"
#include "gk3/game/character_data.h"
#include "gk3/game/path_walker.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

static const float kTwoPi = 6.2831855f;
static const float kHugeFloatPositive = 2147483648.0f;
static const float kApproxEqualTolerance = 0.000001f;

PathWalker::PathWalker() : _closeEnoughToPoint(18.0f) {
	_currPos.x = 0.0f;
	_currHeading = 0.0f;
	_currPos.y = 0.0f;
	_desiredHeading = 0.0f;
	_pathPoints.clear();
	_currPathPoint = 0;
	_currPosOnPath.x = 0.0f;
	_currPosOnPath.y = 0.0f;
	_currPathHeading = 0.0f;
	resetToStart();
}

PathWalker::PathWalker(int dynamicCtor) : _currHeading(0.0f), _currPathPoint(0), _currPathHeading(0.0f), _desiredHeading(0.0f), _closeEnoughToPoint(0.0f) {
	_currPos.x = 0.0f;
	_currPos.y = 0.0f;
	_currPosOnPath.x = 0.0f;
	_currPosOnPath.y = 0.0f;
}

PathWalker::~PathWalker() {
}

PathWalker *PathWalker::createInstance() {
	return new PathWalker(0);
}

void PathWalker::serializeFieldsCallback(PathWalker *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PathWalker::serializeFields(Persist *persist, int version) {
	const float defaultZeroFloat = 0.0f;
	const int32 defaultZeroInt = 0;
	{
		PersistScope scope(persist, "pathPoints", 1);
		int32 count = (int32)_pathPoints.size();
		Common::String countKey = scope.getName() + "-count";

		Persist::persistInt(persist, countKey.c_str(), &count, &count);

		if (count < 0) {
			warning("PathWalker::serializeFields(): negative count %d", count);
			count = 0;
		}

		_pathPoints.resize(count);

		if (count)
			persist->persistVec2Range(&_pathPoints[0], &_pathPoints[0] + count, &scope);
	}

	Persist::persistVec2(persist, "currPos", &_currPos, &Vec2::zero);
	Persist::persistValue(persist, "currHeading", &_currHeading, &defaultZeroFloat);
	Persist::persistValue(persist, "currPathPoint", &_currPathPoint, &defaultZeroInt);
	Persist::persistVec2(persist, "currPosOnPath", &_currPosOnPath, &Vec2::zero);
	Persist::persistValue(persist, "currPathHeading", &_currPathHeading, &defaultZeroFloat);
	Persist::persistValue(persist, "desiredHeading", &_desiredHeading, &defaultZeroFloat);
	Persist::persistValue(persist, "CloseEnoughToPoint", &_closeEnoughToPoint, &defaultZeroFloat);
}

void PathWalker::resetToStart() {
	float heading;

	_currPathPoint = 1;

	if (_pathPoints.size() == 0) {
		_currPosOnPath.x = 0.0f;
		_currPosOnPath.y = 0.0f;
		heading = 0.0f;
		_currPathHeading = heading;
	} else {
		_currPosOnPath.x = _pathPoints[0].x;
		_currPosOnPath.y = _pathPoints[0].y;

		if (_pathPoints.size() < 2) {
			warning("PathWalker::resetToStart(): the path has a single point");
			heading = 0.0f;
		} else if (_pathPoints[0].isApproxEqual(&_pathPoints[1])) {
			heading = 0.0f;
		} else {
			heading = _pathPoints[0].headingTo(&_pathPoints[1]);
		}

		_currPathHeading = heading;
	}

	_desiredHeading = heading;
}

void PathWalker::setPath(const Common::Array<Vec2> &path) {
	_pathPoints = path;
	resetToStart();

	if (path.size() > 2)
		_currPathPoint = 2;
}

void PathWalker::setPosition(const float *position, float heading) {
	_currPos.x = position[0];
	_currPos.y = position[2];
	_currHeading = heading;
}

bool PathWalker::updateHeading() {
	bool arrived = false;

	if (_currPathPoint < 0 || _currPathPoint >= (int32)_pathPoints.size()) {
		warning("PathWalker::updateHeading(): path point %d is outside the path", _currPathPoint);
		return true;
	}

	int32 target = _currPathPoint;
	if (_currPos.distanceTo(&_pathPoints[target]) < _closeEnoughToPoint) {
		int32 count = (int32)_pathPoints.size();
		if (_currPathPoint >= count - 1) {
			arrived = true;
		} else {
			_currPathHeading = _pathPoints[_currPathPoint].headingTo(&_pathPoints[_currPathPoint + 1]);
			if (_currPathHeading < 0.0f) {
				do {
					_currPathHeading = _currPathHeading + kTwoPi;
				} while (_currPathHeading < 0.0f);
			}

			if (_currPathHeading > kTwoPi) {
				do {
					_currPathHeading = _currPathHeading - kTwoPi;
				} while (_currPathHeading > kTwoPi);
			}

			_currPathPoint++;
			target++;
		}
	}

	_desiredHeading = _currPos.headingTo(&_pathPoints[target]);
	return arrived;
}

bool PathWalker::isNearRemainingPath(const float *position, float radius) const {
	Vec2 other;

	other.x = position[0];
	other.y = position[2];

	for (int32 i = _currPathPoint; i < (int32)_pathPoints.size(); i++) {
		if (_pathPoints[i].distanceTo(&other) < radius)
			return true;
	}

	return false;
}

int PathWalker::skipToView(float radius, float *position, float *outHeading, ActorWalker *walker, bool checkVisible) {
	int result = 0;

	if (checkVisible) {
		if (walker->isPositionVisible(position))
			return 0;
	}

	float currentY = position[1];
	float doubleRadius = radius + radius;
	float length = 0.0f;

	for (uint32 i = 1; i < _pathPoints.size(); i++)
		length = _pathPoints[i].distanceTo(&_pathPoints[i - 1]) + length;

	float height = currentY + radius;
	float heading = 0.0f;
	const char *actorName = walker->getCharacterData()->modelName.c_str();

	if (Gk3Engine::isDeveloperMode())
		warning("%s SkipToView from Point(%5.1f, %5.1f)", actorName, position[0], position[2]);

	length = length - walker->getCurrWalkToInfo()->destPosAccuracy;

	float distance = 0.0f;

	if (length > 0.0f) {
		Vec2 point;
		uint32 segment = 0;
		float pointX = 0.0f;
		float pointZ = 0.0f;

		do {
			segment = getPointAtDistance(distance, &point, &heading);

			Vec3 start;
			Vec3 end;
			Vec3 outPoint;

			start.x = point.x;
			start.y = height + doubleRadius;
			start.z = point.y;
			end.x = point.x;
			end.y = height - kHugeFloatPositive;
			end.z = point.y;
			pointX = point.x;
			pointZ = point.y;

			int scene = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();
			if (g_engine->traceSceneRay(scene, &start, &end, nullptr, 0, &outPoint, nullptr, nullptr, nullptr, nullptr))
				height = outPoint.y + radius;

			float current[3];

			current[0] = pointX;
			current[1] = height;
			current[2] = pointZ;
			if (checkVisible && walker->isPositionVisible(current)) {
				result = 2;
				break;
			}

			if (walker->isEnteringNewTrigger(current)) {
				result = 1;
				break;
			}

			distance = distance + radius;
		} while (distance < length);

		if (distance != 0.0f) {
			if (distance > length)
				result = 3;

			int32 count = (int32)_pathPoints.size();
			if ((int32)segment >= count - 1)
				_currPathPoint = count - 1;
			else
				_currPathPoint = segment + 1;

			if (point.distanceTo(&_pathPoints[_currPathPoint]) < _closeEnoughToPoint) {
				pointX = _pathPoints[_currPathPoint].x;
				pointZ = _pathPoints[_currPathPoint].y;

				if (_currPathPoint < count - 1)
					_currPathPoint++;

				heading = atan2(_pathPoints[_currPathPoint].x - _pathPoints[_currPathPoint - 1].x, _pathPoints[_currPathPoint].y - _pathPoints[_currPathPoint - 1].y);
			}

			position[0] = pointX;
			position[1] = height;
			position[2] = pointZ;
			*outHeading = heading;
		}
	}

	if (Gk3Engine::isDeveloperMode())
		warning("%s SkipToView to   Point(%5.1f, %5.1f) Heading(%5.3f)", actorName, position[0], position[2], *outHeading);

	return result;
}

uint32 PathWalker::getPointAtDistance(float distance, Vec2 *outPosition, float *outHeading) const {
	uint32 index = 1;
	float lastLength = 0.0f;
	float accumulated = 0.0f;
	float segmentLength = 0.0f;

	if (_pathPoints.size() < 2) {
		warning("PathWalker::getPointAtDistance(): the path has less than two points");
		return 0;
	}

	while (index < _pathPoints.size()) {
		segmentLength = _pathPoints[index - 1].distanceTo(&_pathPoints[index]);
		lastLength = segmentLength;

		float sum = accumulated + segmentLength;
		if (sum >= distance)
			break;

		accumulated = sum;
		index++;
	}

	if (index == _pathPoints.size()) {
		accumulated = accumulated - segmentLength;
		index = _pathPoints.size() - 1;
		distance = accumulated + segmentLength;
	}

	float fraction;

	if (fabs(segmentLength) < kApproxEqualTolerance)
		fraction = 1.0f;
	else
		fraction = (distance - accumulated) / lastLength;

	const Vec2 &current = _pathPoints[index];
	const Vec2 &previous = _pathPoints[index - 1];
	float deltaX = current.x - previous.x;
	float pointY = (current.y - previous.y) * fraction + previous.y;

	if (outPosition) {
		outPosition->x = deltaX * fraction + previous.x;
		outPosition->y = pointY;
	}

	if (outHeading)
		*outHeading = atan2(current.x - previous.x, current.y - previous.y);

	return index - 1;
}

} // End of namespace Gk3
