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
#include "gk3/game/action_nodes.h"
#include "gk3/game/control_nodes.h"
#include "gk3/game/walk_to_info.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kWalkToInfoDefaultPosAccuracy = 4.0f;
static const float kWalkToInfoUnsetHeading = 2147483648.0f;

ScrNode::ScrNode(int nodeType) : _nodeType(nodeType), _next(nullptr), _prev(nullptr) {
	ClassInfo::registerObject("ScrNode", this);
}

ScrNode::ScrNode(uint32 dynamicCtor) : _nodeType(0), _next(nullptr), _prev(nullptr) {
	ClassInfo::registerObject("ScrNode", this);
}

ScrNode::~ScrNode() {
	ClassInfo::unregisterObject("ScrNode", this);
}

ClassInfo *ScrNode::initClassInfo() {
	return new ClassInfo("ScrNode", 1, 16, 500, reinterpret_cast<CreateInstanceFunction>(&ScrNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&ScrNode::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ScrNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ScrNode", kInstanceKindHeap);
}

void ScrNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("OneOfNode", this);
}

OneOfNode::OneOfNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _numNodes(0), _nodeList(nullptr) {
	ClassInfo::registerObject("OneOfNode", this);
}

OneOfNode::~OneOfNode() {
	ClassInfo::unregisterObject("OneOfNode", this);
}

ClassInfo *OneOfNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("OneOfNode", 1, 28, 500, reinterpret_cast<CreateInstanceFunction>(&OneOfNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&OneOfNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *OneOfNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "OneOfNode", kInstanceKindHeap);
}

void OneOfNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("ResetIPOSNode", this);
}

ResetIPOSNode::ResetIPOSNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("ResetIPOSNode", this);
}

ResetIPOSNode::~ResetIPOSNode() {
	ClassInfo::unregisterObject("ResetIPOSNode", this);
}

ClassInfo *ResetIPOSNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("ResetIPOSNode", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&ResetIPOSNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&ResetIPOSNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *ResetIPOSNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ResetIPOSNode", kInstanceKindHeap);
}

void ResetIPOSNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("SetMoodNode", this);
}

SetMoodNode::SetMoodNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("SetMoodNode", this);
}

SetMoodNode::~SetMoodNode() {
	ClassInfo::unregisterObject("SetMoodNode", this);
}

ClassInfo *SetMoodNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("SetMoodNode", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&SetMoodNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&SetMoodNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *SetMoodNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SetMoodNode", kInstanceKindHeap);
}

void SetMoodNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("StopLookAtNode", this);
}

StopLookAtNode::StopLookAtNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("StopLookAtNode", this);
}

StopLookAtNode::~StopLookAtNode() {
	ClassInfo::unregisterObject("StopLookAtNode", this);
}

ClassInfo *StopLookAtNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("StopLookAtNode", 1, 20, 500, reinterpret_cast<CreateInstanceFunction>(&StopLookAtNode::createInstance), nullptr, nullptr, 1, parents);
}

void *StopLookAtNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "StopLookAtNode", kInstanceKindHeap);
}

void StopLookAtNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

StopLookAtNode *StopLookAtNode::createInstance() {
	return new StopLookAtNode(0u);
}

TurnHeadNode::TurnHeadNode(int x, int y, int durationMs) : ScrNode(kScrNodeTurnHead), _x(x), _y(y), _durationMs(durationMs) {
	ClassInfo::registerObject("TurnHeadNode", this);
}

TurnHeadNode::TurnHeadNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _x(0), _y(0), _durationMs(0) {
	ClassInfo::registerObject("TurnHeadNode", this);
}

TurnHeadNode::~TurnHeadNode() {
	ClassInfo::unregisterObject("TurnHeadNode", this);
}

ClassInfo *TurnHeadNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("TurnHeadNode", 1, 32, 500, reinterpret_cast<CreateInstanceFunction>(&TurnHeadNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&TurnHeadNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *TurnHeadNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TurnHeadNode", kInstanceKindHeap);
}

void TurnHeadNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("WaitNode", this);
}

WaitNode::WaitNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _timerMin(0), _timerMax(0), _randFreq(0), _safe(false) {
	ClassInfo::registerObject("WaitNode", this);
}

WaitNode::~WaitNode() {
	ClassInfo::unregisterObject("WaitNode", this);
}

