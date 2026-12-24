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

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/events/events.h"
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/action_nodes.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/camera.h"
#include "gk3/game/control_nodes.h"
#include "gk3/game/conversation.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun.h"
#include "gk3/game/scene.h"
#include "gk3/game/stage.h"
#include "gk3/game/topic_popup_callback.h"
#include "gk3/game/verb.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/resources/streams.h"

namespace Gk3 {

static const int32 kVerbLineBufferSize = 512;
static const int kMouseTrapNotifyCode = 0x4D4F5554;
static const int kInspectVerb = 108;
static const int kUnInspectVerb = 109;
static const int kTalkVerb = 303;
static const int kChatVerb = 344;
static const int kCancelVerb = 19;
static const int kScreenEdgeMargin = 2;

VerbEntry::VerbEntry() {
	verbType = 5;
	warnedNoCursor = false;
	warnedNoUpIcon = false;
	warnedNoDownIcon = false;
	warnedNoHoverIcon = false;
	warnedNoDisabledIcon = false;
}

const char *VerbEntry::getCursor(int verb) {
	const char *name = cursorName.c_str();
	if (!*name) {
		name = "c_zoom";

		if (!warnedNoCursor) {
			warnedNoCursor = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbEntry::getCursor(): no cursor defined for verb %s", Gk3Engine::verbToString(verb));
		}
	}

	return name;
}

const char *VerbEntry::getUpIcon(int verb) {
	const char *name = upIcon.c_str();
	if (!*name) {
		name = "i_unknownu";

		if (!warnedNoUpIcon) {
			warnedNoUpIcon = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbEntry::getUpIcon(): no up icon defined for verb %s", Gk3Engine::verbToString(verb));
		}
	}

	return name;
}

const char *VerbEntry::getDownIcon(int verb) {
	const char *name = downIcon.c_str();
	if (!*name) {
		name = "i_unknownd";

		if (!warnedNoDownIcon) {
			warnedNoDownIcon = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbEntry::getDownIcon(): no down icon defined for verb %s", Gk3Engine::verbToString(verb));
		}
	}

	return name;
}

const char *VerbEntry::getHoverIcon(int verb) {
	const char *name = hoverIcon.c_str();
	if (!*name) {
		name = getUpIcon(verb);

		if (!warnedNoHoverIcon) {
			warnedNoHoverIcon = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbEntry::getHoverIcon(): no hover icon defined for verb %s", Gk3Engine::verbToString(verb));
		}
	}

	return name;
}

const char *VerbEntry::getDisabledIcon(int verb) {
	const char *name = disabledIcon.c_str();
	if (!*name)
		return getUpIcon(verb);

	return name;
}

VerbTable::VerbTable() {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int fileHandle = *fileMgr->open(&handleStorage, "verbs.txt", 1);
	if (!fileHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("VerbTable::VerbTable(): unable to load verb file: verbs.txt");

		return;
	}

	g_engine->setLineSource("verbs.txt", 0);

	GFileStream stream(fileHandle);
	char line[kVerbLineBufferSize];
	int32 lineNumber = 0;
	while (Gk3Engine::readConfigLine(&stream, line, kVerbLineBufferSize, &lineNumber)) {
		g_engine->setLineNumber(lineNumber);

		if (!Gk3Engine::isSectionLine(line) && !Gk3Engine::isBlankLine(line) && !Gk3Engine::isCommentLine(line))
			parseLine(line);
	}

	fileMgr->close(fileHandle);
}

VerbTable::~VerbTable() {
}

VerbTable *VerbTable::instance() {
	VerbTable *table = g_engine->getVerbTableInstance();
	if (!table) {
		table = new VerbTable();
		g_engine->setVerbTableInstance(table);
	}

	return table;
}

VerbEntry *VerbTable::getEntry(int verb) {
	int index = Gk3Engine::verbToIndex(verb);
	if (index < 0 || index >= kVerbCount) {
		warning("VerbTable::getEntry(): verb %d is outside the table", verb);
		return &_entries[0];
	}

	return &_entries[index];
}

bool VerbTable::parseLine(char *line) {
	char text[Gk3Engine::kLineTokenSize];
	int32 tokenCount = 0;
	bool failed = true;
	char *token = g_engine->nextCommaToken(line);
	while (token) {
		if (tokenCount >= Gk3Engine::kLineTokenCount) {
			if (Gk3Engine::isDeveloperMode())
				warning("VerbTable::parseLine(): too many tokens, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			return false;
		}

		Common::strlcpy(g_engine->getLineToken(tokenCount), token, Gk3Engine::kLineTokenSize);
		tokenCount++;
		token = g_engine->nextCommaToken(nullptr);
	}

	g_engine->parseFirstToken(g_engine->getLineToken(0), text);

	int verb = 0;
	Gk3Engine::stringToVerb(text, &verb);

	if (!verb) {
		if (Gk3Engine::isDeveloperMode())
			warning("VerbTable::parseLine(): unknown verb %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	VerbEntry *entry = getEntry(verb);

	for (int32 index = 1; index < tokenCount; index++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(index), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("VerbTable::parseLine(): error reading verb, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (Gk3Engine::stringsEqualIgnoreCase(text, "cursor")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->cursorName = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "up")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->upIcon = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "down")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->downIcon = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "hover")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->hoverIcon = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "disable")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed)
				entry->disabledIcon = text;
		} else if (Gk3Engine::stringsEqualIgnoreCase(text, "type")) {
			failed = !g_engine->parseNextToken(text);
			stop = failed;

			if (!failed) {
				int type = 0;

				if (Gk3Engine::stringsEqualIgnoreCase(text, "normal")) {
					type = 0;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "topic")) {
					type = 1;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "recurringTopic")) {
					type = 4;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "inventory")) {
					type = 2;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "chat")) {
					type = 3;
				} else if (Gk3Engine::stringsEqualIgnoreCase(text, "coded")) {
					type = 5;
				} else {
					failed = true;
					stop = true;
					type = 5;

					if (Gk3Engine::isDeveloperMode())
						warning("VerbTable::parseLine(): unknown verb type: %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
				}

				entry->verbType = type;
			}
		} else {
			failed = true;
			stop = true;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("VerbTable::parseLine(): error reading %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			return false;
		}
	}

	return !failed;
}

const char *VerbTable::getEntryCursor(int verb) {
	return getEntry(verb)->getCursor(verb);
}

const char *VerbTable::getEntryUpIcon(int verb) {
	return getEntry(verb)->getUpIcon(verb);
}

const char *VerbTable::getEntryDownIcon(int verb) {
	return getEntry(verb)->getDownIcon(verb);
}

const char *VerbTable::getEntryHoverIcon(int verb) {
	return getEntry(verb)->getHoverIcon(verb);
}

const char *VerbTable::getEntryDisabledIcon(int verb) {
	return getEntry(verb)->getDisabledIcon(verb);
}

int VerbTable::getEntryType(int verb) {
	return getEntry(verb)->verbType;
}

bool VerbTable::entryHasIcon(int verb) {
	return *getEntry(verb)->upIcon.c_str() != '\0';
}

bool VerbTable::isValid(int verb) {
	return verb >= 0 && verb <= 345;
}

const char *VerbTable::getCursor(int verb) {
	return instance()->getEntryCursor(verb);
}

const char *VerbTable::getUpIcon(int verb) {
	return instance()->getEntryUpIcon(verb);
}

const char *VerbTable::getDownIcon(int verb) {
	return instance()->getEntryDownIcon(verb);
}

const char *VerbTable::getHoverIcon(int verb) {
	return instance()->getEntryHoverIcon(verb);
}

const char *VerbTable::getDisabledIcon(int verb) {
	return instance()->getEntryDisabledIcon(verb);
}

int VerbTable::getType(int verb) {
	return instance()->getEntryType(verb);
}

bool VerbTable::hasIcon(int verb) {
	return instance()->entryHasIcon(verb);
}

bool VerbTable::isTopic(int verb) {
	return getType(verb) == 1 || getType(verb) == 4;
}

bool VerbTable::isRecurringTopic(int verb) {
	return getType(verb) == 4;
}

bool VerbTable::isInventoryItem(int verb) {
	return getType(verb) == 2;
}

bool VerbTable::isCoded(int verb) {
	return getType(verb) == 5;
}

VerbNode::VerbNode(int nounId, int verbId, int caseNumber, const ActionParams *actionParams) {
	ClassInfo::registerObject("VerbNode", this);
	noun = nounId;
	verb = verbId;
	caseList = new CaseNode(nounId, verbId, caseNumber, actionParams);
	next = nullptr;
}

VerbNode::VerbNode(int dynamicCtor) {
	ClassInfo::registerObject("VerbNode", this);
	noun = 0;
	verb = 0;
	caseList = nullptr;
	next = nullptr;
}

VerbNode::~VerbNode() {
	ClassInfo::unregisterObject("VerbNode", this);

	while (caseList) {
		CaseNode *node = caseList;

		caseList = node->next;
		delete node;
	}
}

ClassInfo *VerbNode::initClassInfo() {
	return new ClassInfo("VerbNode", 1, 16, 500, reinterpret_cast<CreateInstanceFunction>(&VerbNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&VerbNode::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *VerbNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "VerbNode", kInstanceKindHeap);
}

void VerbNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

VerbNode *VerbNode::createInstance() {
	return new VerbNode(0);
}

void VerbNode::serializeFieldsCallback(VerbNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void VerbNode::serializeFields(Persist *persist, int version) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;

	persist->persistNounText("mNoun", &noun, &defaultNoun);
	persist->persistVerbText("mVerb", &verb, &defaultVerb);
	persist->persistInstanceReference("mpCaseList", (void **)&caseList, ClassInfo::findByName("CaseNode"));
	persist->persistInstanceReference("mpNext", (void **)&next, ClassInfo::findByName("VerbNode"));
}

bool VerbNode::hasActiveCase() {
	CaseNode *current = caseList;
	if (!current)
		return false;

	do {
		if (g_engine->getApp()->getFlagMgr()->evaluateCase(current->noun, verb, current->caseId))
			break;

		current = current->next;
	} while (current);

	return current != nullptr;
}

void VerbNode::addCase(int nounId, int caseNumber, const ActionParams *actionParams) {
	CaseNode *previous = nullptr;
	CaseNode *current = caseList;
	int priority = Gk3Engine::getCasePriority(caseNumber);

	while (current) {
		if (current->priority <= priority && (current->priority != priority || current->caseId >= caseNumber))
			break;

		previous = current;
		current = current->next;
	}

	if (current && current->caseId == caseNumber) {
		if (current->act.isDefault || actionParams->isDefault) {
			if (current->act.isDefault)
				current->act = *actionParams;
		} else if (Gk3Engine::isDeveloperMode()) {
			if (nounId == current->noun)
				warning("VerbNode::addCase(): duplicate NVC found: %s:%s:%s", Gk3Engine::nounToString(current->noun).c_str(), Gk3Engine::verbToString(verb), Gk3Engine::getCaseName(caseNumber));
			else
				warning("VerbNode::addCase(): conflicting NVC found: (%s/%s):%s:%s", Gk3Engine::nounToString(nounId).c_str(), Gk3Engine::nounToString(current->noun).c_str(), Gk3Engine::verbToString(verb), Gk3Engine::getCaseName(caseNumber));
		}

		return;
	}

	CaseNode *node = new CaseNode(nounId, verb, caseNumber, actionParams);

	if (previous)
		previous->next = node;
	else
		caseList = node;

	node->next = current;
}

bool VerbNode::getActiveCase(ActionEntry *entry) {
	CaseNode *current = caseList;
	if (!current)
		return false;

	do {
		if (g_engine->getApp()->getFlagMgr()->evaluateCase(current->noun, current->verb, current->caseId))
			break;

		current = current->next;
	} while (current);

	if (!current)
		return false;

	entry->noun = current->noun;
	entry->verb = current->verb;
	entry->caseId = current->caseId;
	entry->params = current->act;
	return true;
}

bool VerbNode::getCase(int caseNumber, ActionEntry *entry) {
	CaseNode *current = caseList;
	if (!current)
		return false;

	do {
		if (current->caseId == caseNumber)
			break;

		current = current->next;
	} while (current);

	if (!current)
		return false;

	entry->noun = current->noun;
	entry->verb = current->verb;
	entry->caseId = current->caseId;
	entry->params = current->act;
	return true;
}

VerbChooser::ButtonArray::~ButtonArray() {
	if (getOwnsItems())
		deleteAll();
}

void VerbChooser::ButtonArray::deleteItem(void *item) {
	delete static_cast<Button *>(item);
}

VerbChooser::VerbChooser(NounObject *object, const Point *position, bool topics) {
	ClassInfo::registerObject("VerbChooser", this);
	_trap = nullptr;
	_inspectButton = nullptr;
	_unInspectButton = nullptr;
	_buttonPosition = Point(0, 0);
	_buttonSize = Point(0, 0);
	g_engine->setCurrentVerbChooser(this);
	_object = object;
	_position = *position;
	*g_engine->getVerbChooserLastPos() = *position;
	_owningLayer = nullptr;
	_topics = topics;
	initialize();
}

VerbChooser::VerbChooser(NounObject *object, bool topics) {
	ClassInfo::registerObject("VerbChooser", this);
	_trap = nullptr;
	_inspectButton = nullptr;
	_unInspectButton = nullptr;
	_buttonPosition = Point(0, 0);
	_buttonSize = Point(0, 0);
	g_engine->setCurrentVerbChooser(this);
	_object = object;

	Point *lastPosition = g_engine->getVerbChooserLastPos();
	if (lastPosition->x < 0)
		*lastPosition = *g_engine->getScreenCenter();

	_position = *lastPosition;
	_owningLayer = nullptr;
	_topics = topics;
	initialize();
}

VerbChooser::VerbChooser(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("VerbChooser", this);
	_object = nullptr;
	_trap = nullptr;
	_position = Point(0, 0);
	_buttonPosition = Point(0, 0);
	_buttonSize = Point(0, 0);
	_topics = false;
	_owningLayer = nullptr;
	_inspectButton = nullptr;
	_unInspectButton = nullptr;
}

VerbChooser::~VerbChooser() {
	ClassInfo::unregisterObject("VerbChooser", this);

	if (!g_engine->isChineseBuild()) {
		g_engine->setCurrentVerbChooser(nullptr);
		callEndConversation(true);
	}

	_owningLayer->removeChild(this);
	_owningLayer->removeChild(_trap);

	for (int32 i = 0; i < _buttons.getCount(); i++)
		removeChild(static_cast<Button *>(*_buttons.elementAt(i)));

	if (g_engine->isChineseBuild())
		setVisible(false);
	else if (isVisible())
		hide();

	_buttons.deleteAll();
	delete _trap;

	if (g_engine->isChineseBuild())
		g_engine->setCurrentVerbChooser(nullptr);
}

ClassInfo *VerbChooser::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("VerbChooser", 1, 296, 500, reinterpret_cast<CreateInstanceFunction>(&VerbChooser::createInstance), reinterpret_cast<PersistCallbackFunction>(&VerbChooser::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&VerbChooser::serializeStatics), 2, parents);
}

void *VerbChooser::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "VerbChooser", kInstanceKindHeap);
}

