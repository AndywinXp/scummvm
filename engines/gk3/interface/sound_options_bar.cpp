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
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/options_bar.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/sound_options_bar.h"
#include "gk3/interface/toggle_button.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

SoundOptionsBar::SoundOptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _spec(spec), _lockedDragUtil(), _selected(5) {
	ClassInfo::registerObject("SoundOptionsBar", this);

	Point origin(0, g_engine->getScreenHeight());

	for (int i = 0; i < 4; i++)
		_soundButtons[i] = nullptr;

	setSprite(&origin, _spec->soundOptBackSprite);
	_buttons.setOwnsItems(true);

	const Point *minimums[5] = { &_spec->soundGlobalSliderMin, &_spec->soundSfxSliderMin, &_spec->soundDialogueSliderMin, &_spec->soundMusicSliderMin, &_spec->soundNumSliderMin };

	for (int i = 0; i < 5; i++) {
		Point position(_rect.left + minimums[i]->x, _rect.top + minimums[i]->y);
		SpriteControl *slider = new SpriteControl(&position, _spec->optSliderSprite);

		slider->setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0));
		_sliders.push_back(slider);
		slider->setVisible(true);
		addChildLast(slider, true);
	}

	_lockedDragUtil.setControl(this);
	_lockedDragUtil.setUseMouseSmoothing(false);

	Point barPosition(_rect.left, _rect.top);

	for (int i = 0; i < 4; i++) {
		ToggleButton *button = new ToggleButton(false);
		ButtonSpec buttonSpec = _spec->soundOptButtons[i];

		buttonSpec.position.x += barPosition.x;
		buttonSpec.position.y += barPosition.y;
		button->initFromSpecHandles(&buttonSpec, this);

		if (buttonSpec.notifyCode >= 0 && buttonSpec.notifyCode < 4)
			_soundButtons[buttonSpec.notifyCode] = button;

		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::soundOptionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::soundOptionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}

	Registry *registry = g_engine->getRegistry();
	if (!registry->getSoundEnabled())
		_soundButtons[0]->toggle();

	if (!registry->getSfxSoundEnabled())
		_soundButtons[1]->toggle();

	if (!registry->getDialogueSoundEnabled())
		_soundButtons[2]->toggle();

	if (!registry->getMusicSoundEnabled())
		_soundButtons[3]->toggle();
}

SoundOptionsBar::SoundOptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _spec(), _lockedDragUtil(dynamicCtor), _selected(0) {
	ClassInfo::registerObject("SoundOptionsBar", this);

	for (int i = 0; i < 4; i++)
		_soundButtons[i] = nullptr;
}

SoundOptionsBar::~SoundOptionsBar() {
	ClassInfo::unregisterObject("SoundOptionsBar", this);

	for (uint32 i = 0; i < _sliders.size(); i++) {
		removeChild(_sliders[i]);
		delete _sliders[i];
	}

	_sliders.clear();
}

ClassInfo *SoundOptionsBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SoundOptionsBar", 2, 324, 500, reinterpret_cast<CreateInstanceFunction>(&SoundOptionsBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&SoundOptionsBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *SoundOptionsBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SoundOptionsBar", kInstanceKindHeap);
}

SoundOptionsBar *SoundOptionsBar::createInstance() {
	return new SoundOptionsBar(0);
}

void SoundOptionsBar::serializeFieldsCallback(SoundOptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SoundOptionsBar::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	Persist::persistValue(persist, "mSelected", &_selected, &defaultZero);
	persist->persistPointerDeque("mSliders", &_sliders, false, "SpriteControl");

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "SoundOptionsBar");

	persist->persistButtonPtrArray("mButtons", &_buttons, false);
}

void SoundOptionsBar::show() {
	setVisible(true);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, _rect.bottom - _rect.top + (bar->getRect().bottom - bar->getRect().top));

	bar->setSize(&size);
}

void SoundOptionsBar::hide() {
	setVisible(false);
	g_engine->flushSoundConfig();

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, bar->getRect().bottom - bar->getRect().top - (_rect.bottom - _rect.top));

	bar->setSize(&size);
}

void SoundOptionsBar::updateSliders() {
	setSliderPercent(4, 100 * (g_engine->getRegistry()->getSoundMax() - 2) / 14);
	setSliderPercent(0, g_engine->getChannelVolume(16));
	setSliderPercent(1, g_engine->getChannelVolume(1));
	setSliderPercent(2, g_engine->getChannelVolume(8));
	setSliderPercent(3, g_engine->getChannelVolume(4));
}

void SoundOptionsBar::refreshControls() {
	updateSliders();

	bool enabled[4] = { true, g_engine->isChannelEnabled(1), g_engine->isChannelEnabled(8), g_engine->isChannelEnabled(4) };

	for (int i = 1; i < 4; i++) {
		if (_soundButtons[i] && _soundButtons[i]->isDown() != enabled[i]) {
			_soundButtons[i]->toggle();
			_soundButtons[i]->invalidate();
		}
	}
}

