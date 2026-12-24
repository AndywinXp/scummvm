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

#include "common/debug.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim.h"
#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/config/config.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/camera.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/puzzle_scenes.h"
#include "gk3/game/scene.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/game/trigger.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/graphics/resource.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

enum {
	kVarSwordCount = 24,
	kVarTileRow = 25,
	kVarTileColumn = 26,
	kVarGabeRow = 27,
	kVarGabeColumn = 28,
	kVarMoveType = 29,
	kVarMoveCode = 30,
	kVarTileState = 31
};

const int32 ChessScene::kInitialBoard[ChessScene::kBoardSize] = {
	0, 0, 0, 2, 2, 0, 0, 0,
	0, 0, 2, 3, 3, 2, 0, 0,
	0, 2, 0, 0, 0, 0, 2, 0,
	2, 3, 0, 3, 3, 0, 3, 2,
	2, 3, 0, 3, 3, 0, 3, 2,
	0, 2, 0, 0, 0, 0, 2, 0,
	0, 0, 2, 3, 3, 2, 0, 0,
	0, 0, 0, 2, 2, 0, 0, 0
};

ChessScene::ChessScene() : Scene(), GNotifyTarget(), _tempTimer(nullptr), _animCount(0) {
	ClassInfo::registerObject("ChessScene", this);

	for (int i = 0; i < kSwordAnimCount; i++)
		_swordAnims[i] = 0;

	for (int i = 0; i < kBoardSize; i++)
		_board[i] = 0;
}

ChessScene::ChessScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _tempTimer(nullptr), _animCount(0) {
	ClassInfo::registerObject("ChessScene", this);

	for (int i = 0; i < kSwordAnimCount; i++)
		_swordAnims[i] = 0;

	for (int i = 0; i < kBoardSize; i++)
		_board[i] = 0;
}

ChessScene::~ChessScene() {
	ClassInfo::unregisterObject("ChessScene", this);
}

void *ChessScene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ChessScene", kInstanceKindHeap);
}

void ChessScene::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ChessScene::initClassInfo() {
	static const char *const parents[] = {"Scene", "GNotifyTarget"};

	return new ClassInfo("ChessScene", 3, 764, 500, reinterpret_cast<CreateInstanceFunction>(&ChessScene::createInstance), reinterpret_cast<PersistCallbackFunction>(&ChessScene::serializeFieldsCallback), nullptr, 2, parents);
}

ChessScene *ChessScene::createInstance() {
	return new ChessScene(0);
}

void ChessScene::serializeFieldsCallback(ChessScene *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ChessScene::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	_externalNotify.persistWithoutAutoSend(persist, "notify");
	persist->persistInstanceReference("pTempTimer", (void **)&_tempTimer, ClassInfo::findByName("Timer"));
	Persist::persistString(persist, "tempName", &_tempName);
	Persist::persistValue(persist, "animCount", &_animCount, &defaultZeroInt);

	for (int i = 0; i < 8; i++) {
		Common::String name = Common::String::format("currMap%d", i);

		persist->serializeIntVectorRange(name.c_str(), &_board[8 * i], &_board[8 * i + 8], 1);
	}
}

void ChessScene::onEvent(int eventId) {
	if (eventId == 1125 || eventId == 1127)
		destroySwordSprites();
	else if (eventId == 1126 || eventId == 1128)
		createSwordSprites();
}

void ChessScene::setupCamera() {
	g_engine->getApp()->getCamera()->setFov(getSceneData()->getDefaultFov());
}

void ChessScene::init() {
	createSwordSprites();
	_tempTimer = new Timer();
	_tempTimer->setParentToDefaultTimeSource();
	_animCount = 0;

	for (int i = 0; i < kBoardSize; i++)
		_board[i] = kInitialBoard[i];

	restart();
}

void ChessScene::shutdown() {
	destroySwordSprites();

	if (_tempTimer)
		delete _tempTimer;
}

void ChessScene::update(uint32 time) {
	Scene::update(time);
}

bool ChessScene::getBoardIndex(int row, int column, int *index, const char *function) {
	int value = 8 * row + column;

	if (value < 0 || value >= kBoardSize) {
		warning("ChessScene::%s(): board cell row %d column %d is out of range", function, row, column);
		return false;
	}

	*index = value;
	return true;
}

bool ChessScene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	bool handled = false;
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	int gabeRow = flagMgr->getGlobalIntVar(kVarGabeRow);
	int gabeColumn = flagMgr->getGlobalIntVar(kVarGabeColumn);
	Common::String name = *modelName;

	name.toLowercase();

	if (name.size() == 10 && scumm_strnicmp(name.c_str(), "te1floor", 8) == 0) {
		int column = (uint8)name[8] - 97;
		int row = (uint8)name[9] - 49;
		int index = 0;

		flagMgr->setGlobalIntVar(kVarTileRow, row);
		flagMgr->setGlobalIntVar(kVarTileColumn, column);

		if (getBoardIndex(row, column, &index, "onModelClick"))
			flagMgr->setGlobalIntVar(kVarTileState, _board[index]);
		else
			flagMgr->setGlobalIntVar(kVarTileState, 0);

		if (Gk3Engine::isDeveloperMode())
			debug("ChessScene::onModelClick(): clicked %d,%d", column, row);

		if (gabeRow >= 0) {
			int deltaX = column - gabeColumn;
			int deltaY = row - gabeRow;

			if (ABS(deltaX) > 2 || ABS(deltaY) > 2 || ABS(deltaX) + ABS(deltaY) > 3) {
				flagMgr->setGlobalIntVar(kVarMoveType, 0);
				return false;
			}

			flagMgr->setGlobalIntVar(kVarMoveCode, deltaY + deltaX + 4 * deltaY + 12);

			if (ABS(deltaY) + ABS(deltaX) != 3)
				flagMgr->setGlobalIntVar(kVarMoveType, 2);
			else
				flagMgr->setGlobalIntVar(kVarMoveType, 1);

			return false;
		}

		if (row == 0)
			flagMgr->setGlobalIntVar(kVarMoveType, 1);
		else
			flagMgr->setGlobalIntVar(kVarMoveType, 0);

		return false;
	}

	if (name.equalsIgnoreCase("te1tilefloor")) {
		ActionMgr *actionMgr = g_engine->getApp()->getActionMgr();

		if (gabeRow < 0) {
			actionMgr->startFloorClickAction(hitPosition);
		} else {
			if (gabeRow)
				flagMgr->setGlobalIntVar(kVarMoveType, 2);
			else
				flagMgr->setGlobalIntVar(kVarMoveType, 1);

			actionMgr->playAction(1037, 111, nullptr, true, false);
		}

		handled = true;
	} else {
		if (gabeRow < 0)
			return false;

		if (Gk3Engine::isDeveloperMode())
			debug("ChessScene::onModelClick(): -------Clicked on invalid model(%s).", modelName->c_str());

		g_engine->getApp()->getActionMgr()->playSheepScript("StartDialogue(\"1SERM44V51\",1);", false, nullptr);
		handled = true;
	}

	return handled;
}

bool ChessScene::onModelHover(const Point *point, const Common::String *modelName) {
	return false;
}

void ChessScene::onNotifyTarget(int code) {
	if (code == 1000) {
		g_engine->setSceneModelVisible(getSceneData()->getGraphicsScene(), _tempName.c_str(), 0);
		g_engine->getSoundMgr()->playSound2D(1, "te1trapdooropen", 100.0f, false, 10, nullptr);
	}
}

void ChessScene::restart() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	flagMgr->setGlobalIntVar(kVarGabeRow, -1);
	flagMgr->setGlobalIntVar(kVarGabeColumn, -1);
	flagMgr->setNounVerbCount(476, 333, 0);
	flagMgr->setNounVerbCount(477, 333, 0);
	flagMgr->setGlobalIntVar(kVarSwordCount, 0);
	flagMgr->setFlagFalse(184);

	Notify emptyNotify;

	g_engine->getApp()->getAnimator()->startAnimByName("Te1godoor", false, &emptyNotify, false, false, false);
	g_engine->getApp()->getAnimator()->stopAnimByName("Te1godoor", 0xFFFF, 0);
}

