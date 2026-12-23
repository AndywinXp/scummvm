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
#include "gk3/graphics/viewport.h"
#include "gk3/host/registry.h"

namespace Gk3 {

void Gk3Engine::onSceneChanged(int redraw) {
	if (!_ignoreSceneChanged && _currentScene)
		_currentScene->onGraphicsSceneChanged();
}

bool Gk3Engine::swapIgnoreSceneChanged(bool ignore) {
	bool previous = _ignoreSceneChanged;

	_ignoreSceneChanged = ignore;
	return previous;
}

bool Gk3Engine::getIncrementalRendering() const {
	return _incrementalRendering;
}

void Gk3Engine::setIncrementalRendering(bool enable, bool saveToIni) {
	if (_incrementalRendering != enable) {
		_incrementalRendering = enable;

		if (_currentScene)
			_currentScene->setIncrementalRendering(enable);
	}

	if (saveToIni)
		getRegistry()->setIncrementalRendering(_incrementalRendering);
}

void Gk3Engine::setRedrawFrames(int32 frames) {
	if (_redrawFramesLeft < frames)
		_redrawFramesLeft = frames;
}

void Gk3Engine::updateAllModelLights() {
	forEachModel(Viewport::updateModelLightFromFloor, nullptr);
}

bool Gk3Engine::snapPointToFloor(Vec3 *point, uint32 *colorBytes) {
	return _currentScene->snapPointToFloor(point, colorBytes);
}

} // End of namespace Gk3
