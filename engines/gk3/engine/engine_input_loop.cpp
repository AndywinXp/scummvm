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

#include "backends/keymapper/action.h"
#include "backends/keymapper/hardware-input.h"
#include "backends/keymapper/keymap.h"
#include "backends/keymapper/keymapper.h"
#include "common/config-manager.h"
#include "common/events.h"
#include "common/keyboard.h"
#include "common/str-enc.h"
#include "common/system.h"
#include "common/ustr.h"
#include "gui/debugger.h"

#include "gk3/gk3.h"
#include "gk3/base/event_handler.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/single_line_edit_box.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/metaengine.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const int kButtonLeft = 1;
static const int kButtonMiddle = 2;
static const int kButtonRight = 4;
static const int kModifierShift = 8;
static const int kModifierCtrl = 0x10;
static const int kModifierAlt = 0x20;

static const int kKeyBindingForward = 17;
static const int kKeyBindingBackward = 18;
static const int kKeyBindingLeft = 19;
static const int kKeyBindingRight = 20;
static const int kKeyBindingForward2 = 21;
static const int kKeyBindingBackward2 = 22;
static const int kKeyBindingLeft2 = 23;
static const int kKeyBindingRight2 = 24;

void Gk3Engine::runFrame() {
	int32 time = getTime();

	renderFullFrame(time);

	for (int32 i = 0; i < _modelTable->getCount(); i++) {
		GModel *model = (GModel *)*_modelTable->elementAt(i);
		if (model)
			model->resetFrameFlags();
	}

	if (!_lastLocalUpdateTime || _lastLocalUpdateTime > (uint32)time)
		_lastLocalUpdateTime = time;

	uint32 elapsed = time - _lastLocalUpdateTime;

	_lastLocalUpdateTime = time;
	updateResources(elapsed);

	if (_soundMgr)
		_soundMgr->update();

	dispatchNotifications();
}

bool Gk3Engine::pumpMessages() {
	collectEvents();

	while (!_messageQueue.empty()) {
		EngineMessage message = _messageQueue.front();

		_messageQueue.pop_front();
		dispatchMessage(message);

		if (shouldQuit()) {
			_messageQueue.clear();
			return true;
		}

		if (_suspended <= 0)
			dispatchNotifications();

		collectEvents();
	}

	if (shouldQuit())
		return true;

	if (_suspended <= 0) {
		runFrame();
		advanceFrameCounter();
	} else {
		g_system->delayMillis(10);
	}

	return false;
}

void Gk3Engine::postMessage(uint32 message, int32 wParam, int32 lParam) {
	EngineMessage entry;

	entry.message = message;
	entry.wParam = wParam;
	entry.lParam = lParam;
	_messageQueue.push_back(entry);
}

void Gk3Engine::collectEvents() {
	Common::Event event;

	updateKeymapEnabled();
	_batchKeyCount = 0;

	while (g_system->getEventManager()->pollEvent(event))
		translateEvent(event);
}

