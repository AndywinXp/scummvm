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

#include "gk3/events/event1029.h"

namespace Gk3 {

Event1029::~Event1029() {
}

RefPtr<ActionEvent> Event1029::makeTag0(int kind, char value) {
	return RefPtr<ActionEvent>(new Event1029(kind, value));
}

RefPtr<ActionEvent> Event1029::makeTag1(int kind, int value) {
	return RefPtr<ActionEvent>(new Event1029(kind, 1, value));
}

RefPtr<ActionEvent> Event1029::makeTag2(int kind, int value) {
	return RefPtr<ActionEvent>(new Event1029(kind, 2, value));
}

} // End of namespace Gk3
