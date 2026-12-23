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

#include "gk3/gk3.h"
#include "gk3/config/config_file.h"
#include "gk3/game/character_data.h"
#include "gk3/game/character_data_mgr.h"
#include "gk3/game/face_data.h"
#include "gk3/game/face_loader.h"

namespace Gk3 {

FaceLoader::FaceLoader(CharacterDataMgr *characterMgr, ConfigFile *config, CharacterFaceMap *faceMap, const RefPtr<FaceData> &defaultFace) : _characterMgr(characterMgr), _config(config), _faceMap(faceMap), _defaultFace(defaultFace) {
}

void FaceLoader::operator()(const Common::String &sectionName) {
	if (sectionName.size() == 0)
		return;

	if (Gk3Engine::stringsEqualIgnoreCase(sectionName.c_str(), "default"))
		return;

	if (!_config->setSection(sectionName.c_str()))
		return;

	Common::String key = sectionName;
	RefPtr<CharacterData> character = _characterMgr->findCharacter(sectionName.c_str());
	if (character.get())
		key = character->baseName;

	RefPtr<FaceData> face(new FaceData());

	face->load(_config, _defaultFace, key.c_str());
	(*_faceMap)[sectionName] = face;
}

} // End of namespace Gk3