void Gk3Engine::translateEvent(const Common::Event &event) {
	EngineMessage entry;

	switch (event.type) {
	case Common::EVENT_KEYDOWN: {
		int key = event.kbd.keycode;
		bool isSystemKey = (event.kbd.flags & Common::KBD_ALT) != 0 || isAltKey(key) || key == Common::KEYCODE_F10;
		int32 lParam = 1;

		if (key > 0 && key < Common::KEYCODE_LAST)
			_keysDown[key] = 1;

		if (event.kbdRepeat)
			lParam |= 1 << 30;

		if ((event.kbd.flags & Common::KBD_ALT) != 0)
			lParam |= 1 << 29;

		postMessage(isSystemKey ? kMessageSysKeyDown : kMessageKeyDown, key, lParam);

		if (key != Common::KEYCODE_F10) {
			int character = 0;

			if ((event.kbd.flags & Common::KBD_CTRL) != 0 && key >= Common::KEYCODE_a && key <= Common::KEYCODE_z) {
				character = key - Common::KEYCODE_a + 1;
			} else if (event.kbd.ascii != 0 && event.kbd.ascii < 0x80) {
				character = event.kbd.ascii;
			} else if (event.kbd.ascii >= 0x80) {
				Common::String encoded = encodeInputCharacter(event.kbd.ascii);

				if (encoded.size() == 1) {
					character = (byte)encoded[0];
				} else if (isDbcsBuild() && encoded.size() == 2) {
					postMessage(isSystemKey ? kMessageSysChar : kMessageChar, (byte)encoded[0], lParam);
					character = (byte)encoded[1];
				}
			}

			if (character != 0)
				postMessage(isSystemKey ? kMessageSysChar : kMessageChar, character, lParam);
		}

		break;
	}
	case Common::EVENT_KEYUP: {
		int key = event.kbd.keycode;
		bool isSystemKey = (event.kbd.flags & Common::KBD_ALT) != 0 || isAltKey(key) || key == Common::KEYCODE_F10;
		int32 lParam = (int32)(1u | (1u << 30) | (1u << 31));

		if (key > 0 && key < Common::KEYCODE_LAST)
			_keysDown[key] = 0;

		if ((event.kbd.flags & Common::KBD_ALT) != 0)
			lParam |= 1 << 29;

		postMessage(isSystemKey ? kMessageSysKeyUp : kMessageKeyUp, key, lParam);
		break;
	}
	case Common::EVENT_MOUSEMOVE:
		entry.message = kMessageMouseMove;
		entry.point = windowToScreen(event.mouse.x, event.mouse.y);
		_messageQueue.push_back(entry);
		break;
	case Common::EVENT_LBUTTONDOWN:
		_heldButtons |= kButtonLeft;
		entry.message = kMessageLeftDown;
		entry.point = windowToScreen(event.mouse.x, event.mouse.y);
		_messageQueue.push_back(entry);
		break;
	case Common::EVENT_LBUTTONUP:
		_heldButtons &= ~kButtonLeft;
		entry.message = kMessageLeftUp;
		entry.point = windowToScreen(event.mouse.x, event.mouse.y);
		_messageQueue.push_back(entry);
		break;
	case Common::EVENT_RBUTTONDOWN:
		_heldButtons |= kButtonRight;
		entry.message = kMessageRightDown;
		entry.point = windowToScreen(event.mouse.x, event.mouse.y);
		_messageQueue.push_back(entry);
		break;
	case Common::EVENT_RBUTTONUP:
		_heldButtons &= ~kButtonRight;
		entry.message = kMessageRightUp;
		entry.point = windowToScreen(event.mouse.x, event.mouse.y);
		_messageQueue.push_back(entry);
		break;
	case Common::EVENT_MBUTTONDOWN:
		_heldButtons |= kButtonMiddle;
		entry.message = kMessageMiddleDown;
		entry.point = windowToScreen(event.mouse.x, event.mouse.y);
		_messageQueue.push_back(entry);
		break;
	case Common::EVENT_MBUTTONUP:
		_heldButtons &= ~kButtonMiddle;
		entry.message = kMessageMiddleUp;
		entry.point = windowToScreen(event.mouse.x, event.mouse.y);
		_messageQueue.push_back(entry);
		break;
	case Common::EVENT_QUIT:
		if (!_closeRequested && isCloseHandledByGame())
			g_system->getEventManager()->resetQuit();

		_returnToLauncherRequested = false;
		postMessage(kMessageClose, 0, 0);
		break;
	case Common::EVENT_RETURN_TO_LAUNCHER:
		if (!_closeRequested && isCloseHandledByGame()) {
			g_system->getEventManager()->resetReturnToLauncher();
			_returnToLauncherRequested = true;
			postMessage(kMessageClose, 0, 0);
		}

		break;
	case Common::EVENT_CUSTOM_ENGINE_ACTION_START:
		if (event.customType == kCommandRequestClose)
			postMessage(kMessageCommand, kCommandRequestClose, 0);
		else if (event.customType >= kKeyBindingActionBase && event.customType < kKeyBindingActionBase + kKeyBindingActionCount)
			translateBindingAction(event.customType - kKeyBindingActionBase, true);

		break;
	case Common::EVENT_CUSTOM_ENGINE_ACTION_END:
		if (event.customType >= kKeyBindingActionBase && event.customType < kKeyBindingActionBase + kKeyBindingActionCount)
			translateBindingAction(event.customType - kKeyBindingActionBase, false);

		break;
	case Common::EVENT_SCREEN_CHANGED:
		onNativeWindowResized();
		break;
	case Common::EVENT_DEBUGGER:
		if (getDebugger())
			getDebugger()->attach();

		break;
	default:
		break;
	}
}

