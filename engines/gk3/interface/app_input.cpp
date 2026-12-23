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

#include "gk3/gk3.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/mini_console.h"
#include "gk3/engine/engine_message.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/ui_translator.h"

namespace Gk3 {

static const int kConsoleKeyIndex = 11;
static const int kMovieLayer = 12;
static const int kSceneLayer = 15;
static const int kConfirmQuitLayer = 3;

void App::requestClose(bool closing, bool fastQuit) {
	if (closing)
		_isClosing = true;

	if (fastQuit) {
		_isClosing = true;
		_fastQuit = true;
	}

	g_engine->postMessage(kMessageClose, 0, 0);
}

int App::handleCloseInput() {
	int result = 0;

	if (_layerMgr->isTop(kMovieLayer)) {
		_layerMgr->popIfTopMode1(kMovieLayer);
		return 1;
	}

	if (_layerMgr->isOpen(kSceneLayer)) {
		if (_debugMgr && _debugMgr->getFlag(DebugMgr::kFlagFastQuitGame)) {
			_isClosing = true;
			_fastQuit = true;
		}

		if (!_isClosing) {
			if (!_layerMgr->isOpen(kConfirmQuitLayer))
				_layerMgr->push(kConfirmQuitLayer, 0);

			return 1;
		}

		if (!_fastQuit) {
			_isClosing = false;
			return 1;
		}

		_isClosing = true;
		result = 0;
		g_engine->redrawWithWaitCursor(0, 1);
	}

	return result;
}

int App::onKeyDown(int key, int modifiers) {
	int result = 0;

	if (key == _interfaceMgr->getUITranslator()->getKeyBinding(kConsoleKeyIndex) && (g_engine->getButtonAndModifierState(0) & 0x38) == 0x18) {
		result = 1;

		if (!_miniConsole) {
			_miniConsole = new MiniConsole();
		} else if (_miniConsole->isVisible()) {
			_miniConsole->show(false);
			return result;
		}

		_miniConsole->show(true);
	}

	return result;
}

int App::onCommand(int commandId) {
	if (commandId == kCommandRequestClose) {
		requestClose(false, false);
		return 1;
	}

	return 0;
}

} // End of namespace Gk3
