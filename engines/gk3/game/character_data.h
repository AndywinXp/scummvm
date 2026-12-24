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

#ifndef GK3_GAME_CHARACTER_DATA_H
#define GK3_GAME_CHARACTER_DATA_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/config/config.h"
#include "gk3/game/actor_face_parts.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ConfigFile;

class CharacterData {
public:
	CharacterData();

	Common::String modelName;
	Common::String baseName;
	Common::String mouthName;
	int32 hipAxesMeshIndex;
	int32 hipAxesGroupIndex;
	int32 hipAxesPointIndex;
	int32 lShoeAxesMeshIndex;
	int32 lShoeAxesGroupIndex;
	int32 lShoeAxesPointIndex;
	int32 rShoeAxesMeshIndex;
	int32 rShoeAxesGroupIndex;
	int32 rShoeAxesPointIndex;
	int32 headMeshIndex;
	Vec4 headFov;
	Vec4 headComfortableFov;
	float walkerHeight;
	float shoeThickness;
	float soundMinDistance;
	float soundMaxDistance;
	Common::String startAnim;
	Common::String contAnim;
	Common::String stopAnim;
	Common::String startTurnRightAnim;
	Common::String startTurnLeftAnim;
	int32 startTurnRightFrame;
	int32 blinkMin;
	int32 blinkMore;
	int32 blinkMax;
	Point mouthCoordinate;
	Point eyeCoordinate;
	Common::String shoeType;
	Common::StableMap<Common::String, Common::String, StringLessNoCase> clothes;
};

class CharacterDataMgr {
public:
	CharacterDataMgr();
	~CharacterDataMgr();

	void load();
	RefPtr<CharacterData> findCharacter(const char *name);
	RefPtr<FaceData> findFace(const char *name);

private:
	void loadCharacters();
	void loadFaces();

	static bool matchesModelName(const RefPtr<CharacterData> &character, const char *name);
	static int32 findCharacterByModelName(const Common::Array<RefPtr<CharacterData> > &characters, const char *name);

	Common::Array<RefPtr<CharacterData> > _characters;
	CharacterFaceMap _faces;
};

} // End of namespace Gk3

#endif // GK3_GAME_CHARACTER_DATA_H
