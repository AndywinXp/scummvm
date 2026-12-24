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
#include "gk3/anim/anim_sequences.h"
#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/config/config.h"
#include "gk3/game/generics.h"
#include "gk3/game/stage.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/movie_layer.h"
#include "gk3/interface/time_block_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

TimeBlockLayer::TimeBlockLayer() : Layer(g_engine->getScreenRect()), _colorLeft(0, 1.0f), _colorRight(0, 1.0f), _colorTop(0, 1.0f), _colorBottom(0, 1.0f), _callback(nullptr), _showTimeblock(false), _buttons(false), _enterTime(0), _exitTime(0), _timeBlockSound(0) {
	ClassInfo::registerObject("TimeBlockLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("TimeBlockLayer");

	ButtonSpec continueSpec(89, 435, "tb_cont_u", "tb_cont_d", "tb_cont_h", "tb_cont_x", nullptr, nullptr, 'C', true, false, 2);
	ButtonSpec saveSpec(175, 435, "tb_save_u", "tb_save_d", "tb_save_h", "tb_save_x", nullptr, nullptr, 'S', true, false, 3);

	_buttonContinue.initFromSpecNames(&continueSpec, this);
	_buttonContinue.setCancel(true);
	_buttonSave.initFromSpecNames(&saveSpec, this);
	_buttonSave.setDefault(true);
	addChildFirst(&_colorLeft, true);
	addChildFirst(&_colorRight, true);
	addChildFirst(&_colorTop, true);
	addChildFirst(&_colorBottom, true);
	addChildFirst(&_cycler, true);
	addChildFirst(&_buttonContinue, true);
	addChildFirst(&_buttonSave, true);
	setVisible(true);
}

TimeBlockLayer::TimeBlockLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _buttonSave(dynamicCtor), _buttonContinue(dynamicCtor), _timer(dynamicCtor), _cycler(dynamicCtor), _colorLeft(dynamicCtor), _colorRight(dynamicCtor), _colorTop(dynamicCtor), _colorBottom(dynamicCtor), _callback(nullptr), _showTimeblock(false), _buttons(false), _enterTime(0), _exitTime(0), _timeBlockSound(dynamicCtor) {
	ClassInfo::registerObject("TimeBlockLayer", this);
}

TimeBlockLayer::~TimeBlockLayer() {
	ClassInfo::unregisterObject("TimeBlockLayer", this);

	delete _callback;
	_callback = nullptr;
}

ClassInfo *TimeBlockLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("TimeBlockLayer", 9, 996, 500, reinterpret_cast<CreateInstanceFunction>(&TimeBlockLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&TimeBlockLayer::serializeFieldsCallback), nullptr, 2, parents);
}

void *TimeBlockLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TimeBlockLayer", kInstanceKindHeap);
}

void TimeBlockLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

TimeBlockLayer *TimeBlockLayer::createInstance() {
	return new TimeBlockLayer(0);
}

void TimeBlockLayer::serializeFieldsCallback(TimeBlockLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TimeBlockLayer::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int defaultTimeblock = 0;

	persist->comment("member: type=%s, owner type=%s", "CyclerControl", "TimeBlockLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "TimeBlockLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "TimeBlockLayer");
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "TimeBlockLayer");
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "TimeBlockLayer");
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "TimeBlockLayer");
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "TimeBlockLayer");
	persist->logMember(this, ClassInfo::findByName("TimeBlockLayer"), &_timer, ClassInfo::findByName("Timer"));
	Persist::persistBool(persist, "mShowTimeblock", &_showTimeblock, &defaultFalse);
	Persist::persistBool(persist, "mButtons", &_buttons);
	persist->persistTimeBlockText("mEnterTime", &_enterTime, &defaultTimeblock);
	persist->persistTimeBlockText("mExitTime", &_exitTime, &defaultTimeblock);
	persist->persistInstanceReference("mCallback", (void **)&_callback, ClassInfo::findByName("Callback"));
	Persist::persistCurrentIndex(persist, "mTimeBlockSound", &_timeBlockSound);
}

