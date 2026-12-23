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

#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/base/vector3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_node.h"
#include "gk3/game/anim_prop.h"
#include "gk3/game/animator.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/choose_walk_node.h"
#include "gk3/game/cleanup_script.h"
#include "gk3/game/clear_mood_node.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/dlg_node.h"
#include "gk3/game/expression_node.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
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
#include "gk3/game/model_object.h"
#include "gk3/game/new_idle_node.h"
#include "gk3/game/one_of_node.h"
#include "gk3/game/reset_ipos_node.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/set_mood_node.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/stop_look_at_node.h"
#include "gk3/game/turn_head_node.h"
#include "gk3/game/wait_node.h"
#include "gk3/game/walk_to_node.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const char *const kDelimiters = " ,\t";

AutoScript::AutoScript(AnimProp *owner) : CScript(0, nullptr, nullptr), _parent(owner), _actorParent(nullptr) {
	ClassInfo::registerObject("AutoScript", this);
	_curAnim = 0;
	_cleanupScript = nullptr;
	_prevAnim = 0;
	_nextAnim = 0;
	initFields();
}

AutoScript::AutoScript(Actor *actor) : CScript(0, nullptr, nullptr), _parent(actor), _actorParent(actor) {
	ClassInfo::registerObject("AutoScript", this);
	_curAnim = 0;
	_cleanupScript = nullptr;
	_prevAnim = 0;
	_nextAnim = 0;
	initFields();
}

AutoScript::AutoScript(int dynamicCtor) : CScript(dynamicCtor), _parent(nullptr), _actorParent(nullptr), _hdr(nullptr), _labelList(nullptr), _current(nullptr), _prevNodeToAffectModel(nullptr), _readError(false), _curAnim(0), _stopRequested(false), _finishing(false), _running(0), _cleanupStateId(0), _isComplex(false), _puppetCleanup(false), _altCleanupExists(false), _cleanupScript(nullptr), _doCleanup(false), _prevAnim(0), _nextAnim(0), _nearTarget(nullptr), _checkNear(false), _nearNounTwo(0), _notNearTarget(nullptr), _checkNotNear(false), _notNearNounTwo(0), _viewTarget(nullptr), _checkView(false), _viewDistance(0.0f) {
	ClassInfo::registerObject("AutoScript", this);

	for (int i = 0; i < kRegisterCount; i++)
		_registers[i] = 0;
}

AutoScript::~AutoScript() {
	ClassInfo::unregisterObject("AutoScript", this);

	if (_hdr) {
		ScrNode *node = _hdr->_next;
		ScrNode *current = node;

		if (node != _hdr) {
			do {
				node = node->_next;

				if (current->_nodeType == kScrNodeOneOf) {
					ScrNode *entry = static_cast<OneOfNode *>(current)->_nodeList;
					while (entry) {
						ScrNode *following = entry->_next;

						delete entry;
						entry = following;
					}
				}

				delete current;
				current = node;
			} while (node != _hdr);
		}

		delete node;
	}

	ListNode *label = _labelList;
	while (label) {
		ListNode *following = static_cast<ListNode *>(label->_next);

		delete label;
		label = following;
	}

	delete _cleanupScript;
	_cleanupNotify.postAndAssign(nullptr);
	_extNotify.postAndAssign(nullptr);
}

ClassInfo *AutoScript::initClassInfo() {
	static const char *const parents[] = {"CScript"};

	return new ClassInfo("AutoScript", 3, 468, 500, reinterpret_cast<CreateInstanceFunction>(&AutoScript::createInstance), reinterpret_cast<PersistCallbackFunction>(&AutoScript::serializeFieldsCallback), nullptr, 1, parents);
}

void *AutoScript::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AutoScript", kInstanceKindHeap);
}

AutoScript *AutoScript::createInstance() {
	return new AutoScript(0);
}

void AutoScript::serializeFieldsCallback(AutoScript *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AutoScript::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int defaultAnimRef = 0;
	const int defaultNounNone = 0;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;

	Persist::persistString(persist, "mFileName", &_fileName);
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("AnimProp"));
	persist->persistInstanceReference("mpActorParent", (void **)&_actorParent, ClassInfo::findByName("Actor"));
	persist->persistInstanceReference("mpHdr", (void **)&_hdr, ClassInfo::findByName("ScrNode"));
	persist->persistInstanceReference("mpLabelList", (void **)&_labelList, ClassInfo::findByName("ListNode"));
	persist->persistInstanceReference("mpCurrent", (void **)&_current, ClassInfo::findByName("ScrNode"));
	persist->persistInstanceReference("mpPrevNodeToAffectModel", (void **)&_prevNodeToAffectModel, ClassInfo::findByName("ScrNode"));
	persist->serializeIntVectorRange("miRegisters", _registers, _registers + kRegisterCount, 1);
	Persist::persistBool(persist, "mbReadError", &_readError, &defaultFalse);
	persist->persistAnimHandle("mhCurAnim", &_curAnim, &defaultAnimRef);
	Persist::persistBool(persist, "mStop", &_stopRequested, &defaultFalse);
	Persist::persistBool(persist, "mFinishing", &_finishing, &defaultFalse);
	_extNotify.persist(persist, "mExtNotify");
	Persist::persistValue(persist, "mRunning", &_running, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mCleanupState", &_cleanupStateId, &defaultZeroUnsigned);
	Persist::persistBool(persist, "mbIsComplex", &_isComplex, &defaultFalse);
	_cleanup.persist(persist, "mstCleanup");
	_altCleanup.persist(persist, "mstAltCleanup");
	Persist::persistBool(persist, "mbPuppetCleanup", &_puppetCleanup);
	Persist::persistBool(persist, "mbAltCleanupExists", &_altCleanupExists);
	_cleanupNotify.persist(persist, "mCleanupNotify");
	persist->persistInstanceReference("mCleanUpScr", (void **)&_cleanupScript, ClassInfo::findByName("CScript"));
	Persist::persistBool(persist, "mbDoCleanUp", &_doCleanup);
	persist->persistAnimHandle("mhPrevAnim", &_prevAnim, &defaultAnimRef);
	persist->persistAnimHandle("mhNextAnim", &_nextAnim, &defaultAnimRef);
	persist->serializeMapStringToFloatString("mNearMap", &_nearMap, 1);
	persist->persistInstanceReference("mpNearTarget", (void **)&_nearTarget, ClassInfo::findByName("ScrNode"));
	Persist::persistBool(persist, "mbCheckNear", &_checkNear, &defaultFalse);
	persist->persistNounText("mNearNounTwo", &_nearNounTwo, &defaultNounNone);
	persist->serializeMapStringToFloatString("mNotNearMap", &_notNearMap, 1);
	persist->persistInstanceReference("mpNotNearTarget", (void **)&_notNearTarget, ClassInfo::findByName("ScrNode"));
	Persist::persistBool(persist, "mbCheckNotNear", &_checkNotNear, &defaultFalse);
	persist->persistNounText("mNotNearNounTwo", &_notNearNounTwo, &defaultNounNone);
	persist->serializeMapStringToFloatString("mViewMap", &_viewMap, 1);
	persist->persistInstanceReference("mpViewTarget", (void **)&_viewTarget, ClassInfo::findByName("ScrNode"));
	Persist::persistBool(persist, "mbCheckView", &_checkView, &defaultFalse);
	Persist::persistValue(persist, "mViewDistance", &_viewDistance, &defaultZeroFloat);
}

void AutoScript::initFields() {
	_hdr = new HdrNode();
	_hdr->_next = _hdr;
	_hdr->_prev = _hdr;
	_current = _hdr;
	_labelList = nullptr;
	_prevNodeToAffectModel = nullptr;

	for (int i = 0; i < kRegisterCount; i++)
		_registers[i] = 0;

	_readError = false;
	_curAnim = 0;
	_stopRequested = false;
	_finishing = false;
	_extNotify.setAutoSend(false);
	_running = 0;
	_cleanupStateId = 0;
	_isComplex = false;
	_puppetCleanup = false;
	_altCleanupExists = false;
	_cleanupNotify.setAutoSend(false);
	_doCleanup = false;
	_prevAnim = 0;
	_nextAnim = 0;
	_nearTarget = nullptr;
	_checkNear = false;
	_nearNounTwo = 0;
	_notNearTarget = nullptr;
	_checkNotNear = false;
	_notNearNounTwo = 0;
	_viewTarget = nullptr;
	_checkView = false;
	_viewDistance = 2147483648.0f;
}

