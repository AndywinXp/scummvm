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

#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/camera.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/tool_tip_spec.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

ButtonPtrArray::ButtonPtrArray() : PtrArray(20) {
}

ButtonPtrArray::~ButtonPtrArray() {
	if (getOwnsItems())
		deleteAll();
}

void ButtonPtrArray::deleteItem(void *item) {
	delete static_cast<Button *>(item);
}

RCBar::RCBar(RefPtr<RCBarData> spec, const Point *point) : _options(spec), _spec(spec), _cameraBar(spec), _moveResize(0xFFFF, 0xFFFF) {
	Point barPosition(0, g_engine->getScreenHeight());

	setSprite(&barPosition, _spec->backSprite);
	_cameraBarBack.setSprite(&barPosition, _spec->camLinkSprite);
	_trap = nullptr;
	_buttons.setOwnsItems(true);
	_optionsButton = nullptr;
	_hintButton = nullptr;
	_radioButton = nullptr;
	_inventoryButton = nullptr;
	_gameHelpButton = nullptr;
	_cinematicButton = nullptr;
	_cameraButton = nullptr;
	_cameraBarDirty = false;
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	_owningLayer = InterfaceMgr::getTopOrPendingLayer();
	_topLayer = g_engine->getApp()->getLayerMgr()->getTopLayerIndex();

	int32 spriteHeight = g_engine->getSpriteSize(getSpriteHandle())->y;
	Point cameraBarPosition(_rect.left, _rect.top + spriteHeight);

	initStatusTexts();
	createButtons();
	createCurrentItemButton();
	addChildLast(&_cameraBarBack, true);
	_cameraBar.moveTo(&cameraBarPosition);
	addChildLast(&_cameraBar, true);
	_cameraBarDirty = true;
	_options.moveTo(&cameraBarPosition);
	addChildLast(&_options, true);
	_moveResize.setModes(256);
	_moveResize.setOptions(0);
	_moveResize.setControl(this);
	_moveResize.setConstrainRect(&_spec->rect);

	Point zero(0, 0);

	_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), this, 1);
	_owningLayer->addChildFirst(_trap, true);
	_trap->setVisible(true);
	_owningLayer->addChildFirst(this, true);

	Point position(point->x - (_rect.right - _rect.left) / 2, point->y - (_rect.bottom - _rect.top) / 2);

	setPosition(&position);
	setVisible(true);
}

RCBar::RCBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _options(dynamicCtor), _owningLayer(nullptr), _topLayer(0), _scoreText(dynamicCtor), _dayText(dynamicCtor), _timeText(dynamicCtor), _cameraButton(nullptr), _cinematicButton(nullptr), _gameHelpButton(nullptr), _inventoryButton(nullptr), _radioButton(nullptr), _hintButton(nullptr), _optionsButton(nullptr), _cameraBarBack(dynamicCtor), _cameraBar(dynamicCtor), _cameraBarDirty(false), _trap(nullptr), _moveResize(dynamicCtor) {
}

RCBar::~RCBar() {
	if (_visible)
		hide();

	Point size;

	_rect.getSize(&size);

	Rect rect(0, g_engine->getScreenHeight(), size.x, g_engine->getScreenHeight() + size.y);

	setRectMovingChildren(&rect);
	_owningLayer->removeChild(this);

	if (_trap)
		_owningLayer->removeChild(_trap);

	delete _trap;
	_trap = nullptr;
}

RCBar *RCBar::createInstance() {
	return new RCBar(0);
}

