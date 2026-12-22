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

#include "gk3/anim/g_anim_events_x.h"

namespace Gk3 {

uint32 GAnimEventsX::_nextSequence = 0;

GAnimEventsX::GAnimEventsX(int32 frame, int32 category, uint32 flags) : _frame(frame), _category(category), _flags(flags), _sequence(_nextSequence++) {
}

GAnimEventsX::~GAnimEventsX() {
}

void GAnimEventsX::preload() {
	acquire();
	release();
}

void GAnimEventsX::acquire() {
}

void GAnimEventsX::release() {
}

void GAnimEventsX::pause() {
}

void GAnimEventsX::resume() {
}

void GAnimEventsX::stop() {
}

void GAnimEventsX::onAnimStopped(int keepNotify) {
}

void GAnimEventsX::update(int32 frame) {
}

} // End of namespace Gk3
