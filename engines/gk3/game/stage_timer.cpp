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
#include "gk3/game/stage_timer.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

StageTimer::StageTimer(int noun, int verb, int period) : Timer() {
	_serial = g_engine->takeStageTimerSerial();
	_noun = noun;
	_verb = verb;
	setParentToDefaultTimeSource();
	_period = period;
}

StageTimer::StageTimer(int dynamicCtor) : Timer(dynamicCtor), _serial(0), _noun(0), _verb(0) {
}

StageTimer::~StageTimer() {
}

StageTimer *StageTimer::createInstance() {
	return new StageTimer(0);
}

void StageTimer::serializeFieldsCallback(StageTimer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void StageTimer::serializeStatics(Persist *persist) {
	const uint16 defaultZeroWord = 0;
	uint16 serial = g_engine->getStageTimerSerial();

	Persist::persistValue(persist, "serial", &serial, &defaultZeroWord);

	if (!persist->isSaving()) {
		if (g_engine->getStageTimerSerial() < serial)
			g_engine->setStageTimerSerial(serial);
	}
}

void StageTimer::serializeFields(Persist *persist, int version) {
	const uint16 defaultZeroWord = 0;
	const int defaultNoun = 0;
	const int defaultVerb = 0;

	Persist::persistValue(persist, "mSerial", &_serial, &defaultZeroWord);
	persist->persistNounText("mNoun", &_noun, &defaultNoun);
	persist->persistVerbText("mVerb", &_verb, &defaultVerb);
}

bool StageTimer::restartIfSame(int noun, int verb, int period) {
	if (!_running || _noun != noun || _verb != verb)
		return false;

	_period = period;
	restart();
	return true;
}

} // End of namespace Gk3