void RCBar::serializeFieldsCallback(RCBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void RCBar::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int defaultLayerType = 0;

	persist->persistInstanceReference("mOwningLayer", (void **)&_owningLayer, ClassInfo::findByName("Layer"));
	persist->persistLayerTypeText("mTopLayer", &_topLayer, &defaultLayerType);
	persist->comment("member: type=%s, owner type=%s", "TextControl", "RCBar");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "RCBar");
	persist->logMember(this, ClassInfo::findByName("RCBar"), &_timeText, ClassInfo::findByName("TextControl"));
	persist->persistButtonPtrArray("mButtons", &_buttons, false);
	persist->persistInstanceReference("mCamBtn", (void **)&_cameraButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mCinematicBtn", (void **)&_cinematicButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mGameHelpBtn", (void **)&_gameHelpButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mInventoryBtn", (void **)&_inventoryButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mRadioBtn", (void **)&_radioButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mHintBtn", (void **)&_hintButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mOptionsBtn", (void **)&_optionsButton, ClassInfo::findByName("Button"));
	persist->comment("member: type=%s, owner type=%s", "Button", "RCBar");
	persist->logMember(this, ClassInfo::findByName("RCBar"), &_cameraBarBack, ClassInfo::findByName("SpriteControl"));
	persist->logMember(this, ClassInfo::findByName("RCBar"), &_cameraBar, ClassInfo::findByName("CameraBar"));
	Persist::persistBool(persist, "mCameraBarDirty", &_cameraBarDirty, &defaultFalse);
	persist->comment("member: type=%s, owner type=%s", "OptionsBar", "RCBar");
	persist->persistInstanceReference("mTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	persist->logMember(this, ClassInfo::findByName("RCBar"), &_moveResize, ClassInfo::findByName("MoveResizeUtil"));
}

void RCBar::postPopperClose() {
	Notify notify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&notify);
}

void RCBar::hideMouseTrap() {
	if (_trap) {
		if (_trap->isVisible())
			_trap->hide();
	}
}

void RCBar::showMouseTrap() {
	if (_trap) {
		if (!_trap->isVisible())
			_trap->setVisible(true);
	}
}

void RCBar::onEnable(int time) {
	_isActive = true;
}

void RCBar::onDisable(int time) {
	_isActive = false;
	_moveResize.onCaptureLost(time);
	hide();

	Notify notify(getHandle(), (int)MKTAG('M', 'O', 'U', 'T'));

	g_engine->postNotify(&notify);
}

void RCBar::bringToFront() {
	if (_trap) {
		_owningLayer->removeChild(_trap);
		_owningLayer->addChildFirst(_trap, true);
	}

	_owningLayer->removeChild(this);
	_owningLayer->addChildFirst(this, true);
}

void RCBar::onGameEvent(int value) {
	App *app = g_engine->getApp();

	switch (value) {
	case 2:
	case 4:
		postPopperClose();
		return;
	case 5:
	case 7:
	case 9:
		bringToFront();

		if (_topLayer == 15) {
			if (value != 5) {
				Camera *camera = app->getCamera();
				bool disable = camera->getForceCameraCuts() || (camera->isCinematicsEnabled() && !app->getGameState()->isIdleState());

				_cameraButton->setActive(!disable);

				if (disable && _cameraBar.isVisible())
					toggleCameraBar();
			}

			_gameHelpButton->setActive(false);
			_inventoryButton->setActive(false);
			_optionsButton->setActive(false);
			collapse();

			if (_radioButton)
				_radioButton->setActive(false);
		} else {
			_inventoryButton->setActive(false);
		}

		if (_hintButton)
			_hintButton->setActive(false);

		return;
	case 6:
		if (!app->getGameState()->isIdleState())
			return;

		if (app->getDialogueMgr()->isSequencePlaying())
			return;

		if (_topLayer == 15) {
			_gameHelpButton->setActive(true);
			_inventoryButton->setActive(true);

			if (app->getStageMgr()->getCurrentLocation() != 69)
				_optionsButton->setActive(true);

			if (_radioButton)
				_radioButton->setActive(true);
		} else {
			_inventoryButton->setActive(true);
		}

		if (app->getStageMgr()->getEgo() == 529 && _hintButton && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14)
			_hintButton->setActive(true);

		return;
	case 8:
	case 10:
		if (_topLayer == 4) {
			if (app->getGameState()->isIdleState() && !app->getDialogueMgr()->isSequencePlaying()) {
				_inventoryButton->setActive(true);
				_hintButton->setActive(true);
			}
		} else {
			if (_topLayer == 15) {
				_cameraButton->setActive(!app->getCamera()->getForceCameraCuts() && !app->getDialogueMgr()->isSequencePlaying());

				if (!app->getGameState()->isIdleState())
					return;

				if (app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation())
					return;

				if (app->getDialogueMgr()->isSequencePlaying())
					return;

				_gameHelpButton->setActive(true);
				_inventoryButton->setActive(true);

				if (app->getStageMgr()->getCurrentLocation() != 69)
					_optionsButton->setActive(true);

				if (_radioButton)
					_radioButton->setActive(true);
			} else {
				if (!app->getGameState()->isIdleState())
					return;

				if (app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation())
					return;

				if (app->getDialogueMgr()->isSequencePlaying())
					return;

				_inventoryButton->setActive(true);
			}

			if (app->getStageMgr()->getEgo() == 529 && _hintButton && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14)
				_hintButton->setActive(true);
		}

		return;
	case 12:
		if (_topLayer != 15)
			return;

		_cameraButton->setActive(false);
		_gameHelpButton->setActive(false);

		if (_cameraBar.isVisible())
			toggleCameraBar();

		_cinematicButton->setActive(false);
		return;
	case 13:
		if (_topLayer != 15)
			return;

		_cameraButton->setActive(app->getGameState()->isIdleState());
		_gameHelpButton->setActive(app->getGameState()->isIdleState());
		_cinematicButton->setActive(true);
		return;
	default:
		return;
	}
}

