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

#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/config/config_file.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/coordinate_device_scene.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/button_spec.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kMinusDegreesToRadians = -0.017453292f;
static const float kSecondsPerMillisecond = 0.001f;
static const float kSixty = 60.0f;

CoordinateDeviceScene::CoordinateDeviceScene() : Scene(), GNotifyTarget(), _turnOnOffTimer(0), _turnOnOffState(0), _playSheep(false), _cornerHeight(0), _cornerWidth(0), _mapWidth(0), _targetWidth(0), _textStartWidth(0), _latHeight(0), _lngHeight(0), _sigLatDeg(0), _sigLngDeg(0), _sigLatMin(0), _sigLngMin(0), _mapOriginXPct(0.0f), _mapOriginYPct(0.0f), _sigLatSec(0.0f), _sigLngSec(0.0f), _angXtoN(0.0f), _worldWidth(0.0f), _sigX(0.0f), _sigZ(0.0f), _lastUpdate(0), _trap(nullptr) {
}

CoordinateDeviceScene::CoordinateDeviceScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _mapControl(dynamicCtor), _vLineControl(dynamicCtor), _hLineControl(dynamicCtor), _targetControl(dynamicCtor), _powerButton(dynamicCtor), _turnOnOffTimer(0), _turnOnOffState(0), _playSheep(false), _latitudeText(dynamicCtor), _longitudeText(dynamicCtor), _cornerHeight(0), _cornerWidth(0), _mapWidth(0), _targetWidth(0), _textStartWidth(0), _latHeight(0), _lngHeight(0), _sigLatDeg(0), _sigLngDeg(0), _sigLatMin(0), _sigLngMin(0), _mapOriginXPct(0.0f), _mapOriginYPct(0.0f), _sigLatSec(0.0f), _sigLngSec(0.0f), _angXtoN(0.0f), _worldWidth(0.0f), _sigX(0.0f), _sigZ(0.0f), _lastUpdate(0), _trap(nullptr) {
}

CoordinateDeviceScene::~CoordinateDeviceScene() {
	delete _trap;
}

CoordinateDeviceScene *CoordinateDeviceScene::createInstance() {
	return new CoordinateDeviceScene(0);
}

