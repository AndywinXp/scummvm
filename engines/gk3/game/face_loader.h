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

#ifndef GK3_GAME_FACE_LOADER_H
#define GK3_GAME_FACE_LOADER_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/config/string_less_no_case.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class CharacterDataMgr;
class ConfigFile;
class FaceData;

typedef Common::StableMap<Common::String, RefPtr<FaceData>, StringLessNoCase> CharacterFaceMap;

class FaceLoader {
public:
	FaceLoader(CharacterDataMgr *characterMgr, ConfigFile *config, CharacterFaceMap *faceMap, const RefPtr<FaceData> &defaultFace);

	void operator()(const Common::String &sectionName);

private:
	CharacterDataMgr *_characterMgr;
	ConfigFile *_config;
	CharacterFaceMap *_faceMap;
	RefPtr<FaceData> _defaultFace;
};

} // End of namespace Gk3

#endif // GK3_GAME_FACE_LOADER_H