void RCBar::initStatusTexts() {
	addChildLast(&_scoreText, true);
	addChildLast(&_dayText, true);
	addChildLast(&_timeText, true);
	updateStatusTexts();
	_scoreText.setVisible(true);
	_dayText.setVisible(true);
	_timeText.setVisible(true);
}

void RCBar::updateStatusTexts() {
	App *app = g_engine->getApp();
	Common::String scoreText = Common::String::format("%03d/%03d", app->getScoreMgr()->getGameScore(), app->getScoreMgr()->getMaxGameScore());

	_scoreText.setFont(_spec->statusFont);
	_scoreText.setText(scoreText.c_str());

	Rect rect = _spec->scoreRect;

	rect.offset(_rect.left, _rect.top);
	_scoreText.setRect(&rect);
	_scoreText.setCentered(true, 2);

	Common::String dayKey = Common::String("day") + Gk3Engine::timeblockToCode(app->getStageMgr()->getCurrentTime());
	Common::String dayString = g_engine->getMappedString("", dayKey.c_str(), true);
	Common::String dayPart;
	Common::String timePart;
	StringTokenizer tokenizer(",", dayString.c_str(), false);

	tokenizer.getToken(&dayPart, true);
	tokenizer.getToken(&timePart, true);

	_dayText.setFont(_spec->statusFont);
	_dayText.setText(dayPart.c_str());
	rect = _spec->dayRect;
	rect.offset(_rect.left, _rect.top);
	_dayText.setRect(&rect);
	_dayText.setCentered(true, 2);
	_timeText.setFont(_spec->statusFont);
	_timeText.setText(timePart.c_str());
	rect = _spec->timeRect;
	rect.offset(_rect.left, _rect.top);
	_timeText.setRect(&rect);
	_timeText.setCentered(true, 2);
}

bool RCBar::isBusy() {
	App *app = g_engine->getApp();
	return !app->getGameState()->isIdleState() || (g_engine->hasCurrentConversation() && app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation()) || (hasDialogueMgr() && app->getDialogueMgr()->isSequencePlaying());
}

bool RCBar::hasDialogueMgr() {
	return Gk3Engine::hasApp() && g_engine->getApp()->getDialogueMgr();
}