void CoordinateDeviceScene::serializeFieldsCallback(CoordinateDeviceScene *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CoordinateDeviceScene::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;
	const bool defaultFalse = false;
	ClassInfo *ownerClass = ClassInfo::findByName("CoordinateDeviceScene");
	ClassInfo *spriteControlClass = ClassInfo::findByName("SpriteControl");
	ClassInfo *textControlClass = ClassInfo::findByName("TextControl");

	persist->logMember(this, ownerClass, &_mapControl, spriteControlClass);
	persist->logMember(this, ownerClass, &_vLineControl, spriteControlClass);
	persist->logMember(this, ownerClass, &_hLineControl, spriteControlClass);
	persist->logMember(this, ownerClass, &_targetControl, spriteControlClass);
	persist->logMember(this, ownerClass, &_latitudeText, textControlClass);
	persist->logMember(this, ownerClass, &_longitudeText, textControlClass);
	persist->logMember(this, ownerClass, &_powerButton, ClassInfo::findByName("Button"));
	Persist::persistValue(persist, "mTurnOnOffTimer", &_turnOnOffTimer, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mTurnOnOffState", &_turnOnOffState, &defaultZeroInt);
	_sceneFuncNotify.persistWithoutAutoSend(persist, "mSceneFuncNotify");
	Persist::persistBool(persist, "mPlaySheep", &_playSheep, &defaultFalse);
	Persist::persistValue(persist, "cornerHeight", &_cornerHeight, &defaultZeroInt);
	Persist::persistValue(persist, "cornerWidth", &_cornerWidth, &defaultZeroInt);
	Persist::persistValue(persist, "mapWidth", &_mapWidth, &defaultZeroInt);
	Persist::persistValue(persist, "targetWidth", &_targetWidth, &defaultZeroInt);
	Persist::persistValue(persist, "textStartWidth", &_textStartWidth, &defaultZeroInt);
	Persist::persistValue(persist, "latHeight", &_latHeight, &defaultZeroInt);
	Persist::persistValue(persist, "lngHeight", &_lngHeight, &defaultZeroInt);
	Persist::persistValue(persist, "sigLatDeg", &_sigLatDeg);
	Persist::persistValue(persist, "sigLngDeg", &_sigLngDeg);
	Persist::persistValue(persist, "sigLatMin", &_sigLatMin);
	Persist::persistValue(persist, "sigLngMin", &_sigLngMin);
	Persist::persistValue(persist, "mapOriginXPct", &_mapOriginXPct);
	Persist::persistValue(persist, "mapOriginYPct", &_mapOriginYPct);
	Persist::persistValue(persist, "sigLatSec", &_sigLatSec);
	Persist::persistValue(persist, "sigLngSec", &_sigLngSec);
	Persist::persistValue(persist, "angXtoN", &_angXtoN, &defaultZeroFloat);
	Persist::persistValue(persist, "worldWidth", &_worldWidth, &defaultZeroFloat);
	Persist::persistValue(persist, "sigx", &_sigX, &defaultZeroFloat);
	Persist::persistValue(persist, "sigz", &_sigZ, &defaultZeroFloat);
	Persist::persistValue(persist, "lastUpdate", &_lastUpdate, &defaultZeroUnsigned);
	persist->persistInstanceReference("mTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
}

void CoordinateDeviceScene::init() {
	g_engine->getApp()->getFlagMgr()->setFlagFalse(182);
	_lastUpdate = 0;
}

void CoordinateDeviceScene::shutdown() {
	if (g_engine->getApp()->getFlagMgr()->isFlagSet(182)) {
		if (_vLineControl.isVisible())
			hideReadouts();

		if (_mapControl.isVisible())
			hideMap();
	}
}

void CoordinateDeviceScene::callSceneFunction(Notify *notify, const char *name) {
	if (notify) {
		_sceneFuncNotify.setTarget(notify->getTarget());
		_sceneFuncNotify.setCode(notify->getCode());
	} else {
		_sceneFuncNotify.setTarget(0);
		_sceneFuncNotify.setCode(0);
	}

	if (scumm_strnicmp(name, "On", 2) == 0) {
		if (!_mapControl.isVisible()) {
			showMap();
			g_engine->getApp()->getFlagMgr()->setFlagFalse(183);
			_turnOnOffState = 1;
			_turnOnOffTimer = g_engine->getTime() + 1000;
		}
	} else if (scumm_strnicmp(name, "Off", 3) == 0) {
		if (_vLineControl.isVisible()) {
			hideReadouts();
			_turnOnOffState = 2;
			_turnOnOffTimer = g_engine->getTime() + 1000;
		}
	} else {
		Scene::callSceneFunction(notify, name);

		if (Notify::isValid(notify))
			g_engine->postNotify(notify);
	}
}

void CoordinateDeviceScene::onNotifyTarget(int code) {
	if (code == 1) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

		if (!flagMgr->isFlagSet(183)) {
			_playSheep = true;
			hideReadouts();
			_turnOnOffTimer = g_engine->getTime() + 1000;
			_turnOnOffState = 2;
			flagMgr->setNounVerbCount(529, 41, 1);
		}
	}
}

void CoordinateDeviceScene::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	if (g_engine->getApp()->getFlagMgr()->isFlagSet(182)) {
		if (_vLineControl.isVisible())
			hideReadouts();

		if (_mapControl.isVisible())
			hideMap();

		showMap();
		showReadouts();
		_turnOnOffState = 0;
	}
}

