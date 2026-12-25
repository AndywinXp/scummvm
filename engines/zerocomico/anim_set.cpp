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

#include "common/str.h"

#include "zerocomico/anim_set.h"

namespace ZeroComico {

StepEventTable::StepEventTable() : entity(nullptr), animCount(0), currentAnim(0), animRecords(nullptr), eventFrames(nullptr), eventSamples(nullptr), tick(0), eventIndex(0) {
}

StepEventTable::~StepEventTable() {
	for (int i = 0; i < animCount; ++i) {
		delete[] eventFrames[i];
		delete[] eventSamples[i];
	}

	delete[] eventFrames;
	delete[] eventSamples;
}

int StepEventTable::seek(int animIndex, int newTick) {
	currentAnim = animIndex;
	tick = newTick;
	eventIndex = 0;

	if (eventFrames) {
		while (eventFrames[currentAnim][eventIndex] < newTick && eventFrames[currentAnim][eventIndex] != -1) {
			++eventIndex;
		}
	}

	return 1;
}

int StepEventTable::nextSample(int *frame) {
	int result;

	*frame = 0;

	if (!eventFrames) {
		return -1;
	}

	if (eventFrames[currentAnim][eventIndex] == -1) {
		result = -2;
	} else if (eventFrames[currentAnim][eventIndex] == tick) {
		result = eventSamples[currentAnim][eventIndex];

		if (result == -1) {
			result = -2;
		}

		++eventIndex;
	} else {
		result = -1;
	}

	++tick;

	return result;
}

AnimSet::AnimSet(const char *setName) : entity(nullptr), animRecords(nullptr), owner(nullptr), morphInfo(nullptr), labialInfo(nullptr), faceLayer(nullptr), speechPanel(nullptr), speechIcon(nullptr), animCount(0),
	turnSpeedStop(1.2f), turnSpeedWalk(1.5f), turnSpeedRun(2.5f), turnSpeedBack(1.0f), unk0C58(0), animEventLists(nullptr), lookAt(nullptr), takeLowFrame(0), takeMidFrame(0), takeHighFrame(0), attackCount(0),
	handicapTick(0), handicapWindow(420), handicapAttacks(0), handicapAllowed(3) {
	Common::strlcpy(name, setName, sizeof(name));

	for (int i = 0; i < 100; ++i) {
		for (int j = 0; j < 2; ++j) {
			slots[i].animIndex[j] = -1;
			slots[i].frameThreshold[j] = 0;
		}

		slots[i].current = 0;
		slots[i].count = 0;
		slots[i].byteList = nullptr;
		slots[i].byteListLen = 0;
		slots[i].byteListPos = 0;
	}

	hideSubObject[0] = 0;
	unhideSubObject[0] = 0;
	prefix[0] = 0;
	lookAtName[0] = 0;
}

AnimSet::~AnimSet() {
}

int AnimSet::parse(const char *, Character *, void *, int) {
	return 1;
}

int LookAt::getStatePtr(LookAt *) {
	return 0;
}

uint32 *LookAt::setFlag(uint32 *flags, int, int) {
	return flags;
}

int LookAt::setTarget(void *, Vec3 *, int, int) {
	return 0;
}

void LookAt::updateCallback(E3d::BodyPart *, int, int) {
}

} // End of namespace ZeroComico