void VerbChooser::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

VerbChooser *VerbChooser::createInstance() {
	return new VerbChooser(0);
}

void VerbChooser::serializeFieldsCallback(VerbChooser *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void VerbChooser::serializeStatics(Persist *persist) {
	persist->persistInstanceReference("mpCurrentVerbChooser", (void **)g_engine->getCurrentVerbChooserSlot(), ClassInfo::findByName("VerbChooser"));
	serializePoint(persist, "mLastPos", g_engine->getVerbChooserLastPos());
}

void VerbChooser::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int32 defaultPoint[2] = { 0, 0 };

	persistActionMap(persist, "mActions", &_actions, 1);
	persist->persistInstanceReference("mObject", (void **)&_object, ClassInfo::findByName("NounObject"));
	persist->persistInstanceReference("mTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	serializePoint(persist, "mPos", &_position);
	serializePoint(persist, "mBtnPos", &_buttonPosition);
	Persist::persistPointOrBytes(persist, "mBtnSz", &_buttonSize.x, defaultPoint);
	Persist::persistBool(persist, "mbTopics", &_topics, &defaultFalse);
	persist->persistInstanceReference("mOwningLayer", (void **)&_owningLayer, ClassInfo::findByName("Layer"));
	persist->persistInstanceReference("mInspectBtn", (void **)&_inspectButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mUnInspectBtn", (void **)&_unInspectButton, ClassInfo::findByName("Button"));

	PersistScope buttonScope(persist, "mButtons", 1);

	persist->persistPtrListHeader(&_buttons, &buttonScope);
	persist->persistPtrArrayElements(&_buttons, ClassInfo::findByName("Button"));
}

bool VerbChooser::persistActionMap(Persist *persist, const char *name, Common::StableMap<int, ActionEntry> *map, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int32 defaultCurrentIndex = 0;
	const int defaultVerbNone = 0;
	Common::String countKey = scope.getName() + "-count";

	if (persist->isSaving()) {
		int32 count = map->size();
		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<int, ActionEntry>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			int verb = it->first;
			if (!persist->persistVerbText((base + "-key").c_str(), &verb, &defaultVerbNone))
				result = false;

			if (!it->second.persist(persist, (base + "-value").c_str()))
				result = false;

			index++;
		}
	} else {
		int32 count = 0;
		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		map->clear();

		ActionEntry entry;
		int verb = 0;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			if (!persist->persistVerbText((base + "-key").c_str(), &verb, &defaultVerbNone))
				result = false;

			if (!entry.persist(persist, (base + "-value").c_str()))
				result = false;

			(*map)[verb] = entry;
		}
	}

	return result;
}

