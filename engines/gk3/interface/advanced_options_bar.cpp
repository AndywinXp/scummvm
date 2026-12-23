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
#include "gk3/host/g_mouse.h"
#include "gk3/interface/advanced_options_bar.h"
#include "gk3/interface/button.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AdvancedOptionsBar::AdvancedOptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _sound(spec), _graphics(spec), _game(spec), _spec(spec) {
	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->advOptBackSprite);
	_sparseRects = true;
	_buttons.setOwnsItems(true);

	Point position(_rect.left, _rect.top);

	moveTo(&position);
	addChildLast(&_sound, true);
	addChildLast(&_graphics, true);
	addChildLast(&_game, true);

	for (int i = 0; i < 3; i++) {
		ButtonSpec buttonSpec = _spec->advancedOptButtons[i];
		Button *button = new Button();

		buttonSpec.position.x += position.x;
		buttonSpec.position.y += position.y;
		button->initFromSpecHandles(&buttonSpec, this);
		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::advancedOptionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::advancedOptionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}
}

AdvancedOptionsBar::AdvancedOptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _sound(dynamicCtor), _graphics(dynamicCtor), _game(dynamicCtor), _spec() {
}

AdvancedOptionsBar::~AdvancedOptionsBar() {
}

AdvancedOptionsBar *AdvancedOptionsBar::createInstance() {
	return new AdvancedOptionsBar(0);
}

void AdvancedOptionsBar::serializeFieldsCallback(AdvancedOptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AdvancedOptionsBar::serializeFields(Persist *persist, int version) {
	persist->persistPtrArray("mButtons", &_buttons, 0);

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "SoundOptionsBar", "AdvancedOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "GraphicsOptionsBar", "AdvancedOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "GameOptionsBar", "AdvancedOptionsBar");
	}
}

void AdvancedOptionsBar::moveTo(const Point *position) {
	ParentControl::moveTo(position);

	Point panelPosition(_rect.left, _rect.top + g_engine->getSpriteSize(getSpriteHandle())->y);

	_sound.moveTo(&panelPosition);
	_graphics.moveTo(&panelPosition);
	_game.moveTo(&panelPosition);
}

void AdvancedOptionsBar::show() {
	setVisible(true);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, _rect.bottom - _rect.top + (bar->getRect().bottom - bar->getRect().top));

	bar->setSize(&size);
}

void AdvancedOptionsBar::hide() {
	setVisible(false);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, bar->getRect().bottom - bar->getRect().top - (_rect.bottom - _rect.top));

	bar->setSize(&size);

	if (_sound.isVisible())
		_sound.hide();

	if (_graphics.isVisible())
		_graphics.hide();

	if (_game.isVisible())
		_game.hide();
}

void AdvancedOptionsBar::onNotifyTarget(int code) {
	if (code == 0)
		toggleSoundPanel();
	else if (code == 1)
		toggleGraphicsPanel();
	else if (code == 2)
		toggleGamePanel();
}

void AdvancedOptionsBar::moveButtonsToMouse() {
	Point mouse;

	GMouse::instance();
	g_engine->getMousePosition(&mouse);

	for (int32 i = 0; i < _buttons.getCount(); i++)
		static_cast<Button *>(*_buttons.elementAt(i))->onMouseMove(&mouse);
}

void AdvancedOptionsBar::toggleSoundPanel() {
	if (_graphics.isVisible())
		_graphics.hide();

	if (_game.isVisible())
		_game.hide();

	if (_sound.isVisible()) {
		_sound.hide();
	} else {
		_sound.updateSliders();
		_sound.show();
		moveButtonsToMouse();
	}
}

void AdvancedOptionsBar::toggleGraphicsPanel() {
	if (_sound.isVisible())
		_sound.hide();

	if (_game.isVisible())
		_game.hide();

	if (_graphics.isVisible()) {
		_graphics.hide();
	} else {
		_graphics.show();
		moveButtonsToMouse();
	}
}

void AdvancedOptionsBar::toggleGamePanel() {
	if (_sound.isVisible())
		_sound.hide();

	if (_graphics.isVisible())
		_graphics.hide();

	if (_game.isVisible()) {
		_game.hide();
	} else {
		_game.show();
		moveButtonsToMouse();
	}
}

} // End of namespace Gk3