bool Gk3Engine::isCloseHandledByGame() const {
	return _closeRequested || (_initialized && _app && _app->handlesClose());
}

void Gk3Engine::dispatchMessage(const EngineMessage &message) {
	if (!_initialized)
		return;

	if (message.message == kMessageClose && _closeRequested)
		return;

	Point point = message.point;

	if (onWindowMessage(message.message, (uint16)message.wParam, message.lParam) == 1) {
		if (message.message == kMessageClose)
			g_system->getEventManager()->resetQuit();

		return;
	}

	switch (message.message) {
	case kMessageClose:
		if (!_app || !_app->handlesClose()) {
			if (!shouldQuit()) {
				Common::Event quitEvent;

				quitEvent.type = Common::EVENT_QUIT;
				g_system->getEventManager()->pushEvent(quitEvent);
			}

			break;
		}

		_closeRequested = true;

		if (_returnToLauncherRequested) {
			Common::Event returnEvent;

			returnEvent.type = Common::EVENT_RETURN_TO_LAUNCHER;
			g_system->getEventManager()->pushEvent(returnEvent);
		} else {
			quitGame();
		}

		break;
	case kMessageKeyDown:
		onKeyDown(message.wParam, message.lParam);
		break;
	case kMessageKeyUp:
		onKeyUp(message.wParam, message.lParam);
		break;
	case kMessageChar:
		onChar(message.wParam, message.lParam);
		break;
	case kMessageSysKeyDown:
		if (message.wParam == Common::KEYCODE_F10)
			onKeyDown(message.wParam, message.lParam);
		else
			onSysKeyDown(message.wParam, message.lParam);

		break;
	case kMessageSysKeyUp:
		if (message.wParam == Common::KEYCODE_F10)
			onKeyUp(message.wParam, message.lParam);
		else
			onSysKeyUp(message.wParam, message.lParam);

		break;
	case kMessageSysChar:
		onSysChar(message.wParam, message.lParam);
		break;
	case kMessageMouseMove:
		onMouseMove(&point);
		break;
	case kMessageLeftDown:
		if (_suspended <= 0)
			onLeftButtonDown(&point);

		break;
	case kMessageLeftUp:
		onLeftButtonUp(&point);
		break;
	case kMessageRightDown:
		if (_suspended <= 0)
			onRightButtonDown(&point);

		break;
	case kMessageRightUp:
		onRightButtonUp(&point);
		break;
	case kMessageMiddleDown:
		if (_suspended <= 0)
			onMiddleButtonDown(&point);

		break;
	case kMessageMiddleUp:
		onMiddleButtonUp(&point);
		break;
	default:
		break;
	}
}

void Gk3Engine::drainMessages(uint32 filterMin, uint32 filterMax) {
	Common::List<EngineMessage>::iterator entry = _messageQueue.begin();
	while (entry != _messageQueue.end()) {
		if (entry->message >= filterMin && entry->message <= filterMax)
			entry = _messageQueue.erase(entry);
		else
			++entry;
	}
}

void Gk3Engine::drainMessage(uint32 filter) {
	drainMessages(filter, filter);
}