void ChessScene::callSceneFunction(Notify *notify, const char *name) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	int row = flagMgr->getGlobalIntVar(kVarGabeRow);
	int column = flagMgr->getGlobalIntVar(kVarGabeColumn);
	int sceneHandle = getSceneData()->getGraphicsScene();
	Common::String tileName = Common::String::format("te1floor%c%d", column + 97, row + 1);
	bool notifyConsumed = false;
	bool callBase = false;
	int swordCount = flagMgr->getGlobalIntVar(kVarSwordCount);
	int index = 0;

	if (scumm_stricmp(name, "restart") == 0) {
		restart();
		return;
	}

	if (scumm_stricmp(name, "centerMe") == 0) {
		flagMgr->setGlobalIntVar(kVarMoveCode, swordCount == 16 && column == 4 && row == 7);
	} else if (scumm_stricmp(name, "landed") == 0) {
		if (getBoardIndex(row, column, &index, "callSceneFunction")) {
			int32 *cell = &_board[index];

			if (*cell == 1) {
				Common::String animName = Common::String::format("Te1UnLight%d%d", column, row);
				const Notify *source = notify;
				Notify animNotify(source);

				g_engine->getApp()->getAnimator()->startAnimByName(animName.c_str(), false, &animNotify, false, false, false);
				g_engine->getSoundMgr()->playSound2D(1, "te1swordoff", 100.0f, false, 10, nullptr);
				swordCount++;
				notifyConsumed = true;
				*cell = 2;

				if (swordCount == 16)
					flagMgr->setFlagTrue(184);
			} else if (*cell == 2 || *cell == 3) {
				g_engine->setSceneModelVisible(sceneHandle, tileName.c_str(), 0);
				g_engine->getSoundMgr()->playSound2D(1, "te1trapdooropen", 100.0f, false, 10, nullptr);
				*cell = 4;
			} else if (*cell != 0) {
				callBase = true;
			}
		}
	} else if (scumm_stricmp(name, "badland") == 0) {
		g_engine->setSceneModelVisible(sceneHandle, tileName.c_str(), 0);
		g_engine->getSoundMgr()->playSound2D(1, "te1trapdooropen", 100.0f, false, 10, nullptr);

		if (getBoardIndex(row, column, &index, "callSceneFunction"))
			_board[index] = 4;
	} else if (scumm_stricmp(name, "takeoff") == 0) {
		if (getBoardIndex(row, column, &index, "callSceneFunction")) {
			int32 *cell = &_board[index];

			if (*cell == 0) {
				_tempTimer->setPeriod(750);
				_tempTimer->getNotify()->setTarget(getHandle());
				_tempTimer->getNotify()->setCode(1000);
				_tempTimer->start();
				_tempName = tileName;
				*cell = 4;
			} else if (*cell != 2) {
				callBase = true;
			}
		}
	} else if (scumm_stricmp(name, "reset") == 0) {
		for (int o = 0; o < 8; o++) {
			for (int k = 0; k < 8; k++) {
				int cellIndex = o + 8 * k;

				if (kInitialBoard[cellIndex] == 2)
					_board[cellIndex] = 1;
				else
					_board[cellIndex] = kInitialBoard[cellIndex];

				Common::String modelName = Common::String::format("te1floor%c%d", k + 97, o + 1);

				if (!g_engine->isSceneModelVisible(sceneHandle, modelName.c_str()))
					g_engine->setSceneModelVisible(sceneHandle, modelName.c_str(), 1);
			}
		}

		for (int i = 0; i < 16; i++) {
			Notify emptyNotify;

			g_engine->getApp()->getAnimator()->startAnim(_swordAnims[2 * i], false, &emptyNotify, false, false, false);
		}

		swordCount = 0;
		flagMgr->setFlagFalse(184);
	} else if (scumm_stricmp(name, "clearTiles") == 0) {
		for (int o = 0; o < 8; o++) {
			for (int k = 0; k < 8; k++) {
				int cellIndex = o + 8 * k;

				_board[cellIndex] = kInitialBoard[cellIndex];

				Common::String modelName = Common::String::format("te1floor%c%d", k + 97, o + 1);

				if (!g_engine->isSceneModelVisible(sceneHandle, modelName.c_str()))
					g_engine->setSceneModelVisible(sceneHandle, modelName.c_str(), 1);
			}
		}

		for (int i = 0; i < 16; i++) {
			Notify emptyNotify;

			g_engine->getApp()->getAnimator()->startAnim(_swordAnims[2 * i + 1], false, &emptyNotify, false, false, false);
		}

		swordCount = 0;
		flagMgr->setFlagFalse(184);
	} else if (scumm_stricmp(name, "fell") != 0) {
		if (scumm_stricmp(name, "hidecurrenttile") == 0)
			g_engine->setSceneModelVisible(sceneHandle, tileName.c_str(), 0);

		callBase = true;
	}

	if (callBase)
		Scene::callSceneFunction(notify, name);
	else if (notify && !notifyConsumed && Notify::isValid(notify))
		g_engine->postNotify(notify);

	flagMgr->setGlobalIntVar(kVarSwordCount, swordCount);
}

void ChessScene::addSwordTileSprites(int row, int column) {
	Common::String lightName = Common::String::format("Te1Light%d%d", column, row);
	Common::String unLightName = Common::String::format("Te1UnLight%d%d", column, row);
	Common::String modelName = Common::String::format("te1floor%c%d", column + 97, row + 1);
	int parity = (row + column) % 2;
	int sceneHandle = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();
	int glowTexture;

	if (parity)
		glowTexture = g_engine->loadTexture("te1swordw_glow", 0, 1, 2);
	else
		glowTexture = g_engine->loadTexture("te1swordb_glow", 0, 1, 2);

	int lightAnim = g_engine->createAnim(lightName.c_str(), -1);

	g_engine->addAnimSceneTexture(lightAnim, 0, sceneHandle, modelName.c_str(), glowTexture);
	g_engine->setAnimNumFrames(lightAnim, 2);

	int plainTexture;

	if (parity)
		plainTexture = g_engine->loadTexture("te1swordw", 0, 1, 2);
	else
		plainTexture = g_engine->loadTexture("te1swordb", 0, 1, 2);

	int unLightAnim = g_engine->createAnim(unLightName.c_str(), -1);

	g_engine->addAnimSceneTexture(unLightAnim, 0, sceneHandle, modelName.c_str(), plainTexture);
	g_engine->setAnimNumFrames(unLightAnim, 2);

	_swordAnims[2 * _animCount] = lightAnim;
	_swordAnims[2 * _animCount + 1] = unLightAnim;
	_animCount++;
}

void ChessScene::createSwordSprites() {
	_animCount = 0;

	for (int o = 0; o < 8; o++) {
		for (int k = 0; k < 8; k++) {
			if (kInitialBoard[o + 8 * k] == 2)
				addSwordTileSprites(o, k);
		}
	}
}

void ChessScene::destroySwordSprites() {
	for (int i = 0; i < kSwordAnimCount; i++) {
		int handle = _swordAnims[i];

		if (handle) {
			g_engine->unlockAnim(handle);
			g_engine->unloadAnimIfUnlocked(handle);
			g_engine->getAnimTable()->destroy(g_engine->getAnim(handle));
		}
	}

	for (int i = 0; i < kSwordAnimCount; i++)
		_swordAnims[i] = 0;

	_animCount = 0;
}

static const float kMinusDegreesToRadians = -0.017453292f;
static const float kSecondsPerMillisecond = 0.001f;
static const float kSixty = 60.0f;

CoordinateDeviceScene::CoordinateDeviceScene() : Scene(), GNotifyTarget(), _turnOnOffTimer(0), _turnOnOffState(0), _playSheep(false), _cornerHeight(0), _cornerWidth(0), _mapWidth(0), _targetWidth(0), _textStartWidth(0), _latHeight(0), _lngHeight(0), _sigLatDeg(0), _sigLngDeg(0), _sigLatMin(0), _sigLngMin(0), _mapOriginXPct(0.0f), _mapOriginYPct(0.0f), _sigLatSec(0.0f), _sigLngSec(0.0f), _angXtoN(0.0f), _worldWidth(0.0f), _sigX(0.0f), _sigZ(0.0f), _lastUpdate(0), _trap(nullptr) {
	ClassInfo::registerObject("CoordinateDeviceScene", this);
}

