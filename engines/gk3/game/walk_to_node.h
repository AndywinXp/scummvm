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

#ifndef GK3_GAME_WALK_TO_NODE_H
#define GK3_GAME_WALK_TO_NODE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/vec3.h"
#include "gk3/game/scr_node.h"

namespace Gk3 {

class WalkToNode : public ScrNode {
public:
	explicit WalkToNode(const char *position);
	WalkToNode(float x, float y, float z);
	explicit WalkToNode(uint32 dynamicCtor);
	~WalkToNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(WalkToNode *object, Persist *persist, int version);
	static WalkToNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	friend class AutoScript;

	Common::String _position;
	Vec3 _point;
};

} // End of namespace Gk3

#endif // GK3_GAME_WALK_TO_NODE_H