void Gk3Engine::flushInputMessages() {
	collectEvents();
	drainMessage(kMessageKeyDown);
	drainMessages(kMessageChar, kMessageSysKeyDown);
	drainMessages(kMessageSysChar, kMessageKeyLast);
	drainMessages(kMessageMouseMove, kMessageLeftDown);
	drainMessages(kMessageLeftDoubleClick, kMessageRightDown);
	drainMessages(kMessageRightDoubleClick, kMessageMiddleDown);
	drainMessage(kMessageMiddleDoubleClick);
}

void Gk3Engine::resetMouseState() {
	_buttonState = 0;
	_previousMousePos = Point(Point::kInvalidCoordinate, Point::kInvalidCoordinate);
	_dragging = false;
	_mousePos = Point(0, 0);
	_leftDownPos = Point(0, 0);
	_rightDownPos = Point(0, 0);
	_middleDownPos = Point(0, 0);
	_mouseDeltaHistory[0] = Point(0, 0);
	_mouseDeltaHistory[1] = Point(0, 0);
}

int Gk3Engine::getButtonAndModifierState(int async) {
	if (!async)
		return _buttonState;

	int state = _heldButtons;
	int modifiers = g_system->getEventManager()->getModifierState();
	if ((modifiers & Common::KBD_SHIFT) != 0)
		state |= kModifierShift;

	if ((modifiers & Common::KBD_CTRL) != 0)
		state |= kModifierCtrl;

	if ((modifiers & Common::KBD_ALT) != 0)
		state |= kModifierAlt;

	return state;
}

void Gk3Engine::setMousePositionTracked(const Point *position) {
	_mousePos = *position;
	_previousMousePos = *position;

	if (!_dragging) {
		_leftDownPos = *position;
		_rightDownPos = *position;
		_middleDownPos = *position;
	}

	setMousePosition(position);
}

bool Gk3Engine::isKeyDown(int keyCode) const {
	int modifiers = g_system->getEventManager()->getModifierState();

	if (keyCode == 1)
		return (_heldButtons & kButtonLeft) != 0;

	if (keyCode == 2)
		return (_heldButtons & kButtonRight) != 0;

	if (keyCode == 4)
		return (_heldButtons & kButtonMiddle) != 0;

	if (isShiftKey(keyCode))
		return (modifiers & Common::KBD_SHIFT) != 0;

	if (isCtrlKey(keyCode))
		return (modifiers & Common::KBD_CTRL) != 0;

	if (isAltKey(keyCode))
		return (modifiers & Common::KBD_ALT) != 0;

	if (keyCode > 0 && keyCode < Common::KEYCODE_LAST)
		return _keysDown[keyCode] != 0;

	return false;
}

int Gk3Engine::getCameraKeyFlags() {
	UITranslator *translator = _app->getInterfaceMgr()->getUITranslator();
	int flags = 0;

	if (isKeyDown(translator->getKeyBinding(kKeyBindingLeft)) || isKeyDown(translator->getKeyBinding(kKeyBindingLeft2)))
		flags = 8;

	if (isKeyDown(translator->getKeyBinding(kKeyBindingRight)) || isKeyDown(translator->getKeyBinding(kKeyBindingRight2)))
		flags |= 4;

	if (isKeyDown(translator->getKeyBinding(kKeyBindingForward)) || isKeyDown(translator->getKeyBinding(kKeyBindingForward2)))
		flags |= 0x30;

	if (isKeyDown(translator->getKeyBinding(kKeyBindingBackward)) || isKeyDown(translator->getKeyBinding(kKeyBindingBackward2)))
		flags |= 0x10;

	return flags;
}

int Gk3Engine::getAsyncModifierFlags() {
	int modifiers = g_system->getEventManager()->getModifierState();
	int flags = 0;

	if ((modifiers & Common::KBD_CTRL) != 0)
		flags = 16;

	if ((modifiers & Common::KBD_SHIFT) != 0)
		flags |= 8;

	if ((modifiers & Common::KBD_ALT) != 0)
		flags |= 0x20;

	return flags;
}

bool Gk3Engine::hasCurrentConversation() {
	return hasStageMgr() && _app->getStageMgr()->getStage();
}