bool VerbChooser::serializePoint(Persist *persist, const char *name, Point *point) {
	const int32 defaultPoint[2] = { 0, 0 };

	if (persist->isTextFormat())
		return persist->serializePointAsText(name, &point->x, defaultPoint);

	if (persist->persistBinary(name, point, 8))
		return true;

	point->x = defaultPoint[0];
	point->y = defaultPoint[1];
	return false;
}

void VerbChooser::onEnable(int value) {
	if (g_engine->isChineseBuild())
		return;

	_isActive = true;

	if (!isVisible())
		setVisible(true);
}

void VerbChooser::onDisable(int value) {
	_isActive = false;

	Notify notify(this, kMouseTrapNotifyCode);

	g_engine->postNotify(&notify);
}

void VerbChooser::initialize() {
	App *app = g_engine->getApp();
	Point screenSize(g_engine->getScreenWidth(), g_engine->getScreenHeight());
	RCBarPopper *popper = RCBarPopper::getInstance();

	_inspectButton = nullptr;
	_unInspectButton = nullptr;

	if (popper) {
		Notify popperNotify(popper, -111);

		g_engine->postNotify(&popperNotify);
	} else {
		warning("VerbChooser::initialize(): there is no status bar to notify");
	}

	app->getActionMgr()->cancelAction();

	Point zeroPoint(0, 0);

	_trap = new MouseTrap(this, &zeroPoint, &screenSize, nullptr, 1);
	buildButtons();
	_owningLayer = InterfaceMgr::getTopOrPendingLayer();
	_owningLayer->addChildFirst(_trap, true);
	_owningLayer->addChildFirst(this, true);

	if (!_trap->isVisible())
		_trap->setVisible(true);

	if (!isVisible())
		setVisible(true);
}

