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

#include "gk3/game/glance_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GlanceNode::GlanceNode(int x, int y, int duration) : ScrNode(kScrNodeGlance), _x(x), _y(y), _duration(duration), _left(0, 0), _right(0, 0) {
	_left.x = -99999;
	_right.x = -99999;
}

GlanceNode::GlanceNode(const Point *left, const Point *right, int duration) : ScrNode(kScrNodeGlance), _x(-99999), _y(-99999), _duration(duration), _left(*left), _right(*right) {
}

GlanceNode::GlanceNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _x(0), _y(0), _duration(0), _left(0, 0), _right(0, 0) {
}

GlanceNode::~GlanceNode() {
}

GlanceNode *GlanceNode::createInstance() {
	return new GlanceNode(0u);
}

void GlanceNode::serializeFieldsCallback(GlanceNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GlanceNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mX", &_x, &defaultZeroInt);
	Persist::persistValue(persist, "mY", &_y, &defaultZeroInt);
	Persist::persistValue(persist, "mDuration", &_duration, &defaultZeroInt);
	Persist::persistPointWithDefault(persist, "mL", &_left.x);
	Persist::persistPointWithDefault(persist, "mR", &_right.x);
}

} // End of namespace Gk3