void CoordinateDeviceScene::loadConfig() {
	Common::String locationCode = Gk3Engine::locationToCode(g_engine->getApp()->getStageMgr()->getCurrentLocation());
	ConfigFile config("gps.txt", "gps");

	if (!config.load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("CoordinateDeviceScene::loadConfig(): unable to find/load/read gps config file 'gps.txt'");

		return;
	}

	config.setSection(locationCode.c_str());

	Common::String name = config.getString("name", "");

	_angXtoN = config.getFloat("angXtoN", 0.0f);
	_worldWidth = config.getFloat("worldWidth", 0.0f);
	_mapOriginXPct = config.getFloat("mapOriginXPct", 0.0f);
	_mapOriginYPct = config.getFloat("mapOriginYPct", 0.0f);
	_sigX = config.getFloat("sigx", 0.0f);
	_sigZ = config.getFloat("sigz", 0.0f);
	_sigLatDeg = config.getInt("sigLatDeg", 0);
	_sigLatMin = config.getInt("sigLatMin", 0);
	_sigLatSec = config.getFloat("sigLatSec", 0.0f);
	_sigLngDeg = config.getInt("sigLngDeg", 0);
	_sigLngMin = config.getInt("sigLngMin", 0);
	_sigLngSec = config.getFloat("sigLngSec", 0.0f);

	int32 screenWidth = g_engine->getScreenSize()->x;

	if (screenWidth < 1024) {
		if (screenWidth < 800)
			config.setSection("small");
		else
			config.setSection("medium");
	} else {
		config.setSection("large");
	}

	name += config.getString("nameExt", "");

	Common::String vLineFile = config.getString("vLineFile", "");
	Common::String hLineFile = config.getString("hLineFile", "");
	Common::String targetFile = config.getString("targetFile", "");
	Common::String fontFile = config.getString("fontFile", "");

	_cornerWidth = config.getInt("cornerWidth", 0);
	_cornerHeight = config.getInt("cornerHeight", 0);
	_mapWidth = config.getInt("mapWidth", 0);
	_targetWidth = config.getInt("targetWidth", 0);
	_textStartWidth = config.getInt("textStartWidth", 0);
	_latHeight = config.getInt("latHeight", 0);
	_lngHeight = config.getInt("lngHeight", 0);

	const int32 zeroPoint[2] = { 0, 0 };
	int32 powerButtonPosition[2];

	config.getPoint(powerButtonPosition, "powerBtnPos", zeroPoint);

	Common::String upSprite = config.getString("powerBtnUpSprite", "");
	Common::String downSprite = config.getString("powerBtnDownSprite", "");
	Common::String hoverSprite = config.getString("powerBtnHoverSprite", "");
	Common::String disabledSprite = config.getString("powerBtnDisabledSprite", "");
	ButtonSpec powerButtonSpec(powerButtonPosition[0], powerButtonPosition[1], upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), disabledSprite.c_str(), nullptr, nullptr, 0, false, false, 1);

	int32 halfMap = _mapWidth / 2;
	int32 halfTarget = _targetWidth / 2;
	Point mapPosition(2, 2);
	Point vLinePosition(_cornerWidth + halfMap, _cornerHeight);
	Point hLinePosition(_cornerWidth, _cornerHeight + halfMap);
	Point targetPosition(halfMap - halfTarget + _cornerWidth + 1, _cornerHeight + (halfMap - halfTarget));

	_mapControl.setSprite(&mapPosition, g_engine->getSprite(name.c_str(), 0, 0));
	_vLineControl.setSprite(&vLinePosition, g_engine->getSprite(vLineFile.c_str(), 0, 0));
	_hLineControl.setSprite(&hLinePosition, g_engine->getSprite(hLineFile.c_str(), 0, 0));
	_targetControl.setSprite(&targetPosition, g_engine->getSprite(targetFile.c_str(), 0, 0));

	Point latitudePosition(_textStartWidth, _latHeight);

	_latitudeText.moveTo(&latitudePosition);
	_latitudeText.setFontByName(fontFile.c_str());
	_latitudeText.setText(Common::String::format("%02d\xB0%02d'%05.2f\"", _sigLatDeg, _sigLatMin, (double)_sigLatSec).c_str());

	Point longitudePosition(_textStartWidth, _lngHeight);

	_longitudeText.moveTo(&longitudePosition);
	_longitudeText.setFontByName(fontFile.c_str());
	_longitudeText.setText(Common::String::format("%02d\xB0%02d'%05.2f\"", _sigLngDeg, _sigLngMin, (double)_sigLngSec).c_str());
	_powerButton.initFromSpecNames(&powerButtonSpec, this);

	const Rect &mapRect = _mapControl.getRect();
	Point trapPosition(mapRect.left, mapRect.top);
	Point trapSize(mapRect.right - mapRect.left, mapRect.bottom - mapRect.top);

	MouseTrap *trap = new MouseTrap(this, &trapPosition, &trapSize, &_powerButton, 0);

	if (_trap != trap)
		delete _trap;

	_trap = trap;
}

