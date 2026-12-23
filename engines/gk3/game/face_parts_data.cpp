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
#include "gk3/base/point.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config_file.h"
#include "gk3/game/character_data.h"
#include "gk3/game/character_data_mgr.h"
#include "gk3/game/face_data.h"
#include "gk3/game/face_eyelids_data.h"
#include "gk3/game/face_eyes_data.h"
#include "gk3/game/face_forehead_data.h"
#include "gk3/game/face_loader.h"
#include "gk3/game/face_mouth_data.h"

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

FaceEyesData::FaceEyesData() {
	reset();
}

void FaceEyesData::reset() {
	leftEyeName.clear();
	rightEyeName.clear();
	leftEyeOffset = Point(0, 0);
	rightEyeOffset = Point(0, 0);
	leftEyeBias = Vec2::zero;
	rightEyeBias = Vec2::zero;
	maxLookDistance = Vec2::zero;
	jitterFrequency = Point(0, 0);
	maxJitterDistance = Point(0, 0);
	eyeFieldOfView = Vec2::zero;
	eyeShortFieldOfView = Vec2::zero;
	eyeSeparation = 0.0f;
	headRadius = 0.0f;
	headCenterOffset = Vec3::zero;
}

void FaceEyesData::load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name) {
	const FaceEyesData *base = nullptr;

	if (defaults.get())
		base = &defaults->eyes;

	if (base)
		leftEyeName = config->getString("Left Eye Name", base->leftEyeName.c_str());
	else
		leftEyeName = config->getString("Left Eye Name", "");

	if (base)
		rightEyeName = config->getString("Right Eye Name", base->rightEyeName.c_str());
	else
		rightEyeName = config->getString("Right Eye Name", "");

	Point zeroPoint(0, 0);

	config->getPoint(&leftEyeOffset.x, "Left Eye Offset", &zeroPoint.x);
	config->getPoint(&rightEyeOffset.x, "Right Eye Offset", &zeroPoint.x);
	config->getPointF(&leftEyeBias.x, "Left Eye Bias", &Vec2::zero.x);
	config->getPointF(&rightEyeBias.x, "Right Eye Bias", &Vec2::zero.x);

	Vec2 defaultMaxLookDistance;

	defaultMaxLookDistance.x = 2.0f;
	defaultMaxLookDistance.y = 2.0f;

	if (base)
		config->getPointF(&maxLookDistance.x, "Max Look Distance", &base->maxLookDistance.x);
	else
		config->getPointF(&maxLookDistance.x, "Max Look Distance", &defaultMaxLookDistance.x);

	Point defaultMaxJitterDistance(2, 2);

	if (base)
		config->getPoint(&maxJitterDistance.x, "Max Jitter Distance", &base->maxJitterDistance.x);
	else
		config->getPoint(&maxJitterDistance.x, "Max Jitter Distance", &defaultMaxJitterDistance.x);

	Vec2 fieldOfView;

	if (base) {
		fieldOfView.y = (float)(base->eyeFieldOfView.y * 57.295776);
		fieldOfView.x = (float)(base->eyeFieldOfView.x * 57.295776);
	} else {
		fieldOfView.x = 120.0f;
		fieldOfView.y = 90.0f;
	}

	Vec2 loaded;

	config->getPointF(&loaded.x, "Eye Field Of View", &fieldOfView.x);
	eyeFieldOfView.y = (float)(loaded.y * 0.017453292);
	eyeFieldOfView.x = (float)(loaded.x * 0.017453292);

	Vec2 shortFieldOfView;
	double degreesY = eyeFieldOfView.y * 57.295776;
	double degreesX = eyeFieldOfView.x * 57.295776;

	shortFieldOfView.x = (float)((float)degreesX * 0.75);
	shortFieldOfView.y = (float)((float)degreesY * 0.75);
	config->getPointF(&loaded.x, "Eye Short Field Of View", &shortFieldOfView.x);
	eyeShortFieldOfView.y = (float)(loaded.y * 0.017453292);
	eyeShortFieldOfView.x = (float)(loaded.x * 0.017453292);

	if (base)
		eyeSeparation = config->getFloat("Eye Separation", base->eyeSeparation);
	else
		eyeSeparation = config->getFloat("Eye Separation", 2.5f);

	if (base)
		headRadius = config->getFloat("Head Radius", base->headRadius);
	else
		headRadius = config->getFloat("Head Radius", 4.0f);

	if (base)
		config->getVector3(&headCenterOffset.x, "Head Center Offset", &base->headCenterOffset.x);
	else
		config->getVector3(&headCenterOffset.x, "Head Center Offset", &Vec3::zero.x);

	Point defaultJitterFrequency(1000, 4000);

	if (base)
		config->getPoint(&jitterFrequency.x, "Jitter Frequency", &base->jitterFrequency.x);
	else
		config->getPoint(&jitterFrequency.x, "Jitter Frequency", &defaultJitterFrequency.x);
}

int32 FaceEyesData::getRandomJitterDelay() const {
	int32 y = jitterFrequency.y;
	int32 x = jitterFrequency.x;
	return x + (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(y - x + 1));
}

FaceEyelidsData::FaceEyelidsData() : eyelidsOffset(0, 0), totalBlinkWeight(0), blinkFrequency(0, 0) {
}

void FaceEyelidsData::reset() {
	eyelidsName.clear();
	eyelidsOffset = Point(0, 0);
	eyelidsBlitFx = BlitFx();
	blinkAnims.clear();
	totalBlinkWeight = 0;
	blinkFrequency = Point(0, 0);
}

void FaceEyelidsData::load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name) {
	Common::String defaultName = Common::String(name) + "_EYELIDS";
	Point zeroPoint(0, 0);

	eyelidsName = config->getString("Eyelids Name", defaultName.c_str());
	config->getPoint(&eyelidsOffset.x, "Eyelids Offset", &zeroPoint.x);
	config->getBlitFx(&eyelidsBlitFx, "Eyelids ");

	Point defaultBlinkFrequency(5000, 12000);

	if (defaults.get())
		config->getPoint(&blinkFrequency.x, "Blink Frequency", &defaults->eyelids.blinkFrequency.x);
	else
		config->getPoint(&blinkFrequency.x, "Blink Frequency", &defaultBlinkFrequency.x);

	totalBlinkWeight = 0;

	Common::String anims = config->getString("Blink Anims", "");
	if (anims.size() != 0) {
		StringTokenizer tokenizer(",", anims.c_str(), false);
		Common::String animName;
		int32 weight;
		bool ok = false;
		while (tokenizer.getToken(&animName, true) && tokenizer.getInt(&weight, &ok) && ok) {
			totalBlinkWeight += weight;
			blinkAnims.push_back(Common::Pair<Common::String, int32>(animName, totalBlinkWeight));
		}
	}
}

Common::String FaceEyelidsData::pickBlinkAnim() const {
	Common::String result;
	int32 pick = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(totalBlinkWeight + 1));

	for (uint i = 0; i < blinkAnims.size(); i++) {
		if (pick <= blinkAnims[i].second) {
			result = blinkAnims[i].first;
			break;
		}
	}

	return result;
}

int32 FaceEyelidsData::getRandomBlinkDelay() const {
	int32 y = blinkFrequency.y;
	int32 x = blinkFrequency.x;
	return x + (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(y - x + 1));
}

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
