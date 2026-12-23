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
#include "gk3/base/notify.h"
#include "gk3/anim/g_anim.h"
#include "gk3/base/timer.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/chess_scene.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/g_sound_mgr.h"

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
	for (int i = 0; i < kSwordAnimCount; i++)
		_swordAnims[i] = 0;

	for (int i = 0; i < kBoardSize; i++)
		_board[i] = 0;
}

ChessScene::ChessScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _tempTimer(nullptr), _animCount(0) {
	for (int i = 0; i < kSwordAnimCount; i++)
		_swordAnims[i] = 0;

	for (int i = 0; i < kBoardSize; i++)
		_board[i] = 0;
}

ChessScene::~ChessScene() {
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

void ChessScene::onGameEvent(int eventId) {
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

} // End of namespace Gk3
