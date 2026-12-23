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

#ifndef GK3_GAME_CHOOSE_WALK_NODE_H
#define GK3_GAME_CHOOSE_WALK_NODE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/scr_node.h"

namespace Gk3 {

class ChooseWalkNode : public ScrNode {
public:
	explicit ChooseWalkNode(const Common::Array<Common::String> &positions);
	explicit ChooseWalkNode(uint32 dynamicCtor);
	~ChooseWalkNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ChooseWalkNode *object, Persist *persist, int version);
	static ChooseWalkNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	const Common::String *pickPosition();

protected:
	friend class AutoScript;

	int randomInRange(int low, int high);

	Common::Array<Common::String> _positions;
	int _lastIndex;
};

} // End of namespace Gk3

#endif // GK3_GAME_CHOOSE_WALK_NODE_H