void CoordinateDeviceScene::showMap() {
	GameLayer *sceneLayer = g_engine->getSceneLayer();

	loadConfig();
	sceneLayer->addChildFirst(&_mapControl, true);

	if (!_mapControl.isVisible())
		_mapControl.setVisible(true);

	if (_trap) {
		sceneLayer->addChildFirst(_trap, true);
		_trap->setVisible(true);
	} else {
		warning("CoordinateDeviceScene::showMap(): the mouse trap was not created");
	}

	_powerButton.setVisible(true);
	sceneLayer->addChildFirst(&_powerButton, true);
}

void CoordinateDeviceScene::showReadouts() {
	GameLayer *sceneLayer = g_engine->getSceneLayer();

	g_engine->getApp()->getFlagMgr()->setFlagTrue(182);
	sceneLayer->addChildFirst(&_vLineControl, true);

	if (!_vLineControl.isVisible())
		_vLineControl.setVisible(true);

	sceneLayer->addChildFirst(&_hLineControl, true);

	if (!_hLineControl.isVisible())
		_hLineControl.setVisible(true);

	sceneLayer->addChildFirst(&_targetControl, true);

	if (!_targetControl.isVisible())
		_targetControl.setVisible(true);

	if (!_latitudeText.isVisible())
		_latitudeText.setVisible(true);

	sceneLayer->addChildFirst(&_latitudeText, true);

	if (!_longitudeText.isVisible())
		_longitudeText.setVisible(true);

	sceneLayer->addChildFirst(&_longitudeText, true);
	_powerButton.setActive(true);

	if (Notify::isValid(&_sceneFuncNotify))
		g_engine->postNotify(&_sceneFuncNotify);

	_sceneFuncNotify.setTarget(0);
	_sceneFuncNotify.setCode(0);
}

void CoordinateDeviceScene::hideReadouts() {
	GameLayer *sceneLayer = g_engine->getSceneLayer();

	_vLineControl.hide();
	sceneLayer->removeChild(&_vLineControl);
	_hLineControl.hide();
	sceneLayer->removeChild(&_hLineControl);
	_targetControl.hide();
	sceneLayer->removeChild(&_targetControl);
	sceneLayer->removeChild(&_latitudeText);
	sceneLayer->removeChild(&_longitudeText);
	_powerButton.setActive(false);
}

void CoordinateDeviceScene::hideMap() {
	GameLayer *sceneLayer = g_engine->getSceneLayer();

	g_engine->getApp()->getFlagMgr()->setFlagFalse(182);
	_mapControl.hide();
	sceneLayer->removeChild(&_mapControl);
	_powerButton.hide();
	sceneLayer->removeChild(&_powerButton);

	if (Notify::isValid(&_sceneFuncNotify))
		g_engine->postNotify(&_sceneFuncNotify);

	_sceneFuncNotify.setTarget(0);
	_sceneFuncNotify.setCode(0);

	if (_trap)
		sceneLayer->removeChild(_trap);

	delete _trap;
	_trap = nullptr;
}

