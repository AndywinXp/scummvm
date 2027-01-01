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

#include "video/quicktime/modern/controller.h"

#include "common/textconsole.h"

#include "video/quicktime/modern/movie.h"

namespace QuickTimeModern {

using namespace QuickTime;

void LoopPolicy::setMode(ModernMovie &movie, LoopMode mode) {
	_mode = mode;
}

bool LoopPolicy::handleEnd(ModernMovie &movie) {
	return false;
}

StandardController::StandardController() : ControllerComponent(0) {
}

ComponentResult StandardController::controllerCall(ComponentInstance *instance, int16 selector, void *params) {
	return kBadComponentSelector;
}

} // End of namespace QuickTimeModern