void RCBar::createButtons() {
	App *app = g_engine->getApp();
	bool enabledByState = true;
	bool optionsEnabled = false;

	if (app->getStageMgr()->getStage())
		enabledByState = !isBusy();

	switch (_topLayer) {
	case 4: {
		DrivingLayer *driving = static_cast<DrivingLayer *>(*app->getLayerMgr()->getLayerSlot(4, true));
		int followMode = driving->getFollowMode();

		addButton(2, enabledByState && !followMode);
		addButton(3, followMode == 0);
		addButton(5, false);

		if (app->getCamera()->isCinematicsEnabled())
			addButton(6, false);
		else
			addButton(7, false);

		addButton(8, false);
		addButton(9, false);
		break;
	}
	case 8:
	case 15:
	default:
		if (_topLayer == 16) {
			addButton(0, enabledByState);

			if (app->getStageMgr()->getEgo() == 507)
				addButton(3, false);
			else
				addButton(3, enabledByState && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14);

			addButton(5, false);

			if (app->getCamera()->isCinematicsEnabled())
				addButton(6, false);
			else
				addButton(7, false);

			addButton(8, false);
			addButton(9, enabledByState);
		} else if (_topLayer == 15) {
			addButton(0, enabledByState);

			int location = app->getStageMgr()->getCurrentLocation();
			if (location < 66 || location > 72) {
				if (app->getStageMgr()->getEgo() == 507)
					addButton(3, false);
				else
					addButton(3, enabledByState && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14);
			} else {
				bool radioEnabled = true;

				if (location == 70)
					radioEnabled = app->getFlagMgr()->getNVMapCount(1193, 186) <= 2;

				addButton(4, enabledByState && radioEnabled);
			}

			Camera *camera = app->getCamera();
			if (camera->getForceCameraCuts() || (camera->isCinematicsEnabled() && (app->getDialogueMgr()->isSequencePlaying() || !app->getGameState()->isIdleState())))
				addButton(5, false);
			else
				addButton(5, true);

			bool cutsAllowed = !camera->getForceCameraCuts();

			if (camera->isCinematicsEnabled())
				addButton(6, cutsAllowed);
			else
				addButton(7, cutsAllowed);

			addButton(8, enabledByState);

			if (enabledByState && app->getStageMgr()->getCurrentLocation() != 69)
				optionsEnabled = true;

			addButton(9, optionsEnabled);
		} else {
			if (_topLayer == 8)
				addButton(1, enabledByState);
			else
				addButton(2, enabledByState);

			int location = app->getStageMgr()->getCurrentLocation();
			if (location >= 66 && location <= 72) {
				addButton(4, false);
			} else if (app->getStageMgr()->getEgo() == 507) {
				addButton(3, false);
			} else {
				addButton(3, enabledByState && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14);
			}

			addButton(5, false);

			if (app->getCamera()->isCinematicsEnabled())
				addButton(6, false);
			else
				addButton(7, false);

			addButton(8, false);
			addButton(9, false);
		}

		break;
	}

	addButton(10, true);
}

void RCBar::createCurrentItemButton() {
	int egoItem = g_engine->getApp()->getFlagMgr()->getEgoItem();
	if (egoItem) {
		if (_topLayer != 4 && _topLayer != 5) {
			addChildLast(&_currentItemButton, true);

			int sprite = g_engine->getSprite(g_engine->getInventoryLayer()->getItemSpriteName3(egoItem).c_str(), 0, 0);
			Notify notify(getHandle(), 12);

			_currentItemButton.init(&_spec->currInvPos, sprite, sprite, 0, 0, nullptr, nullptr, &notify);
			_currentItemButton.moveBy(_rect.left, _rect.top);
			_currentItemButton.setToolTipFromConfig("tb_currInv");
			_currentItemButton.getToolTipSpec()->_extraText = "currInv";
			_currentItemButton.invalidateToolTip();
			_currentItemButton.setVisible(true);
			_currentItemButton.setActive(true);
		}
	}
}

