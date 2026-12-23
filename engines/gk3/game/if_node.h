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

#ifndef GK3_GAME_IF_NODE_H
#define GK3_GAME_IF_NODE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/scr_node.h"

namespace Gk3 {

class IfNode : public ScrNode {
public:
	IfNode(int reg, int comparison, int value, const char *label);
	explicit IfNode(uint32 dynamicCtor);
	~IfNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(IfNode *object, Persist *persist, int version);
	static IfNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	friend class AutoScript;

	Common::String _label;
	int _reg;
	uint32 _comparison;
	int _value;
	ScrNode *_target;
};

} // End of namespace Gk3

#endif // GK3_GAME_IF_NODE_H
