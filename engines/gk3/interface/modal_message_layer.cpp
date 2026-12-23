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
#include "gk3/config/config_file.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/button.h"
#include "gk3/interface/force_show_cursor.h"
#include "gk3/interface/game_help_text.h"
#include "gk3/interface/modal_message_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ModalMessageLayer::ModalMessageLayer() : Layer(g_engine->getScreenRect()), _showCursor(nullptr), _text(nullptr), _target(nullptr), _type(0) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("ModalMessageLayer");

	_appearance.setControl(this);
	setVisible(true);
}

ModalMessageLayer::ModalMessageLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _showCursor(nullptr), _appearance(dynamicCtor), _text(nullptr), _target(nullptr), _type(0) {
}

ModalMessageLayer::~ModalMessageLayer() {
	for (uint32 i = 0; i < _buttons.size(); i++) {
		removeChild(_buttons[i]);
		delete _buttons[i];
	}

	_buttons.clear();

	if (_text) {
		removeChild(_text);
		delete _text;
		_text = nullptr;
	}

	delete _showCursor;
	_showCursor = nullptr;
}

ModalMessageLayer *ModalMessageLayer::createInstance() {
	return new ModalMessageLayer(0);
}

void ModalMessageLayer::serializeFieldsCallback(ModalMessageLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ModalMessageLayer::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mShowCursor", (void **)&_showCursor, ClassInfo::findByName("ForceShowCursor"));
	persist->persistInstanceReference("mpText", (void **)&_text, ClassInfo::findByName("Control"));
	persist->persistButtonVector("mpButtons", &_buttons, false);
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "ModalMessageLayer");
	persist->persistInstanceReference("mpTarget", (void **)&_target, ClassInfo::findByName("GNotifyTarget"));
	Persist::persistCurrentIndex(persist, "mType", &_type);
	Persist::persistString(persist, "mTextString", &_textString);
}

void ModalMessageLayer::setMessage(const Common::String &text) {
	_textString = text;
}

void ModalMessageLayer::onNotifyTarget(int message) {
	if (message == (int)MKTAG('M', 'S', 'N', 'O') || message == (int)MKTAG('M', 'S', 'O', 'K') || message == (int)MKTAG('M', 'S', 'Y', 'S')) {
		if (_target) {
			Notify notify(_target->getHandle(), message);

			g_engine->postNotify(&notify);
		}

		for (uint32 i = 0; i < _buttons.size(); i++) {
			removeChild(_buttons[i]);
			delete _buttons[i];
		}

		_buttons.clear();
		removeChild(_text);
		delete _text;
		_text = nullptr;
		_target = nullptr;
		popIfTopMode1();
	}
}

void ModalMessageLayer::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void ModalMessageLayer::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance.draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

void ModalMessageLayer::onEnable(int time) {
	ForceShowCursor *created = new ForceShowCursor();

	_isActive = true;
	delete _showCursor;
	_showCursor = created;
}

void ModalMessageLayer::onDisable(int time) {
	_isActive = false;
	delete _showCursor;
	_showCursor = nullptr;
}