void AutoScript::start() {
	_stopRequested = false;
	_finishing = false;
	_current = _hdr;

	for (int i = 0; i < kRegisterCount; i++)
		_registers[i] = 0;

	_running = 1;
	CScript::start();
}

void AutoScript::stop(const Notify *notify) {
	Notify param(notify);
	Animator *animator = g_engine->getApp()->getAnimator();

	_stopRequested = true;

	if (!_isComplex || !_running) {
		if (_curAnim) {
			animator->stopAnim(_curAnim, 0xFFFF, 0);
			_curAnim = 0;
			_finishing = false;
		}

		if (param.getTarget()) {
			Notify moved(&param);

			setExtNotify(&moved);
			forceStop();
		} else {
			_running = 0;
			CScript::stop();
		}
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Stop is calling Attention, error.");

		Notify empty(0, 0);
		Notify moved(&param);

		attention(&moved, &empty, 0, false);
	}

	param.postAndAssign(nullptr);
}

void AutoScript::requestFinish(const Notify *notify) {
	Notify param(notify);
	Animator *animator = g_engine->getApp()->getAnimator();

	_stopRequested = true;
	_finishing = true;

	if (!param.getTarget()) {
		clearExtNotify();
	} else {
		Notify moved(&param);

		setExtNotify(&moved);
	}

	_state = 0;

	if (_actorParent) {
		if (!animator->isActorAnimating(_actorParent))
			setWakeDelay(1);

		animator->startActorMorph(_actorParent, -1);
	} else {
		if (!animator->isModelAnimating(_parent->getName()))
			setWakeDelay(1);
	}

	param.postAndAssign(nullptr);
}

void AutoScript::halt() {
	if (_curAnim) {
		g_engine->getApp()->getAnimator()->stopAnim(_curAnim, 0xFFFF, 0);
		_curAnim = 0;
		_finishing = false;
	}

	if (_cleanupScript)
		_cleanupScript->stop();

	CScript::stop();
	_running = 0;
}

void AutoScript::attention(const Notify *extNotify, const Notify *cleanupNotify, int unused, bool puppetCleanup) {
	Notify extParam(extNotify);
	Notify cleanupParam(cleanupNotify);

	_puppetCleanup = puppetCleanup;

	if (extParam.getTarget()) {
		Notify moved(&extParam);

		setExtNotify(&moved);
	}

	if (cleanupParam.getTarget()) {
		Notify source(&cleanupParam);

		_cleanupNotify.postAndAssign(&source);
	}

	if (_isComplex) {
		_doCleanup = true;
		g_engine->getApp()->getAnimator()->startActorMorph(_actorParent, -1);
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Attention called on a flat file, an error.");

		forceStop();
	}

	extParam.postAndAssign(nullptr);
	cleanupParam.postAndAssign(nullptr);
}

void AutoScript::walkToCleanupPosition(const Notify *notify, bool useAlt) {
	Notify param(notify);
	Notify empty(0, 0);

	_running = 0;
	_curAnim = 0;
	stop(&empty);

	CleanupState *state = &_cleanup;

	if (useAlt && _altCleanupExists)
		state = &_altCleanup;

	Notify moved(&param);

	if (!state->_interruptPosName.empty())
		_actorParent->approachWalkTo(state->_interruptPosName.c_str(), &moved, 0, 0, 1);
	else
		_actorParent->walkToPosition(&state->_interruptPos, &moved, 0, 0, 1);

	param.postAndAssign(nullptr);
}

bool AutoScript::hasCleanupEndAnim(bool useAlt) {
	int endAnim;

	if (useAlt && _altCleanupExists)
		endAnim = _altCleanup._endAnim;
	else
		endAnim = _cleanup._endAnim;

	return endAnim != 0;
}

void AutoScript::startCleanup() {
	CScript::stop();
	_running = 2;
	_doCleanup = false;

	bool isNormal = true;

	if (_puppetCleanup && _altCleanupExists)
		isNormal = false;

	delete _cleanupScript;
	_cleanupScript = new CleanupScript(this, isNormal);
	_cleanupScript->start();
}

void AutoScript::forceStop() {
	if (_actorParent) {
		_actorParent->getFidgetMgr()->setFidgetStates(4);
		_actorParent->setState(3);
	}

	_extNotify.postAndClear();
	_finishing = false;
	_running = 0;

	Notify empty(0, 0);

	stop(&empty);
}

void AutoScript::setExtNotify(const Notify *notify) {
	_extNotify.postAndAssign(notify);
}

void AutoScript::clearExtNotify() {
	_extNotify.postAndAssign(nullptr);
}

int AutoScript::findRegisterSlot(const char *table, char letter) {
	int slot = 0;
	while (slot < kRegisterCount) {
		char entry = table[slot];
		if (letter == entry)
			break;

		if (!entry)
			break;

		slot++;
	}

	return slot;
}

ScrNode *AutoScript::appendNode(ScrNode *node) {
	node->_next = _hdr;
	_hdr->_prev->_next = node;
	_hdr->_prev = node;
	return node;
}

ListNode *AutoScript::addLabelListEntry(ScrNode *node) {
	ListNode *entry = new ListNode(node);

	entry->_next = _labelList;
	_labelList = entry;
	return entry;
}

ScrNode *AutoScript::addAnimNode(const char *animName, bool canMove, int chance, int reg) {
	return appendNode(new AnimNode(animName, chance, canMove, reg));
}

ScrNode *AutoScript::addChooseWalkNode(const Common::Array<Common::String> *names) {
	return appendNode(new ChooseWalkNode(*names));
}

ScrNode *AutoScript::addClearMoodNode() {
	return appendNode(new ClearMoodNode());
}

ScrNode *AutoScript::addDlgNode(const char *name) {
	return appendNode(new DlgNode(name));
}

ScrNode *AutoScript::addExpressionNode(const char *name) {
	return appendNode(new ExpressionNode(name));
}

ScrNode *AutoScript::addSplitGlanceNode(const int *left, const int *right, int durationMs) {
	Point leftPoint(left[0], left[1]);
	Point rightPoint(right[0], right[1]);
	return appendNode(new GlanceNode(&leftPoint, &rightPoint, durationMs));
}

ScrNode *AutoScript::addGlanceNode(int x, int y, int durationMs) {
	return appendNode(new GlanceNode(x, y, durationMs));
}

ScrNode *AutoScript::addGotoNode(const char *label) {
	return appendNode(new GotoNode(label));
}

ScrNode *AutoScript::addIfNode(int reg, int comparison, int value, const char *label) {
	return appendNode(new IfNode(reg, comparison, value, label));
}

ListNode *AutoScript::addLabelNode(const char *label) {
	LabelNode *node = new LabelNode(label);

	appendNode(node);
	return addLabelListEntry(node);
}

ScrNode *AutoScript::addLocationNode(int location) {
	return appendNode(new LocationNode(location));
}

ScrNode *AutoScript::addLookAtNode(const char *noun, const char *lookSpec, const char *duration) {
	return appendNode(new LookAtNode(noun, lookSpec, Gk3Engine::parseFloat(duration)));
}

ScrNode *AutoScript::addLoopNode() {
	return appendNode(new LoopNode());
}

ScrNode *AutoScript::addMathNode(int reg, int op, int value) {
	return appendNode(new MathNode(reg, op, value));
}

ScrNode *AutoScript::addNewIdleNode(const char *script) {
	return appendNode(new NewIdleNode(script));
}