void TimeBlockLayer::startTransition(Callback *callback, int enterTime, int exitTime, bool showButtons) {
	delete _callback;
	_callback = callback;
	g_engine->getApp()->getGenerics()->stopAllSoundTracks();
	_enterTime = enterTime;
	_exitTime = exitTime;
	_buttons = showButtons;

	if (showButtons) {
		if (!_buttonContinue.isVisible())
			_buttonContinue.setVisible(true);

		if (!_buttonSave.isVisible())
			_buttonSave.setVisible(true);
	} else {
		if (_buttonContinue.isVisible())
			_buttonContinue.hide();

		if (_buttonSave.isVisible())
			_buttonSave.hide();
	}

	loadTimeBlockSprites();
	push(2);
	playTimeBlockMovie(0);
}

void TimeBlockLayer::finishCallback(bool run) {
	if (run) {
		if (_callback) {
			CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
			Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(_callback));

			_callback = nullptr;
			g_engine->postNotify(&notify);
		}
	} else {
		delete _callback;
		_callback = nullptr;
	}
}

void TimeBlockLayer::onEnable(int time) {
	_isActive = true;
}

void TimeBlockLayer::onDisable(int time) {
	_isActive = false;
}

void TimeBlockLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);

	if (g_engine->isChineseBuild())
		return;

	if (_exitTime && !getSpriteHandle()) {
		Common::String name = Common::String("tbt") + Gk3Engine::timeblockToCode(_exitTime);
		int handle = g_engine->getSprite(name.c_str(), 0, 0);
		Point position(_rect.left, _rect.top);

		setSprite(&position, handle);
		g_engine->addSpriteRef(getSpriteHandle());
	}
}

void TimeBlockLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	if (!g_engine->isChineseBuild() && getSpriteHandle()) {
		g_engine->releaseSpriteRef(getSpriteHandle());
		clearSprite();
	}
}

void TimeBlockLayer::onEvent(int id) {
	if (!g_engine->isChineseBuild() && id == 1127) {
		if (getSpriteHandle()) {
			g_engine->releaseSpriteRef(getSpriteHandle());
			clearSprite();
		}
	}
}

void TimeBlockLayer::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	if (_showTimeblock) {
		ParentControl::draw(surface, clip);
	} else {
		RectList clipped;
		if (clip->clip(&_rect, &clipped)) {
			for (uint32 i = 0; i < clipped.getCount(); i++) {
				Rect rect = clipped.getRect(i);

				g_engine->fillSpriteRectFactor(surface, 0, &rect, 1.0f);
			}
		}
	}
}

void TimeBlockLayer::onNotifyTarget(int message) {
	App *app = g_engine->getApp();

	if (message == 0) {
		setShowTimeblock(true);
		_timeBlockSound = g_engine->getSoundMgr()->playSound2D(2, "clocktimeblock.wav", 100.0f, false, 10, nullptr);

		if (!_buttons) {
			_timer.setParent(this);
			_timer.setPeriod(4000);
			_timer.getNotify()->setTarget(getHandle());
			_timer.getNotify()->setCode(2);
			_timer.start();
		}
	} else if (message == 1) {
		finishCallback(true);
		app->getLayerMgr()->popIfTopMode1(17);
	} else if (message == 2) {
		g_engine->getSoundMgr()->fadeSound(_timeBlockSound, 0.0f, 750, 1, nullptr);
		StageMgr::setDiscForTimeblock(_exitTime);
		setShowTimeblock(false);
		playTimeBlockMovie(1);
	} else if (message == 3 && !g_engine->isDemo()) {
		app->getLayerMgr()->push(14, 1);
	}
}