CoordinateDeviceScene::CoordinateDeviceScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _mapControl(dynamicCtor), _vLineControl(dynamicCtor), _hLineControl(dynamicCtor), _targetControl(dynamicCtor), _powerButton(dynamicCtor), _turnOnOffTimer(0), _turnOnOffState(0), _playSheep(false), _latitudeText(dynamicCtor), _longitudeText(dynamicCtor), _cornerHeight(0), _cornerWidth(0), _mapWidth(0), _targetWidth(0), _textStartWidth(0), _latHeight(0), _lngHeight(0), _sigLatDeg(0), _sigLngDeg(0), _sigLatMin(0), _sigLngMin(0), _mapOriginXPct(0.0f), _mapOriginYPct(0.0f), _sigLatSec(0.0f), _sigLngSec(0.0f), _angXtoN(0.0f), _worldWidth(0.0f), _sigX(0.0f), _sigZ(0.0f), _lastUpdate(0), _trap(nullptr) {
	ClassInfo::registerObject("CoordinateDeviceScene", this);
}

CoordinateDeviceScene::~CoordinateDeviceScene() {
	ClassInfo::unregisterObject("CoordinateDeviceScene", this);

	delete _trap;
}

void *CoordinateDeviceScene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CoordinateDeviceScene", kInstanceKindHeap);
}

void CoordinateDeviceScene::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *CoordinateDeviceScene::initClassInfo() {
	static const char *const parents[] = {"Scene", "GNotifyTarget"};

	return new ClassInfo("CoordinateDeviceScene", 4, 1072, 500, reinterpret_cast<CreateInstanceFunction>(&CoordinateDeviceScene::createInstance), reinterpret_cast<PersistCallbackFunction>(&CoordinateDeviceScene::serializeFieldsCallback), nullptr, 2, parents);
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
		if (g_engine->isChineseBuild() || !_mapControl.isVisible()) {
			showMap();
			g_engine->getApp()->getFlagMgr()->setFlagFalse(183);
			_turnOnOffState = 1;
			_turnOnOffTimer = g_engine->getTime() + 1000;
		}
	} else if (scumm_strnicmp(name, "Off", 3) == 0) {
		if (g_engine->isChineseBuild() || _vLineControl.isVisible()) {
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
	if (g_engine->isChineseBuild())
		return;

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

		matrix.translateX = chopAdd(egoX, matrix.translateX);
		matrix.translateZ = chopAdd(egoZ, matrix.translateZ);
		matrix.rotateY(chopMul(_angXtoN, kMinusDegreesToRadians));

		float mapWidth = (float)_mapWidth;
		float scale = chopDiv(_mapWidth, _worldWidth);
		int32 xOffset = (int32)chopMul(mapWidth, _mapOriginXPct) + (int32)chopMul(matrix.translateX, scale);
		int32 yOffset = _mapWidth - (int32)chopMul(mapWidth, _mapOriginYPct) - (int32)chopMul(matrix.translateZ, scale);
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

		offsetMatrix.translateX = chopAdd(chopSub(egoX, _sigX), offsetMatrix.translateX);
		offsetMatrix.translateZ = chopAdd(chopSub(egoZ, _sigZ), offsetMatrix.translateZ);
		offsetMatrix.rotateY(chopMul(_angXtoN, kMinusDegreesToRadians));

		int32 longitudeMinutes = _sigLngMin;
		float latitudeOffset = chopMul(offsetMatrix.translateZ, kSecondsPerMillisecond);
		float longitudeSeconds = chopAdd(chopMul(offsetMatrix.translateX, kSecondsPerMillisecond), _sigLngSec);

		if (longitudeSeconds < 0.0f) {
			longitudeSeconds = chopAdd(longitudeSeconds, kSixty);
			longitudeMinutes--;
		} else if (longitudeSeconds > kSixty) {
			longitudeSeconds = chopSub(longitudeSeconds, kSixty);
			longitudeMinutes++;
		}

		float latitudeSeconds = chopAdd(latitudeOffset, _sigLatSec);
		int32 latitudeMinutes = _sigLatMin;

		if (latitudeSeconds < 0.0f) {
			latitudeSeconds = chopAdd(latitudeSeconds, kSixty);
			latitudeMinutes--;
		} else if (latitudeSeconds > kSixty) {
			latitudeSeconds = chopSub(latitudeSeconds, kSixty);
			latitudeMinutes++;
		}

		_latitudeText.setText(Common::String::format("%02d\xB0%02d'%05.2f\"", _sigLatDeg, latitudeMinutes, (double)latitudeSeconds).c_str());
		_latitudeText.invalidate();
		_longitudeText.setText(Common::String::format("%02d\xB0%02d'%05.2f\"", _sigLngDeg, longitudeMinutes, (double)longitudeSeconds).c_str());
		_longitudeText.invalidate();
	}
}

static const float kTwoPi = 6.2831855f;
static const float kPi = 3.1415927f;
static const float kRadiansToDegrees = 57.295776f;
static const float kDegreesToRadians = 0.017453292f;
static const float kRingBlocksPerRadian = 3.8197186f;
static const float kRingLandingRadius = 775.0f;
static const float kPendulumGrabSwingStep = 0.034906585f;
static const float kAltarJumpAngle = 1.3f;
static const float kPendulumDecelFactor = 0.0001f;
static const float kCycleBlockFraction = 0.041666668f;
static const float kHighSwingAngle = 6.195919f;
static const float kSwingArcMargin = 0.52359879f;
static const float kLowSwingAngle = 3.0543263f;
static const float kPendulumHeight = 2009.51f;
static const float kJumpAngularStep = 0.2617994f;
static const float kWeightSmall = 0.32f;
static const float kWeightMedium = 0.8f;
static const float kWeightLarge = 1.12f;

CircleScene::CircleScene() : Scene(), GNotifyTarget(), _gabeState(0), _lastState(0), _currState(0), _predState(0), _tempTimer(nullptr), _onPendAnim(nullptr), _offPendAnim(nullptr), _actionLock(nullptr), _pendulum(0), _gabe(0), _gabePend(0), _normPend(0), _lastUpdate(0), _startCycle(0), _lastTime(0), _currTarget(0), _predTarget(0), _tgtBlock(0), _timeDelta(0), _gabeBlock(0), _angRamp(0), _frame(0), _pendOn(false), _gabeWillHit(false), _gabeWillGrab(false), _gabeWasHit(false), _high(false), _canFall(false), _timeLeft(0), _startTime(0), _startJumpRingTime(0), _nextUpdate(0), _pendAngle(0.0f), _pendSpd(0.0f), _pendHeight(0.0f), _floorRot(0.0f), _floorDelta(0.0f), _pendMult(0.0f), _pendInit(0.0f), _pendSwing(0.0f), _gabeHt(0.0f), _predRot(0.0f), _predAng(0.0f), _highDSStart(0.0f), _highDSEnd(0.0f), _lowUSStart(0.0f), _lowUSEnd(0.0f), _lowDSStart(0.0f), _lowDSEnd(0.0f), _highUSStart(0.0f), _highUSEnd(0.0f), _startSafe(0.0f), _endSafe(0.0f), _landDist(0.0f), _pendDecel(0.0f), _gabeAngV(0.0f), _totAng(0.0f) {
	ClassInfo::registerObject("CircleScene", this);

	for (int i = 0; i < kBlockCount; i++)
		_blocks[i] = 0;
}

CircleScene::CircleScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _gabeState(0), _lastState(0), _currState(0), _predState(0), _tempTimer(nullptr), _onPendAnim(nullptr), _offPendAnim(nullptr), _actionLock(nullptr), _pendulum(0), _gabe(0), _gabePend(0), _normPend(0), _lastUpdate(0), _startCycle(0), _lastTime(0), _currTarget(0), _predTarget(0), _tgtBlock(0), _timeDelta(0), _gabeBlock(0), _angRamp(0), _frame(0), _pendOn(false), _gabeWillHit(false), _gabeWillGrab(false), _gabeWasHit(false), _high(false), _canFall(false), _timeLeft(0), _startTime(0), _startJumpRingTime(0), _nextUpdate(0), _pendAngle(0.0f), _pendSpd(0.0f), _pendHeight(0.0f), _floorRot(0.0f), _floorDelta(0.0f), _pendMult(0.0f), _pendInit(0.0f), _pendSwing(0.0f), _gabeHt(0.0f), _predRot(0.0f), _predAng(0.0f), _highDSStart(0.0f), _highDSEnd(0.0f), _lowUSStart(0.0f), _lowUSEnd(0.0f), _lowDSStart(0.0f), _lowDSEnd(0.0f), _highUSStart(0.0f), _highUSEnd(0.0f), _startSafe(0.0f), _endSafe(0.0f), _landDist(0.0f), _pendDecel(0.0f), _gabeAngV(0.0f), _totAng(0.0f) {
	ClassInfo::registerObject("CircleScene", this);

	for (int i = 0; i < kBlockCount; i++)
		_blocks[i] = 0;
}

