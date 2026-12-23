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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/case_node.h"
#include "gk3/game/choose_walk_node.h"
#include "gk3/game/expression_node.h"
#include "gk3/game/glance_node.h"
#include "gk3/game/goto_node.h"
#include "gk3/game/hdr_node.h"
#include "gk3/game/if_node.h"
#include "gk3/game/label_node.h"
#include "gk3/game/list_node.h"
#include "gk3/game/location_node.h"
#include "gk3/game/look_at_node.h"
#include "gk3/game/loop_node.h"
#include "gk3/game/math_node.h"
#include "gk3/game/new_idle_node.h"
#include "gk3/game/one_of_node.h"
#include "gk3/game/reset_ipos_node.h"
#include "gk3/game/scr_node.h"
#include "gk3/game/set_mood_node.h"
#include "gk3/game/stop_look_at_node.h"
#include "gk3/game/turn_head_node.h"
#include "gk3/game/wait_node.h"
#include "gk3/game/walk_to_info.h"
#include "gk3/game/walk_to_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kWalkToInfoDefaultPosAccuracy = 4.0f;
static const float kWalkToInfoUnsetHeading = 2147483648.0f;

ScrNode::ScrNode(int nodeType) : _nodeType(nodeType), _next(nullptr), _prev(nullptr) {
}

ScrNode::ScrNode(uint32 dynamicCtor) : _nodeType(0), _next(nullptr), _prev(nullptr) {
}

ScrNode::~ScrNode() {
}

ScrNode *ScrNode::createInstance() {
	return new ScrNode(0u);
}

void ScrNode::serializeFieldsCallback(ScrNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ScrNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mNodeType", &_nodeType, &defaultZeroInt);
	persist->persistInstanceReference("mpNext", (void **)&_next, ClassInfo::findByName("ScrNode"));
	persist->persistInstanceReference("mpPrev", (void **)&_prev, ClassInfo::findByName("ScrNode"));
}

OneOfNode::OneOfNode() : ScrNode(kScrNodeOneOf), _numNodes(0), _nodeList(nullptr) {
}

OneOfNode::OneOfNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _numNodes(0), _nodeList(nullptr) {
}

OneOfNode::~OneOfNode() {
}

OneOfNode *OneOfNode::createInstance() {
	return new OneOfNode(0u);
}

void OneOfNode::serializeFieldsCallback(OneOfNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void OneOfNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mNumNodes", &_numNodes, &defaultZeroInt);
	persist->persistInstanceReference("mpNodeList", (void **)&_nodeList, ClassInfo::findByName("AnimNode"));
}

ResetIPOSNode::ResetIPOSNode(const char *position) : ScrNode(kScrNodeResetIPos), _position(position) {
}

ResetIPOSNode::ResetIPOSNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

ResetIPOSNode::~ResetIPOSNode() {
}

ResetIPOSNode *ResetIPOSNode::createInstance() {
	return new ResetIPOSNode(0u);
}

void ResetIPOSNode::serializeFieldsCallback(ResetIPOSNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ResetIPOSNode::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "msPos", &_position);
}

SetMoodNode::SetMoodNode(const char *mood) : ScrNode(kScrNodeSetMood), _mood(mood) {
}

SetMoodNode::SetMoodNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

SetMoodNode::~SetMoodNode() {
}

SetMoodNode *SetMoodNode::createInstance() {
	return new SetMoodNode(0u);
}

void SetMoodNode::serializeFieldsCallback(SetMoodNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SetMoodNode::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mMood", &_mood);
}

StopLookAtNode::StopLookAtNode() : ScrNode(kScrNodeStopLookAt) {
}

StopLookAtNode::StopLookAtNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

StopLookAtNode::~StopLookAtNode() {
}

StopLookAtNode *StopLookAtNode::createInstance() {
	return new StopLookAtNode(0u);
}

TurnHeadNode::TurnHeadNode(int x, int y, int durationMs) : ScrNode(kScrNodeTurnHead), _x(x), _y(y), _durationMs(durationMs) {
}

TurnHeadNode::TurnHeadNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _x(0), _y(0), _durationMs(0) {
}

TurnHeadNode::~TurnHeadNode() {
}

TurnHeadNode *TurnHeadNode::createInstance() {
	return new TurnHeadNode(0u);
}

void TurnHeadNode::serializeFieldsCallback(TurnHeadNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TurnHeadNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mX", &_x, &defaultZeroInt);
	Persist::persistValue(persist, "mY", &_y, &defaultZeroInt);
	Persist::persistValue(persist, "mDurationMS", &_durationMs, &defaultZeroInt);
}

