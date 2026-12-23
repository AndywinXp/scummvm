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
#include "gk3/game/actor_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ActorSpec::ActorSpec() {
	noun = 0;
	hidden = false;
	ego = false;
	fixedLight = false;
	fullLight = Vec3::huge;
	ambientRange = -1.0f;
	swAmbientRange = -1.0f;
	shadow = true;
}

bool ActorSpec::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;
	const bool defaultFalse = false;
	const float defaultZeroFloat = 0.0f;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "model", &model);

	if (!persist->persistNounText("noun", &noun, &defaultNoun))
		result = false;

	if (!Persist::persistString(persist, "posLabel", &posLabel))
		result = false;

	if (!Persist::persistString(persist, "idle", &idleAnim))
		result = false;

	if (!Persist::persistString(persist, "talk", &talkAnim))
		result = false;

	if (!Persist::persistString(persist, "listen", &listenAnim))
		result = false;

	if (!Persist::persistBool(persist, "hidden", &hidden))
		result = false;

	if (!Persist::persistBool(persist, "ego", &ego, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "fixedLight", &fixedLight, &defaultFalse))
		result = false;

	if (!Persist::persistVec3(persist, "fullLight", &fullLight, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "ambientRange", &ambientRange, &defaultZeroFloat))
		result = false;

	if (!Persist::persistValue(persist, "swAmbientRange", &swAmbientRange, &defaultZeroFloat))
		result = false;

	if (!Persist::persistBool(persist, "shadow", &shadow, &defaultFalse))
		result = false;

	if (!Persist::persistString(persist, "shadowTexture", &shadowTexture))
		result = false;

	if (!Persist::persistString(persist, "initAnim", &initAnim))
		result = false;

	persist->endObject();
	return result;
}

ModelSpec ActorSpec::toModelSpec() const {
	ModelSpec result;

	result.model = model;
	result.noun = noun;
	result.verb = 345;
	result.type = !ego;
	result.hidden = hidden;
	result.fixedLight = fixedLight;
	result.fullLight = fullLight;
	result.ambientRange = ambientRange;
	result.swAmbientRange = swAmbientRange;
	result.shadow = shadow;
	result.shadowTexture = shadowTexture;
	result.initAnim = initAnim;
	result.gasFile.clear();
	return result;
}

bool ActorSpec::preload() {
	if (!model.empty())
		g_engine->findOrCreateModelHandle(model.c_str(), -1, 1);

	if (!idleAnim.empty())
		g_engine->preloadGenericsFile(idleAnim.c_str(), "");

	if (!talkAnim.empty())
		g_engine->preloadGenericsFile(talkAnim.c_str(), "");

	if (!listenAnim.empty())
		g_engine->preloadGenericsFile(listenAnim.c_str(), "");

	if (!shadowTexture.empty())
		g_engine->loadTexture(shadowTexture.c_str(), 1, 1, 2);

	if (!initAnim.empty())
		g_engine->loadAnimHandle(initAnim.c_str(), -1, 1);

	return true;
}

bool ActorSpec::operator==(const ActorSpec &other) const {
	return model.compareToIgnoreCase(other.model) == 0;
}

} // End of namespace Gk3
