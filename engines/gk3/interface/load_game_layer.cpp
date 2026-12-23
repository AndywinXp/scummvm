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
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/load_game_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

LoadGameLayer::LoadGameLayer() : LoadSaveLayer(0) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("LoadLayer");
}

LoadGameLayer::LoadGameLayer(int dynamicCtor) : LoadSaveLayer(dynamicCtor, true) {
}

LoadGameLayer::~LoadGameLayer() {
}

LoadGameLayer *LoadGameLayer::createInstance() {
	return new LoadGameLayer(0);
}

void LoadGameLayer::serializeFieldsCallback(LoadGameLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LoadGameLayer::serializeFields(Persist *persist, int version) {
}

void LoadGameLayer::loadSelected() {
	if (_selectedNum < 0 || _selectedNum >= (int32)_entries.size()) {
		warning("LoadGameLayer::loadSelected(): there is no selected entry");
		return;
	}

	Common::String fileName = _entries[_selectedNum].fileName;

	g_engine->getApp()->getLayerMgr()->popIfTopMode1(9);
	g_engine->getApp()->getGenerics()->loadGame(fileName.c_str());
}

LoadGameLayer *Gk3Engine::getLoadGameLayer() const {
	return static_cast<LoadGameLayer *>(*_app->getLayerMgr()->getLayerSlot(9, true));
}

} // End of namespace Gk3