void Gk3Engine::onLeftButtonDown(const Point *position) {
	_app->getInterfaceMgr()->onLeftDown(position);
	_buttonState |= kButtonLeft;
	_previousMousePos = Point(Point::kInvalidCoordinate, Point::kInvalidCoordinate);
	_leftDownPos = *position;
}

void Gk3Engine::onMiddleButtonDown(const Point *position) {
	_app->getInterfaceMgr()->onMiddleDown(position);
	_buttonState |= kButtonMiddle;

	if (!_dragging)
		_middleDownPos = *position;
}

void Gk3Engine::onRightButtonDown(const Point *position) {
	_app->getInterfaceMgr()->onRightDown(position);
	_buttonState |= kButtonRight;

	if (!_dragging)
		_rightDownPos = *position;
}

int Gk3Engine::onMouseMove(const Point *position) {
	InterfaceMgr *interfaceMgr = _app->getInterfaceMgr();

	if (_previousMousePos.x == Point::kInvalidCoordinate && _previousMousePos.y == Point::kInvalidCoordinate) {
		_previousMousePos = *position;
		_mouseDeltaHistory[0] = Point(0, 0);
		_mouseDeltaHistory[1] = Point(0, 0);
	}

	_mousePos = *position;

	Point rawDelta(_mousePos.x - _previousMousePos.x, _mousePos.y - _previousMousePos.y);
	Point delta = rawDelta;

	if (_mouseSmoothingEnabled && _mouseSmoothingAllowed) {
		if (rawDelta.x == 0 && rawDelta.y == 0) {
			_mouseDeltaHistory[1].x /= 2;
			_mouseDeltaHistory[1].y /= 2;
		}

		delta.x = (rawDelta.x + _mouseDeltaHistory[0].x + _mouseDeltaHistory[1].x) / 3;
		delta.y = (rawDelta.y + _mouseDeltaHistory[0].y + _mouseDeltaHistory[1].y) / 3;

		if (delta.x == 0) {
			if (rawDelta.x > 0)
				delta.x = 1;
			else if (rawDelta.x < 0)
				delta.x = -1;
		}

		if (delta.y == 0) {
			if (rawDelta.y > 0)
				delta.y = 1;
			else if (rawDelta.y < 0)
				delta.y = -1;
		}

		_mousePos = Point(_previousMousePos.x + delta.x, _previousMousePos.y + delta.y);
		_mouseDeltaHistory[0] = _mouseDeltaHistory[1];
		_mouseDeltaHistory[1] = delta;
	}

	interfaceMgr->onMouseMove(&_mousePos);

	if (_dragging) {
		interfaceMgr->dispatchMouseMoveWithButtons(&_mousePos, &delta, _buttonState, &EventHandler::onDrag);
	} else if ((_buttonState & kButtonLeft) == kButtonLeft && (ABS(_mousePos.x - _leftDownPos.x) > _dragThreshold.x || ABS(_mousePos.y - _leftDownPos.y) > _dragThreshold.y)) {
		_dragging = true;
		interfaceMgr->dispatchDragStart(&_mousePos, &_leftDownPos, _buttonState, &EventHandler::onDragBegin);
		_leftDownPos = Point(Point::kInvalidCoordinate, Point::kInvalidCoordinate);
		_rightDownPos = Point(Point::kInvalidCoordinate, Point::kInvalidCoordinate);
		_middleDownPos = Point(Point::kInvalidCoordinate, Point::kInvalidCoordinate);
	} else {
		interfaceMgr->dispatchMouseMoveWithButtons(&_mousePos, &delta, _buttonState, &EventHandler::onMouseMoveWithButtons);
	}

	_previousMousePos = _mousePos;
	return 0;
}

void Gk3Engine::onLeftButtonUp(const Point *position) {
	InterfaceMgr *interfaceMgr = _app->getInterfaceMgr();

	interfaceMgr->dispatchMouseEvent(position, &EventHandler::onLeftUp);
	_buttonState &= ~kButtonLeft;
	_previousMousePos = Point(Point::kInvalidCoordinate, Point::kInvalidCoordinate);

	if (_dragging) {
		_dragging = false;
		interfaceMgr->dispatchMouseButtonEvent(position, _buttonState, &EventHandler::onDragEnd);
	} else if ((_buttonState & 7) == 0) {
		interfaceMgr->dispatchMouseButtonEvent(position, _buttonState, &EventHandler::onLeftClick);
	}
}

