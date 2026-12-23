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
#include "gk3/config/config_file.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/appearance_util.h"
#include "gk3/interface/button.h"
#include "gk3/interface/config_controls_layer.h"
#include "gk3/interface/force_show_cursor.h"
#include "gk3/interface/game_help_text.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const Point kConfigControlsDefaultSize(320, 240);
static const Point kZeroPoint(0, 0);

ConfigControlsLayer::ConfigControlsLayer() : Layer(), _appearance(nullptr), _keyFont(nullptr), _descFont(nullptr), _selected(0), _keyTextConfig(nullptr), _hideCursor(nullptr), _controlsConfig(nullptr), _showCursor(nullptr) {
	_controlsConfig = new ConfigFile("ConfigScreen.txt", "ConfigScreen");
	if (!_controlsConfig->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Keyboard Configuration layout file '%s'.", "ConfigScreen");

		return;
	}

	_keyTextConfig = new ConfigFile("Keyboard.txt", "Keyboard");
	if (!_keyTextConfig->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Keyboard Text layout file '%s'.", "Keyboard");

		return;
	}

	_appearance = new AppearanceUtil();
	_appearance->setControl(this);

	Common::String top = _controlsConfig->getString("TopSprite", "help_box_top");
	Common::String side = _controlsConfig->getString("SideSprite", "help_box_side");
	Common::String topRight = _controlsConfig->getString("TRCornerSprite", "help_box_corner_tr");
	Common::String bottomLeft = _controlsConfig->getString("BLCornerSprite", "help_box_corner_bl");
	Common::String bottomRight = _controlsConfig->getString("BRCornerSprite", "help_box_corner_br");
	Common::String topLeft = _controlsConfig->getString("TLCornerSprite", "help_box_corner_tl");

	_appearance->setBorderSprites(topLeft.c_str(), bottomRight.c_str(), bottomLeft.c_str(), topRight.c_str(), side.c_str(), top.c_str());

	float alpha = _controlsConfig->getFloat("Alpha", 0.5f);
	uint32 color = _controlsConfig->getColor("BackColor", (uint32)0);

	_appearance->setBackground(color, alpha);

	Point size;

	_controlsConfig->getSize(&size.x, "Size", &kConfigControlsDefaultSize.x);
	setSize(&size);

	Point position((g_engine->getScreenWidth() - size.x) / 2, (g_engine->getScreenHeight() - size.y) / 2);

	setPosition(&position);
	_keyFont = g_engine->getFontMgr()->getFont(_controlsConfig->getString("KeyFont", "f_arial_t12").c_str());
	_descFont = g_engine->getFontMgr()->getFont(_controlsConfig->getString("DescFont", "f_arial_t12").c_str());
	addChildLast(&_title, true);
	_title.setFont(_descFont);
	_title.setText(_controlsConfig->getString("Title", "ConfigScreen").c_str());

	int32 titleTop = _rect.top + 5;
	Rect titleRect(_rect.left + 5, titleTop, _rect.right - 5, titleTop + _descFont->getLineHeight() + _descFont->getLineExtra());

	_title.setRect(&titleRect);
	_title.setCentered(true, 1);
	_title.setVisible(true);
	_selected = -1;
	_hideCursor = nullptr;
	setVisible(true);
}

ConfigControlsLayer::ConfigControlsLayer(int dynamicCtor) : Layer(dynamicCtor), _appearance(nullptr), _title(dynamicCtor), _keyFont(nullptr), _descFont(nullptr), _selected(0), _keyTextConfig(nullptr), _hideCursor(nullptr), _controlsConfig(nullptr), _showCursor(nullptr) {
}

ConfigControlsLayer::~ConfigControlsLayer() {
	delete _appearance;

	for (uint32 i = 0; i < _textControls.size(); i++) {
		removeChild(_textControls[i]);
		delete _textControls[i];
	}

	_textControls.clear();

	for (uint32 i = 0; i < _buttonText.size(); i++) {
		removeChild(_buttonText[i]);
		delete _buttonText[i];
	}

	_buttonText.clear();

	for (uint32 i = 0; i < _buttons.size(); i++) {
		removeChild(_buttons[i]);
		delete _buttons[i];
	}

	_buttons.clear();
	delete _keyTextConfig;
	delete _showCursor;
	delete _controlsConfig;
}

ConfigControlsLayer *ConfigControlsLayer::createInstance() {
	return new ConfigControlsLayer(0);
}

