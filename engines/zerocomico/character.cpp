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

#include "zerocomico/character.h"

namespace ZeroComico {

Character::Character() {
}

Character::~Character() {
}

int Character::parse(World *, void *, const char *, int, int) {
	return 1;
}

void Character::destroyOwnedObjects() {
}

Dialog *Character::runDialog(World *) {
	return nullptr;
}

FightArbiter *FightArbiter::create(void *) {
	return nullptr;
}

FighterAux *FighterAux::create(GameObject *) {
	return nullptr;
}

void *FighterAuxBase::returnZeroStub2(void *) {
	return nullptr;
}

int Character::setPlace(Room *) {
	return 0;
}

int Character::placeAlongVector(Shape *) {
	return 0;
}

void Character::hideSensorSet(NamedList *) {
}

int Character::isPointInsideRoom(Vec3) {
	return 0;
}

int Character::startPath(float, float, float, int) {
	return 0;
}

int Character::setAnimSet(AnimSet *) {
	return 0;
}

GameObject *Character::findObject(const char *) {
	return nullptr;
}

int Character::examineOrOperateObject(GameObject *, int, int) {
	return 0;
}

int Character::say(char *, int, int, int) {
	return 0;
}

int Character::setYInterpolatedOnVector(Shape *) {
	return 0;
}

int Character::setYFromShape(Shape *) {
	return 0;
}

int Character::updateStepEvents() {
	return 0;
}

int Character::startDialog(char *) {
	return 0;
}

int Character::setDialogTextFromTextTable(char *, int, char *, int) {
	return 0;
}

int Character::parseFromText(void *, const char *) {
	return 0;
}

int Character::matchesFlagKeywords(const char *) {
	return 0;
}

void Character::stopSay() {
}

int Character::collidesWithObjectRanges() {
	return 0;
}

int Character::collidesWithCharacters() {
	return 0;
}

int Character::playFirstAnim() {
	return 0;
}

int Character::setPosition(float, float, float, int) {
	return 0;
}

CharacterCombat::CharacterCombat(ZeroComicoEngine *owner) : engine(owner), hitPartsParticles1(nullptr), hitPartsParticles2(nullptr),
	hitSkizzoForce(nullptr), hitPartCacheStarted(0) {
}

int CharacterCombat::findHitParts() {
	return 0;
}

} // End of namespace ZeroComico