void Gk3Engine::onMiddleButtonUp(const Point *position) {
	InterfaceMgr *interfaceMgr = _app->getInterfaceMgr();

	interfaceMgr->dispatchMouseEvent(position, &EventHandler::onMiddleUp);
	_buttonState &= ~kButtonMiddle;
	if (ABS(position->x - _middleDownPos.x) <= _dragThreshold.x && ABS(position->y - _middleDownPos.y) <= _dragThreshold.y && (_buttonState & 7) == 0)
		interfaceMgr->onMiddleClick(position, _buttonState);
}

void Gk3Engine::onRightButtonUp(const Point *position) {
	InterfaceMgr *interfaceMgr = _app->getInterfaceMgr();

	interfaceMgr->dispatchMouseEvent(position, &EventHandler::onRightUp);
	_buttonState &= ~kButtonRight;

	if (ABS(position->x - _rightDownPos.x) <= _dragThreshold.x && ABS(position->y - _rightDownPos.y) <= _dragThreshold.y) {
		if ((_buttonState & 7) == 0)
			interfaceMgr->dispatchMouseButtonEvent(position, _buttonState, &EventHandler::onRightClick);
	}
}

void Gk3Engine::onKeyDown(int key, int flags) {
	if (isShiftKey(key))
		_buttonState |= kModifierShift;
	else if (isCtrlKey(key))
		_buttonState |= kModifierCtrl;
	else if (isAltKey(key))
		_buttonState |= kModifierAlt;

	_app->getInterfaceMgr()->onKeyDown(key, flags);
}

void Gk3Engine::onKeyUp(int key, int flags) {
	if (isShiftKey(key))
		_buttonState &= ~kModifierShift;
	else if (isCtrlKey(key))
		_buttonState &= ~kModifierCtrl;
	else if (isAltKey(key))
		_buttonState &= ~kModifierAlt;

	_app->getInterfaceMgr()->dispatchKeyEvent(key, flags, &EventHandler::onKeyUp);
}

void Gk3Engine::onChar(int key, int flags) {
	_app->getInterfaceMgr()->onChar(key, flags);
}

bool Gk3Engine::onSysKeyDown(int key, int flags) {
	_buttonState |= kModifierAlt;
	_app->getInterfaceMgr()->onKeyDown(key, flags);
	return isAltKey(key);
}

bool Gk3Engine::onSysKeyUp(int key, int flags) {
	if (isShiftKey(key))
		_buttonState &= ~kModifierShift;
	else if (isCtrlKey(key))
		_buttonState &= ~kModifierCtrl;

	_buttonState &= ~kModifierAlt;
	_app->getInterfaceMgr()->dispatchKeyEvent(key, flags, &EventHandler::onKeyUp);
	return isAltKey(key);
}

bool Gk3Engine::onSysChar(int key, int flags) {
	return false;
}

Common::Keymap *Gk3Engine::getGameKeymap() const {
	Common::Keymapper *keymapper = g_system->getEventManager()->getKeymapper();

	if (!keymapper)
		return nullptr;

	return keymapper->getKeymap(kKeymapId);
}

Common::Action *Gk3Engine::getBindingAction(Common::Keymap *keymap, int index) {
	const Common::Keymap::ActionArray &actions = keymap->getActions();
	uint32 customType = kKeyBindingActionBase + index;

	for (uint32 i = 0; i < actions.size(); i++) {
		if (actions[i]->event.type == Common::EVENT_CUSTOM_ENGINE_ACTION_START && actions[i]->event.customType == customType)
			return actions[i];
	}

	return nullptr;
}

void Gk3Engine::registerEditBox(SingleLineEditBox *box) {
	_editBoxes.push_back(box);
}

