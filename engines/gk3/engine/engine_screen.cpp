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

#include "common/events.h"
#include "common/system.h"

#include "gk3/gk3.h"

namespace Gk3 {

void Gk3Engine::initScreenMetrics() {
	_screenSize = Point(_startupWidth, _startupHeight);
	_screenRect = Rect(0, 0, _startupWidth, _startupHeight);
	_screenCenter = Point(_startupWidth / 2, _startupHeight / 2);
	_screenAspect = (float)((double)_startupWidth / (double)_startupHeight);
	_screenInvAspect = (float)((double)_startupHeight / (double)_startupWidth);
	_screenRectCopy = _screenRect;
	_screenRectCopy2 = _screenRect;
	_screenRectCopy3 = _screenRect;
	_screenRectCopy4 = _screenRect;
	_bottomBandRect = Rect(_startupWidth / 2 - 320, _startupHeight - (int32)((double)_startupHeight * 0.25) - 5, _startupWidth / 2 + 320, _startupHeight - 5);
}

int Gk3Engine::getBufferCount() const {
	if (_usePageFlip)
		return _flipBackBufferCount + ((_displayFlags & 8) == 0);

	return 1;
}

Rect Gk3Engine::clientToScreenRect(const Rect *clientRect) const {
	Rect result;

	clientRect->offsetBy(&result, &_windowOrigin);
	return result;
}

Point *Gk3Engine::getMousePosition(Point *position) {
	Common::Point mouse = g_system->getEventManager()->getMousePos();

	position->x = mouse.x - _windowOrigin.x;
	position->y = mouse.y - _windowOrigin.y;
	return position;
}

void Gk3Engine::setMousePosition(const Point *position) {
	g_system->warpMouse(position->x + _windowOrigin.x, position->y + _windowOrigin.y);
}

} // End of namespace Gk3
