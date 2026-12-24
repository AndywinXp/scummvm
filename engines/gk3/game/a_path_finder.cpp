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

#include "common/textconsole.h"

#include "gk3/game/action_nodes.h"
#include "gk3/game/control_nodes.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/path_finding.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/primitives.h"

namespace Gk3 {

APathFinder::APathFinder() : _drivingLayer(nullptr), _openList(nullptr), _closedList(nullptr), _pathList(nullptr), _minimumSteps(0), _currentSteps(0) {
	ClassInfo::registerObject("APathFinder", this);
	_stack = new FinderStack();
}

APathFinder::APathFinder(int dynamicCtor) : _drivingLayer(nullptr), _openList(nullptr), _closedList(nullptr), _pathList(nullptr), _stack(nullptr), _minimumSteps(0), _currentSteps(0) {
	ClassInfo::registerObject("APathFinder", this);
}

APathFinder::~APathFinder() {
	ClassInfo::unregisterObject("APathFinder", this);
	clearLists();
	delete _openList;
	delete _closedList;
	delete _stack;
}

ClassInfo *APathFinder::initClassInfo() {
	return new ClassInfo("APathFinder", 1, 28, 500, reinterpret_cast<CreateInstanceFunction>(&APathFinder::createInstance), reinterpret_cast<PersistCallbackFunction>(&APathFinder::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *APathFinder::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "APathFinder", kInstanceKindHeap);
}

void APathFinder::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

APathFinder *APathFinder::createInstance() {
	return new APathFinder(0);
}

void APathFinder::serializeFieldsCallback(APathFinder *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void APathFinder::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	persist->persistInstanceReference("drivingLayer", (void **)&_drivingLayer, ClassInfo::findByName("DrivingLayer"));
	persist->persistInstanceReference("openList", (void **)&_openList, ClassInfo::findByName("FinderNode"));
	persist->persistInstanceReference("closedList", (void **)&_closedList, ClassInfo::findByName("FinderNode"));
	persist->persistInstanceReference("pathList", (void **)&_pathList, ClassInfo::findByName("FinderNode"));
	persist->persistInstanceReference("Stack", (void **)&_stack, ClassInfo::findByName("FinderStack"));
	Persist::persistValue(persist, "minimumSteps", &_minimumSteps, &defaultZeroInt);
	Persist::persistValue(persist, "currentSteps", &_currentSteps, &defaultZeroInt);
}

FinderNode *APathFinder::findPath(PathNode *start, PathNode *goal, int minimumSteps) {
	_currentSteps = 0;
	_minimumSteps = minimumSteps;
	clearLists();
	return search(start, goal);
}

void APathFinder::clearLists() {
	if (_openList) {
		FinderNode *node = _openList->nextNode;
		while (node) {
			FinderNode *next = node->nextNode;

			delete node;
			node = next;
		}
	}

	if (_closedList) {
		FinderNode *node = _closedList->nextNode;
		while (node) {
			FinderNode *next = node->nextNode;

			delete node;
			node = next;
		}
	}
}

FinderNode *APathFinder::search(PathNode *start, PathNode *goal) {
	delete _openList;
	_openList = new FinderNode();
	delete _closedList;
	_closedList = new FinderNode();

	FinderNode *goalNode = new FinderNode();

	goalNode->g = 0;
	goalNode->h = SidneyPrimitive::pointDistance(&goal->getLocation(), &start->getLocation());
	goalNode->myNode = goal;
	goalNode->f = goalNode->h + goalNode->g;
	goalNode->x = goal->getLocation().x;
	goalNode->y = goal->getLocation().y;
	_openList->nextNode = goalNode;

	FinderNode *result;

	while (true) {
		if (!_openList->nextNode) {
			warning("APathFinder::search(): the open list is empty, there is no route to the goal");
			_pathList = nullptr;
			return nullptr;
		}

		result = popOpenToClosed();
		if (result->myNode == start)
			break;

		_currentSteps++;
		expand(result, start);
	}

	_pathList = result;
	return result;
}

FinderNode *APathFinder::popOpenToClosed() {
	FinderNode *result = _openList->nextNode;

	_openList->nextNode = result->nextNode;
	result->nextNode = _closedList->nextNode;
	_closedList->nextNode = result;
	return result;
}

void APathFinder::expand(FinderNode *current, PathNode *target) {
	const StdDeque<PathLink *> &links = current->myNode->getLinks();

	for (uint32 i = 0; i < links.size(); i++) {
		PathNode *neighbor = _drivingLayer->findNode(links[i]->getDestinationNode());
		if (!neighbor) {
			warning("APathFinder::expand(): the graph has no node named '%s'", links[i]->getDestinationNode().c_str());
			continue;
		}

		addSuccessor(current, neighbor, target);
	}
}

void APathFinder::addSuccessor(FinderNode *current, PathNode *neighbor, PathNode *target) {
	int cost = current->g + 2;

	if (_currentSteps < _minimumSteps)
		cost = current->g + 50;

	FinderNode *found = findInOpenList(neighbor);
	if (found) {
		int slot = 0;
		while (slot < 3 && *getChildSlot(current, slot))
			slot++;

		*getChildSlot(current, slot) = found;

		if (cost < found->g) {
			found->parent = current;
			found->g = cost;
			found->f = cost + found->h;
		}

		return;
	}

	found = findInClosedList(neighbor);
	if (found) {
		int slot = 0;
		while (slot < 3 && *getChildSlot(current, slot))
			slot++;

		*getChildSlot(current, slot) = found;

		if (cost < found->g) {
			found->parent = current;
			found->f = cost + found->h;
			found->g = cost;
			propagateDown(found);
		}

		return;
	}

	FinderNode *created = new FinderNode();

	created->parent = current;
	created->g = cost;
	created->h = SidneyPrimitive::pointDistance(&target->getLocation(), &neighbor->getLocation());
	created->myNode = neighbor;
	created->f = cost + created->h;
	insertOpenSorted(created);

	int slot = 0;
	while (slot < 3 && *getChildSlot(current, slot))
		slot++;

	*getChildSlot(current, slot) = created;
}

FinderNode *APathFinder::findInOpenList(PathNode *node) {
	FinderNode *result = _openList->nextNode;
	while (result) {
		if (result->myNode == node)
			return result;

		result = result->nextNode;
	}

	return nullptr;
}

FinderNode *APathFinder::findInClosedList(PathNode *node) {
	FinderNode *result = _closedList->nextNode;
	while (result) {
		if (result->myNode == node)
			return result;

		result = result->nextNode;
	}

	return nullptr;
}

void APathFinder::insertOpenSorted(FinderNode *node) {
	FinderNode *previous = _openList;
	FinderNode *next = previous->nextNode;
	while (next && next->f < node->f) {
		previous = next;
		next = next->nextNode;
	}

	node->nextNode = next;
	previous->nextNode = node;
}

void APathFinder::propagateDown(FinderNode *node) {
	int nodeCost = node->g;

	for (int i = 0; i < 8; i++) {
		if (i >= 4) {
			warning("APathFinder::propagateDown(): child slot %d lies outside the node", i);
			break;
		}

		FinderNode *child = *getChildSlot(node, i);
		if (!child)
			break;

		int cost = nodeCost + 1;
		if (cost < child->g) {
			child->g = cost;
			child->f = cost + child->h;
			child->parent = node;
			pushStack(child);
		}
	}

	while (_stack->nextStackPtr) {
		FinderNode *popped = popStack();

		for (int i = 0; i < 8; i++) {
			if (i >= 4) {
				warning("APathFinder::propagateDown(): child slot %d lies outside the node", i);
				break;
			}

			FinderNode *child = *getChildSlot(popped, i);
			if (!child)
				break;

			int cost = popped->g + 1;
			if (cost < child->g) {
				child->g = cost;
				child->f = cost + child->h;
				child->parent = popped;
				pushStack(child);
			}
		}
	}
}

void APathFinder::pushStack(FinderNode *node) {
	FinderStack *entry = new FinderStack();

	entry->nodePtr = node;
	entry->nextStackPtr = _stack->nextStackPtr;
	_stack->nextStackPtr = entry;
}

FinderNode *APathFinder::popStack() {
	FinderStack *entry = _stack->nextStackPtr;
	FinderNode *node = entry->nodePtr;

	_stack->nextStackPtr = entry->nextStackPtr;
	delete entry;
	return node;
}

FinderNode **APathFinder::getChildSlot(FinderNode *node, int index) {
	if (index < 3)
		return &node->child[index];

	return &node->nextNode;
}

} // End of namespace Gk3