void Gk3Engine::unregisterEditBox(SingleLineEditBox *box) {
	for (uint32 i = 0; i < _editBoxes.size(); i++) {
		if (_editBoxes[i] == box) {
			_editBoxes.remove_at(i);
			return;
		}
	}
}

bool Gk3Engine::isTextEntryActive() const {
	for (uint32 i = 0; i < _editBoxes.size(); i++) {
		if (_editBoxes[i]->isVisible())
			return true;
	}

	return false;
}

void Gk3Engine::updateKeymapEnabled() {
	Common::Keymap *keymap = getGameKeymap();

	if (!keymap)
		return;

	bool enabled = !isTextEntryActive();

	if (keymap->isEnabled() != enabled) {
		keymap->setEnabled(enabled);

		for (int i = 0; i < kKeyBindingActionCount; i++) {
			if ((_actionsDown & (1u << i)) != 0)
				translateBindingAction(i, false);
		}

		_actionsDown = 0;
	}
}

int Gk3Engine::getAsciiOfKeyCode(int keyCode, int flags) {
	bool upper = ((flags & Common::KBD_SHIFT) != 0) != ((flags & Common::KBD_CAPS) != 0);

	if (keyCode >= Common::KEYCODE_a && keyCode <= Common::KEYCODE_z)
		return (upper ? 'A' : 'a') + (keyCode - Common::KEYCODE_a);

	if (keyCode >= Common::KEYCODE_0 && keyCode <= Common::KEYCODE_9)
		return '0' + (keyCode - Common::KEYCODE_0);

	switch (keyCode) {
	case Common::KEYCODE_BACKSPACE:
		return 8;
	case Common::KEYCODE_TAB:
		return 9;
	case Common::KEYCODE_RETURN:
		return 13;
	case Common::KEYCODE_ESCAPE:
		return 27;
	case Common::KEYCODE_SPACE:
		return ' ';
	case Common::KEYCODE_QUOTE:
		return '\'';
	case Common::KEYCODE_COMMA:
		return ',';
	case Common::KEYCODE_MINUS:
		return '-';
	case Common::KEYCODE_PERIOD:
		return '.';
	case Common::KEYCODE_SLASH:
		return '/';
	case Common::KEYCODE_SEMICOLON:
		return ';';
	case Common::KEYCODE_EQUALS:
		return '=';
	case Common::KEYCODE_LEFTBRACKET:
		return '[';
	case Common::KEYCODE_BACKSLASH:
		return '\\';
	case Common::KEYCODE_RIGHTBRACKET:
		return ']';
	case Common::KEYCODE_BACKQUOTE:
		return '`';
	default:
		return 0;
	}
}

void Gk3Engine::translateBindingAction(int index, bool down) {
	if (!_initialized || !_app || !_app->getInterfaceMgr() || !_app->getInterfaceMgr()->getUITranslator())
		return;

	UITranslator *translator = _app->getInterfaceMgr()->getUITranslator();
	int key = translator->getKeyBinding(index);

	if (key <= 0 || key >= Common::KEYCODE_LAST || key == 1 || key == 2 || key == 4 || isShiftKey(key) || isCtrlKey(key) || isAltKey(key))
		return;

	Common::Event keyEvent;

	keyEvent.kbd.keycode = (Common::KeyCode)key;
	keyEvent.kbd.flags = g_system->getEventManager()->getModifierState();
	keyEvent.kbd.ascii = getAsciiOfKeyCode(key, keyEvent.kbd.flags);

	if (down) {
		keyEvent.type = Common::EVENT_KEYDOWN;
		keyEvent.kbdRepeat = (_actionsDown & (1u << index)) != 0;
		_actionsDown |= 1u << index;

		for (int i = 0; i < _batchKeyCount; i++) {
			if (_batchKeys[i] == key)
				return;
		}

		if (_batchKeyCount < 32)
			_batchKeys[_batchKeyCount++] = key;
	} else {
		keyEvent.type = Common::EVENT_KEYUP;
		_actionsDown &= ~(1u << index);

		for (int i = 0; i < kKeyBindingActionCount; i++) {
			if ((_actionsDown & (1u << i)) != 0 && translator->getKeyBinding(i) == key)
				return;
		}

		for (int i = 0; i < _batchKeyCount; i++) {
			if (_batchKeys[i] == key) {
				_batchKeys[i] = _batchKeys[--_batchKeyCount];
				break;
			}
		}
	}

	translateEvent(keyEvent);
}

