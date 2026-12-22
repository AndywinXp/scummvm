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

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_morph_event.h"

namespace Gk3 {

GAnimMorphEvent::GAnimMorphEvent(int32 frame, int animHandle, int32 targetFrame, int32 frameCount) : GAnimEventsX(frame, kAnimEventMorph, 0), _animHandle(animHandle), _targetFrame(targetFrame), _frameCount(frameCount), _acquireCount(0) {
}

GAnimEventsX *GAnimMorphEvent::clone(GAnim *anim) {
	return new GAnimMorphEvent(_frame, _animHandle, _targetFrame, _frameCount);
}

void GAnimMorphEvent::execute(GAnim *anim) {
	g_engine->startMorph(_animHandle, _targetFrame, _frameCount, nullptr);
}

void GAnimMorphEvent::preload() {
	g_engine->getAnim(_animHandle)->load();
}

void GAnimMorphEvent::acquire() {
	_acquireCount++;
	if (_acquireCount == 1)
		g_engine->getAnim(_animHandle)->lock();
}

void GAnimMorphEvent::release() {
	_acquireCount--;
	if (_acquireCount == 0)
		g_engine->getAnim(_animHandle)->unlock();
}

} // End of namespace Gk3
