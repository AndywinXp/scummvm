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

#ifndef GK3_BASE_TIMER_H
#define GK3_BASE_TIMER_H

#include "gk3/base/broadcast_target.h"
#include "gk3/base/notify.h"

namespace Gk3 {

class ParentControl;

class Timer : public BroadcastTarget {
public:
	Timer();
	explicit Timer(int dynamicCtor);
	~Timer() override;

	void update(uint32 now) override;
	virtual void onExpired(uint32 nextUpdate, uint32 now);

	void destroy();
	void start();
	void stop();
	void restart();
	void setParent(ParentControl *parent);
	void setParentToDefaultTimeSource();

	bool isRunning() const { return _running; }
	uint32 getPeriod() const { return _period; }
	uint32 getNextUpdate() const { return _nextUpdate; }
	Notify *getNotify() { return &_notify; }
	void setUseTime(int useTime) { _useTime = useTime; }
	void setAutoRestart(bool autoRestart) { _autoRestart = autoRestart; }
	void setPeriod(uint32 period) { _period = period; }
	void setNextUpdate(uint32 nextUpdate) { _nextUpdate = nextUpdate; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Timer *object, Persist *persist, int version);
	static Timer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	bool _running;
	int _useTime;
	bool _autoRestart;
	uint32 _period;
	uint32 _nextUpdate;
	Notify _notify;
	int _lockCount;
	bool _deleteRequested;
	ParentControl *_parent;
	bool _registered;

private:
	void releaseLock();
};

} // End of namespace Gk3

#endif // GK3_BASE_TIMER_H
