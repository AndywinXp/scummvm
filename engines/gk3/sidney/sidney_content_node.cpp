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

#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_content_node.h"

namespace Gk3 {

SidneyContentNode::SidneyContentNode() : Control(), _x(0), _y(0) {
}

SidneyContentNode::SidneyContentNode(int dynamicCtor) : Control(dynamicCtor), _x(0), _y(0) {
}

SidneyContentNode::~SidneyContentNode() {
}

void SidneyContentNode::serializeFieldsCallback(SidneyContentNode *object, Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mX", &object->_x, &defaultZero);
	Persist::persistValue(persist, "mY", &object->_y, &defaultZero);
}

void SidneyContentNode::setXY(int32 x, int32 y) {
	_x = x;
	_y = y;
}

void SidneyContentNode::getXY(int32 *x, int32 *y) {
	*y = _y;
	*x = _x;
}

} // End of namespace Gk3