CircleScene::~CircleScene() {
	ClassInfo::unregisterObject("CircleScene", this);

	delete _actionLock;
}

void *CircleScene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CircleScene", kInstanceKindHeap);
}

void CircleScene::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *CircleScene::initClassInfo() {
	static const char *const parents[] = {"Scene", "GNotifyTarget"};

	return new ClassInfo("CircleScene", 6, 656, 500, reinterpret_cast<CreateInstanceFunction>(&CircleScene::createInstance), reinterpret_cast<PersistCallbackFunction>(&CircleScene::serializeFieldsCallback), nullptr, 2, parents);
}

CircleScene *CircleScene::createInstance() {
	return new CircleScene(0);
}

void CircleScene::serializeFieldsCallback(CircleScene *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CircleScene::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;
	const bool defaultFalse = false;
	const int defaultGabeState = 0;
	const int defaultSwingState = 0;
	void *const defaultAnimRefNone = nullptr;
	const int defaultModelRef = 0;

	Persist::persistValue(persist, "gabeBlock", &_gabeBlock, &defaultZeroInt);
	persist->persistGabeStateText("gabeState", &_gabeState, &defaultGabeState);
	persist->persistSwingText("mLastState", &_lastState, &defaultSwingState);
	persist->persistSwingText("mCurrState", &_currState, &defaultSwingState);
	persist->persistSwingText("mPredState", &_predState, &defaultSwingState);
	persist->persistInstanceReference("mpTempTimer", (void **)&_tempTimer, ClassInfo::findByName("Timer"));
	persist->persistAnimRefText("onPendAnim", (void **)&_onPendAnim, &defaultAnimRefNone);
	persist->persistAnimRefText("offPendAnim", (void **)&_offPendAnim, &defaultAnimRefNone);
	persist->persistModelHandleRange("mBlocks", _blocks, _blocks + kBlockCount, 1);
	persist->persistModelHandle("mPendulum", &_pendulum, &defaultModelRef);
	persist->persistModelHandle("mGabe", &_gabe, &defaultModelRef);
	persist->persistModelHandle("mGabePend", &_gabePend, &defaultModelRef);
	persist->persistModelHandle("mNormPend", &_normPend, &defaultModelRef);
	Persist::persistValue(persist, "lastUpdate", &_lastUpdate, &defaultZeroUnsigned);
	Persist::persistValue(persist, "startCycle", &_startCycle, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mLastTime", &_lastTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mCurrTarget", &_currTarget, &defaultZeroInt);
	Persist::persistValue(persist, "mPredTarget", &_predTarget, &defaultZeroInt);
	Persist::persistValue(persist, "tgtBlock", &_tgtBlock, &defaultZeroInt);
	Persist::persistValue(persist, "mTimeDelta", &_timeDelta, &defaultZeroUnsigned);
	Persist::persistValue(persist, "angRamp", &_angRamp, &defaultZeroInt);
	Persist::persistValue(persist, "mFrame", &_frame, &defaultZeroInt);
	Persist::persistBool(persist, "pendOn", &_pendOn, &defaultFalse);
	Persist::persistBool(persist, "mGabeWillHit", &_gabeWillHit, &defaultFalse);
	Persist::persistBool(persist, "mGabeWillGrab", &_gabeWillGrab, &defaultFalse);
	Persist::persistBool(persist, "mGabeWasHit", &_gabeWasHit);
	Persist::persistBool(persist, "mHigh", &_high);
	Persist::persistBool(persist, "mCanFall", &_canFall);
	Persist::persistValue(persist, "timeleft", &_timeLeft);
	Persist::persistValue(persist, "starttime", &_startTime);
	Persist::persistValue(persist, "startJumpRingTime", &_startJumpRingTime);
	Persist::persistValue(persist, "nextUpdate", &_nextUpdate);
	Persist::persistValue(persist, "mPendAngle", &_pendAngle);
	Persist::persistValue(persist, "mPendSpd", &_pendSpd);
	Persist::persistValue(persist, "mPendHeight", &_pendHeight);
	Persist::persistValue(persist, "mFloorRot", &_floorRot);
	Persist::persistValue(persist, "mFloorDelta", &_floorDelta);
	Persist::persistValue(persist, "mPendMult", &_pendMult);
	Persist::persistValue(persist, "mPendInit", &_pendInit);
	Persist::persistValue(persist, "mPendSwing", &_pendSwing);
	Persist::persistValue(persist, "gabeHt", &_gabeHt);
	Persist::persistValue(persist, "mPredRot", &_predRot);
	Persist::persistValue(persist, "mPredAng", &_predAng);
	Persist::persistValue(persist, "highDSstart", &_highDSStart, &defaultZeroFloat);
	Persist::persistValue(persist, "highDSend", &_highDSEnd, &defaultZeroFloat);
	Persist::persistValue(persist, "lowUSstart", &_lowUSStart, &defaultZeroFloat);
	Persist::persistValue(persist, "lowUSend", &_lowUSEnd, &defaultZeroFloat);
	Persist::persistValue(persist, "lowDSstart", &_lowDSStart, &defaultZeroFloat);
	Persist::persistValue(persist, "lowDSend", &_lowDSEnd, &defaultZeroFloat);
	Persist::persistValue(persist, "highUSstart", &_highUSStart, &defaultZeroFloat);
	Persist::persistValue(persist, "highUSend", &_highUSEnd, &defaultZeroFloat);
	Persist::persistValue(persist, "startSafe", &_startSafe, &defaultZeroFloat);
	Persist::persistValue(persist, "endSafe", &_endSafe, &defaultZeroFloat);
	Persist::persistValue(persist, "landDist", &_landDist, &defaultZeroFloat);
	Persist::persistValue(persist, "pendDecel", &_pendDecel, &defaultZeroFloat);
	Persist::persistValue(persist, "gabeAngV", &_gabeAngV, &defaultZeroFloat);
	Persist::persistValue(persist, "totang", &_totAng, &defaultZeroFloat);

	if (!persist->isSaving())
		ActionMgr::resetLock(&_actionLock, nullptr);
}

void CircleScene::setupCamera() {
}

void CircleScene::init() {
	_gabeState = 0;
	restart();
	g_engine->getApp()->getFlagMgr()->setFlagFalse(14);
	_tempTimer = new Timer();
	_tempTimer->setParentToDefaultTimeSource();
	ActionMgr::resetLock(&_actionLock, nullptr);
}

void CircleScene::shutdown() {
	if (!_actionLock)
		ActionMgr::resetLock(&_actionLock, nullptr);

	_tempTimer->destroy();
}

void CircleScene::callSceneFunction(Notify *notify, const char *name) {
	if (scumm_stricmp(name, "restart") == 0)
		restart();
}

bool CircleScene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	bool handled;

	switch (_gabeState) {
	case 0:
		handled = clickWhileAtEntry(modelName->c_str());
		break;
	case 1:
		handled = clickWhileOnRing(modelName->c_str());
		break;
	case 2:
		handled = clickWhileOnPendulum(modelName->c_str());
		break;
	case 3:
		handled = clickWhileOnPillar(modelName->c_str());
		break;
	default:
		return false;
	}

	if (handled)
		return true;

	return false;
}

bool CircleScene::onModelHover(const Point *point, const Common::String *modelName) {
	bool handled;

	switch (_gabeState) {
	case 0:
		handled = hoverAtEntry(modelName->c_str());
		break;
	case 1:
		handled = hoverOnRing(modelName->c_str());
		break;
	case 2:
		handled = hoverOnPendulum(modelName->c_str());
		break;
	case 3:
		handled = hoverOnPillar(modelName->c_str());
		break;
	default:
		return false;
	}

	if (handled)
		return true;

	return false;
}

