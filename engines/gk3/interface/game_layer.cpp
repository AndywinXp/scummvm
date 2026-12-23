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

#include "common/keyboard.h"

#include "gk3/gk3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/dev/dev_control.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GameLayer::GameLayer() : Layer(g_engine->getScreenRect()), _center(nullptr) {
	setVisible(true);
	addChildFirst(g_engine->getApp()->getLayerMgr()->getCaptionMgr(), false);
	addEventHandlerFirst(RCBarPopper::getInstance(), false);
}

GameLayer::GameLayer(int dynamicCtor) : Layer(dynamicCtor), _center(nullptr) {
}

GameLayer::~GameLayer() {
}

GameLayer *GameLayer::createInstance() {
	return new GameLayer(0);
}

void GameLayer::serializeFieldsCallback(GameLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GameLayer::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mCenter", (void **)&_center, ClassInfo::findByName("Control"));
}

int GameLayer::onKeyDown(int key, int modifiers) {
	int result = forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
	if (!result) {
		App *app = g_engine->getApp();
		if (key == app->getInterfaceMgr()->getUITranslator()->getKeyBinding(14)) {
			StdDeque<Actor *> &actors = g_engine->getCurrentScene()->getSceneData()->getActors();
			for (uint32 i = 0; i < actors.size(); i++)
				actors[i]->getWalkerMgr()->skipToViewIfWalking();

			return 1;
		}

		if (Gk3Engine::isDeveloperMode() && key == Common::KEYCODE_TAB && app->getLayerMgr()->isTop(15))
			app->getDevControl()->toggleConstructionMode();
	}

	return result;
}

void GameLayer::setCenter(Control *center) {
	if (_center)
		removeChild(_center);

	_center = center;

	if (center)
		addChildLast(center, true);
}

} // End of namespace Gk3
