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
#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/game/snd_track.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/sprite.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/load_save.h"
#include "gk3/interface/movie_layer.h"
#include "gk3/interface/title_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

TitleLayer::TitleLayer() : Layer(g_engine->getScreenRect()), _mode(0), _hider(nullptr) {
	ClassInfo::registerObject("TitleLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("TitleLayer");

	ButtonSpec specs[4] = {
		ButtonSpec(229, 427, "title_intro_u", "title_intro_d", "title_intro_h", "title_intro_x", "SidButn-1", nullptr, 'I', true, true, 0),
		ButtonSpec(328, 427, "title_play_u", "title_play_d", "title_play_h", "title_play_x", "SidButn-1", nullptr, 'P', true, true, 1),
		ButtonSpec(427, 427, "title_restore_u", "title_restore_d", "title_restore_h", "title_restore_x", "SidButn-1", nullptr, 'R', false, true, 2),
		ButtonSpec(526, 427, "title_quit_u", "title_quit_d", "title_quit_h", "title_quit_x", "SidButn-1", nullptr, 'Q', true, true, 3)
	};

	for (int i = 0; i < 4; i++) {
		Button *button = new Button();

		_buttons.push_back(button);
		button->initFromSpecNames(&specs[i], this);
		addChildLast(button, true);
	}

	_buttons[1]->setDefault(true);
	_buttons[1]->setToolTipFromConfig("titleplay");
	_buttons[3]->setToolTipFromConfig("titlequit");
	_buttons[0]->setToolTipFromConfig("titleintro");
	_buttons[2]->setToolTipFromConfig("titlerestore");
	setupBackground();

	if (g_engine->getScreenSize()->x != Gk3Engine::kDesignScreenWidth || g_engine->getScreenSize()->y != Gk3Engine::kDesignScreenHeight)
		layoutButtons();

	setVisible(true);
}

TitleLayer::TitleLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _mode(0), _hider(nullptr) {
	ClassInfo::registerObject("TitleLayer", this);
}

TitleLayer::~TitleLayer() {
	ClassInfo::unregisterObject("TitleLayer", this);

	for (uint32 i = 0; i < _buttons.size(); i++) {
		removeChild(_buttons[i]);
		delete _buttons[i];
	}

	_buttons.clear();
	g_engine->reloadSpriteByName("title");
	delete _hider;
	_hider = nullptr;
}

ClassInfo *TitleLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("TitleLayer", 3, 388, 500, reinterpret_cast<CreateInstanceFunction>(&TitleLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&TitleLayer::serializeFieldsCallback), nullptr, 2, parents);
}

void *TitleLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TitleLayer", kInstanceKindHeap);
}

void TitleLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

TitleLayer *TitleLayer::createInstance() {
	return new TitleLayer(0);
}

void TitleLayer::serializeFieldsCallback(TitleLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TitleLayer::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;

	Persist::persistValue(persist, "mMode", &_mode, &defaultZero);
	persist->persistInstanceReference("mHider", (void **)&_hider, ClassInfo::findByName("HideCursor"));
	persist->persistPointerDeque("mpButtons", &_buttons, false, "Button");

	if (!persist->isSaving()) {
		setupBackground();

		if (g_engine->getScreenSize()->x != Gk3Engine::kDesignScreenWidth || g_engine->getScreenSize()->y != Gk3Engine::kDesignScreenHeight)
			layoutButtons();
	}
}

void TitleLayer::onEvent(int id) {
	if (id == 1126 || id == 1128)
		updateRestoreButton();
}

void TitleLayer::draw(int surface, const RectList *clip) {
	if (_mode == 1) {
		for (uint32 i = 0; i < clip->getCount(); i++) {
			Rect rect = clip->getRect(i);

			g_engine->fillSpriteRectFactor(surface, 0, &rect, 1.0f);
		}
	} else {
		ParentControl::draw(surface, clip);
	}
}

void TitleLayer::onNotifyTarget(int message) {
	App *app = g_engine->getApp();

	if (message == 0) {
		g_engine->setCurrentDisc(1, 0);
		_mode = 4;

		HideCursor *created = new HideCursor(true);

		delete _hider;
		_hider = created;

		Notify notify(getHandle(), 5);

		g_engine->getMovieLayer()->play("Intro.bik", &notify, true, true, true);
	} else if (message == 1) {
		g_engine->doFrame(0, 0, 1);

		if (!g_engine->isDemo())
			g_engine->setCurrentDisc(1, 0);

		Notify notify;

		notify.setAutoSend(true);
		app->getSoundTrackMgr()->stopTrack("TitleTheme", &notify);
		app->getStageMgr()->startNewGame(nullptr);
	} else if (message == 2 && !g_engine->isDemo()) {
		app->getLayerMgr()->push(9, 1);
	} else if (message == 3) {
		app->requestClose(true, false);
	} else if (message == 4) {
		if (_mode != 1) {
			delete _hider;
			_hider = nullptr;
		}
	} else if (message == 5) {
		delete _hider;
		_hider = nullptr;
	}
}

void TitleLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);
	updateRestoreButton();
	g_engine->flushInputMessages();

	App *app = g_engine->getApp();

	app->getStaticConfig()->setSection("Hacka");
	g_engine->setRedrawFrames(app->getStaticConfig()->getInt("Title Inc Render Skip", 0));
	g_engine->addSpriteRef(g_engine->getSprite("title", 0, 0));

	int index = app->getLayerMgr()->indexOf(layer);
	switch (index) {
	case -1:
		if (Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(21)) {
			app->getSoundTrackMgr()->playTrack("TitleTheme", true);
			break;
		}

		if (!g_engine->isDemo() && g_engine->getRegistry()->isFirstRun()) {
			g_engine->setCurrentDisc(1, 0);
			_mode = 1;
		} else {
			_mode = 3;
		}

		{
			HideCursor *created = new HideCursor(true);

			delete _hider;
			_hider = created;
		}

		{
			Notify notify(getHandle(), 4);

			g_engine->getMovieLayer()->play("Sierra.avi", &notify, true, true, false);
		}

		break;
	case 12:
		if (_mode == 1) {
			invalidate();
			g_engine->doFrame(0, 0, 1);
			g_engine->setCurrentDisc(1, 0);

			Notify notify(getHandle(), 5);

			g_engine->getMovieLayer()->play("Intro.bik", &notify, true, true, true);
			_mode = 2;
		} else {
			if (_mode == 2) {
				delete _hider;
				_hider = nullptr;

				if (g_engine->isStartupComplete()) {
					WaitCursor waitCursor;

					app->getStageMgr()->startNewGame(nullptr);
				}
			} else if (_mode == 3) {
				delete _hider;
				_hider = nullptr;
				app->getSoundTrackMgr()->playTrack("TitleTheme", true);
			} else {
				delete _hider;
				_hider = nullptr;
				app->getSoundTrackMgr()->resumeTrack("TitleTheme");
			}

			_mode = 0;
		}

		break;
	case 15:
		if (g_engine->isStartupComplete()) {
			app->getSoundTrackMgr()->stopAllTracks();
			app->getSoundTrackMgr()->playTrack("TitleTheme", true);
		}

		break;
	default:
		app->getSoundTrackMgr()->resumeTrack("TitleTheme");
		break;
	}
}

void TitleLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	App *app = g_engine->getApp();

	g_engine->releaseSpriteRef(g_engine->getSprite("title", 0, 0));

	if (app->getLayerMgr()->indexOf(other) == 15) {
		delete _hider;
		_hider = nullptr;

		Notify notify;

		notify.setAutoSend(true);
		app->getSoundTrackMgr()->stopTrack("TitleTheme", &notify);
	} else {
		app->getSoundTrackMgr()->fadeOutTrack("TitleTheme");
	}
}

void TitleLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	setupBackground();
	layoutButtons();
}

void TitleLayer::setupBackground() {
	int handle = g_engine->getSprite("title", 0, 0);
	GSprite *sprite = g_engine->getSpriteObject(handle);
	bool force = false;

	if (sprite->isLoaded()) {
		sprite->touch();

		const Point *size = g_engine->getSpriteSize(handle);
		if (size->x != g_engine->getScreenSize()->x || size->y != g_engine->getScreenSize()->y) {
			sprite->touch();

			if (size->x != Gk3Engine::kDesignScreenWidth || size->y != Gk3Engine::kDesignScreenHeight)
				force = true;
		}
	}

	sprite->resize(g_engine->getScreenSize(), force);

	Point position(_rect.left, _rect.top);

	setSprite(&position, handle);
}

void TitleLayer::layoutButtons() {
	static const int32 kButtonX[4] = { 229, 328, 427, 526 };

	for (uint32 i = 0; i < _buttons.size() && i < 4; i++) {
		int32 width = _buttons[i]->getRect().right - _buttons[i]->getRect().left;
		int32 height = _buttons[i]->getRect().bottom - _buttons[i]->getRect().top;
		Rect rect(kButtonX[i], 427, kButtonX[i] + width, 427 + height);
		Rect scaled = rect;

		Gk3Engine::scaleRectToDisplay(&scaled);
		rect.centerOn(&scaled);
		_buttons[i]->setRect(&rect);
	}
}

void TitleLayer::updateRestoreButton() {
	if (g_engine->isDemo())
		return;

	_buttons[2]->setActive(LoadSaveLayer::anySaveGameExists());
}

} // End of namespace Gk3
