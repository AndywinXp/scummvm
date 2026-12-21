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

#include "gk3/base/event_handler.h"
#include "gk3/base/point.h"

namespace Gk3 {

EventHandler::EventHandler() : BroadcastTarget() {
}

EventHandler::EventHandler(int dynamicCtor) : BroadcastTarget(dynamicCtor) {
}

EventHandler::~EventHandler() {
}

int EventHandler::onLeftDown(const Point *point) {
	return 0;
}

int EventHandler::onMiddleDown(const Point *point) {
	return 0;
}

int EventHandler::onRightDown(const Point *point) {
	return 0;
}

int EventHandler::onMouseMove(const Point *point) {
	return 0;
}

int EventHandler::onLeftUp(const Point *point) {
	return 0;
}

int EventHandler::onMiddleUp(const Point *point) {
	return 0;
}

int EventHandler::onRightUp(const Point *point) {
	return 0;
}

int EventHandler::pollKeys() {
	return 0;
}

int EventHandler::onKeyDown(int key, int modifiers) {
	return 0;
}

int EventHandler::onKeyUp(int key, int modifiers) {
	return 0;
}

int EventHandler::onChar(int key, int modifiers) {
	return 0;
}

int EventHandler::onLeftClick(const Point *point, int buttons) {
	return 0;
}

int EventHandler::onRightClick(const Point *point, int buttons) {
	return 0;
}

int EventHandler::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return 0;
}

int EventHandler::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return 0;
}

int EventHandler::onDrag(const Point *point, const Point *delta, int buttons) {
	return 0;
}

int EventHandler::onDragEnd(const Point *point, int buttons) {
	return 0;
}

} // End of namespace Gk3
