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

#include "gk3/game/binocs_zoom_loc.h"
#include "gk3/game/camera_angle_spec.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

BinocsZoomLoc::BinocsZoomLoc() : locRect(0, 0, 0, 0), camSpec(nullptr) {
}

BinocsZoomLoc::~BinocsZoomLoc() {
	delete camSpec;
	camSpec = nullptr;
}

bool BinocsZoomLoc::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = Persist::serializeRect(persist, "locRect", &locRect.left, &Rect::zero.left);

	if (!persist->persistInstanceReference("camSpec", (void **)&camSpec, ClassInfo::findByName("CameraAngleSpec")))
		result = false;

	if (!Persist::persistString(persist, "loc", &loc))
		result = false;

	if (!Persist::persistString(persist, "floor", &floor))
		result = false;

	if (!Persist::persistString(persist, "enterSheep", &enterSheep))
		result = false;

	if (!Persist::persistString(persist, "exitSheep", &exitSheep))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
