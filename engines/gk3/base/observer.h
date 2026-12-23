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

#ifndef GK3_BASE_OBSERVER_H
#define GK3_BASE_OBSERVER_H

#include "common/array.h"

#include "gk3/base/multilink.h"

namespace Gk3 {

class Subject;

class Observer : public Multilink {
public:
	Observer();
	explicit Observer(int dynamicCtor);
	~Observer() override;

	virtual void addSubject(Subject *other);
	virtual void removeSubject(Subject *other);
	virtual void onSubjectUpdate(Subject *subject);
	virtual void onSubjectChanged(Subject *subject) = 0;
	virtual void onSubjectDestroyed(Subject *subject);

	void onPeerDestroyed(Multilink *other) override;

	Common::Array<Subject *> &getIgnoreChanges() { return _ignoreChanges; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(void *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();
	static ClassInfo *initDevObserverClassInfo();
	static void *operator new(size_t size);

private:
	Common::Array<Subject *> _ignoreChanges;
};

} // End of namespace Gk3

#endif // GK3_BASE_OBSERVER_H