ScrNode *AutoScript::addOneOfAnimNode(const char *animName, bool canMove, int chance, int reg) {
	ScrNode *last = _hdr->_prev;
	if (last->_nodeType != kScrNodeOneOf) {
		last = new OneOfNode();
		appendNode(last);
	}

	OneOfNode *oneOf = static_cast<OneOfNode *>(last);
	AnimNode *anim = new AnimNode(animName, chance, canMove, reg);

	oneOf->_numNodes++;

	if (oneOf->_nodeList)
		oneOf->_nodeList->_prev = anim;

	anim->_prev = nullptr;
	anim->_next = oneOf->_nodeList;
	oneOf->_nodeList = anim;
	return anim;
}

ScrNode *AutoScript::addResetIPosNode(const char *position) {
	if (Common::isAlpha(*position))
		return appendNode(new ResetIPOSNode(position));

	return nullptr;
}

ScrNode *AutoScript::addSetMoodNode(const char *mood) {
	return appendNode(new SetMoodNode(mood));
}

ScrNode *AutoScript::addStopLookAtNode() {
	return appendNode(new StopLookAtNode());
}

ScrNode *AutoScript::addTurnHeadNode(int x, int y, int durationMs) {
	return appendNode(new TurnHeadNode(x, y, durationMs));
}

ScrNode *AutoScript::addWaitNode(int timerMin, int timerMax, int randFreq) {
	return appendNode(new WaitNode(timerMin, timerMax, randFreq, true));
}

ScrNode *AutoScript::addWalkToNode(const char *spec, const char *scriptName, int line) {
	if (!Common::isAlpha(*spec)) {
		float x = Gk3Engine::parseFloat(spec);
		char *token = g_engine->splitTokens(nullptr, kDelimiters);
		if (!token) {
			reportParseError(6, scriptName, line);
			return nullptr;
		}

		float y = Gk3Engine::parseFloat(token);

		token = g_engine->splitTokens(nullptr, kDelimiters);
		if (!token) {
			reportParseError(6, scriptName, line);
			return nullptr;
		}

		float z = Gk3Engine::parseFloat(token);
		return appendNode(new WalkToNode(x, y, z));
	}

	return appendNode(new WalkToNode(spec));
}

ScrNode *AutoScript::findLabelNode(const char *label) {
	ScrNode *node = _hdr->_next;
	if (node == _hdr)
		return nullptr;

	while (true) {
		if (node->_nodeType == kScrNodeLabel) {
			ListNode *entry = _labelList;
			if (entry) {
				ScrNode *found = nullptr;
				bool match = false;
				while (!match) {
					found = entry->_node;
					match = Gk3Engine::stringsEqualIgnoreCase(static_cast<LabelNode *>(found)->_label.c_str(), label);
					entry = static_cast<ListNode *>(entry->_next);
					if (!entry) {
						if (match)
							return found;

						break;
					}
				}

				if (match)
					return found;
			}
		}

		node = node->_next;
		if (node == _hdr)
			return nullptr;
	}
}

void AutoScript::resolveLabels(const char *scriptName) {
	ScrNode *node = _hdr->_next;
	while (node != _hdr) {
		if (node->_nodeType == kScrNodeGoto || node->_nodeType == kScrNodeIf) {
			const Common::String &name = (node->_nodeType == kScrNodeGoto) ? static_cast<GotoNode *>(node)->_label : static_cast<IfNode *>(node)->_label;
			ListNode *entry = _labelList;
			ScrNode *found = nullptr;
			bool match = false;
			while (entry && !match) {
				found = entry->_node;
				match = Gk3Engine::stringsEqualIgnoreCase(static_cast<LabelNode *>(found)->_label.c_str(), name.c_str());
				entry = static_cast<ListNode *>(entry->_next);
			}

			if (match) {
				if (node->_nodeType == kScrNodeGoto)
					static_cast<GotoNode *>(node)->_target = found;
				else
					static_cast<IfNode *>(node)->_target = found;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: label not found - %s", scriptName, name.c_str());
			}
		}

		node = node->_next;
	}
}