void RCBar::addButton(int index, bool enabled) {
	Button *button = new Button();
	ButtonSpec spec = _spec->rcButtons[index];

	spec.position.x += _rect.left;
	spec.position.y += _rect.top;
	button->initFromSpecHandles(&spec, this);
	button->setActive(enabled);
	button->setToolTipFromConfig((Common::String("tb_") + RCBarData::rcBarButtonNames[index]).c_str());
	button->getToolTipSpec()->_extraText = RCBarData::rcBarButtonNames[index];
	button->invalidateToolTip();
	_buttons.add(button);
	addChildLast(button, true);

	switch (index) {
	case 0:
	case 1:
	case 2:
		_inventoryButton = button;
		break;
	case 3:
		_hintButton = button;
		break;
	case 4:
		_radioButton = button;
		break;
	case 5:
		_cameraButton = button;
		break;
	case 6:
	case 7:
		_cinematicButton = button;
		break;
	case 8:
		_gameHelpButton = button;
		break;
	case 9:
		_optionsButton = button;
		break;
	default:
		break;
	}
}

int RCBar::onLeftDown(const Point *point) {
	int result = forwardPointEvent(point, &EventHandler::onLeftDown);
	if (!result)
		return _moveResize.startResize(point);

	return result;
}

int RCBar::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int started = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!started) {
		hideMouseTrap();
		started = _moveResize.startMove(point, delta, buttons);
		if (!started)
			showMouseTrap();
	}

	return started;
}

int RCBar::onDrag(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);
	if (!result)
		return _moveResize.updateDrag(point, delta, buttons);

	return result;
}

int RCBar::onDragEnd(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);
	if (!result) {
		result = _moveResize.onMouseUp(point, buttons);
		showMouseTrap();
	}

	return result;
}

void RCBar::setRect(const Rect *rect) {
	Rect constrained;

	_moveResize.getConstrainedRect(&constrained, rect);
	setRectMovingChildren(&constrained);
}

void RCBar::setRectMovingChildren(const Rect *rect) {
	moveChildrenBy(rect->left - _rect.left, rect->top - _rect.top);
	Control::setRect(rect);
}

void RCBar::onNotifyTarget(int code) {
	if (code == (int)MKTAG('M', 'O', 'U', 'T')) {
		postPopperClose();
		return;
	}

	if (code > (int)MKTAG('M', 'O', 'U', 'T')) {
		warning("Unknown notify code %d in RCBar", code);
		postPopperClose();
		return;
	}

	App *app = g_engine->getApp();

	switch (code) {
	case 0:
		openInventory();
		break;
	case 1:
		closeInventory();
		break;
	case 2:
		exitLayer();
		break;
	case 3:
		showHint();
		break;
	case 4:
		playRadioButton();
		break;
	case 5:
		toggleCameraBar();
		break;
	case 6:
	case 7:
		toggleCinematics();
		break;
	case 8:
		openGameHelp();
		break;
	case 9:
		toggleOptions();
		break;
	case 10:
		postPopperClose();
		break;
	case 12:
		if (!app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation() && app->getGameState()->isIdleState() && !app->getDialogueMgr()->isSequencePlaying())
			useCurrentItem();

		break;
	default:
		warning("Unknown notify code %d in RCBar", code);
		postPopperClose();
		break;
	}
}

void RCBar::toggleCameraBar() {
	Point barPosition(_rect.left + _spec->camLinkPos.x, _rect.top + _spec->camLinkPos.y);

	_cameraBarBack.moveTo(&barPosition);

	if (_options.isVisible())
		_options.hide();

	Point size = *g_engine->getSpriteSize(getSpriteHandle());

	if (!_cameraBar.isVisible()) {
		size.y += _cameraBar.getRect().bottom - _cameraBar.getRect().top;

		if (_cameraBarDirty) {
			_cameraBar.refreshThumbnails();
			_cameraBarDirty = false;
		}

		_cameraBar.setVisible(true);
		_cameraBarBack.setVisible(true);
	} else {
		_cameraBarBack.hide();
		_cameraBar.hide();
	}

	setSize(&size);
}

void RCBar::openInventory() {
	if (_topLayer == 8) {
		if (Gk3Engine::isDeveloperMode())
			warning("Inventory screen is already shown.");
	} else {
		g_engine->getApp()->getLayerMgr()->push(8, 1);
	}

	postPopperClose();
}

