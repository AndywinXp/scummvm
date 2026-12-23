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
#include "gk3/interface/control.h"

namespace Gk3 {

void Gk3Engine::scaleRect(Rect *rect, const Rect *design, const Rect *screen) {
	if (*design != *screen) {
		double scaleX = (double)(screen->right - screen->left) / (double)(design->right - design->left);
		double scaleY = (double)(screen->bottom - screen->top) / (double)(design->bottom - design->top);

		rect->left = (int32)((double)rect->left * scaleX);
		rect->top = (int32)((double)rect->top * scaleY);
		rect->right = (int32)((double)rect->right * scaleX);
		rect->bottom = (int32)((double)rect->bottom * scaleY);
	}
}

void Gk3Engine::scaleRectToDisplay(Rect *rect) {
	Rect design(0, 0, kDesignScreenWidth, kDesignScreenHeight);

	scaleRect(rect, &design, g_engine->getScreenRect());
}

void Gk3Engine::scaleControlToDisplay(Control *control) {
	if (g_engine->getScreenSize()->x != kDesignScreenWidth || g_engine->getScreenSize()->y != kDesignScreenHeight) {
		Rect rect = control->getRect();
		Rect scaled = rect;

		scaleRectToDisplay(&scaled);
		rect.centerOn(&scaled);
		control->setRect(&rect);
	}
}

} // End of namespace Gk3