void AutoScript::reportParseError(int code, const char *scriptName, int line) {
	const char *text = "<Unknown error>";

	_readError = true;

	switch (code) {
	case 0:
		text = "unknown operator";
		break;

	case 1:
		text = "ran out of registers";
		break;

	case 2:
		text = "no anim specified";
		break;

	case 3:
		text = "no comparison value";
		break;

	case 4:
		text = "no label given";
		break;

	case 5:
		text = "no register specified";
		break;

	case 6:
		text = "USE missing IPOS or CLEANUP";
		break;

	case 7:
		text = "WALKTO missing position information";
		break;

	case 8:
		text = "CHOOSEWALK missing (, ), or position information";
		break;

	case 9:
		text = "CHOOSEWALK requires at least three positions";
		break;

	case 10:
		text = "LOOKAT requires a noun or g3Point";
		break;

	case 11:
		text = "LOOKAT spec should not use B (body) or A (all) in a Gas";
		break;

	case 12:
		text = "SETMOOD requires a mood to set to";
		break;

	case 13:
		text = "EXPRESSION requires an expression to set to";
		break;

	case 14:
		text = "GLANCE requires X, Y, duration or left:x,y right:x,y Duration";
		break;

	case 15:
		text = "TURNHEAD requires percentages for X and Y";
		break;

	case 16:
		text = "cannot convert string to internal type";
		break;

	case 17:
		text = "unrecognized command";
		break;

	default:
		break;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Script %s: %s, line %d", text, scriptName, line);
}

bool AutoScript::loadScript(const char *fileName, bool isProp) {
	Common::Array<Common::String> allowed;
	char registers[kRegisterCount];
	char text[600];
	char lookSpec[3] = { 'E', 0, 0 };
	char duration[3] = { '2', 0, 0 };
	float distance = 0.0f;
	int value = 0;
	int comparison = 1;
	int32 line = 0;
	Common::String label;

	_fileName = fileName;
	_readError = false;

	for (int i = 0; i < kRegisterCount; i++)
		registers[i] = 0;

	if (isProp) {
		allowed.push_back("ANIM");
		allowed.push_back("ONEOF");
		allowed.push_back("WAIT");
		allowed.push_back("WHENNEAR");
		allowed.push_back("WHENNOLONGERNEAR");
		allowed.push_back("LOOP");
		allowed.push_back("IF");
		allowed.push_back("GOTO");
		allowed.push_back("LABEL");
		allowed.push_back("SET");
		allowed.push_back("INC");
		allowed.push_back("DEC");
		allowed.push_back("//");
	}

	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int fileHandle = *fileMgr->open(&handleStorage, fileName, 1);
	if (!fileHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted to load an invalid fidget file: %s", fileName);

		return false;
	}

	GFileStream stream(fileHandle);
	bool failed = false;

	while (!_readError) {
		if (!Gk3Engine::readConfigLine(&stream, text, 600, &line))
			break;

		for (char *letter = text; *letter; letter++)
			*letter = toupper(*letter);

		char *token = g_engine->splitTokens(text, kDelimiters);
		if (!token) {
			warning("AutoScript::loadScript(): the line %d of %s has no command", line, fileName);
			continue;
		}

		if (isProp) {
			bool permitted = false;
			for (uint32 i = 0; i < allowed.size() && !permitted; i++)
				permitted = Gk3Engine::stringsEqualIgnoreCase(allowed[i].c_str(), token);

			if (!permitted) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: used invalid language statement for a prop, line %d", fileName, line);

				_readError = true;
				break;
			}
		}

		if (!scumm_strnicmp(token, "ANIM", 4)) {
			char *animName = g_engine->splitTokens(nullptr, kDelimiters);
			bool canMove = false;
			int chance = 100;
			int reg = -1;
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				if (*next == 'T')
					canMove = true;

				next = g_engine->splitTokens(nullptr, kDelimiters);
				if (next) {
					if (Common::isAlpha(*next)) {
						canMove = *next == 'T';

						if (Gk3Engine::isDeveloperMode())
							warning("Script %s old GAS ANIM, line %d. Only one True or False needed, can it move?", fileName, line);

						next = g_engine->splitTokens(nullptr, kDelimiters);
					}

					if (next) {
						chance = atoi(next);
						next = g_engine->splitTokens(nullptr, kDelimiters);
						if (next) {
							char letter = toupper(*next);

							*next = letter;
							reg = findRegisterSlot(registers, letter);
							if (reg >= kRegisterCount) {
								if (Gk3Engine::isDeveloperMode())
									warning("Script %s: ran out of registers, line %d", fileName, line);

								_readError = true;
							} else {
								registers[reg] = letter;
							}
						}
					}
				}
			}

			if (!animName) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no anim specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addAnimNode(animName, canMove, chance, reg);
		} else if (!scumm_strnicmp(token, "WAIT", 4)) {
			int timerMin = 1;
			int timerMax = 0;
			int randFreq = 100;
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				timerMin = atoi(next);

			next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				timerMax = atoi(next);

			next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				randFreq = atoi(next);

			addWaitNode(timerMin, timerMax, randFreq);
		} else if (!scumm_strnicmp(token, "ONEOF", 5)) {
			char *animName = g_engine->splitTokens(nullptr, kDelimiters);
			bool canMove = false;
			int chance = 100;
			int reg = -1;
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				if (*next == 'T')
					canMove = true;

				next = g_engine->splitTokens(nullptr, kDelimiters);
				if (next) {
					if (Common::isAlpha(*next)) {
						canMove = *next == 'T';

						if (Gk3Engine::isDeveloperMode())
							warning("Script %s uses old form of GAS file's ONEOF, line %d", fileName, line);

						next = g_engine->splitTokens(nullptr, kDelimiters);
					}

					if (next) {
						chance = atoi(next);
						next = g_engine->splitTokens(nullptr, kDelimiters);
						if (next) {
							char letter = toupper(*next);

							*next = letter;
							reg = findRegisterSlot(registers, letter);
							if (reg >= kRegisterCount) {
								if (Gk3Engine::isDeveloperMode())
									warning("Script %s: ran out of registers, line %d", fileName, line);

								_readError = true;
							} else {
								registers[reg] = letter;
							}
						}
					}
				}
			}

			if (!animName) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no anim specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addOneOfAnimNode(animName, canMove, chance, reg);
		} else if (!scumm_strnicmp(token, "LOOP", 4)) {
			addLoopNode();
		} else if (!scumm_strnicmp(token, "IF", 2)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no register specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			char letter = toupper(*next);

			*next = letter;

			int reg = findRegisterSlot(registers, letter);
			if (reg >= kRegisterCount) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: ran out of registers, line %d", fileName, line);

				_readError = true;
				continue;
			}

			registers[reg] = letter;

			char *operatorToken = g_engine->splitTokens(nullptr, kDelimiters);
			if (!operatorToken) {
				warning("AutoScript::loadScript(): the IF of %s on line %d has no operator", fileName, line);
				_readError = true;
				break;
			}

			if (*operatorToken == '<') {
				comparison = 2;
			} else if (*operatorToken == '=') {
				comparison = 1;
			} else if (*operatorToken == '>') {
				comparison = 0;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: unknown operator %s, line %d", fileName, operatorToken, line);

				_readError = true;
			}

			if (_readError)
				break;

			next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				value = atoi(next);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no comparison value, line %d", fileName, line);

				_readError = true;
			}

			next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no label given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addIfNode(reg, comparison, value, next);
		} else if (!scumm_strnicmp(token, "GOTO", 4)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no label given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addGotoNode(next);
		} else if (!scumm_strnicmp(token, "LABEL", 5)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no label given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addLabelNode(next);
		} else if (!scumm_strnicmp(token, "SET", 3) && scumm_strnicmp(token, "SETMOOD", 7) && scumm_strnicmp(token, "SETDLGCAMS", 10)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				char letter = toupper(*next);

				*next = letter;

				int reg = findRegisterSlot(registers, letter);
				if (reg < kRegisterCount) {
					registers[reg] = letter;
					next = g_engine->splitTokens(nullptr, kDelimiters);
					if (next)
						value = atoi(next);
					else
						value = 0;

					addMathNode(reg, kScrNodeSet, value);
					continue;
				}

				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: ran out of registers, line %d", fileName, line);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no register specified, line %d", fileName, line);
			}

			_readError = true;
			continue;
		} else if (!scumm_strnicmp(token, "INC", 3)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no register specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			char letter = toupper(*next);

			*next = letter;

			int reg = findRegisterSlot(registers, letter);
			if (reg >= kRegisterCount) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: ran out of registers, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addMathNode(reg, kScrNodeInc, 0);
		} else if (!scumm_strnicmp(token, "DEC", 3)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no register specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			char letter = toupper(*next);

			*next = letter;

			int reg = findRegisterSlot(registers, letter);
			if (reg >= kRegisterCount) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: ran out of registers, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addMathNode(reg, kScrNodeDec, 0);
		} else if (!scumm_strnicmp(token, "//", 2)) {
		} else if (!scumm_strnicmp(token, "RESETIPOS", 9)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no position label given for RESETIPOS, line %d", fileName, line);

				_readError = true;
				continue;
			}

			if (!Common::isAlpha(*next)) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: g3 points (numbers) do not work with RESETIPOS, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addResetIPosNode(next);
		} else if (!scumm_strnicmp(token, "SETDLGCAMS", 10)) {
			if (g_engine->hasCurrentConversation()) {
				ConversationMgr *conversations = g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr();

				conversations->clearDialogueCameras();

				for (int i = 0; i < 6; i++) {
					char *next = g_engine->splitTokens(nullptr, kDelimiters);
					if (!next)
						break;

					conversations->addDialogueCamera(next);
				}
			}
		} else if (!scumm_strnicmp(token, "CLEARDLGCAMS", 12)) {
			if (g_engine->hasCurrentConversation())
				g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr()->clearDialogueCameras();
		} else if (!scumm_strnicmp(token, "WALKTO", 6)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				_isComplex = true;
				addWalkToNode(next, fileName, line);
			} else {
				reportParseError(7, fileName, line);
			}
		} else if (!scumm_strnicmp(token, "LOOKAT", 6)) {
			char *noun = g_engine->splitTokens(nullptr, kDelimiters);
			if (!noun) {
				reportParseError(10, fileName, line);
				failed = true;
				break;
			}

			char *spec = g_engine->splitTokens(nullptr, kDelimiters);
			if (spec) {
				if (strstr(spec, "AB"))
					reportParseError(11, fileName, line);

				char *durationToken = g_engine->splitTokens(nullptr, kDelimiters);
				if (!durationToken)
					durationToken = duration;

				addLookAtNode(noun, spec, durationToken);
			} else {
				addLookAtNode(noun, lookSpec, duration);
			}
		} else if (!scumm_strnicmp(token, "TURNHEAD", 8)) {
			char *x = g_engine->splitTokens(nullptr, kDelimiters);
			char *y = g_engine->splitTokens(nullptr, kDelimiters);
			char *durationToken = g_engine->splitTokens(nullptr, kDelimiters);

			if (!x || !y) {
				reportParseError(15, fileName, line);
				failed = true;
				break;
			}

			int turnX = atoi(x);
			int turnY = atoi(y);

			if (durationToken)
				addTurnHeadNode(turnX, turnY, atoi(durationToken));
			else
				addTurnHeadNode(turnX, turnY, 1000);
		} else if (!scumm_strnicmp(token, "STOPLOOKAT", 10)) {
			addStopLookAtNode();
		} else if (!scumm_strnicmp(token, "SETMOOD", 7)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				addSetMoodNode(next);
			else
				reportParseError(12, fileName, line);
		} else if (!scumm_strnicmp(token, "CLEARMOOD", 9)) {
			addClearMoodNode();
		} else if (!scumm_strnicmp(token, "EXPRESSION", 13)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				addExpressionNode(next);
			else
				reportParseError(13, fileName, line);
		} else if (!scumm_strnicmp(token, "GLANCE", 6)) {
			char *first = g_engine->splitTokens(nullptr, kDelimiters);
			char *second = g_engine->splitTokens(nullptr, kDelimiters);
			char *third = g_engine->splitTokens(nullptr, kDelimiters);
			if (!first || !second || !third) {
				reportParseError(14, fileName, line);
				failed = true;
				break;
			}

			int leftX = atoi(first);
			int leftY = atoi(second);
			int rightX = atoi(third);
			int rightY = 0;
			char *fourth = g_engine->splitTokens(nullptr, kDelimiters);
			if (fourth)
				rightY = atoi(fourth);
			else
				addGlanceNode(leftX, leftY, rightX);

			if (fourth) {
				char *fifth = g_engine->splitTokens(nullptr, kDelimiters);
				if (fifth) {
					int leftPoint[2] = { leftX, leftY };
					int rightPoint[2] = { rightX, rightY };

					addSplitGlanceNode(leftPoint, rightPoint, atoi(fifth));
				} else {
					reportParseError(14, fileName, line);
				}
			}
		} else if (!scumm_strnicmp(token, "NEWIDLE", 7)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				if (!strstr(next, ".GAS"))
					Common::strlcat(next, ".GAS", text + sizeof(text) - next);

				addNewIdleNode(next);
				continue;
			}

			if (Gk3Engine::isDeveloperMode())
				warning("Script %s: no new script given, line %d", fileName, line);

			_readError = true;
			continue;
		} else if (!scumm_strnicmp(token, "DLG", 3)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no new script given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addDlgNode(next);
		} else if (!scumm_strnicmp(token, "LOCATION", 11)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			int location;

			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no location given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			if (!Gk3Engine::parseLocationCode(next, &location)) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: bad location given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addLocationNode(location);
		} else if (!scumm_strnicmp(token, "WHENNEAR", 8)) {
			char *noun = g_engine->splitTokens(nullptr, kDelimiters);
			char *range = g_engine->splitTokens(nullptr, kDelimiters);
			char *target = g_engine->splitTokens(nullptr, kDelimiters);
			if (!noun || !range || !target) {
				reportParseError(6, fileName, line);
				failed = true;
				break;
			}

			_checkNear = true;
			distance = Gk3Engine::parseFloat(range);
			label = target;
			_nearMap[Common::String(noun)] = Common::Pair<float, Common::String>(distance, label);

			char *second = g_engine->splitTokens(nullptr, kDelimiters);
			if (second) {
				_nearNounTwo = Gk3Engine::parseNoun(second);
				continue;
			}

			if (!isProp)
				continue;

			if (Gk3Engine::isDeveloperMode())
				warning("Script %s: WhenNear used for a prop w/o second noun, line %d", fileName, line);

			_readError = true;
			continue;
		} else if (!scumm_strnicmp(token, "WHENNOLONGERNEAR", 16)) {
			char *noun = g_engine->splitTokens(nullptr, kDelimiters);
			char *range = g_engine->splitTokens(nullptr, kDelimiters);
			char *target = g_engine->splitTokens(nullptr, kDelimiters);
			if (!noun || !range || !target) {
				reportParseError(6, fileName, line);
				failed = true;
				break;
			}

			_checkNotNear = true;
			distance = Gk3Engine::parseFloat(range);
			label = target;
			_notNearMap[Common::String(noun)] = Common::Pair<float, Common::String>(distance, label);

			char *second = g_engine->splitTokens(nullptr, kDelimiters);
			if (second) {
				_notNearNounTwo = Gk3Engine::parseNoun(second);
				continue;
			}

			if (!isProp)
				continue;

			if (Gk3Engine::isDeveloperMode())
				warning("Script %s: WhenNoLongerNear used for a prop w/o second noun, line %d", fileName, line);

			_readError = true;
			continue;
		} else if (!scumm_strnicmp(token, "WHENINVIEW", 10)) {
			char *noun = g_engine->splitTokens(nullptr, kDelimiters);
			char *range = g_engine->splitTokens(nullptr, kDelimiters);
			char *target = g_engine->splitTokens(nullptr, kDelimiters);
			if (!noun || !range || !target) {
				reportParseError(6, fileName, line);
				failed = true;
				break;
			}

			_checkView = true;
			distance = Gk3Engine::parseFloat(range);
			label = target;
			_viewMap[Common::String(noun)] = Common::Pair<float, Common::String>(distance, label);

			char *fourth = g_engine->splitTokens(nullptr, kDelimiters);
			if (fourth)
				_viewDistance = Gk3Engine::parseFloat(fourth);
		} else if (!scumm_strnicmp(token, "CHOOSEWALK", 10)) {
			char *open = g_engine->splitTokens(nullptr, kDelimiters);
			if (!open || *open != '(') {
				reportParseError(8, fileName, line);
				failed = true;
				break;
			}

			Common::Array<Common::String> positions;
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				warning("AutoScript::loadScript(): the CHOOSEWALK of %s on line %d has no positions", fileName, line);
				reportParseError(8, fileName, line);
				failed = true;
				break;
			}

			bool broken = false;

			while (*next != ')') {
				positions.push_back(next);
				next = g_engine->splitTokens(nullptr, kDelimiters);
				if (!next) {
					reportParseError(8, fileName, line);
					broken = true;
					break;
				}
			}

			if (broken) {
				failed = true;
				break;
			}

			if (positions.size() < 3)
				reportParseError(9, fileName, line);

			addChooseWalkNode(&positions);
		} else {
			if (scumm_strnicmp(token, "USE", 3) && scumm_strnicmp(token, "USETALK", 7)) {
				_readError = strlen(token) != 0;
				if (!_readError)
					continue;

				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: unrecognized command '%s' on line %d", fileName, token, line);

				continue;
			}

			bool useAlt = scumm_strnicmp(token, "USETALK", 7) == 0;
			CleanupState *state = useAlt ? &_altCleanup : &_cleanup;

			if (useAlt)
				_altCleanupExists = true;

			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				reportParseError(6, fileName, line);
				continue;
			}

			_isComplex = true;

			if (!scumm_strnicmp(next, "CLEARMOOD", 9))
				state->_clearMood = true;

			if (!scumm_strnicmp(next, "IPOS", 4)) {
				char *position = g_engine->splitTokens(nullptr, kDelimiters);
				if (!position) {
					reportParseError(6, fileName, line);
					failed = true;
					break;
				}

				if (Common::isAlpha(*position)) {
					state->_interruptPosName = position;
					state->_endAtIPos = true;
					state->_iPosExists = true;
				} else {
					state->_interruptPos.x = Gk3Engine::parseFloat(position);

					char *second = g_engine->splitTokens(nullptr, kDelimiters);
					if (!second) {
						reportParseError(6, fileName, line);
						failed = true;
						break;
					}

					state->_interruptPos.y = Gk3Engine::parseFloat(second);

					char *third = g_engine->splitTokens(nullptr, kDelimiters);
					if (!third) {
						reportParseError(6, fileName, line);
						failed = true;
						break;
					}

					state->_endAtIPos = true;
					state->_iPosExists = true;
					state->_interruptPos.z = Gk3Engine::parseFloat(third);
				}

				char *endAnim = g_engine->splitTokens(nullptr, kDelimiters);
				if (endAnim)
					state->_endAnim = g_engine->loadAnimHandle(endAnim, -1, 0);
			} else if (!scumm_strnicmp(next, "CLEANUP", 7)) {
				char *from = g_engine->splitTokens(nullptr, kDelimiters);
				char *to = g_engine->splitTokens(nullptr, kDelimiters);
				if (!from || !to) {
					reportParseError(6, fileName, line);
					failed = true;
					break;
				}

				state->_animMap[Common::String(from)] = to;
			} else {
				if (!scumm_strnicmp(next, "SETFLAG", 7)) {
					char *flagName = g_engine->splitTokens(nullptr, kDelimiters);
					int flag;

					if (!flagName) {
						warning("AutoScript::loadScript(): the SETFLAG of %s on line %d has no flag", fileName, line);
						continue;
					}

					if (Gk3Engine::findFlagByName(flagName, &flag))
						state->_setFlag = flag;

					continue;
				}

				if (!scumm_strnicmp(next, "CLEARFLAG", 9)) {
					char *flagName = g_engine->splitTokens(nullptr, kDelimiters);
					int flag;

					if (!flagName) {
						warning("AutoScript::loadScript(): the CLEARFLAG of %s on line %d has no flag", fileName, line);
						continue;
					}

					if (Gk3Engine::findFlagByName(flagName, &flag))
						state->_clearFlag = flag;

					continue;
				}

				if (scumm_strnicmp(next, "NEWIDLE", 7)) {
					reportParseError(6, fileName, line);
					continue;
				}

				char *script = g_engine->splitTokens(nullptr, kDelimiters);
				if (!script) {
					reportParseError(6, fileName, line);
					failed = true;
					break;
				}

				if (!strstr(script, ".GAS"))
					Common::strlcat(script, ".GAS", text + sizeof(text) - script);

				state->_newIdle = script;
			}
		}
	}

	if (failed) {
		fileMgr->close(fileHandle);
		return false;
	}

	resolveLabels(fileName);
	fileMgr->close(fileHandle);
	return !_readError;
}

