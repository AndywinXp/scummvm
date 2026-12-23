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
#include "gk3/anim/g_anim_events_x_sheep.h"
#include "gk3/interface/app.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

GAnimEventsXSheep::GAnimEventsXSheep(int32 frame, const char *sheepCommand) : GAnimEventsXDerived(frame, 0, kAnimEventXSheep), _sheepCommand(sheepCommand) {
}

GAnimEventsXSheep::GAnimEventsXSheep(const GAnimEventsXSheep *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _sheepCommand(source->_sheepCommand) {
}

GAnimEventsX *GAnimEventsXSheep::clone(GAnim *anim) {
	return new GAnimEventsXSheep(this);
}

GAnimEventsXSheep *GAnimEventsXSheep::parseSheep(int32 frame, char *text) {
	if (text && *text)
		return new GAnimEventsXSheep(frame, text);

	return nullptr;
}

void GAnimEventsXSheep::execute(GAnim *anim) {
	g_engine->getApp()->getSheepEngine()->runCommand("AnimSheepEvent", _sheepCommand.c_str(), nullptr, nullptr);
}

} // End of namespace Gk3