bool Gk3Engine::setActionKeyMapping(Common::Keymap *keymap, Common::Action *action, int keyCode) {
	Common::Array<Common::HardwareInput> current = keymap->getActionMapping(action);
	Common::HardwareInput input;

	if (keyCode > 0 && keyCode < Common::KEYCODE_LAST && keyCode != 1 && keyCode != 2 && keyCode != 4 && !isShiftKey(keyCode) && !isCtrlKey(keyCode) && !isAltKey(keyCode)) {
		Common::Event event;

		event.type = Common::EVENT_KEYDOWN;
		event.kbd.keycode = (Common::KeyCode)keyCode;
		input = g_system->getEventManager()->getKeymapper()->findHardwareInput(event);
	}

	if (input.type == Common::kHardwareInputTypeInvalid) {
		if (current.empty())
			return false;
	} else if (current.size() == 1 && current[0].id == input.id) {
		return false;
	}

	keymap->unregisterMapping(action);

	if (input.type != Common::kHardwareInputTypeInvalid)
		keymap->registerMapping(action, input);

	return true;
}

void Gk3Engine::mirrorKeyBinding(int index, int keyCode) {
	if (_keymapSyncActive)
		return;

	Common::Keymap *keymap = getGameKeymap();

	if (!keymap)
		return;

	Common::Action *action = getBindingAction(keymap, index);

	if (!action || !setActionKeyMapping(keymap, action, keyCode))
		return;

	keymap->saveMappings();
	ConfMan.flushToDisk();
}

void Gk3Engine::applyKeymapConfig(bool startup) {
	Common::Keymap *keymap = getGameKeymap();

	if (!keymap || !_app || !_app->getInterfaceMgr() || !_app->getInterfaceMgr()->getUITranslator())
		return;

	UITranslator *translator = _app->getInterfaceMgr()->getUITranslator();
	Common::ConfigManager::Domain *domain = ConfMan.getActiveDomain();
	bool changed = false;

	_keymapSyncActive = true;

	for (int i = 0; i < kKeyBindingActionCount; i++) {
		Common::Action *action = getBindingAction(keymap, i);

		if (!action)
			continue;

		int engineKey = translator->getKeyBinding(i);
		Common::String configKey = Common::String("keymap_") + kKeymapId + "_" + action->id;

		if (startup && !(domain && domain->contains(configKey))) {
			if (setActionKeyMapping(keymap, action, engineKey))
				changed = true;

			continue;
		}

		Common::Array<Common::HardwareInput> inputs = keymap->getActionMapping(action);
		int newKey = Common::KEYCODE_INVALID;
		bool found = false;

		for (uint32 j = 0; j < inputs.size(); j++) {
			int code = inputs[j].key.keycode;

			if (inputs[j].type != Common::kHardwareInputTypeKeyboard || (inputs[j].key.flags & Common::KBD_NON_STICKY) != 0)
				continue;

			if (isShiftKey(code) || isCtrlKey(code) || isAltKey(code) || UITranslator::keyCodeToVirtualKey(code) == 0)
				continue;

			if (code == engineKey)
				found = true;
			else if (newKey == Common::KEYCODE_INVALID)
				newKey = code;
		}

		if (!found && newKey != Common::KEYCODE_INVALID)
			translator->setKeyBinding(i, newKey);
	}

	_keymapSyncActive = false;

	if (changed) {
		keymap->saveMappings();
		ConfMan.flushToDisk();
	}
}

void Gk3Engine::applyGameSettings() {
	applyKeymapConfig(false);
}

} // End of namespace Gk3
