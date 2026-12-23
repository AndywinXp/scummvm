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
#include "gk3/game/model_visibility_scope.h"

namespace Gk3 {

ModelVisibilityScope::ModelVisibilityScope() {
}

ModelVisibilityScope::~ModelVisibilityScope() {
	for (uint32 i = 0; i < _saved.size(); i++)
		g_engine->setModelVisible(_saved[i].first, _saved[i].second != 0);

	_saved.clear();
}

void ModelVisibilityScope::set(int model, bool visible, bool force) {
	int wasVisible = g_engine->isModelVisible(model);
	if (force || wasVisible != (int)visible) {
		g_engine->setModelVisible(model, visible);
		_saved.push_back(Common::Pair<int, int>(model, wasVisible));
	}
}

} // End of namespace Gk3