bool AutoScript::isAnimMissingFromMap(int animHandle, const CleanupState *state) {
	Common::String name = g_engine->getAnim(animHandle)->getName();
	return state->_animMap.find(name) == state->_animMap.end();
}

int AutoScript::runStep(int step) {
	int result = 2;
	bool compare = false;
	Animator *animator = g_engine->getApp()->getAnimator();

	if (_actorParent && !_actorParent->isVisible()) {
		Notify empty(0, 0);

		stop(&empty);
		_actorParent->setState(3);
		return 2;
	}

	if (step) {
		if (_finishing)
			forceStop();

		return 2;
	}

	ScrNode *current = _current;
	if (current->_nodeType == kScrNodeNewIdle && _doCleanup) {
		startCleanup();
		return 3;
	}

	ScrNode *node = current->_next;
	int curAnim = _curAnim;

	_current = node;

	if (curAnim)
		_prevAnim = curAnim;

	_curAnim = 0;

	if (_checkView)
		checkWhenInView();

	if (_viewTarget) {
		node = _viewTarget;
		_viewTarget = nullptr;
	}

	if (_checkNear)
		checkWhenNear();

	if (_nearTarget) {
		node = _nearTarget;
		_nearTarget = nullptr;
	}

	if (_checkNotNear)
		checkWhenNoLongerNear();

	if (_notNearTarget) {
		node = _notNearTarget;
		_notNearTarget = nullptr;
	}

	bool reachedAction = false;
	while (!reachedAction) {
		if (!node) {
			warning("AutoScript::runStep(): the script %s jumps to a missing node", _fileName.c_str());
			forceStop();
			return 3;
		}

		switch (node->_nodeType) {
		case kScrNodeClearMood:
			_actorParent->clearMood();
			node = node->_next;
			break;

		case kScrNodeExpression: {
			ExpressionNode *expression = static_cast<ExpressionNode *>(node);

			if (_actorParent->isFaceAttached())
				_actorParent->getFace()->playExpression(expression->_expression.c_str());

			node = node->_next;
			break;
		}

		case kScrNodeGlance: {
			GlanceNode *glance = static_cast<GlanceNode *>(node);
			if (glance->_x == -99999) {
				if (_actorParent->isFaceAttached())
					_actorParent->getFace()->getEyes()->glance(&glance->_left.x, &glance->_right.x, glance->_duration, 1, nullptr);
			} else {
				if (_actorParent->isFaceAttached())
					_actorParent->getFace()->getEyes()->glance(glance->_x, glance->_y, glance->_duration, 1, nullptr);
			}

			node = node->_next;
			break;
		}

		case kScrNodeGoto: {
			GotoNode *go = static_cast<GotoNode *>(node);
			ScrNode *target = go->_target;
			if (!target)
				target = findLabelNode(go->_label.c_str());

			node = target;
			break;
		}

		case kScrNodeHdr:
			forceStop();
			reachedAction = true;
			break;

		case kScrNodeIf: {
			IfNode *conditional = static_cast<IfNode *>(node);
			int value = _registers[conditional->_reg];

			if (conditional->_comparison == 0) {
				compare = value > conditional->_value;
			} else if (conditional->_comparison == 1) {
				compare = value == conditional->_value;
			} else if (conditional->_comparison == 2) {
				compare = value < conditional->_value;
			}

			if (!compare)
				node = node->_next;
			else
				node = conditional->_target;

			break;
		}

		case kScrNodeLabel:
			node = node->_next;
			break;

		case kScrNodeLocation: {
			int actorIndex;

			Gk3Engine::findActorByNoun(_actorParent->getNoun(), &actorIndex);
			g_engine->getApp()->getFlagMgr()->setActorLocation(actorIndex, static_cast<LocationNode *>(node)->_location);
			node = node->_next;
			break;
		}

		case kScrNodeLookAt: {
			LookAtNode *lookAt = static_cast<LookAtNode *>(node);
			Common::String actorName = Gk3Engine::nounToString(_actorParent->getNoun());

			g_engine->getApp()->getGenerics()->lookitNoun(actorName.c_str(), lookAt->_noun.c_str(), lookAt->_lookSpec.c_str(), lookAt->_duration, 0);
			node = node->_next;
			break;
		}

		case kScrNodeLoop:
			node = _hdr->_next;
			break;

		case kScrNodeNewIdle:
			_actorParent->getFidgetMgr()->requestIdleFidget(static_cast<NewIdleNode *>(node)->_script.c_str());
			_state = -1;
			_current = node;
			setWakeDelay(1);
			return 2;

		case kScrNodeResetIPos:
			if (_puppetCleanup && _altCleanupExists)
				_altCleanup._interruptPosName = static_cast<ResetIPOSNode *>(node)->_position;
			else
				_cleanup._interruptPosName = static_cast<ResetIPOSNode *>(node)->_position;

			node = node->_next;
			break;

		case kScrNodeSetMood:
			if (_actorParent->isFaceAttached())
				_actorParent->getFace()->setMood(static_cast<SetMoodNode *>(node)->_mood.c_str());

			node = node->_next;
			break;

		case kScrNodeStopLookAt: {
			Common::String actorName = Gk3Engine::nounToString(_actorParent->getNoun());

			g_engine->getApp()->getGenerics()->lookitCancel(actorName.c_str());
			node = node->_next;
			break;
		}

		case kScrNodeTurnHead: {
			TurnHeadNode *turn = static_cast<TurnHeadNode *>(node);

			_actorParent->turnHead(turn->_x, turn->_y, turn->_durationMs);
			node = node->_next;
			break;
		}

		case kScrNodeDec:
			_registers[static_cast<MathNode *>(node)->_reg]--;
			node = node->_next;
			break;

		case kScrNodeInc:
			_registers[static_cast<MathNode *>(node)->_reg]++;
			node = node->_next;
			break;

		case kScrNodeSet: {
			MathNode *math = static_cast<MathNode *>(node);

			_registers[math->_reg] = math->_value;
			node = node->_next;
			break;
		}

		default:
			reachedAction = true;
			break;
		}
	}

	_current = node;

	if (_doCleanup) {
		startCleanup();
		return 3;
	}

	if (_actorParent)
		_stopRequested = _actorParent->startQueuedFidget();

	if (_stopRequested) {
		_state = 0;
		setWakeDelay(1);
		return 3;
	}

	_state = -1;
	_prevNodeToAffectModel = node;

	Notify empty(0, 0);
	AnimNode *anim = nullptr;

	switch (node->_nodeType) {
	case kScrNodeAnim:
		anim = static_cast<AnimNode *>(node);
		break;

	case kScrNodeChooseWalk: {
		if (!_actorParent) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a ChooseWalk in fidget script with %s.", _parent->getName());

			return 1;
		}

		_prevAnim = 0;

		const Common::String *position = static_cast<ChooseWalkNode *>(node)->pickPosition();
		if (position)
			_actorParent->approachWalkTo(position->c_str(), &empty, 0, 0, 1);

		return result;
	}

	case kScrNodeDlg: {
		Notify scriptNotify;

		getNotifyHandle(&scriptNotify);
		g_engine->getApp()->getDialogueMgr()->playDialogue(static_cast<DlgNode *>(node)->_dialogue.c_str(), &scriptNotify, 1, 0);
		return result;
	}

	case kScrNodeOneOf: {
		OneOfNode *oneOf = static_cast<OneOfNode *>(node);
		if (oneOf->_numNodes == 0) {
			warning("AutoScript::runStep(): the ONEOF node has no animations");
			setWakeDelay(1);
			return result;
		}

		int choice = g_engine->getRandomValue() % oneOf->_numNodes;
		ScrNode *chosen = oneOf->_nodeList;

		while (choice > 0) {
			chosen = chosen->_next;
			choice--;
		}

		anim = static_cast<AnimNode *>(chosen);
		break;
	}

	case kScrNodeWait: {
		WaitNode *wait = static_cast<WaitNode *>(node);
		if (g_engine->getRandomValue() % 100 < wait->_randFreq) {
			_curAnim = 0;

			if (wait->_timerMax) {
				int range = wait->_timerMax - wait->_timerMin + wait->_timerMin;
				if (range == 0) {
					warning("AutoScript::runStep(): the wait range is zero");
					setWakeDelaySeconds((uint16)wait->_timerMin);
				} else {
					setWakeDelaySeconds((uint16)(wait->_timerMin + g_engine->getRandomValue() % range));
				}
			} else {
				setWakeDelaySeconds((uint16)wait->_timerMin);
			}

			return result;
		}

		setWakeDelay(1);
		return result;
	}

	case kScrNodeWalkTo: {
		if (!_actorParent) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WalkTo in fidget script with %s.", _parent->getName());

			return 1;
		}

		WalkToNode *walkTo = static_cast<WalkToNode *>(node);

		_prevAnim = 0;

		if (walkTo->_position.empty())
			_actorParent->walkToPosition(&walkTo->_point, &empty, 0, 0, 1);
		else
			_actorParent->approachWalkTo(walkTo->_position.c_str(), &empty, 0, 0, 1);

		return result;
	}

	default:
		result = 3;

		if (Gk3Engine::isDeveloperMode())
			warning("Non-Looping gas file!");

		return result;
	}

	if (g_engine->getRandomValue() % 100 >= anim->_randFreq) {
		if (anim->_reg >= 0)
			_registers[anim->_reg] = 0;

		setWakeDelay(1);
		return result;
	}

	if (anim->_reg >= 0)
		_registers[anim->_reg] = 1;

	int32 frames;

	g_engine->getAnimFrame(anim->_anim, &frames);

	if (!frames) {
		if (Gk3Engine::isDeveloperMode())
			warning("Zero frame animation: %s", g_engine->getAnim(anim->_anim)->getName());

		setWakeDelay(1);
		return result;
	}

	_curAnim = anim->_anim;

	Notify scriptNotify;

	getNotifyHandle(&scriptNotify);
	animator->startAnim(anim->_anim, false, &scriptNotify, anim->_allowMove, false, true);
	return result;
}

