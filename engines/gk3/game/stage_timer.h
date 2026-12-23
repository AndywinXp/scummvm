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

#ifndef GK3_GAME_STAGE_TIMER_H
#define GK3_GAME_STAGE_TIMER_H

#include "common/scummsys.h"

#include "gk3/base/timer.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class StageTimer : public Timer {
public:
	StageTimer(int noun, int verb, int period);
	explicit StageTimer(int dynamicCtor);
	~StageTimer() override;

	bool restartIfSame(int noun, int verb, int period);

	uint16 getSerial() const { return _serial; }
	int getNoun() const { return _noun; }
	int getVerb() const { return _verb; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(StageTimer *object, Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static StageTimer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	uint16 _serial;
	int _noun;
	int _verb;
};

} // End of namespace Gk3

#endif // GK3_GAME_STAGE_TIMER_H
