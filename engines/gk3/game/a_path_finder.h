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

#ifndef GK3_GAME_A_PATH_FINDER_H
#define GK3_GAME_A_PATH_FINDER_H

#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class DrivingLayer;
class FinderNode;
class FinderStack;
class PathNode;
class Persist;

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

} // End of namespace Gk3

#endif // GK3_GAME_A_PATH_FINDER_H
