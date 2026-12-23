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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/vec4.h"
#include "gk3/config/config_file.h"
#include "gk3/game/character_data.h"
#include "gk3/game/character_data_mgr.h"

namespace Gk3 {

CharacterData::CharacterData() : hipAxesMeshIndex(0), hipAxesGroupIndex(0), hipAxesPointIndex(0), lShoeAxesMeshIndex(0), lShoeAxesGroupIndex(0), lShoeAxesPointIndex(0), rShoeAxesMeshIndex(0), rShoeAxesGroupIndex(0), rShoeAxesPointIndex(0), headMeshIndex(-1), walkerHeight(0.0f), shoeThickness(0.0f), soundMinDistance(0.0f), soundMaxDistance(0.0f), startTurnRightFrame(0), blinkMin(0), blinkMore(0), blinkMax(0), mouthCoordinate(0, 0), eyeCoordinate(0, 0) {
	headFov = Vec4::zero;
	headComfortableFov = Vec4::zero;
}

CharacterDataMgr::CharacterDataMgr() {
}

CharacterDataMgr::~CharacterDataMgr() {
}

void CharacterDataMgr::load() {
	loadCharacters();
	loadFaces();
}

bool CharacterDataMgr::matchesModelName(const RefPtr<CharacterData> &character, const char *name) {
	return Gk3Engine::stringsEqualIgnoreCase(character->modelName.c_str(), name);
}

int32 CharacterDataMgr::findCharacterByModelName(const Common::Array<RefPtr<CharacterData> > &characters, const char *name) {
	for (uint i = 0; i < characters.size(); i++) {
		if (matchesModelName(characters[i], name))
			return (int32)i;
	}

	return (int32)characters.size();
}

RefPtr<CharacterData> CharacterDataMgr::findCharacter(const char *name) {
	int32 index = findCharacterByModelName(_characters, name);
	if (index == (int32)_characters.size())
		return RefPtr<CharacterData>();

	return _characters[index];
}

RefPtr<FaceData> CharacterDataMgr::findFace(const char *name) {
	CharacterFaceMap::iterator face = _faces.find(Common::String(name));
	if (face == _faces.end()) {
		RefPtr<CharacterData> character = findCharacter(name);
		if (character.get() && !Gk3Engine::stringsEqualIgnoreCase(character->baseName.c_str(), name))
			face = _faces.find(character->baseName);
	}

	if (face == _faces.end())
		return RefPtr<FaceData>();

	return face->second;
}

void CharacterDataMgr::loadCharacters() {
	ConfigFile sections("characters.txt", "characters");
	if (!sections.load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read 'characters.txt'.");

		return;
	}

	Common::Array<Common::String> names;

	sections.getSectionNames(&names);

	if (names.size() == 0 && Gk3Engine::isDeveloperMode())
		warning("Error reading characters.txt.");

	for (uint i = 0; i < names.size(); i++) {
		if (names[i].size() == 0)
			continue;

		sections.setSection(names[i].c_str());

		RefPtr<CharacterData> character(new CharacterData());
		CharacterData *data = character.get();

		data->modelName = sections.getString("ModelName", names[i].c_str());
		data->baseName = sections.getString("BaseName", data->modelName.c_str());
		data->mouthName = sections.getString("MouthName", data->baseName.c_str());
		data->hipAxesMeshIndex = sections.getInt("HipAxesMeshIndex", 0);
		data->hipAxesGroupIndex = sections.getInt("HipAxesGroupIndex", 0);
		data->hipAxesPointIndex = sections.getInt("HipAxesPointIndex", 0);
		data->lShoeAxesMeshIndex = sections.getInt("LShoeAxesMeshIndex", 0);
		data->lShoeAxesGroupIndex = sections.getInt("LShoeAxesGroupIndex", 0);
		data->lShoeAxesPointIndex = sections.getInt("LShoeAxesPointIndex", 0);
		data->rShoeAxesMeshIndex = sections.getInt("RShoeAxesMeshIndex", 0);
		data->rShoeAxesGroupIndex = sections.getInt("RShoeAxesGroupIndex", 0);
		data->rShoeAxesPointIndex = sections.getInt("RShoeAxesPointIndex", 0);
		data->headMeshIndex = sections.getInt("HeadMeshIndex", -1);

		Vec4 defaultHeadFov;
		Vec4 fov;

		defaultHeadFov.minX = 60.0f;
		defaultHeadFov.minY = 40.0f;
		defaultHeadFov.maxX = 60.0f;
		defaultHeadFov.maxY = 40.0f;
		sections.getRectF(&fov.minX, "HeadFOV", &defaultHeadFov.minX);
		Gk3Engine::degreesToRadians4(&data->headFov, &fov);

		Vec4 headFovDegrees;
		Vec4 comfortableDefault;

		Gk3Engine::radiansToDegrees4(&headFovDegrees, &data->headFov);
		comfortableDefault = headFovDegrees * 0.75f;
		sections.getRectF(&fov.minX, "HeadComfortableFOV", &comfortableDefault.minX);
		Gk3Engine::degreesToRadians4(&data->headComfortableFov, &fov);

		data->walkerHeight = sections.getFloat("WalkerHeight", 0.0f);
		data->shoeThickness = sections.getFloat("ShoeThickness", 0.0f);
		data->soundMinDistance = sections.getFloat("SoundMinDistance", 1000000000.0f);
		data->soundMaxDistance = sections.getFloat("SoundMaxDistance", 1000000000.0f);
		data->startAnim = sections.getString("StartAnim", "");
		data->contAnim = sections.getString("ContAnim", "");
		data->stopAnim = sections.getString("StopAnim", "");
		data->startTurnRightAnim = sections.getString("StartTurnRightAnim", "");
		data->startTurnLeftAnim = sections.getString("StartTurnLeftAnim", "");
		data->startTurnRightFrame = sections.getInt("StartTurnRightFrame", 0);
		data->blinkMin = sections.getInt("BlinkMin", 0);
		data->blinkMore = sections.getInt("BlinkMore", 0);
		data->blinkMax = sections.getInt("BlinkMax", 0);

		Point zeroPoint(0, 0);

		sections.getPoint(&data->mouthCoordinate.x, "MouthCoordinate", &zeroPoint.x);
		sections.getPoint(&data->eyeCoordinate.x, "EyeCoordinate", &zeroPoint.x);
		data->shoeType = sections.getString("ShoeType", "");

		Common::String clothes = sections.getString("ClothesDefault", "");
		if (clothes.size() != 0)
			data->clothes["default"] = clothes;

		for (int timeblock = 1; timeblock <= 17; timeblock++) {
			Common::String key = Common::String("Clothes") + Gk3Engine::timeblockToCode(timeblock);

			clothes = sections.getString(key.c_str(), "");
			if (clothes.size() != 0)
				data->clothes[key] = clothes;
		}

		_characters.push_back(character);
	}
}

void CharacterDataMgr::loadFaces() {
	ConfigFile sections("faces.txt", "faces");
	if (!sections.load(true))
		return;

	Common::Array<Common::String> names;

	sections.getSectionNames(&names);

	if (names.size() == 0)
		return;

	RefPtr<FaceData> defaultFace;

	if (sections.setSection("default")) {
		defaultFace.reset(new FaceData());
		defaultFace->load(&sections, RefPtr<FaceData>(), "");
	}

	FaceLoader loader(this, &sections, &_faces, defaultFace);

	for (uint i = 0; i < names.size(); i++)
		loader(names[i]);
}

Vec4 *Gk3Engine::degreesToRadians4(Vec4 *out, const Vec4 *in) {
	out->minX = (float)(in->minX * 0.017453292);
	out->minY = (float)(in->minY * 0.017453292);
	out->maxX = (float)(in->maxX * 0.017453292);
	out->maxY = (float)(in->maxY * 0.017453292);
	return out;
}

Vec4 *Gk3Engine::radiansToDegrees4(Vec4 *out, const Vec4 *in) {
	out->minX = (float)(in->minX * 57.295776);
	out->minY = (float)(in->minY * 57.295776);
	out->maxX = (float)(in->maxX * 57.295776);
	out->maxY = (float)(in->maxY * 57.295776);
	return out;
}

} // End of namespace Gk3