void CircleScene::update(uint32 time) {
	if (_lastTime && _canFall && _onPendAnim && _offPendAnim) {
		_onPendAnim->advance(time - _lastTime, 0);
		_offPendAnim->advance(time - _lastTime, 0);
	}

	_lastTime = time;
	Scene::update(time);

	if (_lastUpdate == 0) {
		Matrix4x3 matrix = Matrix4x3::identity;

		g_engine->getModelTransform(_pendulum, &matrix, -1);
		matrix.translateY = -_pendHeight + matrix.translateY;
		matrix.rotateZ(_pendAngle);
		matrix.translateY = _pendHeight + matrix.translateY;
		g_engine->setModelTransform(_pendulum, &matrix, -1);
		_lastUpdate = time;
		_startCycle = time;
		_nextUpdate = time + _timeDelta;
		return;
	}

	if (time <= _nextUpdate)
		return;

	uint32 stepEnd = _timeDelta + _lastUpdate;

	if (stepEnd > time)
		return;

	while (true) {
		uint32 stepLength;

		if (_timeDelta <= time - stepEnd || time == stepEnd)
			stepLength = _timeDelta;
		else
			stepLength = time - stepEnd;

		uint32 elapsed = stepEnd - _lastUpdate;
		Matrix4x3 matrix = Matrix4x3::identity;
		float stepAngle = chopMul((double)elapsed, _floorDelta);

		_floorRot = chopAdd(stepAngle, _floorRot);
		_predRot = chopAdd(stepAngle, _predRot);

		if (_floorRot > kTwoPi)
			_floorRot = chopSub(_floorRot, kTwoPi);

		if (_predRot > kTwoPi)
			_predRot = chopSub(_predRot, kTwoPi);

		for (int i = 0; i < kBlockCount; i++) {
			g_engine->getModelTransform(_blocks[i], &matrix, -1);
			matrix.rotateY(stepAngle);
			g_engine->setModelTransform(_blocks[i], &matrix, -1);
		}

		if (_gabeState == 1 || _gabeState == 6 || _gabeState == 8 || _gabeState == 9) {
			Matrix4x3 micMatrix = Matrix4x3::identity;
			Matrix4x3 bloodMatrix = Matrix4x3::identity;

			g_engine->getModelTransform(_gabe, &matrix, -1);

			int micModel = g_engine->findOrCreateModelHandle("gabmic", -1, 0);

			g_engine->getModelTransform(micModel, &micMatrix, -1);

			int bloodModel = g_engine->findOrCreateModelHandle("groundblood", -1, 0);

			g_engine->getModelTransform(bloodModel, &bloodMatrix, -1);

			if (_timeLeft != 0) {
				uint32 timeLeft = (uint32)_timeLeft;
				uint32 step = elapsed < timeLeft ? elapsed : timeLeft;
				uint32 start = 800 - timeLeft;
				uint32 end = step - timeLeft + 800;
				float weight;

				if (end <= 66) {
					weight = kWeightSmall;
				} else if (end <= 198) {
					if (start >= 66)
						weight = kWeightMedium;
					else
						weight = chopDiv(chopAdd(chopMul(66 - start, kWeightSmall), chopMul(end - 66, kWeightMedium)), (int32)step);
				} else if (start > 198) {
					weight = kWeightLarge;
				} else if (start >= 66) {
					weight = chopDiv(chopAdd(chopMul(198 - start, kWeightMedium), chopMul(end - 198, kWeightLarge)), (int32)step);
				} else {
					weight = chopDiv(chopAdd(chopAdd(chopMul(start - end + step + 132, kWeightMedium), chopMul(66 - start, kWeightSmall)), chopMul(end - 198, kWeightLarge)), (int32)step);
				}

				_angRamp++;

				float ramped = chopMul(chopMul((double)step, _gabeAngV), weight);

				_totAng = chopAdd(ramped, _totAng);
				matrix.rotateY(chopAdd(ramped, stepAngle));
				micMatrix.rotateY(chopAdd(ramped, stepAngle));
				bloodMatrix.rotateY(chopAdd(ramped, stepAngle));
				_timeLeft -= (int32)step;

				if (_timeLeft == 0) {
					_angRamp = 0;
					_gabeBlock = _tgtBlock;
					_totAng = 0.0f;

					if (_gabeWillHit)
						killGabeByPendulum();
					else if (_gabeWillGrab)
						grabPendulum();
				}
			} else {
				matrix.rotateY(stepAngle);
				micMatrix.rotateY(stepAngle);
				bloodMatrix.rotateY(stepAngle);
			}

			g_engine->setModelTransform(_gabe, &matrix, -1);
			g_engine->setModelTransform(micModel, &micMatrix, -1);
			g_engine->setModelTransform(bloodModel, &micMatrix, -1);
		}

		updatePendulum(stepEnd);
		_lastUpdate = stepEnd;
		_nextUpdate = _timeDelta + stepEnd;
		stepEnd += stepLength;

		if (stepEnd > time)
			break;
	}
}

void CircleScene::updatePendulum(uint32 time) {
	if (!_pendOn)
		return;

	uint32 elapsed = time - _startCycle;
	float phase = chopMul((double)elapsed, _pendMult);

	while (phase < -kTwoPi)
		phase = chopAdd(phase, kTwoPi);

	while (phase > kTwoPi)
		phase = chopSub(phase, kTwoPi);

	float swung = chopMul(cos((double)phase), _pendSwing);

	_pendSpd = chopSub(swung, _pendAngle);
	_pendAngle = swung;

	if (_gabeState == 5)
		return;

	Matrix4x3 matrix = Matrix4x3::identity;

	g_engine->getModelTransform(_pendulum, &matrix, -1);
	matrix.translateY = chopAdd(-_pendHeight, matrix.translateY);
	matrix.rotateZ(_pendSpd);
	matrix.translateY = chopAdd(_pendHeight, matrix.translateY);
	g_engine->setModelTransform(_pendulum, &matrix, -1);

	matrix = Matrix4x3::identity;

	float swingX = chopMul(sin((double)_pendAngle), _pendHeight);
	float swingY = chopMul(chopSub(1.0, cos((double)_pendAngle)), _pendHeight);

	matrix.translateX = chopAdd(matrix.translateX, swingX);
	matrix.translateY = chopAdd(matrix.translateY, swingY);
	g_engine->setModelTransform(g_engine->findOrCreateModelHandle("sound_bit", -1, 0), &matrix, -1);

	if (_gabeState == 1) {
		int side = 0;

		_lastState = _currState;
		classifyPendulumPhase(phase, &_currState, &side);

		int ringBlock = (int)chopMul(_floorRot, kRingBlocksPerRadian);

		if (side == 1)
			_currTarget = (29 - ringBlock) % 24;
		else if (side == 2)
			_currTarget = (41 - ringBlock) % 24;
		else
			_currTarget = -1;

		if (_currState == 2) {
			_currTarget = (_currTarget + 23) % 24;

			if (_lastState != 2)
				checkDownswingHit(_currTarget);
		} else if (_currState == 1) {
			if (_lastState != 1)
				checkUpswingHit(_currTarget);
		}

		float predicted = Gk3Engine::wrapAngleTwoPi(chopAdd(chopMul(_pendMult, 1000.0f), phase));

		classifyPendulumPhase(predicted, &_predState, &side);

		int predictedBlock = (int)chopMul(_predRot, kRingBlocksPerRadian);

		if (side == 1)
			_predTarget = (29 - predictedBlock) % 24;
		else if (side == 2)
			_predTarget = (41 - predictedBlock) % 24;
		else
			_predTarget = -1;
	}

	invalidateHotSpot();
}

void CircleScene::classifyPendulumPhase(float phase, int *state, int *side) {
	*state = 0;
	*side = 0;

	bool wrapped = _highDSStart > _highDSEnd;
	bool inHighDS;

	if (wrapped)
		inHighDS = phase < _highDSEnd || phase > _highDSStart;
	else
		inHighDS = phase < _highDSEnd && phase > _highDSStart;

	if (inHighDS) {
		*state = 2;
		*side = 1;
	} else if (phase > _lowUSStart && phase < _lowUSEnd) {
		*state = 1;
		*side = 2;
	} else if (phase > _lowDSStart && phase < _lowDSEnd) {
		*state = 2;
		*side = 2;
	} else if (wrapped) {
		if (phase > _highUSStart && phase < _highUSEnd) {
			*state = 1;
			*side = 1;
		}
	} else if (phase > _highUSStart || phase < _highUSEnd) {
		*state = 1;
		*side = 1;
	}
}

