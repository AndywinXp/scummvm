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

namespace Gk3 {

void Gk3Engine::drawRectOutline(int surface, uint32 color, const Rect *rect) {
	Rect top(rect->left, rect->top, rect->right, rect->top + 1);
	Rect bottom(rect->left, rect->bottom - 1, rect->right, rect->bottom);
	Rect left(rect->left, rect->top, rect->left + 1, rect->bottom);
	Rect right(rect->right - 1, rect->top, rect->right, rect->bottom);

	fillSpriteRect(surface, color, &top, nullptr);
	fillSpriteRect(surface, color, &bottom, nullptr);
	fillSpriteRect(surface, color, &left, nullptr);
	fillSpriteRect(surface, color, &right, nullptr);
}

} // End of namespace Gk3