void VerbChooser::addButton(int verb, bool enabled) {
	int upSprite = g_engine->getSprite(VerbTable::getUpIcon(verb), 0, 0);
	int downSprite = g_engine->getSprite(VerbTable::getDownIcon(verb), 0, 0);
	int hoverSprite = g_engine->getSprite(VerbTable::getHoverIcon(verb), 0, 0);
	int disabledSprite = g_engine->getSprite(VerbTable::getDisabledIcon(verb), 0, 0);
	Button *button = new Button();
	Notify buttonNotify(this, verb);

	button->init(&_buttonPosition, upSprite, downSprite, hoverSprite, disabledSprite, nullptr, nullptr, &buttonNotify);

	Common::String toolTipKey = Common::String("v_") + Gk3Engine::verbToString(verb);

	button->setToolTipFromConfig(toolTipKey.c_str());
	button->setToolTipExtraText(Gk3Engine::verbToString(verb));

	const Point *spriteSize = g_engine->getSpriteSize(upSprite);
	int32 width = spriteSize->x;
	int32 height = spriteSize->y;

	_buttonPosition.x += width;

	if (height > _buttonSize.y)
		_buttonSize.y = height;

	_buttonSize.x += width;
	_buttons.add(button);
	addChildLast(button, true);

	if (!button->isVisible())
		button->setVisible(true);

	button->setActive(enabled);

	if (verb == kInspectVerb)
		_inspectButton = button;
	else if (verb == kUnInspectVerb)
		_unInspectButton = button;
}