ClassInfo *WaitNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("WaitNode", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&WaitNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&WaitNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *WaitNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "WaitNode", kInstanceKindHeap);
}

void WaitNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("WalkToNode", this);
}

WalkToNode::WalkToNode(float x, float y, float z) : ScrNode(kScrNodeWalkTo) {
	ClassInfo::registerObject("WalkToNode", this);

	_point.x = x;
	_point.y = y;
	_point.z = z;
}

WalkToNode::WalkToNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _point(Vec3::zero) {
	ClassInfo::registerObject("WalkToNode", this);
}

WalkToNode::~WalkToNode() {
	ClassInfo::unregisterObject("WalkToNode", this);
}

ClassInfo *WalkToNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("WalkToNode", 1, 48, 500, reinterpret_cast<CreateInstanceFunction>(&WalkToNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&WalkToNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *WalkToNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "WalkToNode", kInstanceKindHeap);
}

void WalkToNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("LabelNode", this);
}

LabelNode::LabelNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("LabelNode", this);
}

LabelNode::~LabelNode() {
	ClassInfo::unregisterObject("LabelNode", this);
}

ClassInfo *LabelNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("LabelNode", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&LabelNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&LabelNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *LabelNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LabelNode", kInstanceKindHeap);
}

void LabelNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("GotoNode", this);
}

GotoNode::GotoNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _target(nullptr) {
	ClassInfo::registerObject("GotoNode", this);
}

GotoNode::~GotoNode() {
	ClassInfo::unregisterObject("GotoNode", this);
}

ClassInfo *GotoNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("GotoNode", 1, 40, 500, reinterpret_cast<CreateInstanceFunction>(&GotoNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&GotoNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *GotoNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GotoNode", kInstanceKindHeap);
}

void GotoNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("IfNode", this);
}

IfNode::IfNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _reg(0), _comparison(0), _value(0), _target(nullptr) {
	ClassInfo::registerObject("IfNode", this);
}

IfNode::~IfNode() {
	ClassInfo::unregisterObject("IfNode", this);
}

ClassInfo *IfNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("IfNode", 1, 52, 500, reinterpret_cast<CreateInstanceFunction>(&IfNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&IfNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *IfNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "IfNode", kInstanceKindHeap);
}

void IfNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("LoopNode", this);
}

LoopNode::LoopNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("LoopNode", this);
}

LoopNode::~LoopNode() {
	ClassInfo::unregisterObject("LoopNode", this);
}

ClassInfo *LoopNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("LoopNode", 1, 20, 500, reinterpret_cast<CreateInstanceFunction>(&LoopNode::createInstance), nullptr, nullptr, 1, parents);
}

void *LoopNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LoopNode", kInstanceKindHeap);
}

void LoopNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

LoopNode *LoopNode::createInstance() {
	return new LoopNode(0u);
}

MathNode::MathNode(int reg, int nodeType, int value) : ScrNode(nodeType), _reg(reg), _value(value) {
	ClassInfo::registerObject("MathNode", this);
}

MathNode::MathNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _reg(0), _value(0) {
	ClassInfo::registerObject("MathNode", this);
}

MathNode::~MathNode() {
	ClassInfo::unregisterObject("MathNode", this);
}

ClassInfo *MathNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("MathNode", 1, 28, 500, reinterpret_cast<CreateInstanceFunction>(&MathNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&MathNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *MathNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MathNode", kInstanceKindHeap);
}

void MathNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("ListNode", this);
}

ListNode::ListNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _node(nullptr) {
	ClassInfo::registerObject("ListNode", this);
}

ListNode::~ListNode() {
	ClassInfo::unregisterObject("ListNode", this);
}

ClassInfo *ListNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("ListNode", 1, 24, 500, reinterpret_cast<CreateInstanceFunction>(&ListNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&ListNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *ListNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ListNode", kInstanceKindHeap);
}

void ListNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("HdrNode", this);
}

HdrNode::HdrNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("HdrNode", this);
}

HdrNode::~HdrNode() {
	ClassInfo::unregisterObject("HdrNode", this);
}

ClassInfo *HdrNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("HdrNode", 1, 20, 500, reinterpret_cast<CreateInstanceFunction>(&HdrNode::createInstance), nullptr, nullptr, 1, parents);
}

void *HdrNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "HdrNode", kInstanceKindHeap);
}

void HdrNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

HdrNode *HdrNode::createInstance() {
	return new HdrNode(0u);
}

