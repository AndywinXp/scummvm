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

#ifndef GK3_GAME_PATH_NODE_H
#define GK3_GAME_PATH_NODE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class PathLink;
class Persist;

class PathNode {
public:
	PathNode();
	explicit PathNode(int dynamicCtor);
	~PathNode();

	void setName(const Common::String &name) { _locationName = name; }
	const Common::String &getName() const { return _locationName; }
	void setLocation(int32 x, int32 y);
	const Point &getLocation() const { return _location; }
	void addLink(PathLink *link) { _linkList.push_back(link); }
	const StdDeque<PathLink *> &getLinks() const { return _linkList; }
	PathLink *findLink(const Common::String &name) const;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PathNode *object, Persist *persist, int version);
	static PathNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::String _locationName;
	Point _location;
	StdDeque<PathLink *> _linkList;
};

} // End of namespace Gk3

#endif // GK3_GAME_PATH_NODE_H
