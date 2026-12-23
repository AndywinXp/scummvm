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
#include "gk3/base/notify.h"
#include "gk3/base/rect.h"
#include "gk3/base/vec3.h"
#include "gk3/events/action_event.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/conversation.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/game/verb_table.h"
#include "gk3/interface/app.h"
#include "gk3/interface/button.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

static const int kMouseTrapNotifyCode = 0x4D545344;
static const int kInspectVerb = 108;
static const int kUnInspectVerb = 109;
static const int kTalkVerb = 303;
static const int kChatVerb = 344;
static const int kCancelVerb = 19;
static const int kScreenEdgeMargin = 2;

VerbChooser::ButtonArray::~ButtonArray() {
	if (getOwnsItems())
		deleteAll();
}

void VerbChooser::ButtonArray::deleteItem(void *item) {
	delete static_cast<Button *>(item);
}

VerbChooser::VerbChooser(NounObject *object, const Point *position, bool topics) {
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
	g_engine->setCurrentVerbChooser(nullptr);
	callEndConversation(true);
	_owningLayer->removeChild(this);
	_owningLayer->removeChild(_trap);

	for (int32 i = 0; i < _buttons.getCount(); i++)
		removeChild(static_cast<Button *>(*_buttons.elementAt(i)));

	if (isVisible())
		hide();

	_buttons.deleteAll();
	delete _trap;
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

		callEndConversation(false);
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
			if (app->getFlagMgr()->evaluateCase(entry.noun, entry.verb, entry.caseId))
				app->getActionMgr()->startAction(&entry, _object);
		}
	}

	delete g_engine->getCurrentVerbChooser();
}

void VerbChooser::dispatchEvent(const RefPtr<ActionEvent> &event) {
	ParentControl::dispatchEvent(event);

	if (event.get()->getCategory() == 5 && event.get()->getId() == 1033) {
		if (isVisible())
			hide();

		callEndConversation(true);
	}
}

void VerbChooser::onGameEvent(int value) {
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
							warning("VerbChooser::onGameEvent(): no model for the actor '%s'", actor->getName());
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

} // End of namespace Gk3
