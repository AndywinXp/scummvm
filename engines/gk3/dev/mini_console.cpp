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

#include "gk3/gk3.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/mini_console.h"
#include "gk3/dev/mini_console_command.h"
#include "gk3/dev/mini_console_display.h"
#include "gk3/interface/app.h"
#include "gk3/interface/background_control.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MiniConsole::MiniConsole() : ParentControl(), _offset(0, 0), _display(nullptr), _command(nullptr), _background(nullptr) {
	rebuild();
}

MiniConsole::MiniConsole(int dynamicCtor) : ParentControl(dynamicCtor), _offset(0, 0), _display(nullptr), _command(nullptr), _background(nullptr) {
}

MiniConsole::~MiniConsole() {
	delete _display;
	delete _command;
	delete _background;
}

MiniConsole *MiniConsole::createInstance() {
	return new MiniConsole(0);
}

void MiniConsole::serializeFieldsCallback(MiniConsole *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MiniConsole::serializeFields(Persist *persist, int version) {
	Persist::persistPointWithDefault(persist, "mOffset", &_offset.x);
	persist->persistInstanceReference("mDisplay", (void **)&_display, ClassInfo::findByName("MiniConsoleDisplay"));
	persist->persistInstanceReference("mCommand", (void **)&_command, ClassInfo::findByName("MiniConsoleCommand"));
	persist->persistInstanceReference("mBackground", (void **)&_background, ClassInfo::findByName("BackgroundControl"));
}

void MiniConsole::rebuild() {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("MiniConsole");

	int32 xOffset = config->getInt("Console X Offset", 5);
	int32 yOffset = config->getInt("Console Y Offset", 5);
	int32 width = config->getInt("Console Width", 45);
	Common::String backgroundName = config->ConfigFile::getString("Console Background", "minisnaky");
	bool transparent = config->ConfigFile::getBool("Console Transparent", false);
	int32 screenWidth = g_engine->getScreenWidth();
	int32 screenHeight = g_engine->getScreenHeight();

	_offset.x = xOffset * screenWidth / 100;
	_offset.y = screenHeight * yOffset / 100;

	int32 pixelWidth = width * screenWidth / 100;

	if (_display) {
		_display->init(pixelWidth);
	} else {
		_display = new MiniConsoleDisplay(pixelWidth);
		addChildLast(_display, true);
		_display->setVisible(true);
	}

	Point origin(0, 0);
	Rect displayRect;

	_display->setOuterPosition(&origin);
	_display->getOuterRect(&displayRect);

	if (_command) {
		_command->init(pixelWidth);
	} else {
		_command = new MiniConsoleCommand(_display, pixelWidth);
		addChildLast(_command, true);
		_command->setVisible(true);
	}

	Point commandPosition(displayRect.left, displayRect.bottom);
	Rect commandRect;

	_command->setOuterPosition(&commandPosition);
	_command->getOuterRect(&commandRect);
	commandRect.unite(&displayRect);
	setRect(&commandRect);
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	setToolTipText("");

	if (_background) {
		removeChild(_background);
		delete _background;
	}

	if (backgroundName.empty() || transparent) {
		_background = nullptr;
	} else {
		_background = new BackgroundControl(&commandRect);

		Point tileOffset(2, 2);

		_background->setBackground(g_engine->getSprite(backgroundName.c_str(), 0, 0), &tileOffset, 0, 0x7FFFFFFF, 0x7FFFFFFF);
		_background->_extraRight = 2;
		_background->_extraBottom = 2;
		_background->recalcTiling();
		addChildLast(_background, true);
		_background->setVisible(true);
	}

	moveTo(&_offset);
}

void MiniConsole::show(bool visible) {
	Layer *globalLayer = g_engine->getInterfaceMgr()->getGlobalLayer();

	if (visible) {
		globalLayer->addChildFirst(this, true);
		_display->showVersionString();
	}

	setVisible(visible);

	if (!visible) {
		globalLayer->removeChild(this);
		disable();
	}
}

void MiniConsole::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	rebuild();
}

int MiniConsole::onKeyDown(int key, int modifiers) {
	int handled = forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);

	if (!handled && (g_engine->getButtonAndModifierState(0) & 0x38) == 0x20) {
		Point position(_rect.left, _rect.top);

		handled = 1;

		switch (UITranslator::keyCodeToVirtualKey(key)) {
		case 37:
			position.x = _offset.x;
			break;

		case 38:
			position.y = _offset.y;
			break;

		case 39:
			position.x = g_engine->getScreenWidth() - _offset.x - (_rect.right - _rect.left);
			break;

		case 40:
			position.y = g_engine->getScreenHeight() - _offset.y - (_rect.bottom - _rect.top);
			break;

		default:
			return 0;
		}

		moveTo(&position);
	}

	return handled;
}

int MiniConsole::pollKeys() {
	forwardPollKeys(&EventHandler::pollKeys);
	return 1;
}

int MiniConsole::onLeftDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onLeftDown);
	return 1;
}

int MiniConsole::onMiddleDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMiddleDown);
	return 1;
}

int MiniConsole::onRightDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onRightDown);
	return 1;
}

int MiniConsole::onMouseMove(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMouseMove);
	return 1;
}

int MiniConsole::onLeftUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onLeftUp);
	return 1;
}

int MiniConsole::onMiddleUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMiddleUp);
	return 1;
}

int MiniConsole::onRightUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onRightUp);
	return 1;
}

int MiniConsole::onLeftClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	return 1;
}

int MiniConsole::onRightClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onRightClick);
	return 1;
}

int MiniConsole::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons);
	return 1;
}

int MiniConsole::onDragBegin(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	return 1;
}

int MiniConsole::onDrag(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);
	return 1;
}

int MiniConsole::onDragEnd(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);
	return 1;
}

} // End of namespace Gk3