void ConfigControlsLayer::serializeFieldsCallback(ConfigControlsLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConfigControlsLayer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mpAppearance", (void **)&_appearance, ClassInfo::findByName("AppearanceUtil"));
	persist->persistPointerDeque("mTextControls", &_textControls, false, "GameHelpText");
	persist->persistPointerDeque("mButtons", &_buttons, false, "Button");
	persist->persistPointerDeque("mButtonText", &_buttonText, false, "TextControl");
	Gk3Engine::persistFont(persist, "mpKeyFont", &_keyFont);
	Gk3Engine::persistFont(persist, "mpDescFont", &_descFont);

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "TextControl", "ConfigControlsLayer");

	Persist::persistValue(persist, "mSelected", &_selected, &defaultZero);
	persist->persistIntVector("mUIKeyMap", &_uiKeyMap, 1);
	persist->persistInstanceReference("mKeyTextConfig", (void **)&_keyTextConfig, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mHideCursor", (void **)&_hideCursor, ClassInfo::findByName("HideCursor"));
	persist->persistInstanceReference("mControlsConfig", (void **)&_controlsConfig, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mShowCursor", (void **)&_showCursor, ClassInfo::findByName("ForceShowCursor"));
}

void ConfigControlsLayer::onNotifyTarget(int code) {
}

void ConfigControlsLayer::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance->renderBox();
}

void ConfigControlsLayer::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance->draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

int ConfigControlsLayer::onLeftDown(const Point *point) {
	if (_selected == -1)
		return forwardPointEvent(point, &EventHandler::onLeftDown);

	return 1;
}

int ConfigControlsLayer::onLeftClick(const Point *point, int buttons) {
	if (_selected == -1 && _buttons.size() > 0) {
		for (uint32 row = 0; row < _buttons.size(); row++) {
			if (_buttons[row]->containsPoint(point)) {
				beginRebind(row);
				return 1;
			}
		}
	}

	if (!_hideCursor && !containsPoint(point))
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(2);

	return 1;
}

int ConfigControlsLayer::onKeyDown(int key, int modifiers) {
	if (_selected == -1) {
		if (key == 27) {
			g_engine->getApp()->getLayerMgr()->popIfTopMode1(2);
			return 1;
		}

		return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
	}

	if (isKeyBindable(key)) {
		int virtualKey = UITranslator::keyCodeToVirtualKey(key);
		Common::String label;
		Common::String keyName;
		ButtonSpec spec;

		if ((virtualKey >= 'A' && virtualKey <= 'Z') || (virtualKey >= '0' && virtualKey <= '9')) {
			label = Common::String::format("%c", virtualKey);
			spec = ButtonSpec(0, 0, "smbuttonup", "smbuttondwn", "smbuttonup", nullptr, nullptr, nullptr, 0, true, true, 0);
		} else {
			keyName = Gk3Engine::keyCodeToName(virtualKey);
			label = _keyTextConfig->getString(keyName.c_str(), "");
			spec = ButtonSpec(0, 0, "lgbuttonup", "lgbuttondwn", "lgbuttonup", nullptr, nullptr, nullptr, 0, true, true, 0);
		}

		Button *button = _buttons[_selected];

		spec.position.x = button->getRect().left;
		spec.position.y = button->getRect().top;
		button->initFromSpecNames(&spec, this);

		TextControl *text = _buttonText[_selected];

		text->setText(label.c_str());
		text->setRect(&button->getRect());
		text->setCentered(true, 2);
		text->setBlink(false, 500);

		if (!text->isVisible())
			text->setVisible(true);

		g_engine->getInterfaceMgr()->getUITranslator()->setKeyBinding(_uiKeyMap[_selected], key);
		delete _hideCursor;
		_hideCursor = nullptr;
		g_engine->getInterfaceMgr()->releaseMouseCaptureIf(this);

		ForceShowCursor *showCursor = new ForceShowCursor();
		if (_showCursor != showCursor) {
			delete _showCursor;
			_showCursor = showCursor;
		}

		_selected = -1;
	}

	return 1;
}

void ConfigControlsLayer::beginRebind(int row) {
	_selected = row;
	_buttonText[row]->setBlink(true, 500);
	delete _showCursor;
	_showCursor = nullptr;
	_hideCursor = new HideCursor(true);
	g_engine->getInterfaceMgr()->setMouseCapture(this);
}

bool ConfigControlsLayer::isKeyBindable(int keyCode) {
	UITranslator *translator = g_engine->getInterfaceMgr()->getUITranslator();
	int action = _uiKeyMap[_selected];

	for (int i = 0; i < 32; i++) {
		if (action != i && translator->getKeyBinding(i) == keyCode)
			return false;
	}

	int key = UITranslator::keyCodeToVirtualKey(keyCode);
	if (!((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))) {
		if (key > 0x1B) {
			if (key != 32 && (key <= 0x6F || (key > 0x79 && key != 123)))
				return false;
		} else if (key != 27 && (key < 8 || (key > 9 && key != 13 && (key <= 0xF || key > 0x12)))) {
			return false;
		}
	}

	return true;
}

