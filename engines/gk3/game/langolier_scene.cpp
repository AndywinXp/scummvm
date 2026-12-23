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
#include "gk3/game/action_mgr.h"
#include "gk3/game/langolier_scene.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"

namespace Gk3 {

LangolierScene::LangolierScene() : Scene() {
}

LangolierScene::LangolierScene(int dynamicCtor) : Scene(dynamicCtor) {
}

LangolierScene::~LangolierScene() {
}

LangolierScene *LangolierScene::createInstance() {
	return new LangolierScene(0);
}

bool LangolierScene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	Common::String floorName = g_engine->getApp()->getStageMgr()->getStage()->getFloorName();
	if (floorName.equalsIgnoreCase(*modelName)) {
		g_engine->getApp()->getActionMgr()->playSheepFunction("glb_all", "FloorClick$", false, nullptr);
		return true;
	}

	return false;
}

} // End of namespace Gk3
