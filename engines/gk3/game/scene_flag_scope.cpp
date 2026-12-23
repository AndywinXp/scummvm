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
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/scene_flag_scope.h"

namespace Gk3 {

SceneFlagScope::SceneFlagScope() {
	_sceneHandle = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();
}

SceneFlagScope::SceneFlagScope(const char *name, int visible, int force) {
	_sceneHandle = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();
	set(name, visible, force);
}

SceneFlagScope::~SceneFlagScope() {
	for (uint32 i = 0; i < _savedVisibility.size(); i++)
		g_engine->setSceneModelVisible(_sceneHandle, _savedVisibility[i].first.c_str(), _savedVisibility[i].second);
}

void SceneFlagScope::set(const char *name, int visible, int force) {
	int old = g_engine->isSceneModelVisible(_sceneHandle, name);
	if (force || old != (uint8)visible) {
		g_engine->setSceneModelVisible(_sceneHandle, name, (uint8)visible);
		_savedVisibility.push_back(Common::Pair<Common::String, int>(name, old));
	}
}

} // End of namespace Gk3
