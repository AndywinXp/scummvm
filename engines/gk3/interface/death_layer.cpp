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
#include "gk3/game/action_mgr.h"
#include "gk3/game/scene.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/death_layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/load_save_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

DeathLayer::DeathLayer() : Layer(g_engine->getScreenRect()) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("DeathLayer");

	ButtonSpec retrySpec(181, 430, "ds_rtry_n", "ds_rtry_d", "ds_rtry_h", "ds_rtry_x", nullptr, nullptr, 'R', true, true, 0);
	ButtonSpec restoreSpec(280, 430, "ds_rest_n", "ds_rest_d", "ds_rest_h", "ds_rest_x", nullptr, nullptr, 'L', false, true, 1);
	ButtonSpec quitSpec(379, 430, "ds_quit_n", "ds_quit_d", "ds_quit_h", "ds_quit_x", nullptr, nullptr, 'Q', true, true, 2);

	_buttonRetry.initFromSpecNames(&retrySpec, this);
	_buttonRetry.setDefault(true);
	_buttonRestore.initFromSpecNames(&restoreSpec, this);
	_buttonQuit.initFromSpecNames(&quitSpec, this);
	_buttonQuit.setCancel(true);
	addChildLast(&_buttonRetry, true);
	addChildLast(&_buttonRestore, true);
	addChildLast(&_buttonQuit, true);
	loadBackground();
	layoutButtons();
	setVisible(true);
}

DeathLayer::DeathLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _buttonRetry(dynamicCtor), _buttonRestore(dynamicCtor), _buttonQuit(dynamicCtor) {
}

DeathLayer::~DeathLayer() {
}

DeathLayer *DeathLayer::createInstance() {
	return new DeathLayer(0);
}

void DeathLayer::serializeFieldsCallback(DeathLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DeathLayer::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "Button", "DeathLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "DeathLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "DeathLayer");

	if (!persist->isSaving()) {
		loadBackground();
		layoutButtons();
	}
}

void DeathLayer::onEvent(int id) {
	if (id == 1126 || id == 1128) {
		updateRestoreButton();
	} else if (id == 1127) {
		if (getSpriteHandle()) {
			g_engine->releaseSpriteRef(getSpriteHandle());
			clearSprite();
		}
	}
}

void DeathLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	loadBackground();
	layoutButtons();
}

void DeathLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);
	updateRestoreButton();
	loadBackground();
	g_engine->addSpriteRef(g_engine->getSprite("deathscreen", 0, 0));
	g_engine->getApp()->getSoundTrackMgr()->playTrack("TempleDeathTag.STK", true);

	App *app = g_engine->getApp();
	if (app->getLayerMgr()->indexOf(layer) != 9) {
		int location = app->getStageMgr()->getCurrentLocation();

		if (app->getActionMgr()->canPlayAction())
			app->getActionMgr()->playSheepFunction(Gk3Engine::locationToCode(location), "Restart$", false, nullptr);

		if (g_engine->getCurrentScene())
			g_engine->getCurrentScene()->callSceneFunction(nullptr, "restart");
		else
			warning("DeathLayer::onLayerActivated(): there is no current scene");
	}
}

void DeathLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	g_engine->releaseSpriteRef(g_engine->getSprite("deathscreen", 0, 0));
}

void DeathLayer::onNotifyTarget(int message) {
	App *app = g_engine->getApp();

	if (message == 0) {
		app->getLayerMgr()->popIfTopMode1(19);
		app->getActionMgr()->playSheepFunction(Gk3Engine::locationToCode(app->getStageMgr()->getCurrentLocation()), "PostDeath$", false, nullptr);
	} else if (message == 1) {
		app->getLayerMgr()->push(9, 1);
	} else if (message == 2) {
		app->getLayerMgr()->push(3, 0);
	}
}

void DeathLayer::loadBackground() {
	int handle = g_engine->getSprite("deathscreen", 0, 0);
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

void DeathLayer::layoutButtons() {
	Point position(181, 430);

	_buttonRetry.releaseResources();
	_buttonRetry.setPosition(&position);

	position = Point(280, 430);
	_buttonRestore.releaseResources();
	_buttonRestore.setPosition(&position);

	position = Point(379, 430);
	_buttonQuit.releaseResources();
	_buttonQuit.setPosition(&position);

	Gk3Engine::scaleControlToDisplay(&_buttonRetry);
	Gk3Engine::scaleControlToDisplay(&_buttonRestore);
	Gk3Engine::scaleControlToDisplay(&_buttonQuit);
}

void DeathLayer::updateRestoreButton() {
	_buttonRestore.setActive(LoadSaveLayer::anySaveGameExists());
}

} // End of namespace Gk3
