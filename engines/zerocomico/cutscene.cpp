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

#include "zerocomico/cutscene.h"

namespace ZeroComico {

void Cut::start(Cut *, ScriptInstruction *, int, int) {
}

ScriptInstruction *Cut::run(Cut *, ScriptInstruction *, int, int) {
	return nullptr;
}

CameraSystem::CameraSystem(ZeroComicoEngine *owner) : engine(owner), spotCameraPreviousValid(false), orbitCameraAngle(0.0f) {
}

int CameraSystem::updateVisibleZones() {
	return 0;
}

int CutList::clear(World *) {
	return 0;
}

void CutList::afterLoad(World *) {
}

int CutList::loadFile(World *, char *, int, int) {
	return 0;
}

GameTick::GameTick(ZeroComicoEngine *owner) : engine(owner), ticksPerSecond(0.0f) {
}

void GameTick::frame(World *) {
}

} // End of namespace ZeroComico