WaitNode::WaitNode(int timerMin, int timerMax, int randFreq, bool safe) : ScrNode(kScrNodeWait), _timerMin(timerMin), _timerMax(timerMax), _randFreq(randFreq), _safe(safe) {
}

WaitNode::WaitNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _timerMin(0), _timerMax(0), _randFreq(0), _safe(false) {
}

WaitNode::~WaitNode() {
}

WaitNode *WaitNode::createInstance() {
	return new WaitNode(0u);
}

void WaitNode::serializeFieldsCallback(WaitNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void WaitNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mTimerMin", &_timerMin, &defaultZeroInt);
	Persist::persistValue(persist, "mTimerMax", &_timerMax, &defaultZeroInt);
	Persist::persistValue(persist, "mRandFreq", &_randFreq, &defaultZeroInt);
	Persist::persistBool(persist, "mbSafe", &_safe, &defaultFalse);
}

WalkToInfo::WalkToInfo() {
	destPos = Vec3::zero;
	destPosAccuracy = kWalkToInfoDefaultPosAccuracy;
	destHeading = kWalkToInfoUnsetHeading;
	destHeadingAccuracy = kWalkToInfoUnsetHeading;
	startIdle = 1;
	skipToView = 1;
	autoScriptWalk = 1;
	userWalk = 0;
	destPosMustBeExact = 0;
	usePathEndAsDestHeading = 0;
	stopType = 0;
	keepHandsOff = 0;
	modelName[0] = 0;
	modelPos = Vec3::zero;
	modelHeading = 0.0f;
	region = Vec4::zero;
}