void CircleScene::checkUpswingHit(int block) {
	if (!_gabeWasHit) {
		if (_gabeBlock == _tgtBlock && _gabeBlock == block)
			killGabeByPendulum();
	}
}

void CircleScene::checkDownswingHit(int block) {
	if (!_gabeWasHit) {
		if (_gabeBlock == _tgtBlock && _gabeBlock == block)
			killGabeByPendulum();
	}
}

void CircleScene::killGabeByPendulum() {
	CameraAngleMgr *cameraAngleMgr = g_engine->getApp()->getCameraAngleMgr();

	if (_pendAngle <= 0.0f)
		cameraAngleMgr->cutTo("KILL_LOW", false, true);
	else
		cameraAngleMgr->cutTo("KILL_HIGH", false, true);

	_timeLeft = 0;
	_gabeWillHit = false;
	_gabeWillGrab = false;
	_gabeWasHit = true;
	_gabeState = 5;

	Notify scriptNotify(getHandle(), 0);

	g_engine->getApp()->getCamera()->setForceCameraCuts(true);
	g_engine->setModelVisible(_pendulum, false);
	g_engine->setModelVisible(g_engine->findOrCreateModelHandle("te3_pendulum_center", -1, 0), true);

	Common::String script = "StartDialogue(\"1regj67q81\",1);";

	if (_pendAngle <= 0.0f) {
		if (_currState == 1)
			script += "wait StartAnimation(\"GabTE3PnFtL\");";
		else
			script += "wait StartAnimation(\"GabTE3PnBkL\");";
	} else if (_currState == 1) {
		script += "wait StartAnimation(\"GabTE3PnFtH\");";
	} else {
		script += "wait StartAnimation(\"GabTE3PnBkH\");";
	}

	g_engine->getApp()->getActionMgr()->playSheepScript(script.c_str(), false, &scriptNotify);
}

void CircleScene::grabPendulum() {
	if (_pendAngle <= 0.0f)
		g_engine->getApp()->getCameraAngleMgr()->cutTo("KILL_LOW", false, true);
	else
		g_engine->getApp()->getCameraAngleMgr()->cutTo("KILL_HIGH", false, true);

	_timeLeft = 0;
	_gabeWillHit = false;
	_gabeWillGrab = false;
	_gabeState = 2;
	_gabeBlock = -3;
	_tgtBlock = -3;

	Matrix4x3 matrix = Matrix4x3::identity;

	g_engine->getModelTransform(_pendulum, &matrix, -1);
	_pendSwing = chopSub(_pendSwing, kPendulumGrabSwingStep);
	g_engine->setModelVisible(_normPend, false);
	g_engine->setModelVisible(_gabePend, true);
	g_engine->setModelVisible(_gabe, false);
	g_engine->setModelVisible(g_engine->findOrCreateModelHandle("gabmic", -1, 0), false);

	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	if (!flagMgr->isFlagSet(15)) {
		g_engine->getApp()->getScoreMgr()->increaseScore(371);
		flagMgr->setFlagTrue(15);
	}

	_pendulum = _gabePend;

	if ((_pendAngle < 0.0f && _high) || (_pendAngle > 0.0f && !_high)) {
		matrix.translateY = chopAdd(-_pendHeight, matrix.translateY);
		matrix.rotateZ(-_pendAngle);
		matrix.rotateY(kPi);
		matrix.rotateZ(_pendAngle);
		matrix.translateY = chopAdd(_pendHeight, matrix.translateY);
		_high = !_high;
	}

	g_engine->setModelTransform(_pendulum, &matrix, -1);
	_tempTimer->setPeriod(2000);
	_tempTimer->getNotify()->setTarget(getHandle());
	_tempTimer->getNotify()->setCode(2);
	_tempTimer->start();
	g_engine->loadAnimHandle("GabeFallDeath", -1, 1);
	g_engine->loadAnimHandle("GabTE3LndOnPillar", -1, 1);
	_offPendAnim->touch();
}

void CircleScene::finishJumpToAltar() {
	Matrix4x3 matrix = Matrix4x3::identity;

	g_engine->getModelTransform(_pendulum, &matrix, -1);
	g_engine->setModelVisible(_gabePend, false);
	g_engine->setModelVisible(_normPend, true);
	g_engine->setModelVisible(_gabe, true);
	g_engine->setModelVisible(g_engine->findOrCreateModelHandle("gabmic", -1, 0), true);
	_pendulum = _normPend;
	g_engine->setModelTransform(_normPend, &matrix, -1);

	float angleDegrees = chopMul(_pendAngle, kRadiansToDegrees);
	Actor *ego = getEgo();
	Position *fallReference = Gk3Engine::getPositionByName("gabe_fall_reference");

	if (!fallReference) {
		warning("CircleScene::finishJumpToAltar(): scene position 'gabe_fall_reference' does not exist");
		return;
	}

	Vec3 position;

	position.x = matrix.translateX;
	position.y = fallReference->getPosition().y;
	position.z = matrix.translateZ;

	float heading;

	if (_pendSpd > 0.0f)
		heading = kAltarJumpAngle;
	else
		heading = -kAltarJumpAngle;

	if (ego)
		ego->getWalkerMgr()->setPositionAndHeading(position, heading);

	if (-_landDist > angleDegrees || angleDegrees > _landDist) {
		g_engine->getApp()->getCameraAngleMgr()->cutTo("FALL_DOWN", false, true);

		Notify fallNotify(getHandle(), 1);

		ActionMgr::resetLock(&_actionLock, new StateLock(1));
		g_engine->getApp()->getAnimator()->startAnimByName("GabeFallDeath", false, &fallNotify, true, false, false);
		_gabeState = 4;
	} else {
		Position *altarStand = Gk3Engine::getPositionByName("ALTAR_STAND");

		if (ego && altarStand)
			ego->getWalkerMgr()->setPositionAndHeading(altarStand->getPosition(), altarStand->getHeading());

		_canFall = false;
		g_engine->getApp()->getCameraAngleMgr()->cutTo("ALTAR_UP", false, true);
		_pendOn = false;

		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

		_gabeState = 3;
		_timeLeft = 0;
		_pendSwing = 0.0f;

		if (!flagMgr->isFlagSet(16)) {
			g_engine->getApp()->getScoreMgr()->increaseScore(372);
			flagMgr->setFlagTrue(16);
		}

		flagMgr->setFlagTrue(14);
		g_engine->getApp()->getActionMgr()->playSheepFunction("te3", "GabeOnPillar$", false, nullptr);
	}
}

void CircleScene::onNotifyTarget(int code) {
	if (code <= 8) {
		if (code != 8) {
			switch (code) {
			case 0: {
				_gabeState = 6;
				g_engine->setModelVisible(_pendulum, true);
				g_engine->setModelVisible(g_engine->findOrCreateModelHandle("te3_pendulum_center", -1, 0), false);
				g_engine->getApp()->getCamera()->setForceCameraCuts(false);

				if (_pendAngle <= 0.0f)
					g_engine->getApp()->getCameraAngleMgr()->cutTo("AFTERKILL_LOW", false, true);
				else
					g_engine->getApp()->getCameraAngleMgr()->cutTo("AFTERKILL_HIGH", false, true);

				_tempTimer->setPeriod(2000);
				_tempTimer->getNotify()->setTarget(getHandle());
				_tempTimer->getNotify()->setCode(1);
				_tempTimer->start();
				ActionMgr::resetLock(&_actionLock, new StateLock(1));
				break;
			}
			case 1:
				_tempTimer->stop();

				if (!g_engine->isChineseBuild())
					g_engine->getApp()->getActionMgr()->releaseSkipLock();

				ActionMgr::resetLock(&_actionLock, nullptr);
				g_engine->getApp()->getActionMgr()->playSheepFunction("te3", "die$", false, nullptr);
				break;
			case 2:
				_tempTimer->stop();
				g_engine->getApp()->getCamera()->setForceCameraCuts(true);
				g_engine->getApp()->getCameraAngleMgr()->cutTo("LONG_ALTAR", false, true);
				break;
			case 6:
				landOnRingFromEntry();
				break;
			case 7:
				_gabeState = 1;
				break;
			default:
				break;
			}

			return;
		}

		startMiddleJump("right");
		return;
	}

	switch (code) {
	case 9:
		startMiddleJump("left");
		break;
	case 10: {
		Notify jumpNotify(getHandle(), 7);

		g_engine->getApp()->getAnimator()->startAnimByName("GabTE3JumpRE", false, &jumpNotify, true, false, false);
		break;
	}
	case 11: {
		Notify jumpNotify(getHandle(), 7);

		g_engine->getApp()->getAnimator()->startAnimByName("GabTE3JumpLE", false, &jumpNotify, true, false, false);
		break;
	}
	case 13:
		g_engine->getApp()->getCamera()->setForceCameraCuts(false);
		finishJumpToAltar();
		break;
	default:
		break;
	}
}