LocationNode::LocationNode(int location) : ScrNode(kScrNodeLocation), _location(location) {
	ClassInfo::registerObject("LocationNode", this);
}

LocationNode::LocationNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _location(0) {
	ClassInfo::registerObject("LocationNode", this);
}

LocationNode::~LocationNode() {
	ClassInfo::unregisterObject("LocationNode", this);
}

ClassInfo *LocationNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("LocationNode", 1, 24, 500, reinterpret_cast<CreateInstanceFunction>(&LocationNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&LocationNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *LocationNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LocationNode", kInstanceKindHeap);
}

void LocationNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("NewIdleNode", this);

	if (script)
		_script = script;
}

NewIdleNode::NewIdleNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("NewIdleNode", this);
}

NewIdleNode::~NewIdleNode() {
	ClassInfo::unregisterObject("NewIdleNode", this);
}

ClassInfo *NewIdleNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("NewIdleNode", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&NewIdleNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&NewIdleNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *NewIdleNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "NewIdleNode", kInstanceKindHeap);
}

void NewIdleNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("GlanceNode", this);

	_left.x = -99999;
	_right.x = -99999;
}

GlanceNode::GlanceNode(const Point *left, const Point *right, int duration) : ScrNode(kScrNodeGlance), _x(-99999), _y(-99999), _duration(duration), _left(*left), _right(*right) {
	ClassInfo::registerObject("GlanceNode", this);
}

GlanceNode::GlanceNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _x(0), _y(0), _duration(0), _left(0, 0), _right(0, 0) {
	ClassInfo::registerObject("GlanceNode", this);
}

GlanceNode::~GlanceNode() {
	ClassInfo::unregisterObject("GlanceNode", this);
}

ClassInfo *GlanceNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("GlanceNode", 1, 48, 500, reinterpret_cast<CreateInstanceFunction>(&GlanceNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&GlanceNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *GlanceNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GlanceNode", kInstanceKindHeap);
}

void GlanceNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("LookAtNode", this);
}

LookAtNode::LookAtNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _duration(0.0f) {
	ClassInfo::registerObject("LookAtNode", this);
}

LookAtNode::~LookAtNode() {
	ClassInfo::unregisterObject("LookAtNode", this);
}

ClassInfo *LookAtNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("LookAtNode", 1, 56, 500, reinterpret_cast<CreateInstanceFunction>(&LookAtNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&LookAtNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *LookAtNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LookAtNode", kInstanceKindHeap);
}

void LookAtNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("ChooseWalkNode", this);
}

ChooseWalkNode::ChooseWalkNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _lastIndex(0) {
	ClassInfo::registerObject("ChooseWalkNode", this);
}

ChooseWalkNode::~ChooseWalkNode() {
	ClassInfo::unregisterObject("ChooseWalkNode", this);
}

ClassInfo *ChooseWalkNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("ChooseWalkNode", 1, 40, 500, reinterpret_cast<CreateInstanceFunction>(&ChooseWalkNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&ChooseWalkNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *ChooseWalkNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ChooseWalkNode", kInstanceKindHeap);
}

void ChooseWalkNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("CaseNode", this);

	noun = nounId;
	verb = verbId;
	caseId = caseNumber;
	priority = Gk3Engine::getCasePriority(caseNumber);
	act = *actionParams;
	next = nullptr;
}

CaseNode::CaseNode(int dynamicCtor) {
	ClassInfo::registerObject("CaseNode", this);

	noun = 0;
	verb = 0;
	caseId = 0;
	priority = 0;
	next = nullptr;
}

CaseNode::~CaseNode() {
	ClassInfo::unregisterObject("CaseNode", this);
}

ClassInfo *CaseNode::initClassInfo() {
	return new ClassInfo("CaseNode", 1, 64, 500, reinterpret_cast<CreateInstanceFunction>(&CaseNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&CaseNode::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *CaseNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CaseNode", kInstanceKindHeap);
}

void CaseNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
	ClassInfo::registerObject("ExpressionNode", this);
}

ExpressionNode::ExpressionNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("ExpressionNode", this);
}

ExpressionNode::~ExpressionNode() {
	ClassInfo::unregisterObject("ExpressionNode", this);
}

ClassInfo *ExpressionNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("ExpressionNode", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&ExpressionNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&ExpressionNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *ExpressionNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ExpressionNode", kInstanceKindHeap);
}

void ExpressionNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
