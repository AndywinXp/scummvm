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

#ifndef GK3_GAME_CLEANUP_H
#define GK3_GAME_CLEANUP_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/math_types.h"
#include "gk3/config/config.h"
#include "gk3/game/c_script.h"

namespace Gk3 {

class AutoScript;
class ClassInfo;
class Persist;

class CleanupScript : public CScript {
public:
	CleanupScript(AutoScript *script, bool isNormal);
	explicit CleanupScript(int dynamicCtor);
	~CleanupScript() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CleanupScript *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static CleanupScript *createInstance();
	static ClassInfo *initClassInfo();

	int runStep(int step) override;

private:
	AutoScript *_script;
	bool _isNormal;
};

class CleanupState {
public:
	CleanupState();

	bool persist(Persist *persist, const char *name);

protected:
	friend class AutoScript;

	Vec3 _interruptPos;
	Common::String _interruptPosName;
	int _endAnim;
	Common::String _newIdle;
	int _setFlag;
	int _clearFlag;
	bool _endAtIPos;
	bool _iPosExists;
	bool _clearMood;
	Common::StableMap<Common::String, Common::String, StringLessNoCase> _animMap;
};

} // End of namespace Gk3

#endif // GK3_GAME_CLEANUP_H
