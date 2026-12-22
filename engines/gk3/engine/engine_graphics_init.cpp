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
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/host/g_mouse.h"

namespace Gk3 {

void Gk3Engine::initGraphics() {
	setupDisplay();

	_camera = new GCamera();

	recreateViewportSurfaces();
	createDisplaySprites();
	clearViewport(0, 1, 1);

	if (_hardwareRenderer)
		_displayFlags &= 0xFFFFFFF8;
	else
		_displayFlags |= 7;

	GMouse::instance();
}

void Gk3Engine::releaseGraphics() {
	if (_mouse)
		_mouse->shutdown();

	releaseDisplaySprites();
	GMousePainter::destroyDefaultPainter();
	releaseRasterState();

	delete _camera;
	_camera = nullptr;
}

} // End of namespace Gk3