int SoundOptionsBar::dragSelectedSlider(int deltaX) {
	int percent = setSliderPosition(_selected, deltaX + _sliders[_selected]->getRect().left);
	Registry *registry = g_engine->getRegistry();

	switch (_selected) {
	case 0:
		g_engine->setChannelVolume(0x10, percent);
		registry->setVolume(percent);
		RCBarPopper::getInstance()->getRCBar()->getOptionsBar()->setSliderPercent(percent);
		break;
	case 1:
		g_engine->setChannelVolume(1, percent);
		registry->setSfxVolume(percent);
		g_engine->setChannelVolume(2, percent);
		registry->setAmbientVolume(percent);
		g_engine->mirrorChannelVolume(3, percent);
		break;
	case 2:
		g_engine->setChannelVolume(8, percent);
		registry->setDialogueVolume(percent);
		g_engine->mirrorChannelVolume(8, percent);
		break;
	case 3:
		g_engine->setChannelVolume(4, percent);
		registry->setMusicVolume(percent);
		g_engine->mirrorChannelVolume(4, percent);
		break;
	case 4: {
		int soundMax = 14 * percent / 100 + 2;

		g_engine->getSoundMgr()->setMaxVoices(soundMax);
		registry->setSoundMax(soundMax);
		break;
	}
	default:
		break;
	}

	return percent;
}

int SoundOptionsBar::setSliderPosition(int index, int x) {
	const Point *minimums[5] = { &_spec->soundGlobalSliderMin, &_spec->soundSfxSliderMin, &_spec->soundDialogueSliderMin, &_spec->soundMusicSliderMin, &_spec->soundNumSliderMin };
	const Point *maximums[5] = { &_spec->soundGlobalSliderMax, &_spec->soundSfxSliderMax, &_spec->soundDialogueSliderMax, &_spec->soundMusicSliderMax, &_spec->soundNumSliderMax };
	SpriteControl *slider = _sliders[index];
	int left = _rect.left + minimums[index]->x;
	int right = _rect.left + maximums[index]->x;
	Point position(x, slider->getRect().top);

	if (x >= left) {
		if (x > right)
			position.x = right;
	} else {
		position.x = left;
	}

	slider->moveTo(&position);

	if (right == left) {
		warning("SoundOptionsBar::setSliderPosition(): the slider has no range");
		return 0;
	}

	return 100 * (position.x - left) / (right - left);
}

int SoundOptionsBar::setSliderPercent(int index, int percent) {
	const Point *minimums[5] = { &_spec->soundGlobalSliderMin, &_spec->soundSfxSliderMin, &_spec->soundDialogueSliderMin, &_spec->soundMusicSliderMin, &_spec->soundNumSliderMin };
	const Point *maximums[5] = { &_spec->soundGlobalSliderMax, &_spec->soundSfxSliderMax, &_spec->soundDialogueSliderMax, &_spec->soundMusicSliderMax, &_spec->soundNumSliderMax };
	return setSliderPosition(index, percent * (maximums[index]->x - minimums[index]->x) / 100 + minimums[index]->x + _rect.left);
}

int SoundOptionsBar::onLeftClick(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (!result) {
		for (int i = 0; i < 5; i++) {
			if (_sliders[i]->containsPoint(point))
				return 1;
		}
	}

	return result;
}

void SoundOptionsBar::onEvent(int id) {
	_lockedDragUtil.onCaptureLost(id);
}

int SoundOptionsBar::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!result) {
		for (int i = 0; i < 5; i++) {
			if (_sliders[i]->containsPoint(delta)) {
				RCBarPopper::getInstance()->getRCBar()->hideMouseTrap();
				_lockedDragUtil.start();
				_selected = i;
				return 1;
			}
		}
	}

	return result;
}

int SoundOptionsBar::onDrag(const Point *point, const Point *delta, int buttons) {
	if (!_lockedDragUtil.hasCapture())
		return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);

	dragSelectedSlider(delta->x);
	return 1;
}

int SoundOptionsBar::onDragEnd(const Point *point, int buttons) {
	if (!_lockedDragUtil.hasCapture())
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);

	_lockedDragUtil.stop(false);
	g_engine->flushSoundConfig();
	RCBarPopper::getInstance()->getRCBar()->showMouseTrap();

	const Rect &sliderRect = _sliders[_selected]->getRect();
	Point mouse((sliderRect.left + sliderRect.right) >> 1, (sliderRect.top + sliderRect.bottom) / 2);

	g_engine->setMousePosition(&mouse);
	_selected = 5;
	return 1;
}

void SoundOptionsBar::onDisable(int time) {
	_isActive = false;
	_lockedDragUtil.stop(false);
	g_engine->flushSoundConfig();
}

void SoundOptionsBar::update(uint32 now) {
	_lockedDragUtil.recenterMouse(now);
}

void SoundOptionsBar::onNotifyTarget(int code) {
	Registry *registry = g_engine->getRegistry();

	if (code >= 0 && code < 4 && !_soundButtons[code]) {
		warning("SoundOptionsBar::onNotifyTarget(): the sound buttons are not bound");
		return;
	}

	switch (code) {
	case 0: {
		bool enabled = _soundButtons[0]->isDown();

		registry->setSoundEnabled(enabled);
		g_engine->setChannelEnabled(0x10, enabled);
		break;
	}
	case 1: {
		bool enabled = _soundButtons[1]->isDown();

		registry->setSfxSoundEnabled(enabled);
		registry->setAmbientSoundEnabled(enabled);
		g_engine->setChannelEnabled(1, enabled);
		g_engine->setChannelEnabled(2, enabled);
		g_engine->mirrorChannelEnabled(3, enabled);
		break;
	}
	case 2: {
		bool enabled = _soundButtons[2]->isDown();

		registry->setDialogueSoundEnabled(enabled);
		g_engine->setChannelEnabled(8, enabled);
		g_engine->mirrorChannelEnabled(8, enabled);
		break;
	}
	case 3: {
		bool enabled = _soundButtons[3]->isDown();

		registry->setMusicSoundEnabled(enabled);
		g_engine->setChannelEnabled(4, enabled);
		g_engine->mirrorChannelEnabled(4, enabled);
		break;
	}
	default:
		break;
	}

	updateSliders();
}

} // End of namespace Gk3
