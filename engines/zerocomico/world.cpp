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

#include "zerocomico/world.h"

namespace ZeroComico {

int GameObject::parseText(Character *, const char *) {
	return 0;
}

int GameObject::flagsMatch(const char *) {
	return 0;
}

Portal::Portal(char *) {
}

void Door::destroyDoorSet() {
}

ScriptInstruction *Door::runOpenDoor(ScriptInstruction *, int, int, int) {
	return nullptr;
}

World::World() {
}

World::~World() {
}

int World::prepareShadowMapping() {
	return 0;
}

int World::addPortalLightsToRoomSets() {
	return 0;
}

int World::clearAnimSetEntityFlags() {
	return 0;
}

int World::clear() {
	return 0;
}

Room *World::findRoom(const char *) {
	return nullptr;
}

int World::enterRoomByName(const char *, int) {
	return 0;
}

int World::enterRoom(Room *, int) {
	return 0;
}

int World::updateCamera(Character *, int) {
	return 0;
}

int World::runInitialScripts() {
	return 0;
}

int World::bindInterfaceSpans() {
	return 0;
}

int World::setShadowType(int, int) {
	return 0;
}

int World::parseUniversal(const char *, int) {
	return 0;
}

int World::selectInterface(char *) {
	return 0;
}

int World::clearInterfaceSelection() {
	return 0;
}

Character *World::findCharacter(const char *) {
	return nullptr;
}

} // End of namespace ZeroComico
