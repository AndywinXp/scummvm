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
#include "gk3/sidney/sidney_content_node_p.h"

namespace Gk3 {

SidneyContentNodeP::SidneyContentNodeP() : SidneyContentNode(), _height(0), _width(0) {
}

SidneyContentNodeP::SidneyContentNodeP(int dynamicCtor) : SidneyContentNode(dynamicCtor), _height(0), _width(0) {
}

SidneyContentNodeP::~SidneyContentNodeP() {
}

SidneyContentNodeP *SidneyContentNodeP::createInstance() {
	return new SidneyContentNodeP(0);
}

void SidneyContentNodeP::serializeFieldsCallback(SidneyContentNodeP *object, Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mHeight", &object->_height, &defaultZero);
	Persist::persistValue(persist, "mWidth", &object->_width, &defaultZero);
}

void SidneyContentNodeP::draw(int surface, const RectList *clip) {
}

void SidneyContentNodeP::setXY(int32 x, int32 y) {
}

void SidneyContentNodeP::setWidth(int32 width) {
	_width = width;
}

int32 SidneyContentNodeP::getWidth() {
	return _width;
}

int32 SidneyContentNodeP::getHeightForWidth(int32 width) {
	return _height;
}

int SidneyContentNodeP::getNodeType() {
	return 3;
}

bool SidneyContentNodeP::isInline() {
	return true;
}

bool SidneyContentNodeP::getLinkAt(int32 x, int32 y, Common::String &link) {
	return false;
}

} // End of namespace Gk3
