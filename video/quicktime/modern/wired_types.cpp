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

#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

WiredEvent::WiredEvent() : version(0), type(0), flags(0), payload(0) {
	param[0] = param[1] = param[2] = 0;
}

WiredNumberRules::WiredNumberRules() : flagsMask(0), hasCurrent(false), hasMinimum(false), hasMaximum(false), current(0), minimum(0), maximum(0), isSigned(false) {
}

} // End of namespace QuickTimeModern
