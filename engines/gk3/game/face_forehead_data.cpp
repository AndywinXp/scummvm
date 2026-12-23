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

#include "gk3/config/config_file.h"
#include "gk3/game/face_forehead_data.h"

namespace Gk3 {

FaceForeheadData::FaceForeheadData() : foreheadOffset(0, 0) {
}

void FaceForeheadData::reset() {
	foreheadName.clear();
	foreheadOffset = Point(0, 0);
}

void FaceForeheadData::load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name) {
	Common::String defaultName = Common::String(name) + "_FOREHEAD";
	Point zeroPoint(0, 0);

	foreheadName = config->getString("Forehead Name", defaultName.c_str());
	config->getPoint(&foreheadOffset.x, "Forehead Offset", &zeroPoint.x);
}

} // End of namespace Gk3