void VerbChooser::buildButtons() {
	App *app = g_engine->getApp();
	bool lastInspected = false;
	bool talkAdded = false;
	bool chatFound = false;
	bool actorBusy = false;
	bool inBounds = true;

	_object->resetVerbCursor();
	_buttonSize.x = 0;
	_buttonPosition.x = 0;
	_buttonPosition.y = g_engine->getScreenHeight();
	_buttonSize.y = 0;
	setPosition(&_buttonPosition);
	_buttons.deleteAll();
	_object->resetVerbCursor();

	ActionEntry entry;
	ModelObject *lastObject = app->getCamera()->getLastObject();
	if (lastObject && lastObject->getNoun() == _object->getId())
		lastInspected = true;

	if (app->getLayerMgr()->getTopLayerIndex() == 1 || app->getLayerMgr()->getTopLayerIndex() == 10)
		lastInspected = true;

	Actor *actor = app->getAnimator()->findActorById(_object->getId());
	if (actor)
		actorBusy = actor->getWalkerMgr()->getCurWalkState() != ActorWalker::kWalkStateDone;

	CameraAngle angle;
	const char *modelName = actor ? actor->getName() : _object->getName();
	ModelObject *model = g_engine->getCurrentScene()->getSceneData()->getModelFromName(modelName);
	if (model) {
		Vec3 position;

		model->fillInspectCameraAngle(&angle);
		angle.spec.getPosition(&position.x);

		if (!app->getCamera()->isPathInBounds(&position.x))
			inBounds = false;
	}

	while (_object->getNextAction(&entry)) {
		int verb = entry.verb;
		if (!VerbTable::isCoded(verb) && !VerbTable::isInventoryItem(verb) && (!_topics || VerbTable::isTopic(verb)) && (verb == kUnInspectVerb || verb == kInspectVerb) && (verb != kInspectVerb || !lastInspected) && (verb != kUnInspectVerb || lastInspected)) {
			bool enabled = !actorBusy && !app->getCamera()->getForceCameraCuts() && inBounds;

			addButton(verb, enabled);
		}
	}

	_object->resetVerbCursor();

	if (_object->getNextAction(&entry)) {
		for (;;) {
			int verb = entry.verb;
			bool addIt = false;

			_actions[verb] = entry;

			if (!VerbTable::isCoded(verb) && !VerbTable::isInventoryItem(verb)) {
				bool skip = false;

				if (verb == kTalkVerb) {
					if (talkAdded)
						skip = true;
					else
						talkAdded = true;
				}

				if (!skip) {
					if (verb == kChatVerb) {
						chatFound = true;
					} else if (verb != kCancelVerb) {
						if (_topics) {
							if (VerbTable::isTopic(verb))
								addIt = true;
						} else if (!VerbTable::isTopic(verb)) {
							addIt = true;
						} else if (!talkAdded) {
							talkAdded = true;
							verb = kTalkVerb;
							addIt = true;
						}
					}
				}

				if (addIt && verb != kInspectVerb && verb != kUnInspectVerb)
					addButton(verb, true);
			}

			if (!_object->getNextAction(&entry)) {
				if (chatFound && !talkAdded)
					addButton(kChatVerb, true);

				break;
			}
		}
	}

	int egoItem = app->getFlagMgr()->getEgoItem();
	if (!_topics && egoItem) {
		int noun = 0;

		Gk3Engine::getInvItemNoun(egoItem, &noun);

		if (noun != _object->getId()) {
			int group = g_engine->nextNounGroup(_object->getId());
			if (noun != group) {
				int verb = 0;

				Gk3Engine::getInvItemVerb(egoItem, &verb);
				addButton(verb, true);
			}
		}
	}

	if (!app->getStageMgr()->getPreventVerbCancel())
		addButton(kCancelVerb, true);

	setSize(&_buttonSize);

	int32 width = _buttonSize.x;
	const Rect *screenRect = g_engine->getScreenRect();

	_position.x += width / -2;
	_position.y += _buttonSize.y / -2;

	int32 left = screenRect->left + kScreenEdgeMargin;
	int32 top = screenRect->top + kScreenEdgeMargin;
	int32 right = screenRect->right - kScreenEdgeMargin;
	int32 bottom = screenRect->bottom - kScreenEdgeMargin;

	if (_position.x >= left) {
		if (width + _position.x > right)
			_position.x = right - width;
	} else {
		_position.x = left;
	}

	if (_position.y < top) {
		_position.y = top;
	} else if (_buttonSize.y + _position.y > bottom) {
		_position.y = bottom - _buttonSize.y;
	}

	moveTo(&_position);
}

