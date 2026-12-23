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
#include "gk3/engine/g_render_options.h"
#include "gk3/events/action_event.h"
#include "gk3/game/actor.h"
#include "gk3/game/generics.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/host/registry.h"
#include "gk3/sound/sound_resource.h"

namespace Gk3 {

int Generics::set2xLightingEnabled(int enabled) {
	GRenderOptions *renderOptions = g_engine->getRenderOptions();
	uint32 flags = renderOptions->getFlags();

	if (enabled)
		flags |= 2;
	else
		flags &= ~2u;

	renderOptions->setFlags(flags);
	return 0;
}

int Generics::setIncrementalRenderingEnabled(int enabled) {
	g_engine->setIncrementalRendering(enabled != 0, true);
	return 0;
}

int Generics::getGamma(float *out) {
	*out = g_engine->getRenderOptions()->getGamma();
	return 0;
}

int Generics::getLight2xMax(float *out) {
	*out = g_engine->getRenderOptions()->getMaxLighting2x();
	return 0;
}

int Generics::setGamma(float gamma, bool force, bool storeInRegistry) {
	if (gamma < 0.5 || gamma > 4.0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Gamma level of %f is out of range. Must be between %f and %f", gamma, 0.5, 4.0);

		return 1;
	}

	if (g_engine->isSoftwareRenderer() || g_engine->hasGammaControl()) {
		g_engine->getRenderOptions()->setGamma(gamma, force);

		if (storeInRegistry)
			g_engine->getRegistry()->setGamma(gamma);

		Gk3Engine::sendEventToInterface(ActionEvent::create(1130));
	}

	return 0;
}

int Generics::setLight2xMax(float max) {
	g_engine->getRenderOptions()->setMaxLighting2x(max);
	return 0;
}

int Generics::setMipMapLodBias(float bias) {
	if (g_engine->isHardwareRenderer())
		warning("Generics::setMipMapLodBias(): the hardware renderer is not available yet");

	return 0;
}

int Generics::setAutoSmoothingCallback(GModel *model, void *argument) {
	model->setAutoSmoothing(argument != nullptr);
	return 1;
}

int Generics::setModelAutoSmoothing(uint8 enable) {
	g_engine->forEachModel(setAutoSmoothingCallback, (void *)(uintptr)enable);
	return 0;
}

int Generics::setModelShadeMode(const char *mode) {
	int shadeMode;

	if (Gk3Engine::parseModelShadeMode(mode, &shadeMode)) {
		g_engine->getRenderOptions()->setModelShadeMode(shadeMode);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: invalid model shade mode '%s'", mode);

	return 1;
}

int Generics::setRenderFlat() {
	g_engine->getRenderOptions()->setSceneShadeMode(3);
	g_engine->getRenderOptions()->setModelShadeMode(3);
	return 0;
}

int Generics::setRenderFull() {
	g_engine->getRenderOptions()->setSceneShadeMode(4);
	g_engine->getRenderOptions()->setModelShadeMode(5);
	return 0;
}

int Generics::setRenderShaded() {
	g_engine->getRenderOptions()->setSceneShadeMode(3);
	g_engine->getRenderOptions()->setModelShadeMode(5);
	return 0;
}

int Generics::setRenderWireframe() {
	g_engine->getRenderOptions()->setSceneShadeMode(1);
	g_engine->getRenderOptions()->setModelShadeMode(2);
	return 0;
}

int Generics::setRenderWireframeNoFill() {
	g_engine->getRenderOptions()->setSceneShadeMode(1);
	g_engine->getRenderOptions()->setModelShadeMode(1);
	return 0;
}

int Generics::setSceneShadeMode(const char *mode) {
	int shadeMode;

	if (Gk3Engine::parseSceneShadeMode(mode, &shadeMode)) {
		g_engine->getRenderOptions()->setSceneShadeMode(shadeMode);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: invalid scene shade mode '%s'", mode);

	return 1;
}

int Generics::setShadowTypeNone() {
	g_engine->setShadowType(0, 0);
	return 0;
}

int Generics::setShadowTypeBlobby() {
	int texture = g_engine->loadTexture("shadow", 1, 1, 2);

	g_engine->setShadowType(1, texture);
	return 0;
}

int Generics::setShadowTypeModel() {
	g_engine->setShadowType(2, 0);
	return 0;
}

int Generics::setSurfaceQuality(int quality) {
	if (quality != 0 && quality != 1 && quality != 2) {
		if (Gk3Engine::isDeveloperMode())
			warning("Illegal surface quality: %d", quality);

		return 1;
	}

	if (quality != g_engine->getRenderOptions()->getSurfaceQuality()) {
		g_engine->getRegistry()->setSurfaceQuality(quality);
		g_engine->getRenderOptions()->setSurfaceQuality(quality);

		Scene *scene = g_engine->getCurrentScene();
		if (scene) {
			const StdDeque<Actor *> &actors = scene->getSceneData()->getActors();
			for (uint32 i = 0; i < actors.size(); i++) {
				if (actors[i])
					actors[i]->createFace();
			}
		}
	}

	return 0;
}

int Generics::unloadAll() {
	unloadAllAnimations();
	unloadAllModels();
	unloadAllScenes();
	unloadAllSounds();
	unloadAllSprites();
	unloadAllTextures();
	return 0;
}

int Generics::unloadAllAnimations() {
	g_engine->unloadUnlockedAnims();
	return 0;
}

int Generics::unloadAllModels() {
	g_engine->unloadUnlockedModels();
	return 0;
}

int Generics::unloadAllScenes() {
	g_engine->unloadUnlockedScenes();
	return 0;
}

int Generics::unloadAllSounds() {
	if (g_engine->getSoundMgr())
		SoundResource::purgeUnused();

	return 0;
}

int Generics::unloadAllSprites() {
	g_engine->unloadUnreferencedSprites();
	return 0;
}

int Generics::unloadAllTextures() {
	g_engine->unloadAllTextures();
	return 0;
}

int Generics::unloadAnimation(const char *name) {
	int handle = Gk3Engine::getAnimationHandleByName(name, -1);
	if (handle) {
		g_engine->unloadAnimIfUnlocked(handle);
		return 0;
	}

	return 1;
}

int Generics::unloadModel(const char *name) {
	int handle = Gk3Engine::getModelHandleByName(name);
	if (handle) {
		g_engine->unloadModel(handle);
		return 0;
	}

	return 1;
}

int Generics::unloadScene(const char *name) {
	int handle = Gk3Engine::getSceneHandleByName(name, true);
	if (handle) {
		g_engine->unloadSceneIfUnlocked(handle);
		return 0;
	}

	return 1;
}

int Generics::unloadSound(const char *name) {
	return 0;
}

int Generics::unloadSprite(const char *name) {
	int handle = Gk3Engine::getSpriteHandleByName(name);
	if (handle) {
		g_engine->unloadSpriteIfUnused(handle);
		return 0;
	}

	return 1;
}

int Generics::unloadTexture(const char *name) {
	int handle = Gk3Engine::getTextureHandleByName(name);
	if (handle) {
		g_engine->unloadTexture(handle);
		return 0;
	}

	return 1;
}

int Generics::saveSprite(const char *spriteName, const char *fileName) {
	if (Gk3Engine::isDeveloperMode())
		warning("Saving sprite '%s' to %s...", spriteName, fileName);

	int sprite = g_engine->getSprite(spriteName, 0, 0);
	if (g_engine->saveSpriteToFile(sprite, fileName, 0))
		return 0;

	if (Gk3Engine::isDeveloperMode())
		warning("Unable to save sprite");

	return 1;
}

int Generics::saveTexture(const char *textureName, int surfaceIndex, const char *fileName) {
	int result = 1;
	int handle = g_engine->loadTexture(textureName, 0, 1, 2);
	GTexture *texture = g_engine->getTexture(handle);
	if (!texture) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/use texture");

		return result;
	}

	if (surfaceIndex == -1) {
		Common::String baseName = fileName;
		uint32 dot = baseName.rfind('.');
		if (dot != Common::String::npos)
			baseName.erase(dot);

		result = 0;
		texture->touch();

		int count = texture->getSurfaceCount();
		for (int i = 0; i < count; i++) {
			Common::String path = Common::String::format("%s_%03d.bmp", baseName.c_str(), i);
			if (!texture->getSurface(i)->save(path.c_str(), 2, 1)) {
				if (Gk3Engine::isDeveloperMode())
					warning("Unable to save texture %s surface %d", textureName, i);

				result = 1;
				break;
			}
		}
	} else {
		texture->touch();

		if (surfaceIndex < 0 || surfaceIndex > texture->getSurfaceCount() - 1) {
			texture->touch();

			if (Gk3Engine::isDeveloperMode())
				warning("Texture surface index of %d is out of range. Max texture index is %d", surfaceIndex, texture->getSurfaceCount() - 1);
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Saving texture '%s' surface %d to %s...", textureName, surfaceIndex, fileName);

			if (texture->getSurface(surfaceIndex)->save(fileName, 2, 1))
				return 0;

			if (Gk3Engine::isDeveloperMode())
				warning("Unable to save texture");
		}
	}

	return result;
}

int Generics::setMemoryLimits(int bytesPhysicalMemory, int surfacePercent, int softwareCachePercent) {
	g_engine->setMemoryLimits(bytesPhysicalMemory, surfacePercent, softwareCachePercent);
	return 0;
}

int Generics::dumpLoadedSurfaceObjects() {
	g_engine->dumpLoadedObjects();
	return 0;
}

} // End of namespace Gk3
