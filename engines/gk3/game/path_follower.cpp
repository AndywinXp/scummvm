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
#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/base/rect_list.h"
#include "gk3/game/a_path_finder.h"
#include "gk3/game/driving_hotspot.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/finder_node.h"
#include "gk3/game/generics.h"
#include "gk3/game/path_follower.h"
#include "gk3/game/path_link.h"
#include "gk3/game/path_node.h"
#include "gk3/game/path_segment.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int32 kMaskRows[6][2] = { { 2, 4 }, { 1, 5 }, { 0, 6 }, { 0, 6 }, { 1, 5 }, { 2, 4 } };

PathFollower::PathFollower() : Control(), _currentPathList(nullptr), _staticPath(nullptr), _dynamicPath(nullptr), _mySegment(nullptr), _myNode(nullptr), _pathFinder(nullptr), _drivingLayer(nullptr), _color(0xFFFFFF), _destination(48), _isStatic(0), _isLooping(0), _isCircling(0), _isVisible(1), _direction(1), _isMoving(0), _isEgo(0), _hasNewLocation(0), _newLocation(-1), _segmentIndex(0), _loopCount(0), _blinkCount(0) {
	_actorName[0] = '\0';

	const Rect markerRect(0, 0, 6, 6);

	setRect(&markerRect);

	if (!_visible)
		setVisible(true);
}

PathFollower::PathFollower(int dynamicCtor) : Control(), _currentPathList(nullptr), _staticPath(nullptr), _dynamicPath(nullptr), _mySegment(nullptr), _myNode(nullptr), _pathFinder(nullptr), _drivingLayer(nullptr), _color(0), _destination(0), _isStatic(0), _isLooping(0), _isCircling(0), _isVisible(0), _direction(0), _isMoving(0), _isEgo(0), _hasNewLocation(0), _newLocation(0), _segmentIndex(0), _loopCount(0), _blinkCount(0) {
	_actorName[0] = '\0';
}

PathFollower::~PathFollower() {
	freeStaticPath();
	delete _pathFinder;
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

} // End of namespace Gk3