void VerbChooser::callEndConversation(bool skipAction) {
	App *app = g_engine->getApp();
	Stage *stage = app->getStageMgr()->getStage();
	if (!stage) {
		warning("VerbChooser::callEndConversation(): no stage");
		return;
	}

	Conversation *conversation = stage->getConversationMgr()->getCurrentConversation();
	if (conversation) {
		if (app->getActionMgr()->canPlayAction()) {
			if (!app->getStageMgr()->getVerbModal()) {
				app->getActionMgr()->playSheepFunction("Glb_all", "CodeCallEndConv$", false, nullptr);

				if (skipAction)
					GameState::skipCurrentAction();
			}
		}
	}
}

void VerbChooser::onNotifyTarget(int code) {
	App *app = g_engine->getApp();

	if (code == kMouseTrapNotifyCode) {
		if (app->getStageMgr()->getVerbModal())
			return;

		if (g_engine->isChineseBuild()) {
			Stage *stage = app->getStageMgr()->getStage();

			if (stage && stage->getConversationMgr()->getCurrentConversation())
				app->getActionMgr()->playSheepFunction("Glb_all", "CodeCallEndConv$", false, nullptr);
		} else {
			callEndConversation(false);
		}
	} else {
		Common::StableMap<int, ActionEntry>::iterator it = _actions.find(code);
		if (it == _actions.end()) {
			if (code == kTalkVerb) {
				app->getActionMgr()->playAction(_object->getId(), kTalkVerb, _object, false, false);
			} else if (code == kCancelVerb) {
				app->getActionMgr()->playSheepFunction("Glb_all", "CodeCallEndConv$", false, nullptr);
			} else if (VerbTable::isInventoryItem(code)) {
				if (code == 69)
					app->getActionMgr()->playAction(_object->getId(), 69, _object, false, false);
				else
					app->getActionMgr()->playAction(_object->getId(), 4, _object, false, false);
			} else if (VerbTable::isValid(code)) {
				if (Gk3Engine::isDeveloperMode())
					warning("VerbChooser::onNotifyTarget(): no actions found for %s:%s in VerbChooser", Gk3Engine::nounToString(_object->getId()).c_str(), Gk3Engine::verbToString(code));
			} else if (Gk3Engine::isDeveloperMode()) {
				warning("VerbChooser::onNotifyTarget(): unknown notify code %d in VerbChooser", code);
			}
		} else {
			ActionEntry entry = it->second;
			if (g_engine->isChineseBuild() || app->getFlagMgr()->evaluateCase(entry.noun, entry.verb, entry.caseId))
				app->getActionMgr()->startAction(&entry, _object);
		}
	}

	delete g_engine->getCurrentVerbChooser();
}

