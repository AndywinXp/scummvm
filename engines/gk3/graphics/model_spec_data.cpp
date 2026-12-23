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
#include "gk3/game/generics.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/model_diffs.h"
#include "gk3/graphics/model_group.h"
#include "gk3/graphics/model_spec.h"
#include "gk3/graphics/model_type_registry.h"
#include "gk3/interface/app.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

ModelSpec::ModelSpec() {
	noun = 0;
	type = 4;
	verb = 0;
	hidden = false;
	fixedLight = false;
	fullLight = Vec3::huge;
	ambientRange = -1.0f;
	swAmbientRange = -1.0f;
	shadow = false;
}

bool ModelSpec::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;
	const int defaultType = 4;
	const int defaultVerb = 0;
	const bool defaultFalse = false;
	const float defaultZeroFloat = 0.0f;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "model", &model);

	if (!persist->persistNounText("noun", &noun, &defaultNoun))
		result = false;

	if (!persist->persistModelObjectType("type", &type, &defaultType))
		result = false;

	if (!persist->persistVerbText("verb", &verb, &defaultVerb))
		result = false;

	if (!Persist::persistBool(persist, "hidden", &hidden))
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

	if (!Persist::persistString(persist, "gasFile", &gasFile))
		result = false;

	persist->endObject();
	return result;
}

bool ModelSpec::preload() {
	if (!model.empty())
		g_engine->findOrCreateModelHandle(model.c_str(), -1, 1);

	if (!shadowTexture.empty())
		g_engine->loadTexture(shadowTexture.c_str(), 1, 1, 2);

	if (!initAnim.empty())
		g_engine->loadAnimHandle(initAnim.c_str(), -1, 1);

	if (!gasFile.empty())
		g_engine->getApp()->getGenerics()->preloadFile(gasFile.c_str(), "");

	return true;
}

bool ModelSpec::operator==(const ModelSpec &other) const {
	return model.compareToIgnoreCase(other.model) == 0;
}

bool ModelDiffs::persist(Persist *persist, const char *name) {
	const uint32 defaultZeroUnsigned = 0;

	persist->enterState4(name);

	bool result = Persist::persistHexValue(persist, "mModelDiffs", &flags, &defaultZeroUnsigned);

	PersistScope scope(persist, "mMeshes", kScopeNone);
	int32 count = meshes.size();
	Common::String countKey = scope.getName() + "-count";
	bool meshesResult = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("ModelDiffs::persist(): negative mesh count %d", count);
		count = 0;
	}

	meshes.resize(count);

	bool elementsResult = true;

	for (int32 i = 0; i < count; i++) {
		Common::String key = scope.getName() + Gk3Engine::toString(i);

		if (!meshes[i].persist(persist, key.c_str()))
			elementsResult = false;
	}

	if (!elementsResult)
		meshesResult = false;

	if (!meshesResult)
		result = false;

	persist->leaveState4();
	return result;
}

bool ModelGroup::persist(Persist *persist, const char *objectName) {
	persist->enterState4(objectName);

	bool result = Persist::persistString(persist, "groupName", &name);

	if (!persist->serializeStringVector("groupModelList", &modelNames, 2))
		result = false;

	persist->leaveState4();
	return result;
}

ModelTypeRegistry::ModelTypeRegistry() : hasDefaultType(false), defaultType(-1) {
}

GModel *ModelTypeRegistry::create(const char *name, int type, int persistConstructor) {
	int wantedType = type;

	if (type == -1) {
		if (!hasDefaultType)
			return new GModel(name, -1);

		wantedType = defaultType;
	}

	for (uint32 i = 0; i < creators.size(); i++) {
		if (creators[i].type == wantedType) {
			GModel *model = creators[i].create(name, wantedType, persistConstructor != 0);

			if (model)
				return model;

			break;
		}
	}

	return new GModel(name, -1);
}

} // End of namespace Gk3