int AutoScript::runCleanupStep(int step, bool isNormal) {
	int result = 2;
	CleanupState *state = &_cleanup;
	Animator *animator = g_engine->getApp()->getAnimator();
	bool fromNewIdle = false;

	if (!isNormal)
		state = &_altCleanup;

	switch (step) {
	case 0: {
		int nodeType = _current->_nodeType;
		bool immediate = false;
		bool endStep = false;
		bool afterAnim = false;
		bool afterWait = false;

		if (nodeType == kScrNodeNewIdle) {
			fromNewIdle = true;

			if (!_prevNodeToAffectModel)
				immediate = true;
			else
				nodeType = _prevNodeToAffectModel->_nodeType;
		}

		if (!immediate) {
			if (nodeType == kScrNodeAnim || nodeType == kScrNodeDlg || nodeType == kScrNodeOneOf)
				afterAnim = true;
			else if (nodeType == kScrNodeChooseWalk || nodeType == kScrNodeWalkTo)
				immediate = true;
			else if (nodeType == kScrNodeWait)
				afterWait = true;
			else
				endStep = true;
		}

		if (endStep)
			break;

		if (afterAnim) {
			if (!_prevAnim) {
				immediate = true;
			} else if (isAnimMissingFromMap(_prevAnim, state)) {
				_cleanupScript->_state = 1;
				_cleanupScript->setWakeDelay(1);
				break;
			} else if (fromNewIdle) {
				_cleanupStateId = 0;
				_cleanupScript->setWakeDelay(1);
				break;
			} else {
				Common::String name = g_engine->getAnim(_prevAnim)->getName();
				Common::StableMap<Common::String, Common::String, StringLessNoCase>::iterator entry = state->_animMap.find(name);
				if (entry != state->_animMap.end()) {
					_cleanupStateId = 1;
					_curAnim = g_engine->loadAnimHandle(entry->second.c_str(), -1, 0);
				}

				_cleanupScript->setWakeDelay(1);
				break;
			}
		}

		if (afterWait) {
			if (!_prevAnim || isAnimMissingFromMap(_prevAnim, state)) {
				immediate = true;
			} else {
				_cleanupStateId = 0;
				_cleanupScript->setWakeDelay(1);
				break;
			}
		}

		if (immediate) {
			_cleanupScript->_state = 1;
			_cleanupScript->setWakeDelay(1);
		}

		break;
	}

	case 1: {
		int selected;
		Common::String key;

		if (_cleanupStateId == 0)
			selected = _prevAnim;
		else if (_cleanupStateId == 1)
			selected = _curAnim;
		else if (_cleanupStateId == 2)
			selected = _nextAnim;
		else
			selected = 0;

		if (_cleanupStateId <= 2 && selected)
			key = g_engine->getAnim(selected)->getName();

		Common::StableMap<Common::String, Common::String, StringLessNoCase>::iterator entry = state->_animMap.find(key);
		if (entry == state->_animMap.end()) {
			if (_nextAnim)
				_curAnim = _nextAnim;

			_nextAnim = 0;

			if (!_curAnim) {
				_cleanupScript->setWakeDelay(1);
				break;
			}

			Notify notify;

			_cleanupScript->getNotifyHandle(&notify);
			animator->startAnim(_curAnim, false, &notify, true, false, true);
			break;
		}

		_cleanupScript->_state = 0;
		_nextAnim = g_engine->loadAnimHandle(entry->second.c_str(), -1, 0);

		int previousState = _cleanupStateId;

		_curAnim = g_engine->loadAnimHandle(key.c_str(), -1, 0);
		_cleanupStateId = 2;

		if (!previousState) {
			_cleanupScript->setWakeDelay(1);
			break;
		}

		Notify notify;

		_cleanupScript->getNotifyHandle(&notify);
		animator->startAnim(_curAnim, false, &notify, true, false, true);
		_curAnim = 0;
		break;
	}

	case 2:
		if (state->_endAtIPos && state->_iPosExists) {
			if (!state->_interruptPosName.empty()) {
				Notify notify;

				_cleanupScript->getNotifyHandle(&notify);
				_actorParent->approachWalkTo(state->_interruptPosName.c_str(), &notify, 0, 0, 1);
				break;
			}

			Vector3 zero(0.0f, 0.0f, 0.0f);
			Vector3 position(state->_interruptPos.x, state->_interruptPos.y, state->_interruptPos.z);
			if (!position.approxEquals(&zero.x)) {
				Notify notify;

				_cleanupScript->getNotifyHandle(&notify);
				_actorParent->walkToPosition(&state->_interruptPos, &notify, 0, 0, 1);
				break;
			}
		}

		_cleanupScript->setWakeDelay(1);
		break;

	case 3:
		if (state->_endAnim) {
			Notify notify;

			_cleanupScript->getNotifyHandle(&notify);
			animator->startAnim(state->_endAnim, false, &notify, true, false, true);
			break;
		}

		_cleanupScript->setWakeDelay(1);
		break;

	case 4:
		_prevAnim = 0;
		_running = 0;
		result = 3;

		if (state->_setFlag != -1)
			g_engine->getApp()->getFlagMgr()->setFlag(state->_setFlag, true);

		if (state->_clearFlag != -1)
			g_engine->getApp()->getFlagMgr()->setFlag(state->_clearFlag, false);

		if (state->_clearMood)
			_actorParent->clearMood();

		if (!state->_newIdle.empty())
			_actorParent->getFidgetMgr()->requestIdleFidget(state->_newIdle.c_str());

		break;

	default:
		break;
	}

	return result;
}

