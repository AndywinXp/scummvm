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
#include "gk3/base/rect.h"
#include "gk3/events/screen_size_changed_data.h"

namespace Gk3 {

ScreenSizeChangedData::ScreenSizeChangedData(int32 width, int32 height) {
	Rect design(0, 0, 640, 480);
	Rect windowRect(0, 0, width, height);
	Rect screen(0, 0, 640, 480);

	size.x = width;
	size.y = height;
	design.centerOn(&windowRect);
	designRect = design;
	screen.centerOn(g_engine->getScreenRect());
	screenRect = screen;
}

} // End of namespace Gk3
