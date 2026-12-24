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
#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/action_nodes.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/character_data.h"
#include "gk3/game/control_nodes.h"
#include "gk3/game/driving_hotspot.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/generics.h"
#include "gk3/game/path_finding.h"
#include "gk3/game/scene.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const int32 kMaskRows[6][2] = { { 2, 4 }, { 1, 5 }, { 0, 6 }, { 0, 6 }, { 1, 5 }, { 2, 4 } };
static const float kTwoPi = 6.2831855f;
static const float kHugeFloatPositive = 2147483648.0f;
static const float kApproxEqualTolerance = 0.000001f;

PathLink::PathLink() : _forward(0) {
	ClassInfo::registerObject("PathLink", this);
}

PathLink::PathLink(int dynamicCtor) : _forward(0) {
	ClassInfo::registerObject("PathLink", this);
}

PathLink::~PathLink() {
	ClassInfo::unregisterObject("PathLink", this);
}

ClassInfo *PathLink::initClassInfo() {
	return new ClassInfo("PathLink", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&PathLink::createInstance), reinterpret_cast<PersistCallbackFunction>(&PathLink::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *PathLink::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PathLink", kInstanceKindHeap);
}

void PathLink::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

PathLink *PathLink::createInstance() {
	return new PathLink(0);
}

void PathLink::serializeFieldsCallback(PathLink *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PathLink::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistString(persist, "destinationSegment", &_destinationSegment);
	Persist::persistValue(persist, "fForward", &_forward, &defaultZeroInt);
	Persist::persistString(persist, "destinationNode", &_destinationNode);
}

PathNode::PathNode() : _location(0, 0) {
	ClassInfo::registerObject("PathNode", this);
}

PathNode::PathNode(int dynamicCtor) : _location(0, 0) {
	ClassInfo::registerObject("PathNode", this);
}

PathNode::~PathNode() {
	ClassInfo::unregisterObject("PathNode", this);

	for (uint32 i = 0; i < _linkList.size(); i++)
		delete _linkList[i];

	_linkList.clear();
}

ClassInfo *PathNode::initClassInfo() {
	return new ClassInfo("PathNode", 1, 72, 500, reinterpret_cast<CreateInstanceFunction>(&PathNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&PathNode::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *PathNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PathNode", kInstanceKindHeap);
}

void PathNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

PathNode *PathNode::createInstance() {
	return new PathNode(0);
}

void PathNode::serializeFieldsCallback(PathNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PathNode::serializeFields(Persist *persist, int version) {
	const Point defaultOrigin(0, 0);

	Persist::persistString(persist, "locationName", &_locationName);
	Persist::persistPointOrBytes(persist, "location", &_location.x, &defaultOrigin.x);
	persist->persistPointerDeque("linkList", &_linkList, false, "PathLink");
}

void PathNode::setLocation(int32 x, int32 y) {
	_location.x = x;
	_location.y = y;
}

PathLink *PathNode::findLink(const Common::String &name) const {
	for (uint32 i = 0; i < _linkList.size(); i++) {
		if (name.equalsIgnoreCase(_linkList[i]->getDestinationNode()))
			return _linkList[i];
	}

	return nullptr;
}

PathSegment::PathSegment() {
	ClassInfo::registerObject("PathSegment", this);
}

PathSegment::PathSegment(int dynamicCtor) {
	ClassInfo::registerObject("PathSegment", this);
}

PathSegment::~PathSegment() {
	ClassInfo::unregisterObject("PathSegment", this);
}

ClassInfo *PathSegment::initClassInfo() {
	return new ClassInfo("PathSegment", 1, 64, 500, reinterpret_cast<CreateInstanceFunction>(&PathSegment::createInstance), reinterpret_cast<PersistCallbackFunction>(&PathSegment::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *PathSegment::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PathSegment", kInstanceKindHeap);
}

void PathSegment::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

PathSegment *PathSegment::createInstance() {
	return new PathSegment(0);
}

void PathSegment::serializeFieldsCallback(PathSegment *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PathSegment::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "segmentName", &_segmentName);
	persist->persistDeque("pointList", &_pointList, 1);
}

void PathSegment::addPoint(int32 x, int32 y) {
	_pointList.push_back(Point(x, y));
}

Point PathSegment::getPoint(int index) const {
	if (index < 0 || (uint32)index >= _pointList.size()) {
		warning("PathSegment::getPoint(): index %d out of range", index);
		return Point(0, 0);
	}

	return _pointList[index];
}

PathFollower::PathFollower() : Control(), _currentPathList(nullptr), _staticPath(nullptr), _dynamicPath(nullptr), _mySegment(nullptr), _myNode(nullptr), _pathFinder(nullptr), _drivingLayer(nullptr), _color(0xFFFFFF), _destination(48), _isStatic(0), _isLooping(0), _isCircling(0), _isVisible(1), _direction(1), _isMoving(0), _isEgo(0), _hasNewLocation(0), _newLocation(-1), _segmentIndex(0), _loopCount(0), _blinkCount(0) {
	ClassInfo::registerObject("PathFollower", this);
	_actorName[0] = '\0';

	const Rect markerRect(0, 0, 6, 6);

	setRect(&markerRect);

	if (!_visible)
		setVisible(true);
}

PathFollower::PathFollower(int dynamicCtor) : Control(), _currentPathList(nullptr), _staticPath(nullptr), _dynamicPath(nullptr), _mySegment(nullptr), _myNode(nullptr), _pathFinder(nullptr), _drivingLayer(nullptr), _color(0), _destination(0), _isStatic(0), _isLooping(0), _isCircling(0), _isVisible(0), _direction(0), _isMoving(0), _isEgo(0), _hasNewLocation(0), _newLocation(0), _segmentIndex(0), _loopCount(0), _blinkCount(0) {
	ClassInfo::registerObject("PathFollower", this);
	_actorName[0] = '\0';
}

PathFollower::~PathFollower() {
	ClassInfo::unregisterObject("PathFollower", this);
	freeStaticPath();
	delete _pathFinder;
}

ClassInfo *PathFollower::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("PathFollower", 2, 392, 500, reinterpret_cast<CreateInstanceFunction>(&PathFollower::createInstance), reinterpret_cast<PersistCallbackFunction>(&PathFollower::serializeFieldsCallback), nullptr, 1, parents);
}

void *PathFollower::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PathFollower", kInstanceKindHeap);
}

void PathFollower::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

PathFollower *PathFollower::createInstance() {
	return new PathFollower(0);
}

void PathFollower::serializeFieldsCallback(PathFollower *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PathFollower::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;
	const int defaultLocation = 0;

	persist->persistInstanceReference("CurrentPathList", (void **)&_currentPathList, ClassInfo::findByName("FinderNode"));
	persist->persistInstanceReference("staticPath", (void **)&_staticPath, ClassInfo::findByName("FinderNode"));
	persist->persistInstanceReference("dynamicPath", (void **)&_dynamicPath, ClassInfo::findByName("FinderNode"));
	persist->persistInstanceReference("mySegment", (void **)&_mySegment, ClassInfo::findByName("PathSegment"));
	persist->persistInstanceReference("myNode", (void **)&_myNode, ClassInfo::findByName("PathNode"));
	persist->persistInstanceReference("PathFinder", (void **)&_pathFinder, ClassInfo::findByName("APathFinder"));
	persist->persistInstanceReference("drivingLayer", (void **)&_drivingLayer, ClassInfo::findByName("DrivingLayer"));
	Persist::persistValue(persist, "myColor", &_color, &defaultZeroUnsigned);

	if (!persist->isSaving())
		setColor(_color);

	persist->persistLocationName("myDestination", &_destination, &defaultLocation);
	persist->persistCharBuffer("actorName", _actorName, 255, false);
	Persist::persistValue(persist, "fStatic", &_isStatic, &defaultZeroInt);
	Persist::persistValue(persist, "fLooping", &_isLooping);
	Persist::persistValue(persist, "fCircling", &_isCircling);
	Persist::persistValue(persist, "fVisible", &_isVisible);
	Persist::persistValue(persist, "direction", &_direction);
	Persist::persistValue(persist, "fMoving", &_isMoving);
	Persist::persistValue(persist, "fEgo", &_isEgo);
	Persist::persistValue(persist, "fNewLocation", &_hasNewLocation, &defaultZeroInt);
	Persist::persistValue(persist, "newLocation", &_newLocation, &defaultZeroInt);
	Persist::persistValue(persist, "mySegmentIndex", &_segmentIndex, &defaultZeroInt);
	Persist::persistValue(persist, "loopCount", &_loopCount, &defaultZeroInt);
	Persist::persistValue(persist, "blinkCount", &_blinkCount, &defaultZeroInt);
}

void PathFollower::setDrivingLayer(DrivingLayer *layer) {
	_pathFinder = new APathFinder();
	_pathFinder->setDrivingLayer(layer);
	_drivingLayer = layer;
}

void PathFollower::setColor(uint32 color) {
	_color = color;
}

void PathFollower::setActorName(const char *name) {
	Common::strlcpy(_actorName, name, sizeof(_actorName));
}

FinderNode *PathFollower::buildStaticPath(const char *route) {
	Common::String routeText(route);
	FinderNode *previous = nullptr;

	_staticPath = nullptr;
	g_engine->splitTokens(routeText.begin(), "/");

	for (char *token = g_engine->splitTokens(nullptr, "/"); token; token = g_engine->splitTokens(nullptr, "/")) {
		FinderNode *node = new FinderNode();

		if (!previous)
			_staticPath = node;

		node->myNode = _drivingLayer->findNode(Common::String(token));
		if (!node->myNode)
			warning("PathFollower::buildStaticPath(): the graph has no node named '%s'", token);

		if (previous)
			previous->nextNode = node;

		previous = node;
	}

	return _staticPath;
}

void PathFollower::freeStaticPath() {
	if (_staticPath) {
		FinderNode *node = _staticPath->nextNode;
		while (node) {
			FinderNode *next = node->nextNode;

			delete node;
			node = next;
		}
	}

	delete _staticPath;
	_staticPath = nullptr;
}

void PathFollower::step() {
	Gk3Engine *engine = g_engine;
	App *app = engine->getApp();
	int32 screenWidth = engine->getScreenWidth();
	int32 screenHeight = engine->getScreenHeight();
	Point position;

	invalidate();
	_blinkCount++;

	if (!_myNode) {
		warning("PathFollower::step(): the follower has no graph node");
		return;
	}

	if (!_isMoving) {
		position.x = _myNode->getLocation().x * screenWidth / 640 - 2;
		position.y = _myNode->getLocation().y * screenHeight / 480 - 2;
		moveTo(&position);
		return;
	}

	bool segmentContinues = false;

	if (_mySegment) {
		if (_direction) {
			_segmentIndex++;
			if (_segmentIndex < _mySegment->getPointCount())
				segmentContinues = true;
		} else {
			_segmentIndex--;
			if (_segmentIndex >= 1)
				segmentContinues = true;
		}
	}

	if (!segmentContinues) {
		FinderNode *next = nullptr;

		if (_currentPathList)
			next = _currentPathList->nextNode;

		if (next) {
			_currentPathList = next;

			Common::String nextName;

			if (next->myNode)
				nextName = next->myNode->getName();

			PathLink *link = _myNode->findLink(nextName);
			if (link) {
				_mySegment = _drivingLayer->findSegment(link->getDestinationSegment());
				if (_mySegment) {
					_direction = link->isForward();
					if (_direction)
						_segmentIndex = 0;
					else
						_segmentIndex = _mySegment->getPointCount();
				}

				_myNode = _currentPathList->myNode;
			} else {
				_mySegment = nullptr;
				_myNode = _currentPathList->myNode;
			}
		} else {
			_isMoving = 0;

			if (_hasNewLocation) {
				bool found = false;

				for (int i = 0; i < 16 && !found; i++) {
					DrivingHotspot *hotspot = _drivingLayer->getDestination(i);
					if (hotspot->getLocationTag() == _newLocation) {
						hotspot->setVisible(1);
						_drivingLayer->syncHotspotControls();
						found = true;
					}
				}

				if (_newLocation == 22) {
					for (int i = 0; i < 16; i++) {
						DrivingHotspot *hotspot = _drivingLayer->getDestination(i);
						if (hotspot->getLocationTag() == 46) {
							hotspot->setVisible(1);
							_drivingLayer->syncHotspotControls();
						}
					}
				} else if (_newLocation == 84) {
					_drivingLayer->setNoGo(true);

					Notify dialogueNotify(_drivingLayer, 0xFFFD);

					DrivingLayer::playDialogueScript("21K6L3WJI1", &dialogueNotify, 1, 1);
				}

				_drivingLayer->invalidate();
			}

			if (_isCircling && _isStatic) {
				_isMoving = 1;
				_currentPathList = _staticPath;
			}

			if (scumm_stricmp(_actorName, "Lady_Howard") == 0) {
				if (_drivingLayer->getFollowMode() == 4) {
					_drivingLayer->setPlaceToGoToAfterDialogue(app->getStageMgr()->getLastLocation());

					Notify dialogueNotify(_drivingLayer, 0xFFFF);

					DrivingLayer::playDialogueScript("21A6L3WLX1", &dialogueNotify, 1, 1);
				}
			}

			if (_isEgo) {
				if (!_isLooping) {
					int followMode = _drivingLayer->getFollowMode();
					if (followMode == 3 || followMode == 4 || followMode > 7) {
						_drivingLayer->setPlaceToGoToAfterDialogue(_destination);

						Notify arrivedNotify(_drivingLayer, 0xFFFF);

						engine->postNotify(&arrivedNotify);
					}
				}
			} else {
				int followMode = _drivingLayer->getFollowMode();
				if (followMode == 1) {
					_drivingLayer->setNoGo(true);

					Notify dialogueNotify(_drivingLayer, 0xFFFD);

					DrivingLayer::playDialogueScript("2196L3WL71", &dialogueNotify, 1, 1);
					app->getGenerics()->incNounVerbCount("Buthane", "Follow");
				} else if (followMode == 2) {
					_drivingLayer->setNoGo(true);

					Notify dialogueNotify(_drivingLayer, 0xFFFD);

					DrivingLayer::playDialogueScript("2196L3WLM1", &dialogueNotify, 1, 1);
					app->getGenerics()->incNounVerbCount("Wilkes", "Follow");
				} else if (followMode == 5) {
					_drivingLayer->setNoGo(true);

					Notify dialogueNotify(_drivingLayer, 0xFFFD);

					DrivingLayer::playDialogueScript("21F6L3WBH1", &dialogueNotify, 1, 1);
				}

				if (!_isLooping)
					_drivingLayer->setFollowMode(0);
			}
		}
	}

	int32 pointX;
	int32 pointY;

	if (_isMoving && _mySegment) {
		if (_segmentIndex >= _mySegment->getPointCount())
			return;

		Point point = _mySegment->getPoint(_segmentIndex);

		pointX = point.x;
		pointY = point.y;
	} else {
		if (!_myNode) {
			warning("PathFollower::step(): the follower has no graph node");
			return;
		}

		pointX = _myNode->getLocation().x;
		pointY = _myNode->getLocation().y;
	}

	position.x = pointX * screenWidth / 640 - 2;
	position.y = pointY * screenHeight / 480 - 2;
	moveTo(&position);
	invalidate();
}

void PathFollower::draw(int surface, const RectList *clip) {
	if (!_isVisible)
		return;

	if (!_isEgo || _blinkCount <= 2) {
		RectList clipped;
		if (clip->clip(&_rect, &clipped)) {
			GSurface *target = g_engine->getSpriteObject(surface)->getSurface();

			for (int32 row = 0; row < 6; row++) {
				Rect span(_rect.left + kMaskRows[row][0], _rect.top + row, _rect.left + kMaskRows[row][1], _rect.top + row + 1);

				target->fillRect(_color, &span, nullptr);
			}
		}

		clipped.clear();
	} else if (_blinkCount > 4) {
		_blinkCount = 0;
	}
}

void PathFollower::startMoving() {
	_isMoving = 1;

	if (!_isStatic) {
		PathNode *goal = _drivingLayer->findNode(Common::String(Gk3Engine::locationToCode(_destination)));
		if (!goal || !_myNode) {
			warning("PathFollower::startMoving(): the follower has no route between its node and destination %d", _destination);
			_dynamicPath = nullptr;
			_currentPathList = nullptr;
			return;
		}

		_pathFinder->findPath(_myNode, goal, 2);
		_dynamicPath = _pathFinder->getPathList();
		_currentPathList = _pathFinder->getPathList();
	} else {
		_currentPathList = _staticPath;
	}
}

PathWalker::PathWalker() : _closeEnoughToPoint(18.0f) {
	ClassInfo::registerObject("PathWalker", this);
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
	ClassInfo::registerObject("PathWalker", this);
	_currPos.x = 0.0f;
	_currPos.y = 0.0f;
	_currPosOnPath.x = 0.0f;
	_currPosOnPath.y = 0.0f;
}

PathWalker::~PathWalker() {
	ClassInfo::unregisterObject("PathWalker", this);
}

ClassInfo *PathWalker::initClassInfo() {
	return new ClassInfo("PathWalker", 1, 52, 500, reinterpret_cast<CreateInstanceFunction>(&PathWalker::createInstance), reinterpret_cast<PersistCallbackFunction>(&PathWalker::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *PathWalker::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PathWalker", kInstanceKindHeap);
}

void PathWalker::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
