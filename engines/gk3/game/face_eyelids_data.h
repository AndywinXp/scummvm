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

#ifndef GK3_GAME_FACE_EYELIDS_DATA_H
#define GK3_GAME_FACE_EYELIDS_DATA_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/util.h"

#include "gk3/base/point.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ConfigFile;
class FaceData;

class FaceEyelidsData {
public:
	FaceEyelidsData();

	void reset();
	void load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name);
	Common::String pickBlinkAnim() const;
	int32 getRandomBlinkDelay() const;

	Common::String eyelidsName;
	Point eyelidsOffset;
	BlitFx eyelidsBlitFx;
	Common::Array<Common::Pair<Common::String, int32> > blinkAnims;
	int32 totalBlinkWeight;
	Point blinkFrequency;
};

} // End of namespace Gk3

#endif // GK3_GAME_FACE_EYELIDS_DATA_H
