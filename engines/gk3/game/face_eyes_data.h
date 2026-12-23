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

#ifndef GK3_GAME_FACE_EYES_DATA_H
#define GK3_GAME_FACE_EYES_DATA_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ConfigFile;
class FaceData;

class FaceEyesData {
public:
	FaceEyesData();

	void reset();
	void load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name);
	int32 getRandomJitterDelay() const;

	Common::String leftEyeName;
	Common::String rightEyeName;
	Point leftEyeOffset;
	Point rightEyeOffset;
	Vec2 leftEyeBias;
	Vec2 rightEyeBias;
	Vec2 maxLookDistance;
	Point jitterFrequency;
	Point maxJitterDistance;
	Vec2 eyeFieldOfView;
	Vec2 eyeShortFieldOfView;
	float eyeSeparation;
	float headRadius;
	Vec3 headCenterOffset;
};

} // End of namespace Gk3

#endif // GK3_GAME_FACE_EYES_DATA_H
