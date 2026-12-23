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

#ifndef GK3_GAME_C_SCRIPT_H
#define GK3_GAME_C_SCRIPT_H

#include "common/scummsys.h"

#include "gk3/base/broadcast_target.h"
#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"

namespace Gk3 {

class ClassInfo;
class Layer;
class Persist;

class CScript : public GNotifyTarget, public BroadcastTarget {
public:
	CScript(int initState, const Notify *extNotify, Layer *timeSource);
	explicit CScript(int dynamicCtor);
	~CScript() override;

	void onNotifyTarget(int code) override;
	void update(uint32 now) override;

	virtual void start();
	virtual void stop();
	virtual void pause();
	virtual void resume();
	virtual int setWakeDelay(int milliseconds);
	virtual int setWakeDelaySeconds(int seconds);
	virtual void clearWakeTime();
	virtual bool isRunning();
	virtual bool isPaused();
	virtual void advance();
	virtual int runStep(int state) = 0;

	Notify *getNotifyHandle(Notify *out) const;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CScript *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	friend class AutoScript;

	int _initState;
	Notify _extNotify;
	Layer *_timeSource;
	uint32 _targetTime;
	uint32 _status;
	int _state;
	Notify _scriptNotify;
};

} // End of namespace Gk3

#endif // GK3_GAME_C_SCRIPT_H
