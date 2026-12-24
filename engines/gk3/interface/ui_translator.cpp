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

#include "common/config-manager.h"
#include "common/keyboard.h"
#include "common/savefile.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/conversation.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generics.h"
#include "gk3/game/stage.h"
#include "gk3/game/verb.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/game_saver.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

UITranslator::UITranslator() : ParentControl() {
	ClassInfo::registerObject("UITranslator", this);

	loadKeyBindings();
}

UITranslator::UITranslator(int dynamicCtor) : ParentControl(dynamicCtor) {
	ClassInfo::registerObject("UITranslator", this);

	for (int i = 0; i < kKeyBindingCount; i++)
		_keys[i] = 0;
}

UITranslator::~UITranslator() {
	ClassInfo::unregisterObject("UITranslator", this);
}

ClassInfo *UITranslator::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("UITranslator", 1, 328, 500, reinterpret_cast<CreateInstanceFunction>(&UITranslator::createInstance), reinterpret_cast<PersistCallbackFunction>(&UITranslator::serializeFieldsCallback), nullptr, 1, parents);
}

void *UITranslator::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "UITranslator", kInstanceKindHeap);
}

void UITranslator::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

UITranslator *UITranslator::createInstance() {
	return new UITranslator(0);
}

void UITranslator::serializeFieldsCallback(UITranslator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void UITranslator::serializeFields(Persist *persist, int version) {
	if (!persist->isSaving())
		loadKeyBindings();
}

void UITranslator::loadKeyBindings() {
	for (int i = 0; i < kKeyBindingCount; i++)
		_keys[i] = virtualKeyToKeyCode(g_engine->getRegistry()->getKeyBinding(i));
}

void UITranslator::setKeyBinding(int index, int keyCode) {
	if (index < 0 || index >= kKeyBindingCount) {
		warning("UITranslator::setKeyBinding(): key binding index %d out of range", index);
		return;
	}

	_keys[index] = keyCode;
	g_engine->getRegistry()->setKeyBinding(index, (byte)keyCodeToVirtualKey(keyCode));
	g_engine->mirrorKeyBinding(index, keyCode);
}

int UITranslator::getKeyBinding(int index) const {
	if (index < 0 || index >= kKeyBindingCount) {
		warning("UITranslator::getKeyBinding(): key binding index %d out of range", index);
		return 0;
	}

	return _keys[index];
}

int UITranslator::pollKeys() {
	return 0;
}

int UITranslator::onChar(int key, int modifiers) {
	return 0;
}

int UITranslator::onKeyDown(int key, int modifiers) {
	App *app = g_engine->getApp();

	if ((g_engine->getButtonAndModifierState(0) & 0x38) != 0)
		return 0;

	if (key == Common::KEYCODE_INVALID)
		return 0;

	int topLayerIndex = app->getLayerMgr()->getTopLayerIndex();
	int index = 0;
	while (key != _keys[index]) {
		if (++index >= kKeyBindingCount)
			return 0;
	}

	switch (index) {
	case 0:
		if ((topLayerIndex == 1 || topLayerIndex == 5 || topLayerIndex == 10) && app->getGameState()->getTopState() == 0) {
			if (!app->getDialogueMgr()->isSequencePlaying()) {
				app->getLayerMgr()->popIfTopMode1(topLayerIndex);
				return 1;
			}
		}

		return 0;
	case 1:
		if ((topLayerIndex == 1 || topLayerIndex == 5) && app->getGameState()->getTopState() == 0) {
			if (!app->getDialogueMgr()->isSequencePlaying()) {
				app->getLayerMgr()->popIfTopMode1(topLayerIndex);

				if ((*app->getLayerMgr()->getLayerSlot(8, true))->isTop())
					app->getLayerMgr()->popIfTopMode1(8);

				return 1;
			}
		}

		return 0;
	case 2:
		if (topLayerIndex == 8) {
			if (app->getGameState()->isIdleState()) {
				if (!app->getDialogueMgr()->isSequencePlaying()) {
					app->getLayerMgr()->popIfTopMode1(8);
					return 1;
				}
			}
		} else if (topLayerIndex == 15 && app->getGameState()->isIdleState()) {
			if (g_engine->isChineseBuild()) {
				VerbChooser::closeCurrent();
				app->getLayerMgr()->push(8, 1);
				return 1;
			}

			if (!app->getStageMgr()->getVerbModal()) {
				app->getLayerMgr()->push(8, 1);
				return 1;
			}
		}

		return 0;
	case 3:
	case 4:
		if (g_engine->isChineseBuild()) {
			if (topLayerIndex == 12 || topLayerIndex == 15) {
				app->getLayerMgr()->push(13, 0);
				return 1;
			}

			if (topLayerIndex == 13) {
				app->getLayerMgr()->popIfTopMode1(13);
				return 1;
			}

			return 0;
		}

		if (topLayerIndex != 0&& (topLayerIndex != 4 || g_engine->isPortugueseBuild()) && topLayerIndex != 12) {
			if (topLayerIndex == 13) {
				app->getLayerMgr()->popIfTopMode1(13);
				return 1;
			}

			if (topLayerIndex != 15)
				return 0;
		}

		if (!g_engine->hasCurrentConversation() || !app->getStageMgr()->getStage()->getConversationMgr()->hasPendingNotifies()) {
			app->getLayerMgr()->push(13, 0);
			return 1;
		}

		return 0;
	case 5:
		if (!g_engine->isDemo() && canQuickSave(topLayerIndex))
			app->getGenerics()->saveGame("fastsave", Gk3Engine::getExeString(0x3F2).c_str());

		return 1;
	case 6:
		if (!g_engine->isDemo() && canQuickLoad(topLayerIndex)) {
			if (g_system->getSavefileManager()->exists(GameSaver::makeSaveFilePath("fastsave")))
				app->getGenerics()->loadGame("fastsave");
		}

		return 1;
	case 7:
	case 8: {
		if (topLayerIndex != 15)
			return 0;

		float gamma;
		double value;

		app->getGenerics()->getGamma(&gamma);

		if (index == 7) {
			value = gamma + 0.1;
			if (value > 4.0)
				value = 4.0;
		} else {
			value = gamma - 0.1;
			if (value < 0.5)
				value = 0.5;
		}

		app->getGenerics()->setGamma((float)value, 0.0f, true);
		return 0;
	}
	case 9:
	case 10:
		if (topLayerIndex != 15)
			return 0;

		if (app->getGameState()->isIdleState()) {
			if (g_engine->isChineseBuild()) {
				VerbChooser::closeCurrent();
				app->getLayerMgr()->push(6, 1);
			} else if (!app->getStageMgr()->getVerbModal()) {
				app->getLayerMgr()->push(6, 1);
			}
		}

		return 1;
	default:
		return 0;
	}
}

bool UITranslator::canQuickSave(int layerIndex) {
	if (g_engine->isChineseBuild())
		return !RCBar::isBusy() && layerIndex != 0 && (layerIndex <= 1 || (layerIndex > 3 && layerIndex != 9 && layerIndex != 11 && layerIndex != 14 && layerIndex != 20));

	if (RCBar::isBusy() || VerbChooser::isOpen() || g_engine->getApp()->getStageMgr()->getCurrentLocation() == 69)
		return false;

	if (layerIndex < 0)
		return true;

	return layerIndex > 4 && layerIndex != 6 && (layerIndex <= 7 || (layerIndex > 14 && layerIndex != 20));
}

bool UITranslator::canQuickLoad(int layerIndex) {
	if (g_engine->isChineseBuild())
		return layerIndex != 0 && layerIndex != 14 && layerIndex != 20;

	return g_engine->getApp()->getGameState()->isIdleState() && layerIndex && layerIndex != 12 && layerIndex != 14 && layerIndex != 20;
}

int UITranslator::virtualKeyToKeyCode(int virtualKey) {
	if (virtualKey >= 'A' && virtualKey <= 'Z')
		return Common::KEYCODE_a + (virtualKey - 'A');

	if (virtualKey >= '0' && virtualKey <= '9')
		return Common::KEYCODE_0 + (virtualKey - '0');

	if (virtualKey >= 0x70 && virtualKey <= 0x7B)
		return Common::KEYCODE_F1 + (virtualKey - 0x70);

	if (virtualKey >= 0x60 && virtualKey <= 0x69)
		return Common::KEYCODE_KP0 + (virtualKey - 0x60);

	switch (virtualKey) {
	case 0x01:
	case 0x02:
	case 0x04:
		return virtualKey;
	case 0x08:
		return Common::KEYCODE_BACKSPACE;
	case 0x09:
		return Common::KEYCODE_TAB;
	case 0x0D:
		return Common::KEYCODE_RETURN;
	case 0x10:
		return Common::KEYCODE_LSHIFT;
	case 0x11:
		return Common::KEYCODE_LCTRL;
	case 0x12:
		return Common::KEYCODE_LALT;
	case 0x13:
		return Common::KEYCODE_PAUSE;
	case 0x14:
		return Common::KEYCODE_CAPSLOCK;
	case 0x1B:
		return Common::KEYCODE_ESCAPE;
	case 0x20:
		return Common::KEYCODE_SPACE;
	case 0x21:
		return Common::KEYCODE_PAGEUP;
	case 0x22:
		return Common::KEYCODE_PAGEDOWN;
	case 0x23:
		return Common::KEYCODE_END;
	case 0x24:
		return Common::KEYCODE_HOME;
	case 0x25:
		return Common::KEYCODE_LEFT;
	case 0x26:
		return Common::KEYCODE_UP;
	case 0x27:
		return Common::KEYCODE_RIGHT;
	case 0x28:
		return Common::KEYCODE_DOWN;
	case 0x2D:
		return Common::KEYCODE_INSERT;
	case 0x2E:
		return Common::KEYCODE_DELETE;
	case 0x6A:
		return Common::KEYCODE_KP_MULTIPLY;
	case 0x6B:
		return Common::KEYCODE_KP_PLUS;
	case 0x6D:
		return Common::KEYCODE_KP_MINUS;
	case 0x6E:
		return Common::KEYCODE_KP_PERIOD;
	case 0x6F:
		return Common::KEYCODE_KP_DIVIDE;
	case 0x90:
		return Common::KEYCODE_NUMLOCK;
	case 0x91:
		return Common::KEYCODE_SCROLLOCK;
	case 0xBA:
		return Common::KEYCODE_SEMICOLON;
	case 0xBB:
		return Common::KEYCODE_EQUALS;
	case 0xBC:
		return Common::KEYCODE_COMMA;
	case 0xBD:
		return Common::KEYCODE_MINUS;
	case 0xBE:
		return Common::KEYCODE_PERIOD;
	case 0xBF:
		return Common::KEYCODE_SLASH;
	case 0xC0:
		return Common::KEYCODE_BACKQUOTE;
	case 0xDB:
		return Common::KEYCODE_LEFTBRACKET;
	case 0xDC:
		return Common::KEYCODE_BACKSLASH;
	case 0xDD:
		return Common::KEYCODE_RIGHTBRACKET;
	case 0xDE:
		return Common::KEYCODE_QUOTE;
	default:
		return Common::KEYCODE_INVALID;
	}
}

int UITranslator::keyCodeToVirtualKey(int keyCode) {
	if (keyCode == Common::KEYCODE_INVALID)
		return 0;

	for (int virtualKey = 1; virtualKey < 255; virtualKey++) {
		if (virtualKeyToKeyCode(virtualKey) == keyCode)
			return virtualKey;
	}

	return 0;
}

} // End of namespace Gk3