void ConfigControlsLayer::onEnable(int time) {
	if (!_hideCursor) {
		delete _showCursor;
		_showCursor = new ForceShowCursor();
	}

	createKeyRows();

	if (_selected != -1)
		_buttonText[_selected]->setBlink(true, 500);

	_isActive = true;
}

void ConfigControlsLayer::onDisable(int time) {
	delete _showCursor;
	_showCursor = nullptr;

	for (uint32 i = 0; i < _textControls.size(); i++) {
		removeChild(_textControls[i]);
		delete _textControls[i];
	}

	_textControls.clear();

	for (uint32 i = 0; i < _buttonText.size(); i++) {
		removeChild(_buttonText[i]);
		delete _buttonText[i];
	}

	_buttonText.clear();

	for (uint32 i = 0; i < _buttons.size(); i++) {
		removeChild(_buttons[i]);
		delete _buttons[i];
	}

	_buttons.clear();
	_isActive = false;
}

void ConfigControlsLayer::createKeyRows() {
	_controlsConfig->setSection("");

	Point origin(_rect.left + 5, _rect.top);
	int32 right = _rect.right - 5;
	GameHelpText *instructions = new GameHelpText();
	Point instructionsPosition(origin.x, _rect.top + 5 + 2 * (_descFont->getLineExtra() + _descFont->getLineHeight()));

	instructions->init(_controlsConfig->getString("Instructions", "").c_str(), &instructionsPosition, right - origin.x, _descFont);
	_textControls.push_back(instructions);
	instructions->setVisible(true);
	addChildLast(instructions, true);

	Common::Array<Common::String> sections;

	_controlsConfig->getSectionNames(&sections);

	for (uint32 i = 0; i < sections.size(); i++) {
		if (sections[i].empty())
			continue;

		_controlsConfig->setSection(sections[i].c_str());

		GameHelpText *description = new GameHelpText();
		Point descriptionOffset;

		_controlsConfig->getPoint(&descriptionOffset.x, "DescPos", &kZeroPoint.x);

		Point descriptionPosition(descriptionOffset.x + _rect.left, _rect.top + descriptionOffset.y);

		description->init(_controlsConfig->getString("DescText", "").c_str(), &descriptionPosition, _controlsConfig->getInt("DescWidth", 0), _descFont);
		_textControls.push_back(description);
		description->setVisible(true);
		addChildLast(description, true);

		Common::String keyCodeName = _controlsConfig->getString("KeyCode", "");
		int action = 0;

		Gk3Engine::stringToUIKeyType(keyCodeName.c_str(), &action);

		int keyCode = g_engine->getInterfaceMgr()->getUITranslator()->getKeyBinding(action);
		int virtualKey = UITranslator::keyCodeToVirtualKey(keyCode);

		_uiKeyMap.push_back(action);

		Common::String label;
		ButtonSpec spec;

		if ((virtualKey >= 'A' && virtualKey <= 'Z') || (virtualKey >= '0' && virtualKey <= '9')) {
			label = Common::String::format("%c", virtualKey);
			spec = ButtonSpec(0, 0, "smbuttonup", "smbuttondwn", "smbuttonup", nullptr, nullptr, nullptr, 0, true, true, 0);
		} else {
			keyCodeName = Gk3Engine::keyCodeToName(virtualKey);
			label = _keyTextConfig->getString(keyCodeName.c_str(), "");
			spec = ButtonSpec(0, 0, "lgbuttonup", "lgbuttondwn", "lgbuttonup", nullptr, nullptr, nullptr, 0, true, true, 0);
		}

		Point keyOffset;

		_controlsConfig->getPoint(&keyOffset.x, "KeyPos", &kZeroPoint.x);
		spec.position.x = _rect.left + keyOffset.x;
		spec.position.y = _rect.top + keyOffset.y;

		Button *button = new Button();

		button->initFromSpecNames(&spec, this);
		_buttons.push_back(button);

		TextControl *text = new TextControl();

		text->setFont(_keyFont);
		text->setText(label.c_str());
		text->setRect(&button->getRect());
		text->setCentered(true, 2);
		text->setVisible(true);
		_buttonText.push_back(text);
		addChildLast(text, true);
		addChildLast(button, true);
	}
}

} // End of namespace Gk3
