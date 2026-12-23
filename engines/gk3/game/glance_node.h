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

#ifndef GK3_GAME_GLANCE_NODE_H
#define GK3_GAME_GLANCE_NODE_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/game/scr_node.h"

namespace Gk3 {

class GlanceNode : public ScrNode {
public:
	GlanceNode(int x, int y, int duration);
	GlanceNode(const Point *left, const Point *right, int duration);
	explicit GlanceNode(uint32 dynamicCtor);
	~GlanceNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GlanceNode *object, Persist *persist, int version);
	static GlanceNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	friend class AutoScript;

	int _x;
	int _y;
	int _duration;
	Point _left;
	Point _right;
};

} // End of namespace Gk3

#endif // GK3_GAME_GLANCE_NODE_H
