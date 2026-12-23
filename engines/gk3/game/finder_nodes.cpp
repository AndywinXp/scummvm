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

#include "gk3/game/finder_node.h"
#include "gk3/game/finder_stack.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

FinderNode::FinderNode() : f(0), h(0), g(0), x(0), y(0), myNode(nullptr), parent(nullptr), nextNode(nullptr) {
	child[0] = nullptr;
	child[1] = nullptr;
	child[2] = nullptr;
}

FinderNode::FinderNode(int dynamicCtor) : f(0), h(0), g(0), x(0), y(0), myNode(nullptr), parent(nullptr), nextNode(nullptr) {
	child[0] = nullptr;
	child[1] = nullptr;
	child[2] = nullptr;
}

FinderNode::~FinderNode() {
}

FinderNode *FinderNode::createInstance() {
	return new FinderNode(0);
}

void FinderNode::serializeFieldsCallback(FinderNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FinderNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "f", &f, &defaultZeroInt);
	Persist::persistValue(persist, "h", &h, &defaultZeroInt);
	Persist::persistValue(persist, "g", &g, &defaultZeroInt);
	Persist::persistValue(persist, "x", &x, &defaultZeroInt);
	Persist::persistValue(persist, "y", &y, &defaultZeroInt);
	persist->persistInstanceReference("myNode", (void **)&myNode, ClassInfo::findByName("PathNode"));
	persist->persistInstanceReference("Parent", (void **)&parent, ClassInfo::findByName("FinderNode"));
	persist->persistPointerArray("Child", child, child + 3, false);
	persist->persistInstanceReference("NextNode", (void **)&nextNode, ClassInfo::findByName("FinderNode"));
}

FinderStack::FinderStack() : nodePtr(nullptr), nextStackPtr(nullptr) {
}

FinderStack::FinderStack(int dynamicCtor) : nodePtr(nullptr), nextStackPtr(nullptr) {
}

FinderStack::~FinderStack() {
}

FinderStack *FinderStack::createInstance() {
	return new FinderStack(0);
}

void FinderStack::serializeFieldsCallback(FinderStack *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FinderStack::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("NodePtr", (void **)&nodePtr, ClassInfo::findByName("FinderNode"));
	persist->persistInstanceReference("NextStackPtr", (void **)&nextStackPtr, ClassInfo::findByName("FinderStack"));
}

} // End of namespace Gk3
