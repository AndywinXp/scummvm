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

#ifndef GK3_GAME_SCORE_MGR_H
#define GK3_GAME_SCORE_MGR_H

#include "common/array.h"
#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class ScoreMgr {
public:
	enum {
		kScoreFlagCount = 385
	};

	ScoreMgr();
	explicit ScoreMgr(int dynamicCtor);
	~ScoreMgr();

	void reset(bool keepMaxScore);
	bool isExclusiveScoreAwarded(int index);
	void increaseScore(int index);
	void increaseScore(const char *name);

	int getGameScore() const { return _gameScore; }
	int getMaxGameScore() const { return _maxGameScore; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ScoreMgr *object, Persist *persist, int version);
	static ScoreMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	void resizeScoreFlags();
	static bool getScoreFlag(int index);
	static void setScoreFlag(int index, bool flag);
	static void persistFlagTable(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, bool (*getter)(int), void (*setter)(int, bool));

	int _maxGameScore;
	int _gameScore;
	Common::Array<uint8> _scoreFlags;
};

} // End of namespace Gk3

#endif // GK3_GAME_SCORE_MGR_H