void VerbChooser::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	ParentControl::dispatchEvent(event);

	if (!g_engine->isChineseBuild() && event.get()->getCategory() == 5 && event.get()->getId() == 1033) {
		if (isVisible())
			hide();

		callEndConversation(true);
	}
}

void VerbChooser::onGameProgressEvent(int value) {
	App *app = g_engine->getApp();

	switch (value) {
	case 2:
	case 4: {
		Notify notify(this, kMouseTrapNotifyCode);

		g_engine->postNotify(&notify);
		return;
	}

	case 12:
		if (_inspectButton)
			_inspectButton->setActive(false);
		else if (_unInspectButton)
			_unInspectButton->setActive(false);

		break;

	case 13:
	case 15:
		if (_inspectButton) {
			Actor *actor = app->getAnimator()->findActorById(_object->getId());

			if (!app->getCamera()->getForceCameraCuts()) {
				if (actor) {
					if (actor->getWalkerMgr()->getCurWalkState() == ActorWalker::kWalkStateDone) {
						ModelObject *model = g_engine->getCurrentScene()->getSceneData()->getModelFromName(actor->getName());
						if (!model) {
							warning("VerbChooser::onGameProgressEvent(): no model for the actor '%s'", actor->getName());
							break;
						}

						CameraAngle angle;
						Vec3 position;

						model->fillInspectCameraAngle(&angle);
						angle.spec.getPosition(&position.x);

						if (app->getCamera()->isPathInBounds(&position.x))
							_inspectButton->setActive(true);
					}
				}
			}
		} else if (_unInspectButton) {
			_unInspectButton->setActive(true);
		}

		break;

	case 14:
		if (_inspectButton) {
			Actor *actor = app->getAnimator()->findActorById(_object->getId());
			if (actor) {
				if (actor->getWalkerMgr()->getCurWalkState() != ActorWalker::kWalkStateDone)
					_inspectButton->setActive(false);
			}
		}

		break;

	default:
		break;
	}
}

