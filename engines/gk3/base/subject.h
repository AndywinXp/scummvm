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

#ifndef GK3_BASE_SUBJECT_H
#define GK3_BASE_SUBJECT_H

#include "gk3/base/multilink.h"

namespace Gk3 {

class Observer;

class Subject : public Multilink {
public:
	Subject();
	explicit Subject(int dynamicCtor);
	Subject(const Subject &other);
	~Subject() override;

	virtual void addObserver(Observer *other);
	virtual void removeObserver(Observer *other);
	virtual void notifyObservers();
	virtual void onPeerRemoved(Multilink *peer);

	void onPeerDestroyed(Multilink *other) override;

	void registerRttiInstance();
	static Subject *createInstance();
	static ClassInfo *initClassInfo();
	static ClassInfo *initDevSubjectClassInfo();
	static const char *getRegisteredName();
	static void *operator new(size_t size);
};

} // End of namespace Gk3

#endif // GK3_BASE_SUBJECT_H
