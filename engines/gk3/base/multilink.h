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

#ifndef GK3_BASE_MULTILINK_H
#define GK3_BASE_MULTILINK_H

#include "common/list.h"
#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class Multilink {
public:
	Multilink();
	explicit Multilink(int dynamicCtor);
	Multilink(const Multilink &other);
	virtual ~Multilink();

	virtual void link(Multilink *other);
	virtual void unlinkPeer(Multilink *other);
	virtual void onPeerDestroyed(Multilink *other);

	void removeLink(Multilink *other);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(void *object, Persist *persist, int version);
	static Multilink *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	Common::List<Multilink *> _links;
};

} // End of namespace Gk3

#endif // GK3_BASE_MULTILINK_H
