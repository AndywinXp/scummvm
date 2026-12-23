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
#include "gk3/base/notify.h"
#include "gk3/game/camera.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/game_options_bar.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/toggle_button.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GameOptionsBar::GameOptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _spec(spec), _glide(nullptr), _captions(nullptr) {
	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->gameOptBackSprite);
	_buttons.setOwnsItems(true);

	Point position(_rect.left, _rect.top);

	for (int i = 0; i < 3; i++) {
		ButtonSpec buttonSpec = _spec->gameOptButtons[i];
		Button *button;

		if (buttonSpec.notifyCode == 0) {
			_glide = new ToggleButton(false);
			button = _glide;
		} else if (buttonSpec.notifyCode == 1) {
			_captions = new ToggleButton(false);
			button = _captions;
		} else {
			button = new Button();
		}

		buttonSpec.position.x += position.x;
		buttonSpec.position.y += position.y;
		button->initFromSpecHandles(&buttonSpec, this);
		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::gameOptionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::gameOptionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}

	if (g_engine->getApp()->getCamera()->getSmoothMotion())
		_glide->toggle();

	if (g_engine->getApp()->getLayerMgr()->getCaptionMgr()->isCaptionsEnabled())
		_captions->toggle();
}

GameOptionsBar::GameOptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _spec(), _glide(nullptr), _captions(nullptr) {
}

GameOptionsBar::~GameOptionsBar() {
}

GameOptionsBar *GameOptionsBar::createInstance() {
	return new GameOptionsBar(0);
}

void GameOptionsBar::serializeFieldsCallback(GameOptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GameOptionsBar::serializeFields(Persist *persist, int version) {
	persist->persistPtrArray("mButtons", &_buttons, 0);
	persist->persistInstanceReference("mpGlide", (void **)&_glide, ClassInfo::findByName("ToggleButton"));
	persist->persistInstanceReference("mpCaptions", (void **)&_captions, ClassInfo::findByName("ToggleButton"));
}

void GameOptionsBar::show() {
	setVisible(true);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, _rect.bottom - _rect.top + (bar->getRect().bottom - bar->getRect().top));

	bar->setSize(&size);
}

void GameOptionsBar::hide() {
	setVisible(false);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, bar->getRect().bottom - bar->getRect().top - (_rect.bottom - _rect.top));

	bar->setSize(&size);
}

void GameOptionsBar::onNotifyTarget(int code) {
	if (code == 0)
		onGlideToggled();
	else if (code == 1)
		onCaptionsToggled();
	else if (code == 2)
		openControlsLayer();
}

void GameOptionsBar::onGlideToggled() {
	bool value = !_glide->isDown();

	g_engine->getApp()->getCamera()->setSmoothMotion(value);
	g_engine->getRegistry()->setCameraGlide(value);
}

void GameOptionsBar::onCaptionsToggled() {
	bool value = !_captions->isDown();

	g_engine->getApp()->getLayerMgr()->getCaptionMgr()->setCaptionsEnabled(value);
	g_engine->getRegistry()->setCaptions(value);
}

void GameOptionsBar::openControlsLayer() {
	Notify notify(static_cast<GNotifyTarget *>(RCBarPopper::getInstance()), -111);

	g_engine->postNotify(&notify);
	g_engine->getApp()->getLayerMgr()->push(2, 1);
}

} // End of namespace Gk3
