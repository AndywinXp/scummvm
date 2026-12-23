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

#ifndef GK3_GAME_PATH_FOLLOWER_H
#define GK3_GAME_PATH_FOLLOWER_H

#include "common/scummsys.h"

#include "gk3/interface/control.h"

namespace Gk3 {

class APathFinder;
class ClassInfo;
class DrivingLayer;
class FinderNode;
class PathNode;
class PathSegment;
class Persist;
class RectList;

class PathFollower : public Control {
public:
	PathFollower();
	explicit PathFollower(int dynamicCtor);
	~PathFollower() override;

	void draw(int surface, const RectList *clip) override;

	void setDrivingLayer(DrivingLayer *layer);
	void setColor(uint32 color);
	FinderNode *buildStaticPath(const char *route);
	void freeStaticPath();
	void step();
	void startMoving();

	void setNode(PathNode *node) { _myNode = node; }
	PathNode *getNode() const { return _myNode; }
	void setDestination(int location) { _destination = location; }
	int getDestination() const { return _destination; }
	void setActorName(const char *name);
	const char *getActorName() const { return _actorName; }
	void setStatic(int enabled) { _isStatic = enabled; }
	int isStatic() const { return _isStatic; }
	void setLooping(int enabled) { _isLooping = enabled; }
	int isLooping() const { return _isLooping; }
	void setCircling(int enabled) { _isCircling = enabled; }
	int isCircling() const { return _isCircling; }
	void setMarkerVisible(int visible) { _isVisible = visible; }
	int isMarkerVisible() const { return _isVisible; }
	void setEgo(int enabled) { _isEgo = enabled; }
	int isEgo() const { return _isEgo; }
	void setNewLocation(int location) { _hasNewLocation = 1; _newLocation = location; }
	void clearNewLocation() { _hasNewLocation = 0; }
	int isMoving() const { return _isMoving; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PathFollower *object, Persist *persist, int version);
	static PathFollower *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	FinderNode *_currentPathList;
	FinderNode *_staticPath;
	FinderNode *_dynamicPath;
	PathSegment *_mySegment;
	PathNode *_myNode;
	APathFinder *_pathFinder;
	DrivingLayer *_drivingLayer;
	uint32 _color;
	int _destination;
	char _actorName[256];
	int _isStatic;
	int _isLooping;
	int _isCircling;
	int _isVisible;
	int _direction;
	int _isMoving;
	int _isEgo;
	int _hasNewLocation;
	int _newLocation;
	int _segmentIndex;
	int _loopCount;
	int _blinkCount;
};

} // End of namespace Gk3

#endif // GK3_GAME_PATH_FOLLOWER_H
