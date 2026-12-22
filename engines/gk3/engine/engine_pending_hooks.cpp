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
#include "gk3/graphics/g_vertex.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

void Gk3Engine::onSceneChanged(int redraw) {
}

int Gk3Engine::getNotifyHandle() const {
	return 0;
}

GSoundMgr *Gk3Engine::getSoundMgr() const {
	return _soundMgr;
}

void Gk3Engine::beginSceneHardware() {
	warning("Gk3Engine::beginSceneHardware(): the hardware renderer is not available");
}

void Gk3Engine::endSceneHardware() {
	warning("Gk3Engine::endSceneHardware(): the hardware renderer is not available");
}

void Gk3Engine::drawFacesHardware(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors, bool shadowPass) {
	warning("Gk3Engine::drawFacesHardware(): the hardware renderer is not available");
}

void Gk3Engine::drawWireLineHardware(GVertex *vertices, int32 count) {
	warning("Gk3Engine::drawWireLineHardware(): the hardware renderer is not available");
}

} // End of namespace Gk3
