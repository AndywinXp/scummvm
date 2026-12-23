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

#ifndef GK3_GAME_CHARACTER_DATA_MGR_H
#define GK3_GAME_CHARACTER_DATA_MGR_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/character_data.h"
#include "gk3/game/face_data.h"
#include "gk3/game/face_loader.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ConfigFile;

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

#endif // GK3_GAME_CHARACTER_DATA_MGR_H
