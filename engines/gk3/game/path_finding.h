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

#ifndef GK3_GAME_PATH_FINDING_H
#define GK3_GAME_PATH_FINDING_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class ActorWalker;
class ClassInfo;
class DrivingLayer;
class FinderNode;
class FinderStack;
class PathNode;
class PathSegment;
class Persist;
class RectList;

class APathFinder {
public:
	APathFinder();
	explicit APathFinder(int dynamicCtor);
	~APathFinder();

	FinderNode *findPath(PathNode *start, PathNode *goal, int minimumSteps);
	void clearLists();

	void setDrivingLayer(DrivingLayer *layer) { _drivingLayer = layer; }
	FinderNode *getPathList() const { return _pathList; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(APathFinder *object, Persist *persist, int version);
	static APathFinder *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	FinderNode *search(PathNode *start, PathNode *goal);
	FinderNode *popOpenToClosed();
	void expand(FinderNode *current, PathNode *target);
	void addSuccessor(FinderNode *current, PathNode *neighbor, PathNode *target);
	FinderNode *findInOpenList(PathNode *node);
	FinderNode *findInClosedList(PathNode *node);
	void insertOpenSorted(FinderNode *node);
	void propagateDown(FinderNode *node);
	void pushStack(FinderNode *node);
	FinderNode *popStack();

	static FinderNode **getChildSlot(FinderNode *node, int index);

	DrivingLayer *_drivingLayer;
	FinderNode *_openList;
	FinderNode *_closedList;
	FinderNode *_pathList;
	FinderStack *_stack;
	int _minimumSteps;
	int _currentSteps;
};

class FinderStack {
public:
	FinderStack();
	explicit FinderStack(int dynamicCtor);
	~FinderStack();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(FinderStack *object, Persist *persist, int version);
	static FinderStack *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	FinderNode *nodePtr;
	FinderStack *nextStackPtr;
};

struct PathOpenCell {
	uint16 x = 0;
	uint16 y = 0;
	uint32 priority = 0;
	uint8 dir = 0;
};

class PathCellGrid {
public:
	PathCellGrid() : _cells(nullptr), _width(0), _height(0) {}
	~PathCellGrid() { delete[] _cells; }

	void allocate(int32 width, int32 height);

	uint8 *_cells;
	int32 _width;
	int32 _height;
};

class GridPathFinder {
public:
	static const uint8 kNoDirection = 255;

	GridPathFinder();
	~GridPathFinder();

	int32 heuristic(int32 x, int32 y) const;
	void setMap(const Point *mapSize, uint8 *map);
	void allocateGrid();
	void adjustStart();
	void setGoalDirection(int goalDirection);
	bool stepPoint(Point *point, int direction);
	void initSearch(int startDirection);
	void dumpOpenList() const;
	void popBest(Point *xy, int *direction);
	void setOpenCellPriority(const PathOpenCell *cell);
	void updateOpenCell(const PathOpenCell *cell);
	bool relax(const Point *xy, int direction, float costFactor);
	void buildPath(int32 x, int32 y, Common::Array<Point> *result);
	int findPath(uint8 *map, const Point *start, const Point *goal, const Point *mapSize, int startDirection, int goalDirection, int32 maxRange, Common::Array<Point> *result);

	static int getCellCost(int cellValue);
	static int angleToDirection(float angle);
	static int findGridPath(uint8 *map, const Point *start, const Point *goal, const Point *mapSize, float startAngle, float goalAngle, int32 maxRange, Common::Array<Point> *result);

private:
	void growOpenList();

	int _flags;
	Point _originalStart;
	uint8 _hasAltGoal;
	Point _originalGoal;
	int _goalDirection;
	int32 _openCount;
	Common::Array<PathOpenCell> _open;
	PathCellGrid _grid;
	int32 _maxRange;
	int32 _mapWidth;
	int32 _mapHeight;
	Point _start;
	Point _goal;
	uint8 *_map;
};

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
	static void operator delete(void *block);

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

class PathLink {
public:
	PathLink();
	explicit PathLink(int dynamicCtor);
	~PathLink();

	void setDestinationSegment(const Common::String &segment) { _destinationSegment = segment; }
	void setDestinationNode(const Common::String &node) { _destinationNode = node; }
	const Common::String &getDestinationSegment() const { return _destinationSegment; }
	const Common::String &getDestinationNode() const { return _destinationNode; }
	void setForward(int forward) { _forward = forward; }
	int isForward() const { return _forward; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PathLink *object, Persist *persist, int version);
	static PathLink *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _destinationSegment;
	int _forward;
	Common::String _destinationNode;
};

class PathSegment {
public:
	PathSegment();
	explicit PathSegment(int dynamicCtor);
	~PathSegment();

	void setName(const Common::String &name) { _segmentName = name; }
	const Common::String &getName() const { return _segmentName; }
	void addPoint(int32 x, int32 y);
	Point getPoint(int index) const;
	int32 getPointCount() const { return _pointList.size(); }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PathSegment *object, Persist *persist, int version);
	static PathSegment *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _segmentName;
	StdDeque<Point> _pointList;
};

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
	static void operator delete(void *block);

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

#endif // GK3_GAME_PATH_FINDING_H
