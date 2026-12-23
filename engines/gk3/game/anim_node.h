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

#ifndef GK3_GAME_ANIM_NODE_H
#define GK3_GAME_ANIM_NODE_H

#include "common/scummsys.h"

#include "gk3/game/scr_node.h"

namespace Gk3 {

class AnimNode : public ScrNode {
public:
	AnimNode(const char *animName, int randFreq, bool allowMove, int reg);
	explicit AnimNode(uint32 dynamicCtor);
	~AnimNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimNode *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static AnimNode *createInstance();
	static ClassInfo *initClassInfo();

protected:
	friend class AutoScript;

	int _anim;
	int _randFreq;
	bool _allowMove;
	int _reg;
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_NODE_H
