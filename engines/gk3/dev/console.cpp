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
#include "gk3/dev/console.h"
#include "gk3/dev/console_command.h"
#include "gk3/dev/console_display.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/dev/report_stream.h"
#include "gk3/interface/app.h"
#include "gk3/interface/background_control.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Console::Console() : ParentControl(), _visibleLines(0), _maxVisibleLines(0), _animationSpeed(0), _display(nullptr), _command(nullptr), _backgroundSprite(0), _background(nullptr) {
	rebuild();
}

Console::Console(int dynamicCtor) : ParentControl(dynamicCtor), _visibleLines(0), _maxVisibleLines(0), _animationSpeed(0), _display(nullptr), _command(nullptr), _backgroundSprite(0), _background(nullptr) {
}

Console::~Console() {
	g_engine->releaseSpriteRef(_backgroundSprite);
	delete _display;
	delete _command;
	delete _background;
}

Console *Console::createInstance() {
	return new Console(0);
}

void Console::serializeFieldsCallback(Console *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Console::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const int defaultSpriteHandle = 0;

	Persist::persistValue(persist, "mVisibleLines", &_visibleLines, &defaultZero);
	Persist::persistValue(persist, "mMaxVisibleLines", &_maxVisibleLines, &defaultZero);
	Persist::persistValue(persist, "mAnimationSpeed", &_animationSpeed, &defaultZero);
	persist->persistInstanceReference("mDisplay", (void **)&_display, ClassInfo::findByName("ConsoleDisplay"));
	persist->persistInstanceReference("mCommand", (void **)&_command, ClassInfo::findByName("ConsoleCommand"));
	persist->persistSpriteHandle("mBackgroundSprite", &_backgroundSprite, &defaultSpriteHandle);
	persist->persistInstanceReference("mBackground", (void **)&_background, ClassInfo::findByName("BackgroundControl"));
}

void Console::rebuild() {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("Console");

	int32 xOffset = config->getInt("Console X Offset", 0);
	int32 width = config->getInt("Console Width", 100);
	Common::String backgroundName = config->ConfigFile::getString("Console Background", "snaky");
	bool transparent = config->ConfigFile::getBool("Console Transparent", false);
	int32 initialLines = config->getInt("Console Initial Lines", 7);
	int32 animationSpeed = config->getInt("Console Anim Speed", 200);
	int32 screenWidth = g_engine->getScreenWidth();
	int32 commandX = xOffset * screenWidth / 100;
	int32 commandWidth = width * screenWidth / 100;
	ReportStream *stream = g_engine->getApp()->getReportMgr()->getStream(4);
	bool hadConsoleOutput = (stream->getOutput() & ReportStream::kOutputConsole) == ReportStream::kOutputConsole;

	stream->setOutput(stream->getOutput() & ~(uint32)ReportStream::kOutputConsole);

	if (_command) {
		_command->init(commandX, commandWidth);
	} else {
		_command = new ConsoleCommand(commandX, commandWidth);
		addChildLast(_command, true);
		_command->setVisible(true);
	}

	Rect commandRect;

	_command->getOuterRect(&commandRect);

	Rect displayRect(commandRect.left, -g_engine->getScreenHeight(), commandRect.right, commandRect.top);

	if (_display) {
		_display->init(&displayRect);
	} else {
		_display = new ConsoleDisplay(&displayRect);
		addChildLast(_display, true);
	}

	Rect consoleRect(displayRect.left, displayRect.top, displayRect.right, commandRect.bottom);

	setRect(&consoleRect);
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	setToolTipText("");

	if (_background) {
		g_engine->releaseSpriteRef(_backgroundSprite);
		removeChild(_background);
		delete _background;
	}

	if (!backgroundName.empty()) {
		_backgroundSprite = g_engine->getSprite(backgroundName.c_str(), 0, 0);
		g_engine->addSpriteRef(_backgroundSprite);
		_background = new BackgroundControl(&consoleRect);

		Point offset(0, consoleRect.bottom - consoleRect.top);

		_background->setBackground(_backgroundSprite, &offset, 0, 0x7FFFFFFF, -2147483647);
		addChildLast(_background, true);

		if (!transparent)
			_background->setVisible(true);
	} else {
		_background = nullptr;
	}

	_animationSpeed = animationSpeed;
	_maxVisibleLines = _display->getLinesForHeight(commandRect.top + consoleRect.bottom - consoleRect.top - commandRect.bottom);
	_visibleLines = 0;
	setVisibleLines(initialLines);

	if (hadConsoleOutput) {
		stream = g_engine->getApp()->getReportMgr()->getStream(4);
		stream->setOutput(stream->getOutput() | ReportStream::kOutputConsole);
	}
}