void CoordinateDeviceScene::update(uint32 time) {
	Scene::update(time);

	if (_turnOnOffState && _turnOnOffTimer < time) {
		if (_turnOnOffState == 1) {
			showReadouts();
		} else if (_turnOnOffState == 2) {
			hideMap();

			if (_playSheep) {
				int location = g_engine->getApp()->getStageMgr()->getCurrentLocation();
				const char *sheepFile = "";
				const char *sheepFunction = "";

				switch (location) {
				case 40:
					sheepFile = "ler307a";
					sheepFunction = "HideCoord";
					break;
				case 50:
					sheepFile = "mcf_all";
					sheepFunction = "HideCoord";
					break;
				case 65:
					sheepFile = "bec312p";
					sheepFunction = "HideCoord";
					break;
				default:
					break;
				}

				g_engine->getApp()->getActionMgr()->playSheepFunction(sheepFile, sheepFunction, false, nullptr);
				_playSheep = false;
			}
		}

		_turnOnOffState = 0;
	}

	if (g_engine->getApp()->getFlagMgr()->isFlagSet(182) && time - 250 > _lastUpdate) {
		_lastUpdate = time;

		const Vec3 *egoPosition = getEgo()->getWalkerMgr()->getCurPos();
		float egoX = egoPosition->x;
		float egoZ = egoPosition->z;
		Matrix4x3 matrix = Matrix4x3::identity;

		matrix.translateX = egoX + matrix.translateX;
		matrix.translateZ = egoZ + matrix.translateZ;
		matrix.rotateY(_angXtoN * kMinusDegreesToRadians);

		float mapWidth = (float)_mapWidth;
		float scale = (float)((double)_mapWidth / _worldWidth);
		int32 xOffset = (int32)(mapWidth * _mapOriginXPct) + (int32)(matrix.translateX * scale);
		int32 yOffset = _mapWidth - (int32)(mapWidth * _mapOriginYPct) - (int32)(matrix.translateZ * scale);
		Point position(_cornerWidth + xOffset, _cornerHeight);

		_vLineControl.moveTo(&position);
		position = Point(_cornerWidth, _cornerHeight + yOffset);
		_hLineControl.moveTo(&position);
		position = Point(_cornerWidth - _targetWidth / 2 + xOffset + 1, _cornerHeight - _targetWidth / 2 + yOffset);
		_targetControl.moveTo(&position);
		_vLineControl.invalidate();
		_hLineControl.invalidate();
		_targetControl.invalidate();

		Matrix4x3 offsetMatrix = Matrix4x3::identity;

		offsetMatrix.translateX = (egoX - _sigX) + offsetMatrix.translateX;
		offsetMatrix.translateZ = ((egoZ - _sigZ) + offsetMatrix.translateZ);
		offsetMatrix.rotateY(_angXtoN * kMinusDegreesToRadians);

		int32 longitudeMinutes = _sigLngMin;
		float latitudeOffset = offsetMatrix.translateZ * kSecondsPerMillisecond;
		float longitudeSeconds = offsetMatrix.translateX * kSecondsPerMillisecond + _sigLngSec;

		if (longitudeSeconds < 0.0f) {
			longitudeSeconds = longitudeSeconds + kSixty;
			longitudeMinutes--;
		} else if (longitudeSeconds > kSixty) {
			longitudeSeconds = longitudeSeconds - kSixty;
			longitudeMinutes++;
		}

		float latitudeSeconds = latitudeOffset + _sigLatSec;
		int32 latitudeMinutes = _sigLatMin;

		if (latitudeSeconds < 0.0f) {
			latitudeSeconds = latitudeSeconds + kSixty;
			latitudeMinutes--;
		} else if (latitudeSeconds > kSixty) {
			latitudeSeconds = latitudeSeconds - kSixty;
			latitudeMinutes++;
		}

		_latitudeText.setText(Common::String::format("%02d\xB0%02d'%05.2f\"", _sigLatDeg, latitudeMinutes, (double)latitudeSeconds).c_str());
		_latitudeText.invalidate();
		_longitudeText.setText(Common::String::format("%02d\xB0%02d'%05.2f\"", _sigLngDeg, longitudeMinutes, (double)longitudeSeconds).c_str());
		_longitudeText.invalidate();
	}
}

} // End of namespace Gk3
