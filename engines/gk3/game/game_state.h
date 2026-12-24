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

#ifndef GK3_GAME_GAME_STATE_H
#define GK3_GAME_GAME_STATE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/std_deque.h"

namespace Gk3 {

class ActionSkipper;
class ClassInfo;
class HandsOffControl;
class Persist;

class GameState {
public:
	GameState();
	explicit GameState(int dynamicCtor);
	~GameState();

	bool isIdleState();
	bool isStateOneOrTwo();
	bool isStateTwo();
	bool isMovieState();
	bool isSidneyState();

	void pushState(int state);
	void popState();

	static void skipCurrentAction();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GameState *object, Persist *persist, int version);
	static GameState *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	friend class UITranslator;

	typedef void (GameState::*TransitionFunction)();

	int getTopState();
	void doTransition(int from, int to);
	void noTransition();
	void createActionSkipper();
	void destroyActionSkipper();
	void createHandsOffControl();
	void destroyHandsOffControl();
	bool persistStateStack(Persist *persist, const char *name, int32 kind);

	static const TransitionFunction kTransitions[25];

	ActionSkipper *_actionSkipper;
	HandsOffControl *_handsOff;
	StdDeque<int32> _stateStack;
};

} // End of namespace Gk3

#endif // GK3_GAME_GAME_STATE_H
