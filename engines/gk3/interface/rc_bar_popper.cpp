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
#include "gk3/base/timer.h"
#include "gk3/game/camera.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/fading_text_control.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/modal_message_layer.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

RCBarPopper::RCBarPopper() : _statusState(0), _rcBar(nullptr), _status(nullptr), _timer(nullptr), _statusLayer(nullptr) {
	g_engine->setRCBarPopper(this);
	_timer = new Timer();
	_timer->getNotify()->setTarget(getHandle());
	_timer->getNotify()->setCode(-113);
	_timer->setPeriod(3500);
}

RCBarPopper::RCBarPopper(int dynamicCtor) : EventHandler(dynamicCtor), GNotifyTarget(dynamicCtor), _statusState(0), _rcBar(nullptr), _status(nullptr), _timer(nullptr), _statusLayer(nullptr) {
}

RCBarPopper::~RCBarPopper() {
	g_engine->setRCBarPopper(nullptr);

	Timer *timer = _timer;

	_timer = nullptr;

	if (timer)
		timer->destroy();

	delete _status;
	delete _rcBar;
}

RCBarPopper *RCBarPopper::createInstance() {
	return new RCBarPopper(0);
}

void RCBarPopper::serializeFieldsCallback(RCBarPopper *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void RCBarPopper::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;

	Persist::persistValue(persist, "mStatusState", &_statusState, &defaultZero);
	persist->persistInstanceReference("mpRCBar", (void **)&_rcBar, ClassInfo::findByName("RCBar"));
	persist->persistInstanceReference("mpStatus", (void **)&_status, ClassInfo::findByName("FadingTextControl"));
	persist->persistInstanceReference("mpTimer", (void **)&_timer, ClassInfo::findByName("Timer"));
	persist->persistInstanceReference("mStatusLayer", (void **)&_statusLayer, ClassInfo::findByName("Layer"));
}

void RCBarPopper::serializeStatics(Persist *persist) {
	RCBarPopper *popper = g_engine->getRCBarPopper();

	persist->persistInstanceReference("mpCurrentRCBarPopper", (void **)&popper, ClassInfo::findByName("RCBarPopper"));
	g_engine->setRCBarPopper(popper);
}

RCBar *RCBarPopper::getRCBar() {
	return _rcBar;
}

void RCBarPopper::createRCBar(const Point *point) {
	if (!_spec.get())
		_spec.reset(new RCBarData());

	RCBar *created = new RCBar(_spec, point);

	delete _rcBar;
	_rcBar = created;
}

void RCBarPopper::destroyRCBar() {
	if (_rcBar) {
		delete _rcBar;
		_rcBar = nullptr;
	}
}

void RCBarPopper::showStatusText() {
	App *app = g_engine->getApp();
	if (app->getLayerMgr()->getTopLayerIndex() != 4 && app->getLayerMgr()->getTopLayerIndex() != 12) {
		if (_status)
			removeStatusText();

		int score = app->getScoreMgr()->getGameScore();
		int maxScore = app->getScoreMgr()->getMaxGameScore();
		Common::String scoreText = Common::String::format(g_engine->getMappedString("", "ScoreText", true).c_str(), score, maxScore);
		Common::String dayKey = Common::String("day") + Gk3Engine::timeblockToCode(app->getStageMgr()->getCurrentTime());
		Common::String locationKey = Common::String("loc_") + Gk3Engine::locationToCode(app->getStageMgr()->getCurrentLocation());
		Common::String text = g_engine->getMappedString("", locationKey.c_str(), true) + ", " + g_engine->getMappedString("", dayKey.c_str(), true) + ", " + scoreText;
		FadingTextControl *created = new FadingTextControl();

		delete _status;
		_status = created;
		_status->setFontByName("f_status_fade");
		_status->setText(text.c_str());

		Point position(5, 5);

		_status->setPosition(&position);
		_statusLayer = InterfaceMgr::getTopOrPendingLayer();
		_statusLayer->addChildFirst(_status, true);
		_status->setVisible(true);
		_statusState = 1;

		RCBar *rcBar = getInstance()->getRCBar();
		if (rcBar)
			rcBar->updateStatusTexts();
	}
}

void RCBarPopper::removeStatusText() {
	if (_status) {
		_statusLayer->removeChild(_status);
		_status->hide();
		delete _status;
		_status = nullptr;
		_statusState = 0;
	}
}

void RCBarPopper::onEnable(int time) {
	_isActive = true;

	Notify notify(getHandle(), -114);

	g_engine->postNotify(&notify);
}

void RCBarPopper::onDisable(int time) {
	_isActive = false;
	destroyRCBar();
	removeStatusText();
	_timer->stop();
}

int RCBarPopper::onRightClick(const Point *point, int buttons) {
	createRCBar(point);
	return 1;
}

int RCBarPopper::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (point->y > 16) {
		if (_statusState == 1) {
			_timer->setParentToDefaultTimeSource();
			_timer->start();
			_statusState = 2;
		}
	} else {
		if (_statusState == 0) {
			showStatusText();
			return 0;
		}

		if (_statusState == 2) {
			_timer->stop();
			_statusState = 1;
		} else if (_statusState == 3) {
			if (_status)
				_status->stopFade();

			removeStatusText();
			showStatusText();
			_statusState = 1;
		}
	}

	return 0;
}

void RCBarPopper::onNotifyTarget(int id) {
	switch (id) {
	case -115: {
		if (!_spec.get()) {
			warning("RCBarPopper::onNotifyTarget(): no right click bar data");
			break;
		}

		const Common::String &text = g_engine->getApp()->getCamera()->isCinematicsEnabled() ? _spec->cinematicEnable : _spec->cinematicDisable;
		ModalMessageLayer *modal = g_engine->getModalMessageLayer();

		modal->setMessage(text);
		modal->setType(0);
		modal->buildLayout();
		g_engine->getApp()->getLayerMgr()->push(11, 0);
		break;
	}
	case -114:
		showStatusText();

		if (_statusState == 1) {
			_timer->setParentToDefaultTimeSource();
			_timer->start();
			_statusState = 2;
		}

		break;
	case -113:
		if (_status) {
			Notify notify(getHandle(), -112);

			_status->startFade(1000, &notify);
			_statusState = 3;
		} else {
			_statusState = 0;
		}

		break;
	case -112:
		removeStatusText();
		break;
	case -111:
		destroyRCBar();
		break;
	default:
		break;
	}
}

RCBarPopper *RCBarPopper::getInstance() {
	if (!g_engine->getRCBarPopper())
		new RCBarPopper();

	return g_engine->getRCBarPopper();
}

bool RCBarPopper::hasInstance() {
	return g_engine->getRCBarPopper() != nullptr;
}

void RCBarPopper::destroyInstance() {
	RCBarPopper *popper = g_engine->getRCBarPopper();
	if (popper)
		delete popper;

	g_engine->setRCBarPopper(nullptr);
}

ModalMessageLayer *Gk3Engine::getModalMessageLayer() const {
	return static_cast<ModalMessageLayer *>(*_app->getLayerMgr()->getLayerSlot(11, true));
}

} // End of namespace Gk3
