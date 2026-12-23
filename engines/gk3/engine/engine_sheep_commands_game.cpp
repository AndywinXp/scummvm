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
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/persist/game_saver.h"
#include "gk3/persist/persist_header.h"
#include "gk3/sheep/sheep_call.h"
#include "gk3/sheep/sheep_value.h"

namespace Gk3 {

int Gk3Engine::sheepCallEnableSurfFlags(SheepCall *call) {
	SceneData *sceneData = Generics::getCurrentSceneData("Gk3Engine::sheepCallEnableSurfFlags");
	if (!sceneData)
		return 1;

	GScene *scene = g_engine->getScene(sceneData->getGraphicsScene());

	scene->enableSurfFlags(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue);
	return 0;
}

int Gk3Engine::sheepCallSetChromeTexture(SheepCall *call) {
	SceneData *sceneData = Generics::getCurrentSceneData("Gk3Engine::sheepCallSetChromeTexture");
	if (!sceneData)
		return 1;

	GScene *scene = g_engine->getScene(sceneData->getGraphicsScene());

	scene->setChromeTexture(call->args[0].stringValue);
	return 0;
}

int Gk3Engine::sheepCallBlitThumbnail(SheepCall *call) {
	const char *saveFileName = call->args[0].stringValue;
	Common::String path = GameSaver::makeSaveFilePath(saveFileName);
	PersistHeader header;

	if (header.loadFromFile(path.c_str())) {
		GSprite *thumbnail = header.getThumbnail();
		if (!thumbnail) {
			warning("Gk3Engine::sheepCallBlitThumbnail(): the save file '%s' has no thumbnail", saveFileName);
			return 1;
		}

		Point position(call->args[1].intValue, call->args[2].intValue);

		g_engine->getSpriteObject(g_engine->getPrimarySprite())->blit(thumbnail, &position, nullptr, nullptr);
		return 0;
	}

	if (isDeveloperMode())
		warning("Not a valid save file: '%s'", saveFileName);

	return 1;
}

} // End of namespace Gk3
