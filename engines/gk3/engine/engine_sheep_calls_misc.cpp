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

#include "common/fs.h"
#include "common/path.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/config/g_config_file.h"
#include "gk3/game/generics.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/persist/game_saver.h"
#include "gk3/persist/persist_header.h"
#include "gk3/resources/path_file_mgr.h"
#include "gk3/sheep/sheep_call.h"
#include "gk3/sheep/sheep_code_cursor.h"
#include "gk3/sheep/sheep_value.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

int Gk3Engine::sheepCallDebugBreak(SheepCall *call) {
	warning("Gk3Engine::sheepCallDebugBreak(): the debugger breakpoint is not raised");
	return 0;
}

int Gk3Engine::sheepCallThrowException(SheepCall *call) {
	warning("Gk3Engine::sheepCallThrowException(): the original throws an exception that nothing handles, not thrown");
	return 0;
}

int Gk3Engine::sheepCallLockup(SheepCall *call) {
	int32 now = (int32)g_system->getMillis();
	int32 end = (int32)((uint32)now + (uint32)call->args[0].intValue);
	while (now < end) {
		g_system->delayMillis(1);
		now = (int32)g_system->getMillis();
	}

	return 0;
}

int Gk3Engine::sheepCallDeath(SheepCall *call) {
	warning("Gk3Engine::sheepCallDeath(): the original writes to address 0, not executed");
	return 0;
}

int Gk3Engine::sheepCallDeath2(SheepCall *call) {
	warning("Gk3Engine::sheepCallDeath2(): the original throws an exception that nothing handles, not thrown");
	return 0;
}

int Gk3Engine::sheepCallHang(SheepCall *call) {
	warning("Gk3Engine::sheepCallHang(): the original loops forever, not executed");
	return 0;
}

int Gk3Engine::sheepCallSleep(SheepCall *call) {
	int32 milliseconds = call->args[0].intValue;
	if (milliseconds < 0) {
		warning("Gk3Engine::sheepCallSleep(): the negative duration %d would sleep for about 49 days", milliseconds);
		return 0;
	}

	g_system->delayMillis((uint32)milliseconds);
	return 0;
}

int Gk3Engine::sheepCallGetTime(SheepCall *call) {
	call->result->intValue = g_engine->getLayerTime();
	return 0;
}

int Gk3Engine::sheepCallGetSystemTime(SheepCall *call) {
	call->result->intValue = g_engine->getTime();
	return 0;
}

int Gk3Engine::sheepCallGetWin32Time(SheepCall *call) {
	call->result->intValue = (int32)g_engine->getSystemTime();
	return 0;
}

int Gk3Engine::sheepCallSetGlobalSheep(SheepCall *call) {
	Layer *layer = getInterfaceMgr()->getPausingGlobalLayer();
	if (!layer) {
		warning("Gk3Engine::sheepCallSetGlobalSheep(): there is no pausing global layer");
		return 1;
	}

	call->thread->getMachine()->setOwner(layer);
	return 0;
}

int Gk3Engine::sheepCallTestConfig(SheepCall *call) {
	GConfigFile config("c:\\temp\\test.cfg");
	if (config.load(nullptr)) {
		config.setSection("Test Section");

		const char *value = config.getString("Test Key", nullptr);
		if (value) {
			if (isDeveloperMode())
				warning("Value length is %d", (int)strlen(value));
		} else if (isDeveloperMode()) {
			warning("Unable to find string in config file...");
		}
	} else if (isDeveloperMode()) {
		warning("Unable to read from file...");
	}

	return 0;
}

int Gk3Engine::sheepCallOpenFile(SheepCall *call) {
	Common::SeekableReadStream *stream = Common::FSNode(Common::Path(PathFileMgr::resolveCase(call->args[0].stringValue, nullptr))).createReadStream();

	if (stream)
		g_engine->_openedFiles.push_back(stream);

	return 0;
}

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
