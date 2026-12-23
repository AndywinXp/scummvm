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

#include "gk3/base/point.h"
#include "gk3/config/config_file.h"
#include "gk3/game/face_mouth_data.h"

namespace Gk3 {

FaceMouthData::FaceMouthData() : mouthRect(0, 0, 0, 0) {
}

void FaceMouthData::reset() {
	mouthRect = Rect(0, 0, 0, 0);
}

void FaceMouthData::load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name) {
	Point zeroPoint(0, 0);
	Point size;
	Point offset;

	config->getSize(&size.x, "Mouth Size", &zeroPoint.x);
	config->getPoint(&offset.x, "Mouth Offset", &zeroPoint.x);
	mouthRect.left = offset.x;
	mouthRect.top = offset.y;
	mouthRect.right = offset.x + size.x;
	mouthRect.bottom = offset.y + size.y;
}

} // End of namespace Gk3
