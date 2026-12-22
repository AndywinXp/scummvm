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
#include "gk3/graphics/viewport_state_guard.h"

namespace Gk3 {

ViewportStateGuard::ViewportStateGuard(const Rect *rect, float fov, bool rebuildSurfaces) : _rebuildSurfaces(rebuildSurfaces), _savedNearDist(0.0f), _savedFarDist(0.0f), _savedFov(0.0f), _savedCameraHeading(0.0f), _savedCameraPitch(0.0f), _savedCameraDistance(0.0f) {
	capture();
	g_engine->setViewport(rect, _savedNearDist, _savedFarDist, fov, _rebuildSurfaces);
}

ViewportStateGuard::~ViewportStateGuard() {
	g_engine->setViewport(&_viewportRect, _savedNearDist, _savedFarDist, _savedFov, _rebuildSurfaces);
	g_engine->setGlobalLight(&_globalLight);
	g_engine->setCameraHeading(_savedCameraHeading, 0);
	g_engine->setCameraPitch(_savedCameraPitch, 0);
	g_engine->setCameraTarget(&_savedCameraTarget, 0);
	g_engine->setCameraDistance(_savedCameraDistance, 0);
	g_engine->updateCamera();
}

void ViewportStateGuard::capture() {
	g_engine->getViewport(&_viewportRect, &_savedNearDist, &_savedFarDist, &_savedFov);
	_globalLight = *g_engine->getLightPosition();
	_savedCameraHeading = g_engine->getCameraHeading();
	_savedCameraPitch = g_engine->getCameraPitch();
	_savedCameraTarget = *g_engine->getCameraTarget();
	_savedCameraDistance = g_engine->getCameraDistance();
}

} // End of namespace Gk3
