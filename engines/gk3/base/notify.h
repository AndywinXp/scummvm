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

#ifndef GK3_BASE_NOTIFY_H
#define GK3_BASE_NOTIFY_H

#include "common/scummsys.h"

namespace Gk3 {

class GNotifyTarget;
class Persist;

class Notify {
public:
	Notify();
	explicit Notify(int dynamicCtor);
	explicit Notify(Notify *source);
	explicit Notify(const Notify *source);
	Notify(const GNotifyTarget *target, int code);
	Notify(int target, int code);

	bool isValid() const;
	static bool isValid(const Notify *notify);
	void deliver() const;
	void postAndClear();
	void postAndAssign(const Notify *source);
	Notify *moveTo(Notify *destination);
	Notify *assignFrom(const Notify *source);

	static void send(const Notify *notify);

	int getTarget() const { return _target; }
	int getCode() const { return _code; }
	bool getAutoSend() const { return _autoSend; }
	void setTarget(int target) { _target = target; }
	void setCode(int code) { _code = code; }
	void setAutoSend(bool autoSend) { _autoSend = autoSend; }

	bool persistWithoutAutoSend(Persist *persist, const char *name);
	bool persistTargetAndCode(Persist *persist);
	bool persist(Persist *persist, const char *name);

private:
	int _target;
	int _code;
	bool _autoSend;
};

} // End of namespace Gk3

#endif // GK3_BASE_NOTIFY_H