bool CircleScene::clickWhileAtEntry(const char *modelName) {
	if (scumm_strnicmp(modelName, "te3_r", 5) == 0 && strlen(modelName) == 7) {
		_gabeState = 7;

		Notify jumpNotify(getHandle(), 6);

		g_engine->getApp()->getAnimator()->startAnimByName("GabTE3JumpFS", false, &jumpNotify, true, false, false);
		_startJumpRingTime = g_engine->getTime();
		return true;
	}

	return false;
}

void CircleScene::landOnRingFromEntry() {
	int block = 23 - (int)chopMul(_floorRot, kRingBlocksPerRadian);
	Notify jumpNotify(getHandle(), 7);

	g_engine->getApp()->getAnimator()->startAnimByName("GabTE3JumpFE", false, &jumpNotify, true, false, false);

	Notify emptyNotify;

	g_engine->getApp()->getAnimator()->startAnimByName("te3_doorclose", false, &emptyNotify, true, false, false);
	g_engine->getApp()->getCamera()->setForceCameraCuts(false);
	_gabeState = 8;
	_gabeBlock = block;
	_tgtBlock = block;

	if (block < 0 || block >= kBlockCount) {
		warning("CircleScene::landOnRingFromEntry(): ring block index %d is out of range", block);
		return;
	}

	Matrix4x3 matrix = Matrix4x3::identity;
	BoundingBox *bounds = g_engine->getModelBoundingBox(_blocks[block]);
	Vector3 pair[2];

	pair[0].x = bounds->min.x;
	pair[0].y = bounds->min.y;
	pair[0].z = bounds->min.z;
	pair[1].x = bounds->max.x;
	pair[1].y = bounds->max.y;
	pair[1].z = bounds->max.z;

	Vector3 center;

	pair[0].midpointOfPair(&center.x);
	center.normalize();

	double heading = atan2((double)center.x, (double)center.z);

	center.x = chopMul(center.x, kRingLandingRadius);
	center.y = chopMul(center.y, kRingLandingRadius);
	center.z = chopMul(center.z, kRingLandingRadius);
	matrix.translateX = chopAdd(center.x, matrix.translateX);
	matrix.translateY = chopAdd(center.y, matrix.translateY);
	matrix.translateZ = chopAdd(center.z, matrix.translateZ);

	Actor *ego = getEgo();

	if (!ego) {
		warning("CircleScene::landOnRingFromEntry(): the scene has no ego");
		return;
	}

	Vec3 position;

	position.x = matrix.translateX;
	position.z = matrix.translateZ;
	_gabeHt = ego->getWalkerMgr()->getCurPos()->y;
	position.y = _gabeHt;
	ego->getWalkerMgr()->setPositionAndHeading(position, chopAdd(heading, kPi));
	g_engine->getApp()->getCameraAngleMgr()->cutTo("JUMP_OUT", false, true);
}

void CircleScene::startMiddleJump(const char *direction) {
	if (scumm_stricmp(direction, "left") == 0) {
		Notify jumpNotify(getHandle(), 11);

		g_engine->getApp()->getAnimator()->startAnimByName("GabTE3JumpLM", false, &jumpNotify, true, false, false);
	} else if (scumm_stricmp(direction, "right") == 0) {
		Notify jumpNotify(getHandle(), 10);

		g_engine->getApp()->getAnimator()->startAnimByName("GabTE3JumpRM", false, &jumpNotify, true, false, false);
	}

	_timeLeft = 800;
	_startTime = g_engine->getTime();
	_gabeAngV = chopDiv(_gabeAngV, _timeLeft);
}

bool CircleScene::clickWhileOnRing(const char *modelName) {
	if (scumm_strnicmp(modelName, "te3_pend", 8) == 0) {
		bool grab = false;

		if (_predState == 1 && (_gabeBlock + 1) % 24 == _predTarget)
			grab = true;
		else if (_predTarget == _gabeBlock && (_predState == 2 || _predState == 0))
			grab = true;

		if (grab) {
			_onPendAnim->play(0, nullptr);
			grabPendulum();

			if (!g_engine->isChineseBuild())
				g_engine->getApp()->getScoreMgr()->increaseScore(371);

			return true;
		}
	}

	if ((_gabeBlock + 23) % 24 == _predTarget)
		return true;

	if (scumm_strnicmp(modelName, "te3_r", 5) == 0 && strlen(modelName) == 7) {
		int target = atoi(modelName + 5) - 1;

		if (_timeLeft != 0)
			return false;

		if ((_gabeBlock + 1) % 24 != target && (_gabeBlock + 23) % 24 != target)
			return false;

		if (_predState != 0 && _predTarget == _tgtBlock) {
			if (Gk3Engine::isDeveloperMode())
				debug("CircleScene::clickWhileOnRing(): jumpingToPend or killing Gabe while he is clicking on the ring");

			if (_pendAngle <= 0.0f)
				g_engine->getApp()->getCameraAngleMgr()->cutTo("KILL_LOW", false, true);
			else
				g_engine->getApp()->getCameraAngleMgr()->cutTo("KILL_HIGH", false, true);

			if (_predState == 2 && _tgtBlock == (_gabeBlock + 1) % 24) {
				_gabeWillHit = false;
				_gabeWillGrab = true;
			} else {
				_gabeWillHit = true;
				_gabeWillGrab = false;
			}

			return true;
		}

		_gabeWillHit = false;
		_gabeWillGrab = false;

		bool jumpLeft;

		if (target == 0 && _gabeBlock == 23)
			jumpLeft = true;
		else if (target < _gabeBlock)
			jumpLeft = false;
		else if (target == 23 && _gabeBlock == 0)
			jumpLeft = false;
		else
			jumpLeft = true;

		if (jumpLeft) {
			Notify jumpNotify(getHandle(), 9);

			g_engine->getApp()->getAnimator()->startAnimByName("GabTE3JumpLS", false, &jumpNotify, true, false, false);
			_gabeAngV = kJumpAngularStep;
		} else {
			Notify jumpNotify(getHandle(), 8);

			g_engine->getApp()->getAnimator()->startAnimByName("GabTE3JumpRS", false, &jumpNotify, true, false, false);
			_gabeAngV = -kJumpAngularStep;
		}

		_gabeState = 9;
		_tgtBlock = target;
		return true;
	}

	if (scumm_stricmp(modelName, "te3_pendulum_center_code") == 0) {
		if (Gk3Engine::isDeveloperMode())
			debug("CircleScene::clickWhileOnRing(): ***PState: %d, target %d, Gabe %d", _predState, _predTarget, _gabeBlock);

		int predState = _predState;

		if (predState == 2 || predState == 0) {
			if (_predTarget == _gabeBlock || (_gabeBlock + 1) % 24 == _predTarget) {
				_onPendAnim->play(0, nullptr);
				grabPendulum();
				return true;
			}
		}

		if (Gk3Engine::isDeveloperMode()) {
			if (predState == 0)
				debug("CircleScene::clickWhileOnRing(): tried grab midswing");
			else if (predState == 1)
				debug("CircleScene::clickWhileOnRing(): tried grab upswing");
			else if (predState == 2)
				debug("CircleScene::clickWhileOnRing(): tried grab downswing");
		}

		return true;
	}

	if (scumm_stricmp(modelName, "te3_cieling") != 0 && scumm_stricmp(modelName, "te3_innerwalls") != 0 && scumm_stricmp(modelName, "te3_outer_walls") != 0 && scumm_stricmp(modelName, "te3_wallslots") != 0) {
		if (Gk3Engine::isDeveloperMode())
			debug("CircleScene::clickWhileOnRing(): -------Clicked on invalid model(%s) while on ring.", modelName);

		g_engine->getApp()->getActionMgr()->playSheepScript("StartDialogue(\"1SERM44V51\",1);", false, nullptr);
		return true;
	}

	return false;
}