void TimeBlockLayer::playTimeBlockMovie(int which) {
	const char *code = nullptr;
	const char *suffix;
	int time;

	if (which == 0) {
		time = _enterTime;
		suffix = "End";
	} else if (which == 1) {
		time = _exitTime;
		suffix = "Begin";
	} else {
		return;
	}

	if (time)
		code = Gk3Engine::timeblockToCode(time);

	Notify notify(getHandle(), which);
	bool played = false;

	if (code) {
		Common::String bikName = Common::String(code) + suffix + ".bik";
		Common::String aviName = Common::String(code) + suffix + ".avi";
		const char *movieName = nullptr;

		if (g_engine->getFileMgr()->fileExists(bikName.c_str()))
			movieName = bikName.c_str();
		else if (g_engine->getFileMgr()->fileExists(aviName.c_str()))
			movieName = aviName.c_str();

		if (movieName) {
			g_engine->getMovieLayer()->play(movieName, &notify, true, true, true);
			played = true;
		}
	}

	if (!played)
		g_engine->postNotify(&notify);
}

void TimeBlockLayer::setShowTimeblock(bool show) {
	if (_showTimeblock == show)
		return;

	_showTimeblock = show;

	if (show) {
		if (g_engine->getScreenSize()->x == Gk3Engine::kDesignScreenWidth && g_engine->getScreenSize()->y == Gk3Engine::kDesignScreenHeight) {
			if (_colorLeft.isVisible())
				_colorLeft.hide();

			if (_colorRight.isVisible())
				_colorRight.hide();

			if (_colorTop.isVisible())
				_colorTop.hide();

			if (_colorBottom.isVisible())
				_colorBottom.hide();
		} else {
			const Rect *screen = g_engine->getScreenRect();
			Rect leftRect(0, 0, _rect.left, screen->bottom);
			Rect rightRect(_rect.right, 0, screen->right, screen->bottom);
			Rect topRect(_rect.left, 0, _rect.right, _rect.top);
			Rect bottomRect(_rect.left, _rect.bottom, _rect.right, screen->bottom);

			_colorLeft.setRect(&leftRect);
			_colorRight.setRect(&rightRect);
			_colorTop.setRect(&topRect);
			_colorBottom.setRect(&bottomRect);

			if (!_colorLeft.isVisible())
				_colorLeft.setVisible(true);

			if (!_colorRight.isVisible())
				_colorRight.setVisible(true);

			if (!_colorTop.isVisible())
				_colorTop.setVisible(true);

			if (!_colorBottom.isVisible())
				_colorBottom.setVisible(true);
		}

		_cycler.start(nullptr);
	} else {
		g_engine->releaseSpriteRef(getSpriteHandle());
		clearSprite();
	}

	g_engine->invalidateScreen();
}

void TimeBlockLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	if (_showTimeblock) {
		setShowTimeblock(false);
		loadTimeBlockSprites();
		setShowTimeblock(true);
	}
}

void TimeBlockLayer::loadTimeBlockSprites() {
	const char *code = Gk3Engine::timeblockToCode(_exitTime);
	Common::String spriteName = Common::String("tbt") + code;
	int handle = g_engine->getSprite(spriteName.c_str(), 0, 0);
	Point spritePosition(_rect.left, _rect.top);

	setSprite(&spritePosition, handle);

	Common::String sequenceName = Common::String("d") + code + ".seq";
	ConfigFile sequenceFile(sequenceName.c_str(), nullptr);
	if (sequenceFile.load(true)) {
		Point cyclerPosition(14, 347);

		if (_exitTime == 3)
			cyclerPosition = Point(8, 354);
		else if (_exitTime == 8 || _exitTime == 10)
			cyclerPosition = Point(14, 346);
		else if (_exitTime == 14)
			cyclerPosition = Point(13, 347);

		AnimSequence *sequence = AnimSequence::createFromData(&sequenceFile);

		_cycler.setSequence(sequence);
		_cycler.updateSize();
		cyclerPosition.x += _rect.left;
		cyclerPosition.y += _rect.top;
		_cycler.setPosition(&cyclerPosition);

		if (!_cycler.isVisible())
			_cycler.setVisible(true);

		delete sequence;
	}

	g_engine->addSpriteRef(getSpriteHandle());
	_cycler.acquireResources();
	centerIn(g_engine->getScreenRect());
}

} // End of namespace Gk3
