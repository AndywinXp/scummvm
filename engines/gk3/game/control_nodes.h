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

#ifndef GK3_GAME_CONTROL_NODES_H
#define GK3_GAME_CONTROL_NODES_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/action_data.h"

namespace Gk3 {

class AnimNode;
class ClassInfo;
class PathNode;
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
	static void operator delete(void *block);

	int getNodeType() const { return _nodeType; }
	ScrNode *getNext() const { return _next; }
	ScrNode *getPrev() const { return _prev; }

protected:
	friend class AutoScript;

	int _nodeType;
	ScrNode *_next;
	ScrNode *_prev;
};

class CaseNode {
public:
	CaseNode(int nounId, int verbId, int caseNumber, const ActionParams *actionParams);
	explicit CaseNode(int dynamicCtor);
	~CaseNode();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CaseNode *object, Persist *persist, int version);
	static CaseNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	int noun;
	int verb;
	int caseId;
	ActionParams act;
	int priority;
	CaseNode *next;
};

class DlgNode : public ScrNode {
public:
	explicit DlgNode(const char *dialogue);
	explicit DlgNode(uint32 dynamicCtor);
	~DlgNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DlgNode *object, Persist *persist, int version);
	static DlgNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _dialogue;
};

class ExpressionNode : public ScrNode {
public:
	explicit ExpressionNode(const char *expression);
	explicit ExpressionNode(uint32 dynamicCtor);
	~ExpressionNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ExpressionNode *object, Persist *persist, int version);
	static ExpressionNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _expression;
};

class FinderNode {
public:
	FinderNode();
	explicit FinderNode(int dynamicCtor);
	~FinderNode();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(FinderNode *object, Persist *persist, int version);
	static FinderNode *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	int f;
	int h;
	int g;
	int x;
	int y;
	PathNode *myNode;
	FinderNode *parent;
	FinderNode *child[3];
	FinderNode *nextNode;
};

class GotoNode : public ScrNode {
public:
	explicit GotoNode(const char *label);
	explicit GotoNode(uint32 dynamicCtor);
	~GotoNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GotoNode *object, Persist *persist, int version);
	static GotoNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _label;
	ScrNode *_target;
};

class HdrNode : public ScrNode {
public:
	HdrNode();
	explicit HdrNode(uint32 dynamicCtor);
	~HdrNode() override;

	static HdrNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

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
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	Common::String _label;
	int _reg;
	uint32 _comparison;
	int _value;
	ScrNode *_target;
};

class LabelNode : public ScrNode {
public:
	explicit LabelNode(const char *label);
	explicit LabelNode(uint32 dynamicCtor);
	~LabelNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LabelNode *object, Persist *persist, int version);
	static LabelNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	const Common::String &getLabel() const { return _label; }

protected:
	friend class AutoScript;

	Common::String _label;
};

class ListNode : public ScrNode {
public:
	explicit ListNode(ScrNode *node);
	explicit ListNode(uint32 dynamicCtor);
	~ListNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ListNode *object, Persist *persist, int version);
	static ListNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	ScrNode *_node;
};

class LoopNode : public ScrNode {
public:
	LoopNode();
	explicit LoopNode(uint32 dynamicCtor);
	~LoopNode() override;

	static LoopNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

class MathNode : public ScrNode {
public:
	MathNode(int reg, int nodeType, int value);
	explicit MathNode(uint32 dynamicCtor);
	~MathNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MathNode *object, Persist *persist, int version);
	static MathNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	int _reg;
	int _value;
};

class OneOfNode : public ScrNode {
public:
	OneOfNode();
	explicit OneOfNode(uint32 dynamicCtor);
	~OneOfNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(OneOfNode *object, Persist *persist, int version);
	static OneOfNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	int _numNodes;
	AnimNode *_nodeList;
};

class WaitNode : public ScrNode {
public:
	WaitNode(int timerMin, int timerMax, int randFreq, bool safe);
	explicit WaitNode(uint32 dynamicCtor);
	~WaitNode() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(WaitNode *object, Persist *persist, int version);
	static WaitNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	friend class AutoScript;

	int _timerMin;
	int _timerMax;
	int _randFreq;
	bool _safe;
};

} // End of namespace Gk3

#endif // GK3_GAME_CONTROL_NODES_H