void Console::show(bool visible, int arg) {
	Layer *globalLayer = g_engine->getInterfaceMgr()->getGlobalLayer();

	if (visible)
		globalLayer->addChildAfter(g_engine->getApp()->getDebugMgr(), this, true);

	setVisible(visible);

	if (!visible) {
		globalLayer->removeChild(this);
		disable();
	}
}

void Console::hide(int arg) {
	show(false, arg);
}

void Console::setTransparent(bool transparent) {
	if (_background) {
		bool visible = !transparent;

		if (_background->isVisible() != visible)
			_background->setVisible(visible);
	}
}

int Console::print(const char *text) {
	return _display->addText(text);
}

void Console::setVisibleLines(int32 lines) {
	int32 clamped = lines;

	if (lines >= 1) {
		if (lines > _maxVisibleLines)
			clamped = _maxVisibleLines;
	} else {
		clamped = 1;
	}

	if (_visibleLines != clamped) {
		Point position(_rect.left, _rect.top);

		_visibleLines = clamped;
		position.y += getHeightForLines(clamped) - _rect.bottom;
		moveTo(&position);
	}
}

void Console::removeVisibleLines(int32 lines) {
	setVisibleLines(_visibleLines - lines);
}

int32 Console::getHeightForLines(int32 lines) const {
	int32 commandHeight = _command->getRect().bottom - _command->getRect().top;

	return commandHeight + _display->getHeightForLines(lines);
}

void Console::setVisible(bool visible) {
	Control::setVisible(visible);
	_display->setVisible(visible);
}

void Console::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	rebuild();
}

int Console::onKeyDown(int key, int modifiers) {
	int handled = forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);

	if (!handled && (g_engine->getButtonAndModifierState(0) & 0x38) == 0x20) {
		handled = 1;

		switch (UITranslator::keyCodeToVirtualKey(key)) {
		case 33:
			removeVisibleLines(10);
			break;

		case 34:
			removeVisibleLines(-10);
			break;

		case 35:
			setVisibleLines(_maxVisibleLines);
			break;

		case 36:
			setVisibleLines(0);
			break;

		case 38:
			removeVisibleLines(1);
			break;

		case 40:
			removeVisibleLines(-1);
			break;

		default:
			return 0;
		}
	}

	return handled;
}

int Console::pollKeys() {
	forwardPollKeys(&EventHandler::pollKeys);
	return 1;
}

int Console::onLeftDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onLeftDown);
	return 1;
}

int Console::onMiddleDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMiddleDown);
	return 1;
}

int Console::onRightDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onRightDown);
	return 1;
}

int Console::onMouseMove(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMouseMove);
	return 1;
}

int Console::onLeftUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onLeftUp);
	return 1;
}

int Console::onMiddleUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMiddleUp);
	return 1;
}

int Console::onRightUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onRightUp);
	return 1;
}

int Console::onLeftClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	return 1;
}

int Console::onRightClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onRightClick);
	return 1;
}

int Console::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons);
	return 1;
}

int Console::onDragBegin(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	return 1;
}

int Console::onDrag(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);
	return 1;
}

int Console::onDragEnd(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);
	return 1;
}

void Console::insertTextAtCaret(const char *text) {
	_command->insertText(_command->getCaretPos(), text);
}

} // End of namespace Gk3
