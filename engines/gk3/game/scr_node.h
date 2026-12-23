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

#ifndef GK3_GAME_SCR_NODE_H
#define GK3_GAME_SCR_NODE_H

#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class Persist;

enum ScrNodeType {
	kScrNodeAnim = 0,
	kScrNodeChooseWalk = 1,
	kScrNodeClearMood = 2,
	kScrNodeDlg = 3,
	kScrNodeExpression = 4,
	kScrNodeGlance = 5,
	kScrNodeGoto = 6,
	kScrNodeHdr = 7,
	kScrNodeIf = 8,
	kScrNodeLabel = 9,
	kScrNodeList = 10,
	kScrNodeLocation = 11,
	kScrNodeLookAt = 12,
	kScrNodeLoop = 13,
	kScrNodeNewIdle = 14,
	kScrNodeOneOf = 15,
	kScrNodeResetIPos = 16,
	kScrNodeSetMood = 17,
	kScrNodeStopLookAt = 18,
	kScrNodeTurnHead = 19,
	kScrNodeWait = 20,
	kScrNodeWalkTo = 21,
	kScrNodeDec = 22,
	kScrNodeInc = 23,
	kScrNodeSet = 24
};

class ScrNode {
public:
	explicit ScrNode(int nodeType);
	explicit ScrNode(uint32 dynamicCtor);
	virtual ~ScrNode();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ScrNode *object, Persist *persist, int version);
	static ScrNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	int getNodeType() const { return _nodeType; }
	ScrNode *getNext() const { return _next; }
	ScrNode *getPrev() const { return _prev; }

protected:
	friend class AutoScript;

	int _nodeType;
	ScrNode *_next;
	ScrNode *_prev;
};

} // End of namespace Gk3

#endif // GK3_GAME_SCR_NODE_H