void RCBar::closeInventory() {
	if (_topLayer == 8) {
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(8);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Inventory screen is already hidden.");
	}

	postPopperClose();
}

void RCBar::exitLayer() {
	App *app = g_engine->getApp();

	if (_topLayer == 7) {
		app->getStageMgr()->getStage()->hideInset();
	} else if (_topLayer == 4) {
		DrivingLayer *driving = static_cast<DrivingLayer *>(*app->getLayerMgr()->getLayerSlot(4, true));
		if (!driving->getFollowMode())
			app->getStageMgr()->setLocation(app->getStageMgr()->getLastLocation(), app->getStageMgr()->getCurrentTime(), false, nullptr);
	} else {
		app->getLayerMgr()->popIfTopMode1(_topLayer);
	}

	postPopperClose();
}

void RCBar::openGameHelp() {
	Notify notify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&notify);
	g_engine->getApp()->getLayerMgr()->push(6, 1);
}

void RCBar::toggleCinematics() {
	Camera *camera = g_engine->getApp()->getCamera();

	camera->setCinematicsEnabled(!camera->isCinematicsEnabled(), true);

	Notify closeNotify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&closeNotify);

	int toggleCount = g_engine->getRCBarCinematicToggleCount();

	g_engine->setRCBarCinematicToggleCount(toggleCount + 1);

	if (toggleCount < 2) {
		Notify messageNotify(RCBarPopper::getInstance()->getHandle(), -115);

		g_engine->postNotify(&messageNotify);
	}
}

void RCBar::showHint() {
	App *app = g_engine->getApp();
	if (app->getStageMgr()->getEgo() == 507 || app->getLayerMgr()->getTopLayerIndex() == 4) {
		DrivingLayer *driving = static_cast<DrivingLayer *>(*app->getLayerMgr()->getLayerSlot(4, true));

		driving->showHints();
	} else {
		SidneyMgr *sidney = static_cast<SidneyMgr *>(*app->getLayerMgr()->getLayerSlot(16, true));

		sidney->showHint();
	}

	Notify notify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&notify);
}

void RCBar::playRadioButton() {
	App *app = g_engine->getApp();

	app->getActionMgr()->playSheepFunction(Gk3Engine::locationToCode(app->getStageMgr()->getCurrentLocation()), "RadioButton$", false, nullptr);

	Notify notify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&notify);
}

void RCBar::toggleOptions() {
	Point size = *g_engine->getSpriteSize(getSpriteHandle());

	if (_cameraBar.isVisible()) {
		_cameraBarBack.hide();
		_cameraBar.hide();
	}

	if (_options.isVisible()) {
		_options.hide();
	} else {
		size.y += _options.getRect().bottom - _options.getRect().top;
		_options.refreshState();
		_options.setVisible(true);

		Point mouse;

		g_engine->getMousePosition(&mouse);

		for (int32 i = 0; i < _buttons.getCount(); i++)
			static_cast<Button *>(*_buttons.elementAt(i))->onMouseMove(&mouse);
	}

	setSize(&size);
}

void RCBar::collapse() {
	Point size = *g_engine->getSpriteSize(getSpriteHandle());

	if (_cameraBar.isVisible()) {
		_cameraBarBack.hide();
		_cameraBar.hide();
	}

	if (_options.isVisible())
		_options.hide();

	setSize(&size);
}

void RCBar::useCurrentItem() {
	App *app = g_engine->getApp();

	if (_topLayer == 1) {
		app->getLayerMgr()->popIfTopMode1(1);
	} else if (_topLayer == 10) {
		app->getLayerMgr()->popIfTopMode1(10);
	} else {
		int egoItem = app->getFlagMgr()->getEgoItem();
		if (egoItem == 72) {
			app->getLayerMgr()->push(10, 1);
		} else {
			static_cast<CloseUpLayer *>(*app->getLayerMgr()->getLayerSlot(1, true))->setItem(egoItem);
			app->getLayerMgr()->push(1, 1);
		}
	}

	postPopperClose();
}

} // End of namespace Gk3