bool WalkToInfo::persist(Persist *persist, const char *name) {
	const float defaultZeroFloat = 0.0f;
	const uint32 defaultZeroUnsigned = 0;

	persist->beginObject(name);

	bool result = Persist::persistVec3(persist, "mDestPos", &destPos);

	if (!Persist::persistValue(persist, "mDestPosAccuracy", &destPosAccuracy))
		result = false;

	if (!Persist::persistValue(persist, "mDestHeading", &destHeading))
		result = false;

	if (!Persist::persistValue(persist, "mDestHeadingAccuracy", &destHeadingAccuracy))
		result = false;

	if (!Persist::persistValue(persist, "mbStartIdle", &startIdle))
		result = false;

	if (!Persist::persistValue(persist, "mbSkipToView", &skipToView))
		result = false;

	if (!Persist::persistValue(persist, "mbAutoScrWalk", &autoScriptWalk))
		result = false;

	if (!Persist::persistValue(persist, "mbUserWalk", &userWalk))
		result = false;

	if (!Persist::persistValue(persist, "mDestPosMustBeExact", &destPosMustBeExact, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mUsePathEndAsDestHeading", &usePathEndAsDestHeading, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mStopType", &stopType, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mKeepHandsOff", &keepHandsOff, &defaultZeroUnsigned))
		result = false;

	if (!persist->persistCharBuffer("mModelName", modelName, 32, false))
		result = false;

	if (!Persist::persistVec3(persist, "mModelPos", &modelPos, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "mModelHeading", &modelHeading, &defaultZeroFloat))
		result = false;

	if (!Persist::persistVec4(persist, "mRegion", &region, &Vec4::zero))
		result = false;

	persist->endObject();
	return result;
}

WalkToNode::WalkToNode(const char *position) : ScrNode(kScrNodeWalkTo), _position(position), _point(Vec3::zero) {
}

WalkToNode::WalkToNode(float x, float y, float z) : ScrNode(kScrNodeWalkTo) {
	_point.x = x;
	_point.y = y;
	_point.z = z;
}

WalkToNode::WalkToNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _point(Vec3::zero) {
}

WalkToNode::~WalkToNode() {
}

WalkToNode *WalkToNode::createInstance() {
	return new WalkToNode(0u);
}

void WalkToNode::serializeFieldsCallback(WalkToNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void WalkToNode::serializeFields(Persist *persist, int version) {
	const Vec3 defaultPoint = Vec3::zero;

	Persist::persistString(persist, "msPos", &_position);
	Persist::persistVec3(persist, "mg3Pos", &_point, &defaultPoint);
}

LabelNode::LabelNode(const char *label) : ScrNode(kScrNodeLabel), _label(label) {
}

LabelNode::LabelNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

LabelNode::~LabelNode() {
}

LabelNode *LabelNode::createInstance() {
	return new LabelNode(0u);
}

void LabelNode::serializeFieldsCallback(LabelNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LabelNode::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "msLabel", &_label);
}

GotoNode::GotoNode(const char *label) : ScrNode(kScrNodeGoto), _label(label), _target(nullptr) {
}

GotoNode::GotoNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _target(nullptr) {
}

GotoNode::~GotoNode() {
}

GotoNode *GotoNode::createInstance() {
	return new GotoNode(0u);
}

void GotoNode::serializeFieldsCallback(GotoNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GotoNode::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "msLabel", &_label);
	persist->persistInstanceReference("mpTarget", (void **)&_target, ClassInfo::findByName("ScrNode"));
}

IfNode::IfNode(int reg, int comparison, int value, const char *label) : ScrNode(kScrNodeIf), _label(label), _reg(reg), _comparison(comparison), _value(value), _target(nullptr) {
}

IfNode::IfNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _reg(0), _comparison(0), _value(0), _target(nullptr) {
}

IfNode::~IfNode() {
}

IfNode *IfNode::createInstance() {
	return new IfNode(0u);
}

void IfNode::serializeFieldsCallback(IfNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void IfNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistValue(persist, "mReg", &_reg, &defaultZeroInt);
	Persist::persistValue(persist, "mCmp", &_comparison, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mVal", &_value, &defaultZeroInt);
	Persist::persistString(persist, "msLabel", &_label);
	persist->persistInstanceReference("mpTarget", (void **)&_target, ClassInfo::findByName("ScrNode"));
}

LoopNode::LoopNode() : ScrNode(kScrNodeLoop) {
}

LoopNode::LoopNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

LoopNode::~LoopNode() {
}

LoopNode *LoopNode::createInstance() {
	return new LoopNode(0u);
}

MathNode::MathNode(int reg, int nodeType, int value) : ScrNode(nodeType), _reg(reg), _value(value) {
}

MathNode::MathNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _reg(0), _value(0) {
}

MathNode::~MathNode() {
}

MathNode *MathNode::createInstance() {
	return new MathNode(0u);
}

void MathNode::serializeFieldsCallback(MathNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MathNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mReg", &_reg, &defaultZeroInt);
	Persist::persistValue(persist, "mVal", &_value, &defaultZeroInt);
}

ListNode::ListNode(ScrNode *node) : ScrNode(kScrNodeList), _node(node) {
}

ListNode::ListNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _node(nullptr) {
}

ListNode::~ListNode() {
}

ListNode *ListNode::createInstance() {
	return new ListNode(0u);
}

void ListNode::serializeFieldsCallback(ListNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ListNode::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpNode", (void **)&_node, ClassInfo::findByName("ScrNode"));
}

HdrNode::HdrNode() : ScrNode(kScrNodeHdr) {
}

HdrNode::HdrNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

HdrNode::~HdrNode() {
}

HdrNode *HdrNode::createInstance() {
	return new HdrNode(0u);
}

LocationNode::LocationNode(int location) : ScrNode(kScrNodeLocation), _location(location) {
}

LocationNode::LocationNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _location(0) {
}

LocationNode::~LocationNode() {
}

LocationNode *LocationNode::createInstance() {
	return new LocationNode(0u);
}

void LocationNode::serializeFieldsCallback(LocationNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LocationNode::serializeFields(Persist *persist, int version) {
	const int defaultLocation = 0;

	persist->persistLocationName("mLocation", &_location, &defaultLocation);
}

NewIdleNode::NewIdleNode(const char *script) : ScrNode(kScrNodeNewIdle) {
	if (script)
		_script = script;
}

NewIdleNode::NewIdleNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

NewIdleNode::~NewIdleNode() {
}

NewIdleNode *NewIdleNode::createInstance() {
	return new NewIdleNode(0u);
}

void NewIdleNode::serializeFieldsCallback(NewIdleNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void NewIdleNode::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "msPos", &_script);
}

GlanceNode::GlanceNode(int x, int y, int duration) : ScrNode(kScrNodeGlance), _x(x), _y(y), _duration(duration), _left(0, 0), _right(0, 0) {
	_left.x = -99999;
	_right.x = -99999;
}

GlanceNode::GlanceNode(const Point *left, const Point *right, int duration) : ScrNode(kScrNodeGlance), _x(-99999), _y(-99999), _duration(duration), _left(*left), _right(*right) {
}

GlanceNode::GlanceNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _x(0), _y(0), _duration(0), _left(0, 0), _right(0, 0) {
}

GlanceNode::~GlanceNode() {
}

GlanceNode *GlanceNode::createInstance() {
	return new GlanceNode(0u);
}

void GlanceNode::serializeFieldsCallback(GlanceNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GlanceNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mX", &_x, &defaultZeroInt);
	Persist::persistValue(persist, "mY", &_y, &defaultZeroInt);
	Persist::persistValue(persist, "mDuration", &_duration, &defaultZeroInt);
	Persist::persistPointWithDefault(persist, "mL", &_left.x);
	Persist::persistPointWithDefault(persist, "mR", &_right.x);
}

LookAtNode::LookAtNode(const char *noun, const char *lookSpec, float duration) : ScrNode(kScrNodeLookAt), _lookSpec(lookSpec), _noun(noun), _duration(duration) {
}

LookAtNode::LookAtNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _duration(0.0f) {
}

LookAtNode::~LookAtNode() {
}

LookAtNode *LookAtNode::createInstance() {
	return new LookAtNode(0u);
}

void LookAtNode::serializeFieldsCallback(LookAtNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LookAtNode::serializeFields(Persist *persist, int version) {
	const float defaultZeroFloat = 0.0f;

	Persist::persistString(persist, "mNoun", &_noun);
	Persist::persistString(persist, "mLookSpec", &_lookSpec);
	Persist::persistValue(persist, "mDuration", &_duration, &defaultZeroFloat);
}

ChooseWalkNode::ChooseWalkNode(const Common::Array<Common::String> &positions) : ScrNode(kScrNodeChooseWalk), _positions(positions), _lastIndex(-1) {
}

ChooseWalkNode::ChooseWalkNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _lastIndex(0) {
}

ChooseWalkNode::~ChooseWalkNode() {
}

ChooseWalkNode *ChooseWalkNode::createInstance() {
	return new ChooseWalkNode(0u);
}

void ChooseWalkNode::serializeFieldsCallback(ChooseWalkNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ChooseWalkNode::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	persist->serializeStringVector("mlPositions", &_positions, 1);
	Persist::persistValue(persist, "mLastIndex", &_lastIndex, &defaultZeroInt);
}

int ChooseWalkNode::randomInRange(int low, int high) {
	int range = high - low + 1;
	if (range == 0) {
		warning("ChooseWalkNode::randomInRange(): the range is empty");
		return low;
	}

	int value = low + g_engine->getRandomValue() % range;
	if (high < value)
		value = high;

	if (low >= value)
		value = low;

	return value;
}

const Common::String *ChooseWalkNode::pickPosition() {
	if (_positions.empty()) {
		warning("ChooseWalkNode::pickPosition(): the node has no positions");
		return nullptr;
	}

	int index = randomInRange(0, (int)_positions.size() - 1);
	if (index == _lastIndex) {
		if (index)
			index--;
		else
			index = 1;
	}

	_lastIndex = index;

	if (index >= (int)_positions.size()) {
		warning("ChooseWalkNode::pickPosition(): the position index %d is out of range", index);
		return nullptr;
	}

	return &_positions[index];
}

CaseNode::CaseNode(int nounId, int verbId, int caseNumber, const ActionParams *actionParams) {
	noun = nounId;
	verb = verbId;
	caseId = caseNumber;
	priority = Gk3Engine::getCasePriority(caseNumber);
	act = *actionParams;
	next = nullptr;
}

CaseNode::CaseNode(int dynamicCtor) {
	noun = 0;
	verb = 0;
	caseId = 0;
	priority = 0;
	next = nullptr;
}

CaseNode::~CaseNode() {
}

CaseNode *CaseNode::createInstance() {
	return new CaseNode(0);
}

void CaseNode::serializeFieldsCallback(CaseNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CaseNode::serializeFields(Persist *persist, int version) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;
	const int defaultCase = 0;
	const int32 defaultZero = 0;

	persist->persistNounText("mNoun", &noun, &defaultNoun);
	persist->persistVerbText("mVerb", &verb, &defaultVerb);
	persist->persistCaseText("mCase", &caseId, &defaultCase);
	act.persist(persist, "mAct");
	Persist::persistValue(persist, "mPri", &priority, &defaultZero);
	persist->persistInstanceReference("mpNext", (void **)&next, ClassInfo::findByName("CaseNode"));
}

ExpressionNode::ExpressionNode(const char *expression) : ScrNode(kScrNodeExpression), _expression(expression) {
}

ExpressionNode::ExpressionNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
}

ExpressionNode::~ExpressionNode() {
}

ExpressionNode *ExpressionNode::createInstance() {
	return new ExpressionNode(0u);
}

void ExpressionNode::serializeFieldsCallback(ExpressionNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ExpressionNode::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mExpression", &_expression);
}

} // End of namespace Gk3
