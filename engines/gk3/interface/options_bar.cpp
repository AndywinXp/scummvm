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
#include "gk3/host/g_mouse.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/button.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/load_save_layer.h"
#include "gk3/interface/options_bar.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

OptionsBar::OptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _advanced(spec), _spec(spec), _restore(nullptr) {
	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->optBackSprite);
	_sparseRects = true;
	_buttons.setOwnsItems(true);

	Point position(_rect.left, _rect.top);

	addChildLast(&_volumeSlider, true);
	_volumeSlider.setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0));
	_volumeSlider.setSprite(&origin, _spec->optSliderSprite);

	Point sliderPosition(position.x + _spec->optSliderMin.x, position.y + _spec->optSliderMin.y);

	_volumeSlider.moveTo(&sliderPosition);
	_volumeSlider.setVisible(true);
	OptionsBar::moveTo(&position);
	addChildLast(&_advanced, true);
	_sliderDrag.setControl(this);
	_sliderDrag.setUseMouseSmoothing(false);

	for (int i = 0; i < 4; i++) {
		ButtonSpec buttonSpec = _spec->optionsButtons[i];
		Button *button = new Button();

		buttonSpec.position.x += position.x;
		buttonSpec.position.y += position.y;
		button->initFromSpecHandles(&buttonSpec, this);

		if (buttonSpec.notifyCode == 1)
			_restore = button;

		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::optionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::optionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}
}

OptionsBar::OptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _advanced(dynamicCtor), _spec(), _volumeSlider(dynamicCtor), _sliderDrag(dynamicCtor), _restore(nullptr) {
}

OptionsBar::~OptionsBar() {
}

OptionsBar *OptionsBar::createInstance() {
	return new OptionsBar(0);
}

void OptionsBar::serializeFieldsCallback(OptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void OptionsBar::serializeFields(Persist *persist, int version) {
	persist->persistPtrArray("mButtons", &_buttons, 0);
	persist->persistInstanceReference("mpRestore", (void **)&_restore, ClassInfo::findByName("Button"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "OptionsBar");
		persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "OptionsBar");
		persist->comment("member: type=%s, owner type=%s", "AdvancedOptionsBar", "OptionsBar");
	}
}

void OptionsBar::moveTo(const Point *position) {
	ParentControl::moveTo(position);

	Point advancedPosition(_rect.left, _rect.top + g_engine->getSpriteSize(getSpriteHandle())->y);

	_advanced.moveTo(&advancedPosition);
}

void OptionsBar::hide() {
	setVisible(false);

	if (_advanced.isVisible())
		_advanced.hide();
}

void OptionsBar::refreshState() {
	g_engine->getLoadGameLayer();
	_restore->setActive(LoadSaveLayer::anySaveGameExists());
	setSliderPercent(g_engine->getChannelVolume(16));
}

int OptionsBar::dragVolumeSlider(int deltaX) {
	int percent = setSliderPosition(deltaX + _volumeSlider.getRect().left);

	g_engine->setChannelVolume(0x10, percent);
	g_engine->getRegistry()->setVolume(percent);
	_advanced._sound.updateSliders();
	return percent;
}

int OptionsBar::setSliderPosition(int x) {
	int left = _rect.left + _spec->optSliderMin.x;
	int right = _rect.left + _spec->optSliderMax.x;
	Point position(x, _volumeSlider.getRect().top);

	if (x >= left) {
		if (x > right)
			position.x = right;
	} else {
		position.x = left;
	}

	_volumeSlider.moveTo(&position);

	if (right == left) {
		warning("OptionsBar::setSliderPosition(): the slider has no range");
		return 0;
	}

	return 100 * (position.x - left) / (right - left);
}

int OptionsBar::setSliderPercent(int percent) {
	return setSliderPosition(percent * (_spec->optSliderMax.x - _spec->optSliderMin.x) / 100 + _spec->optSliderMin.x + _rect.left);
}

int OptionsBar::onLeftClick(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (!result && _volumeSlider.containsPoint(point))
		return 1;

	return result;
}

void OptionsBar::onEvent(int id) {
	_sliderDrag.onCaptureLost(id);
}

int OptionsBar::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!result && _volumeSlider.containsPoint(delta)) {
		RCBarPopper::getInstance()->getRCBar()->hideMouseTrap();
		_sliderDrag.start();
		return 1;
	}

	return result;
}

int OptionsBar::onDrag(const Point *point, const Point *delta, int buttons) {
	if (!_sliderDrag.hasCapture())
		return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);

	dragVolumeSlider(delta->x);
	return 1;
}

int OptionsBar::onDragEnd(const Point *point, int buttons) {
	if (!_sliderDrag.hasCapture())
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);

	_sliderDrag.stop(false);
	RCBarPopper::getInstance()->getRCBar()->showMouseTrap();
	GMouse::instance();

	const Rect &sliderRect = _volumeSlider.getRect();
	Point mouse((sliderRect.left + sliderRect.right) / 2, (sliderRect.top + sliderRect.bottom) / 2);

	g_engine->setMousePosition(&mouse);
	return 1;
}

void OptionsBar::onDisable(int time) {
	_isActive = false;
	_sliderDrag.stop(false);
}

void OptionsBar::update(uint32 now) {
	_sliderDrag.recenterMouse(now);
}

void OptionsBar::onNotifyTarget(int code) {
	switch (code) {
	case 0:
		openSaveGameLayer();
		break;
	case 1:
		openLoadGameLayer();
		break;
	case 2:
		toggleAdvancedPanel();
		break;
	case 3:
		requestQuit();
		break;
	default:
		break;
	}
}

void OptionsBar::openSaveGameLayer() {
	g_engine->getApp()->getLayerMgr()->push(14, 1);

	Notify notify(static_cast<GNotifyTarget *>(RCBarPopper::getInstance()), -111);

	g_engine->postNotify(&notify);
}

void OptionsBar::openLoadGameLayer() {
	g_engine->getApp()->getLayerMgr()->push(9, 1);

	Notify notify(static_cast<GNotifyTarget *>(RCBarPopper::getInstance()), -111);

	g_engine->postNotify(&notify);
}

void OptionsBar::toggleAdvancedPanel() {
	if (!_advanced.isVisible()) {
		_advanced.show();
		GMouse::instance();

		Point mouse;

		g_engine->getMousePosition(&mouse);

		for (int32 i = 0; i < _buttons.getCount(); i++)
			static_cast<Button *>(*_buttons.elementAt(i))->onMouseMove(&mouse);
	} else {
		_advanced.hide();
	}
}

bool OptionsBar::requestQuit() {
	g_engine->getApp()->requestClose(false, false);
	return true;
}

} // End of namespace Gk3