bool CircleScene::clickWhileOnPendulum(const char *modelName) {
	float angleDegrees = chopMul(_pendAngle, kRadiansToDegrees);

	if (scumm_stricmp(modelName, "te3_hpaltar") != 0) {
		if (scumm_stricmp(modelName, "te3_cieling") != 0 && scumm_stricmp(modelName, "te3_innerwalls") != 0 && scumm_stricmp(modelName, "te3_outer_walls") != 0 && scumm_stricmp(modelName, "te3_wallslots") != 0) {
			if (Gk3Engine::isDeveloperMode())
				debug("CircleScene::clickWhileOnPendulum(): -------Clicked on invalid model(%s) while on pendulum.", modelName);

			g_engine->getApp()->getActionMgr()->playSheepScript("StartDialogue(\"1SERM44V51\",1);", false, nullptr);
			return true;
		}

		return false;
	}

	if ((angleDegrees > -_startSafe && angleDegrees < -_endSafe && _pendSpd > 0.0f) || (angleDegrees > _endSafe && angleDegrees < _startSafe && _pendSpd < 0.0f)) {
		g_engine->getApp()->getCameraAngleMgr()->cutTo("LONG_ALTAR", false, true);
		_gabeState = 10;

		Notify altarNotify(getHandle(), 13);

		_offPendAnim->play(0, &altarNotify);
	}

	return true;
}

bool CircleScene::clickWhileOnPillar(const char *modelName) {
	return false;
}

bool CircleScene::hoverAtEntry(const char *modelName) {
	if (scumm_strnicmp(modelName, "te3_r", 5) == 0 && strlen(modelName) == 7) {
		setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0));
		return true;
	}

	return false;
}

bool CircleScene::hoverOnRing(const char *modelName) {
	if (scumm_strnicmp(modelName, "te3_pend", 8) == 0) {
		if (_predTarget == _gabeBlock || (_gabeBlock + 1) % 24 == _predTarget) {
			setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_grab", 0));
			return true;
		}
	}

	if (scumm_strnicmp(modelName, "te3_r", 5) == 0 && strlen(modelName) == 7) {
		int target = atoi(modelName + 5) - 1;

		if ((_gabeBlock + 1) % 24 == target || (_gabeBlock + 23) % 24 == target) {
			setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0));
			return true;
		}
	}

	return false;
}

bool CircleScene::hoverOnPendulum(const char *modelName) {
	bool handled = false;
	float angleDegrees = chopAdd(chopMul(_pendAngle, kRadiansToDegrees), _pendSpd);

	if (scumm_stricmp(modelName, "te3_hpaltar") == 0 && _gabeBlock == -3) {
		if ((angleDegrees > -_startSafe && angleDegrees < -_endSafe && _pendSpd > 0.0f) || (angleDegrees > _endSafe && angleDegrees < _startSafe && _pendSpd < 0.0f)) {
			setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_grab", 0));
			handled = true;
		}
	}

	_offPendAnim->touch();
	return handled;
}

bool CircleScene::hoverOnPillar(const char *modelName) {
	return false;
}

void CircleScene::restart() {
	if (_gabeState == 3)
		return;

	ConfigFile config("pendulum.txt", "pendulum");

	if (!config.load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("CircleScene::restart(): unable to find/load/read pendulum config file 'pendulum.txt'");

		return;
	}

	_timeLeft = 0;
	_startTime = 0;
	_startJumpRingTime = 0;
	_nextUpdate = 0;

	int32 circlePeriod = config.getInt("circlePeriod", 0);
	int32 pendulumCycle = config.getInt("pendulumCycle", 0);

	_pendInit = chopMul(config.getFloat("pendulumAngle", 0.0f), kDegreesToRadians);
	_pendSwing = _pendInit;
	_timeDelta = (uint32)config.getInt("updateTime", 0);
	_startSafe = config.getFloat("startSafe", 0.0f);
	_endSafe = config.getFloat("endSafe", 0.0f);
	_landDist = config.getFloat("landDist", 0.0f);
	_pendDecel = chopMul(_pendSwing, kPendulumDecelFactor);

	float periodMilliseconds = chopMul(circlePeriod, 1000.0f);
	float cycleMilliseconds = chopMul(chopMul(pendulumCycle, periodMilliseconds), kCycleBlockFraction);

	_floorDelta = chopDiv(kTwoPi, periodMilliseconds);
	_pendMult = chopDiv(kTwoPi, cycleMilliseconds);
	_highDSStart = Gk3Engine::wrapAngleTwoPi(kHighSwingAngle);
	_highDSEnd = Gk3Engine::wrapAngleTwoPi(chopAdd(_highDSStart, kSwingArcMargin));
	_lowUSEnd = Gk3Engine::wrapAngleTwoPi(kLowSwingAngle);
	_lowUSStart = Gk3Engine::wrapAngleTwoPi(chopSub(_lowUSEnd, kSwingArcMargin));
	_lowDSStart = _lowUSEnd;
	_lowDSEnd = Gk3Engine::wrapAngleTwoPi(chopAdd(_lowUSEnd, kSwingArcMargin));
	_highUSEnd = _highDSStart;
	_highUSStart = Gk3Engine::wrapAngleTwoPi(chopSub(chopAdd(_highDSStart, kTwoPi), kSwingArcMargin));
	_gabeWillHit = false;
	_gabeWillGrab = false;
	_gabeWasHit = false;
	_high = true;
	_totAng = 0.0f;
	_canFall = true;
	_angRamp = 0;
	_pendOn = true;

	Matrix4x3 matrix = Matrix4x3::identity;

	for (int i = 0; i < kBlockCount; i++) {
		Common::String name = Common::String::format("te3_r%02d", i + 1);

		_blocks[i] = g_engine->findOrCreateModelHandle(name.c_str(), -1, 0);
		g_engine->setModelTransform(_blocks[i], &matrix, -1);
	}

	_lastUpdate = 0;
	_nextUpdate = 0;
	_normPend = g_engine->findOrCreateModelHandle("te3_pendulum_center_code", -1, 0);
	_gabePend = g_engine->findOrCreateModelHandle("te3__pendulum_gabe", -1, 0);
	g_engine->setModelVisible(_gabePend, false);
	g_engine->setModelVisible(_normPend, true);
	g_engine->setModelVisible(g_engine->findOrCreateModelHandle("te3_pendulum_center", -1, 0), false);
	_pendulum = _normPend;
	g_engine->setModelTransform(_normPend, &matrix, -1);
	_pendAngle = chopMul(_pendInit, kDegreesToRadians);
	_pendSpd = 0.0f;
	_floorRot = 0.0f;
	_gabeState = 0;
	_predRot = chopMul(_floorDelta, 1000.0f);
	_gabe = g_engine->findOrCreateModelHandle("gab", -1, 0);
	_onPendAnim = nullptr;

	int onPendHandle = g_engine->loadAnimHandle("GabJmpPndulm", -1, 0);

	if (onPendHandle) {
		_onPendAnim = g_engine->getAnim(onPendHandle);
		_onPendAnim->setFlags(_onPendAnim->getFlags() | kAnimFlagOwnerAdvances);
	}

	_offPendAnim = nullptr;

	int offPendHandle = g_engine->loadAnimHandle("GabJmpOffPen", -1, 0);

	if (offPendHandle) {
		_offPendAnim = g_engine->getAnim(offPendHandle);
		_offPendAnim->setFlags(_offPendAnim->getFlags() | kAnimFlagOwnerAdvances);
		_offPendAnim->touch();
	}

	_frame = 0;
	_lastTime = 0;

	if (getEgo())
		getEgo()->getWalkerMgr()->setFloorClamp(0);
	else
		warning("CircleScene::restart(): the scene has no ego");

	_gabeBlock = -2;
	_tgtBlock = -2;
	_pendHeight = kPendulumHeight;
	_lastState = 2;
	_currState = 2;
	_predState = 0;

	Notify emptyNotify;

	g_engine->getApp()->getAnimator()->startAnimByName("te3_doorclose", false, &emptyNotify, false, false, false);
	g_engine->getApp()->getAnimator()->stopAnimByName("te3_doorclose", 0xFFFF, 0);
}

} // End of namespace Gk3