void AutoScript::checkWhenNear() {
	NearEntryMap::iterator entry = _nearMap.begin();
	if (entry == _nearMap.end()) {
		_nearTarget = nullptr;
		return;
	}

	Animator *animator = g_engine->getApp()->getAnimator();
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	int noun = Gk3Engine::parseNoun(entry->first.c_str());
	if (!noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted a WhenNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

		return;
	}

	float distance = entry->second.first;
	Vector3 first;
	Vector3 second;
	Actor *actor = animator->findActorById(noun);
	if (actor) {
		const Vec3 *position = actor->getWalker()->getCurPos();

		first.x = position->x;
		first.y = position->y;
		first.z = position->z;
	} else {
		ModelObject *model = sceneData->getModelFromNoun(noun);
		if (!model) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WhenNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

			return;
		}

		if (model->getType() == 4) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WhenNear in fidget script with first Noun as %s. It is a scene model.", entry->first.c_str());

			return;
		}

		BoundingBox *bounds = g_engine->getModelBoundingBox(model->getHandle());
		Vector3 corners[2];

		corners[0].x = bounds->min.x;
		corners[0].y = bounds->min.y;
		corners[0].z = bounds->min.z;
		corners[1].x = bounds->max.x;
		corners[1].y = bounds->max.y;
		corners[1].z = bounds->max.z;
		corners[0].midpointOfPair(&first.x);
	}

	if (_nearNounTwo) {
		Actor *otherActor = animator->findActorById(_nearNounTwo);
		if (otherActor) {
			const Vec3 *position = otherActor->getWalker()->getCurPos();

			second.x = position->x;
			second.y = position->y;
			second.z = position->z;
		} else {
			ModelObject *otherModel = sceneData->getModelFromNoun(_nearNounTwo);
			if (!otherModel) {
				if (Gk3Engine::isDeveloperMode())
					warning("Attempted a WhenNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

				return;
			}

			BoundingBox sceneBounds;
			BoundingBox *bounds;

			if (otherModel->getType() == 4) {
				g_engine->getSceneModelBounds(&sceneBounds, sceneData->getGraphicsScene(), otherModel->getName());
				bounds = &sceneBounds;
			} else {
				bounds = g_engine->getModelBoundingBox(otherModel->getHandle());
			}

			Vector3 corners[2];

			corners[0].x = bounds->min.x;
			corners[0].y = bounds->min.y;
			corners[0].z = bounds->min.z;
			corners[1].x = bounds->max.x;
			corners[1].y = bounds->max.y;
			corners[1].z = bounds->max.z;
			corners[0].midpointOfPair(&second.x);
		}

		if (distance > fabs(first.distanceTo(&second.x))) {
			ScrNode *label = findLabelNode(entry->second.second.c_str());

			_checkNear = false;
			_nearTarget = label;
			return;
		}

		_nearTarget = nullptr;
		return;
	}

	const Vec3 *ownPosition = _actorParent->getWalker()->getCurPos();
	if (distance > fabs(first.distanceTo(&ownPosition->x))) {
		ScrNode *label = findLabelNode(entry->second.second.c_str());

		_checkNear = false;
		_nearTarget = label;
		return;
	}

	_nearTarget = nullptr;
}