void ModalMessageLayer::buildLayout() {
	ConfigFile config("msgbox.txt", "msgbox");
	if (!config.load(true) && Gk3Engine::isDeveloperMode())
		warning("Unable to find/load/read modal message box layout file '%s'.", "msgbox");

	Common::String horizSprite = config.getString("horizSprite", "");
	Common::String vertSprite = config.getString("vertSprite", "");
	Common::String urCornerSprite = config.getString("urCornerSprite", "");
	Common::String llCornerSprite = config.getString("llCornerSprite", "");
	Common::String lrCornerSprite = config.getString("lrCornerSprite", "");
	Common::String ulCornerSprite = config.getString("ulCornerSprite", "");

	_appearance.setBorderSprites(ulCornerSprite.c_str(), lrCornerSprite.c_str(), llCornerSprite.c_str(), urCornerSprite.c_str(), vertSprite.c_str(), horizSprite.c_str());
	_appearance.setBackground(config.getColor("backgroundColor", (uint32)0), 1.0f);

	if (_type != 0 && _type != 4) {
		warning("ModalMessageLayer::buildLayout(): unsupported message type %d", _type);
		return;
	}

	Button *button = new Button();
	Common::String upSprite;
	Common::String downSprite;
	Common::String hoverSprite;

	if (_type == 4) {
		upSprite = config.getString("yesSpriteUp", "");
		downSprite = config.getString("yesSpriteDown", "");
		hoverSprite = config.getString("yesSpriteHov", "");

		ButtonSpec spec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, MKTAG('M', 'S', 'Y', 'S'));

		button->initFromSpecNames(&spec, this);
	} else {
		upSprite = config.getString("okSpriteUp", "");
		downSprite = config.getString("okSpriteDown", "");
		hoverSprite = config.getString("okSpriteHov", "");

		ButtonSpec spec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, MKTAG('M', 'S', 'O', 'K'));

		button->initFromSpecNames(&spec, this);
	}

	addChildLast(button, true);
	_buttons.push_back(button);

	Point zero(0, 0);
	Point minSize;
	Point textOffset;

	config.getSize(&minSize.x, "minSize", &zero.x);
	config.getSize(&textOffset.x, "textOffset", &zero.x);

	Common::String fontName = config.getString("Font", "");
	Font *font = g_engine->getFontMgr()->getFont(fontName.c_str());
	int32 textWidth = minSize.x - 2 * textOffset.x;

	_text = new GameHelpText();

	Point textPosition(0, 0);

	_text->init(_textString.c_str(), &textPosition, textWidth, font);

	int32 width = _text->getRect().right - _text->getRect().left;
	int32 height = _text->getRect().bottom - _text->getRect().top;
	if (2 * height > width) {
		do {
			if (width == 0) {
				warning("ModalMessageLayer::buildLayout(): the message text has no width");
				break;
			}

			int32 growth = (int32)(((double)(2 * height) / (double)width - 1.0) * (double)width);
			if (growth < 5)
				growth = 5;

			int32 grownWidth = textWidth + growth;
			if (grownWidth > 640)
				break;

			textPosition = Point(0, 0);
			textWidth = grownWidth;
			_text->init(_textString.c_str(), &textPosition, textWidth, font);
			width = _text->getRect().right - _text->getRect().left;
			height = _text->getRect().bottom - _text->getRect().top;
		} while (2 * height > width);
	}

	_text->setVisible(true);
	addChildBefore(button, _text, true);

	int32 buttonHeight = button->getRect().bottom - button->getRect().top;
	Point size(textWidth + 2 * textOffset.x, height + buttonHeight + 2 * textOffset.y + textOffset.y);

	setSize(&size);

	Point position((g_engine->getScreenWidth() - size.x) / 2, (g_engine->getScreenHeight() - size.y) / 2);

	setPosition(&position);

	Point textTarget(textOffset.x + position.x, textOffset.y + position.y);

	_text->setPosition(&textTarget);

	Rect layerRect = _rect;

	if (_type != 0) {
		int32 buttonWidth = button->getRect().right - button->getRect().left;
		int32 third = (layerRect.right - layerRect.left) / 3;

		position.x += third - buttonWidth / 2;
		position.y = layerRect.bottom - (button->getRect().bottom - button->getRect().top) - textOffset.y;
		button->setPosition(&position);
		button->setVisible(true);

		Button *noButton = new Button();

		upSprite = config.getString("noSpriteUp", "");
		downSprite = config.getString("noSpriteDown", "");
		hoverSprite = config.getString("noSpriteHov", "");

		ButtonSpec noSpec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, MKTAG('M', 'S', 'N', 'O'));

		noButton->initFromSpecNames(&noSpec, this);
		position.x += third;
		position.y = layerRect.bottom - (noButton->getRect().bottom - noButton->getRect().top) - textOffset.y;
		noButton->setPosition(&position);
		noButton->setVisible(true);
		addChildLast(noButton, true);
		_buttons.push_back(noButton);
	} else {
		position.x = (g_engine->getScreenWidth() - (button->getRect().right - button->getRect().left)) / 2;
		position.y = layerRect.bottom - (button->getRect().bottom - button->getRect().top) - textOffset.y;
		button->setPosition(&position);
		button->setVisible(true);
	}
}

} // End of namespace Gk3
