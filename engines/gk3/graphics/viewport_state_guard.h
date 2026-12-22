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

#ifndef GK3_GRAPHICS_VIEWPORT_STATE_GUARD_H
#define GK3_GRAPHICS_VIEWPORT_STATE_GUARD_H

#include "common/scummsys.h"

#include "gk3/base/rect.h"
#include "gk3/base/vec3.h"

namespace Gk3 {

class ViewportStateGuard {
public:
	ViewportStateGuard(const Rect *rect, float fov, bool rebuildSurfaces);
	~ViewportStateGuard();

	void capture();

private:
	bool _rebuildSurfaces;
	Rect _viewportRect;
	float _savedNearDist;
	float _savedFarDist;
	float _savedFov;
	Vec3 _globalLight;
	float _savedCameraHeading;
	float _savedCameraPitch;
	Vec3 _savedCameraTarget;
	float _savedCameraDistance;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_VIEWPORT_STATE_GUARD_H
