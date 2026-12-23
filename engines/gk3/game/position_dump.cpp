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

#include "gk3/dev/report_scope.h"
#include "gk3/game/position.h"

namespace Gk3 {

static const float kRadiansToDegrees = 57.295776f;

void Position::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *camera = _camera.empty() ? "<none>" : _camera.c_str();

	scope.print("heading: %f\nposition: x = %f, y = %f, z = %f\nassociated camera: %s\n", _heading * kRadiansToDegrees, _position.x, _position.y, _position.z, camera);
}

void Position::dumpBrief(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *camera = _camera.empty() ? "<none>" : _camera.c_str();

	scope.print("h=%.2f, pos=(%.2f,%.2f,%.2f), cam=%s", _heading * kRadiansToDegrees, _position.x, _position.y, _position.z, camera);
}

} // End of namespace Gk3
