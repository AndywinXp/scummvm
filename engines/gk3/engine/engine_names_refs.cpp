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
#include "gk3/anim/g_anim.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_scene.h"

namespace Gk3 {

Common::String Gk3Engine::formatModelRef(const GModel *model) {
	Common::String result;

	if (model)
		result = Common::String(model->getName()) + "/" + toString(model->getType());

	return result;
}

Common::String Gk3Engine::formatAnimRef(const GAnim *anim) {
	Common::String result;

	if (anim)
		result = Common::String(anim->getName()) + "/" + toString(anim->getFactoryId());

	return result;
}

Common::String Gk3Engine::modelHandleToStringVia(int handle) {
	GModel *model = nullptr;

	if (handle != 0)
		model = g_engine->getModel(handle);

	return formatModelRef(model);
}

Common::String Gk3Engine::animHandleToStringVia(int handle) {
	GAnim *anim = nullptr;

	if (handle != 0)
		anim = g_engine->getAnim(handle);

	return formatAnimRef(anim);
}

bool Gk3Engine::parseModelRef(const char *text, int *handle) {
	*handle = 0;

	if (*text == '\0')
		return true;

	const char *start = text;

	if (skipPastChar(&text, '/')) {
		int32 type = -1;
		const char *nameEnd = text - 1;

		if (text > start && fromString(text, &type)) {
			Common::String name(start, nameEnd);

			*handle = g_engine->findOrCreateModelHandle(name.c_str(), type, 0);
		}
	}

	return *handle != 0;
}

bool Gk3Engine::parseAnimRef(const char *text, int *handle) {
	*handle = 0;

	if (*text == '\0')
		return true;

	const char *start = text;

	if (skipPastChar(&text, '/')) {
		int32 type = -1;
		const char *nameEnd = text - 1;

		if (text > start && fromString(text, &type)) {
			Common::String name(start, nameEnd);

			*handle = g_engine->loadAnimHandle(name.c_str(), type, 0);
		}
	}

	return *handle != 0;
}

Common::String Gk3Engine::modelToString(void *model) {
	return formatModelRef(static_cast<GModel *>(model));
}

bool Gk3Engine::modelFromString(const char *text, void **model) {
	int handle = 0;

	*model = nullptr;

	if (!parseModelRef(text, &handle))
		return false;

	if (handle != 0)
		*model = g_engine->getModel(handle);

	return true;
}

Common::String Gk3Engine::animToString(void *anim) {
	return formatAnimRef(static_cast<GAnim *>(anim));
}

bool Gk3Engine::animFromString(const char *text, void **anim) {
	int handle = 0;

	*anim = nullptr;

	if (!parseAnimRef(text, &handle))
		return false;

	if (handle != 0)
		*anim = g_engine->getAnim(handle);

	return true;
}

Common::String Gk3Engine::modelHandleToString(int handle) {
	return modelHandleToStringVia(handle);
}

bool Gk3Engine::modelHandleFromString(const char *text, int *handle) {
	return parseModelRef(text, handle);
}

Common::String Gk3Engine::animHandleToString(int handle) {
	return animHandleToStringVia(handle);
}

bool Gk3Engine::animHandleFromString(const char *text, int *handle) {
	return parseAnimRef(text, handle);
}

const char *Gk3Engine::sceneHandleToName(int handle) {
	if (handle == 0)
		return "";

	GScene *scene = g_engine->getScene(handle);
	if (!scene) {
		warning("Gk3Engine::sceneHandleToName(): handle %d has no scene", handle);
		return "";
	}

	return scene->getName();
}

bool Gk3Engine::sceneHandleFromName(const char *name, uint32 *handle) {
	if (*name == '\0') {
		*handle = 0;
		return true;
	}

	*handle = g_engine->loadSceneHandle(name, 0);
	return *handle != 0;
}

} // End of namespace Gk3
