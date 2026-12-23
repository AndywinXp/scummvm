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
#include "gk3/game/face_data.h"

namespace Gk3 {

FaceData::FaceData() {
}

void FaceData::reset() {
	faceName.clear();
	eyes.reset();
	forehead.reset();
	eyelids.reset();
	mouth.reset();
}

void FaceData::load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name) {
	reset();

	Common::String defaultName = Common::String(name) + "_FACE";

	faceName = config->getString("Face Name", defaultName.c_str());
	eyes.load(config, defaults, name);
	forehead.load(config, defaults, name);
	eyelids.load(config, defaults, name);
	mouth.load(config, defaults, name);
}

} // End of namespace Gk3