VerbChooser *VerbChooser::getCurrent() {
	return g_engine->getCurrentVerbChooser();
}

bool VerbChooser::isOpen() {
	return g_engine->getCurrentVerbChooser() != nullptr;
}

void VerbChooser::closeCurrent() {
	if (isOpen()) {
		if (g_engine->getCurrentVerbChooser())
			delete g_engine->getCurrentVerbChooser();
	}
}

VerbChooser *VerbChooser::create(NounObject *object, const Point *position, bool topics) {
	closeCurrent();
	return new VerbChooser(object, position, topics);
}

VerbChooser *VerbChooser::create(NounObject *object, bool topics) {
	closeCurrent();
	return new VerbChooser(object, topics);
}

TopicPopupCallback::TopicPopupCallback(NounObject *object) {
	ClassInfo::registerObject("TopicPopupCallback", this);
	_object = object;
}

TopicPopupCallback::TopicPopupCallback(int dynamicCtor) {
	ClassInfo::registerObject("TopicPopupCallback", this);
	_object = nullptr;
}

TopicPopupCallback::~TopicPopupCallback() {
	ClassInfo::unregisterObject("TopicPopupCallback", this);
}

ClassInfo *TopicPopupCallback::initClassInfo() {
	static const char *const parents[] = {"Callback"};

	return new ClassInfo("TopicPopupCallback", 1, 12, 500, reinterpret_cast<CreateInstanceFunction>(&TopicPopupCallback::createInstance), reinterpret_cast<PersistCallbackFunction>(&TopicPopupCallback::serializeFieldsCallback), nullptr, 1, parents);
}

void *TopicPopupCallback::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TopicPopupCallback", kInstanceKindHeap);
}

void TopicPopupCallback::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

void TopicPopupCallback::execute() {
	VerbChooser::create(_object, true);
}

TopicPopupCallback *TopicPopupCallback::createInstance() {
	return new TopicPopupCallback(0);
}

void TopicPopupCallback::serializeFieldsCallback(TopicPopupCallback *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TopicPopupCallback::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpObj", (void **)&_object, ClassInfo::findByName("NounObject"));
}

} // End of namespace Gk3