void AutoScript::checkWhenNoLongerNear() {
	NearEntryMap::iterator entry = _notNearMap.begin();
	if (entry == _notNearMap.end()) {
		_notNearTarget = nullptr;
		return;
	}

	Animator *animator = g_engine->getApp()->getAnimator();
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	int noun = Gk3Engine::parseNoun(entry->first.c_str());
	if (!noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted a WhenNoLongerNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

		return;
	}

	float distance = entry->second.first;
	Vector3 first;
	Vector3 second;
	Actor *actor = animator->findActorById(noun);
	if (actor) {
		const Vec3 *position = actor->getWalker()->getCurPos();

		first.x = position->x;
		first.y = position->y;
		first.z = position->z;
	} else {
		ModelObject *model = sceneData->getModelFromNoun(noun);
		if (!model) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WhenNoLongerNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

			return;
		}

		if (model->getType() == 4) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WhenNoLongerNear in fidget script with first Noun as %s. It is a scene model.", entry->first.c_str());

			return;
		}

		BoundingBox *bounds = g_engine->getModelBoundingBox(model->getHandle());
		Vector3 corners[2];

		corners[0].x = bounds->min.x;
		corners[0].y = bounds->min.y;
		corners[0].z = bounds->min.z;
		corners[1].x = bounds->max.x;
		corners[1].y = bounds->max.y;
		corners[1].z = bounds->max.z;
		corners[0].midpointOfPair(&first.x);
	}

	if (_notNearNounTwo) {
		Actor *otherActor = animator->findActorById(_notNearNounTwo);
		if (otherActor) {
			const Vec3 *position = otherActor->getWalker()->getCurPos();

			second.x = position->x;
			second.y = position->y;
			second.z = position->z;
		} else {
			ModelObject *otherModel = sceneData->getModelFromNoun(_notNearNounTwo);
			if (!otherModel) {
				if (Gk3Engine::isDeveloperMode())
					warning("Attempted a WhenNoLongerNear in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

				return;
			}

			BoundingBox sceneBounds;
			BoundingBox *bounds;

			if (otherModel->getType() == 4) {
				g_engine->getSceneModelBounds(&sceneBounds, sceneData->getGraphicsScene(), otherModel->getName());
				bounds = &sceneBounds;
			} else {
				bounds = g_engine->getModelBoundingBox(otherModel->getHandle());
			}

			Vector3 corners[2];

			corners[0].x = bounds->min.x;
			corners[0].y = bounds->min.y;
			corners[0].z = bounds->min.z;
			corners[1].x = bounds->max.x;
			corners[1].y = bounds->max.y;
			corners[1].z = bounds->max.z;
			corners[0].midpointOfPair(&second.x);
		}

		if (distance < fabs(first.distanceTo(&second.x))) {
			ScrNode *label = findLabelNode(entry->second.second.c_str());

			_checkNotNear = false;
			_notNearTarget = label;
			return;
		}

		_notNearTarget = nullptr;
		return;
	}

	const Vec3 *ownPosition = _actorParent->getWalker()->getCurPos();
	if (distance < fabs(first.distanceTo(&ownPosition->x))) {
		ScrNode *label = findLabelNode(entry->second.second.c_str());

		_checkNotNear = false;
		_notNearTarget = label;
		return;
	}

	_notNearTarget = nullptr;
}

void AutoScript::checkWhenInView() {
	NearEntryMap::iterator entry = _viewMap.begin();
	if (entry == _viewMap.end()) {
		_viewTarget = nullptr;
		return;
	}

	int noun = Gk3Engine::parseNoun(entry->first.c_str());
	if (!noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted a WhenInView in fidget script with Noun %s ,unknown or not in the current scene.", entry->first.c_str());

		return;
	}

	if (!_actorParent->inView(noun, entry->second.first, _viewDistance)) {
		_viewTarget = nullptr;
		return;
	}

	ScrNode *label = findLabelNode(entry->second.second.c_str());

	_checkView = false;
	_viewTarget = label;
}

} // End of namespace Gk3
