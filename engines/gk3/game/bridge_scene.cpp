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

#include "common/array.h"
#include "common/debug.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/camera.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/puzzle_scenes.h"
#include "gk3/game/scene.h"
#include "gk3/game/trigger.h"
#include "gk3/graphics/model_support.h"
#include "gk3/graphics/model_x.h"
#include "gk3/graphics/viewports.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"

namespace Gk3 {

const Vec3 BridgeScene::kBlockOffsets[9] = {
	{ -80.0f, 0.0f, -180.0f },
	{ -35.0f, 0.0f, -135.0f },
	{ -125.0f, 0.0f, -90.0f },
	{ -125.0f, 0.0f, 0.0f },
	{ -80.0f, 0.0f, 45.0f },
	{ -35.0f, 0.0f, 135.0f },
	{ -125.0f, 0.0f, 180.0f },
	{ -125.0f, 0.0f, 225.0f },
	{ -80.0f, 0.0f, 270.0f }
};

BridgeScene::BridgeScene() : Scene(), GNotifyTarget(), _cameraController(nullptr), _gabeAnimating(false), _blockAnimating(false), _glimmerOn(false), _glimmerStart(false), _approachedPuzzle(false), _startTime(0), _beginTime(0), _checkTime(0), _timeBetweenTiles(0), _oldCurTile(0), _stillGlowing(0), _curBlockPos(0) {
	ClassInfo::registerObject("BridgeScene", this);

	for (int i = 0; i < 9; i++)
		_showTile[i] = 0;
}

BridgeScene::BridgeScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _cameraController(nullptr), _cameraAngle(dynamicCtor), _gabeAnimating(false), _blockAnimating(false), _glimmerOn(false), _glimmerStart(false), _approachedPuzzle(false), _startTime(0), _beginTime(0), _checkTime(0), _timeBetweenTiles(0), _oldCurTile(0), _stillGlowing(0), _curBlockPos(0) {
	ClassInfo::registerObject("BridgeScene", this);

	for (int i = 0; i < 9; i++)
		_showTile[i] = 0;
}

BridgeScene::~BridgeScene() {
	ClassInfo::unregisterObject("BridgeScene", this);

	delete _cameraController;
}

void *BridgeScene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "BridgeScene", kInstanceKindHeap);
}

void BridgeScene::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *BridgeScene::initClassInfo() {
	static const char *const parents[] = {"Scene", "GNotifyTarget"};

	return new ClassInfo("BridgeScene", 3, 504, 500, reinterpret_cast<CreateInstanceFunction>(&BridgeScene::createInstance), reinterpret_cast<PersistCallbackFunction>(&BridgeScene::serializeFieldsCallback), nullptr, 2, parents);
}

BridgeScene *BridgeScene::createInstance() {
	return new BridgeScene(0);
}

void BridgeScene::serializeFieldsCallback(BridgeScene *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

bool BridgeScene::persistBlockHandles(Persist *persist, const char *name, Common::Array<int> *blocks, int32 kind) {
	PersistScope scope(persist, name, kind);
	bool result = persist->persistSpriteHandleVectorCount(blocks, &scope);

	if (!blocks->empty()) {
		int *first = &(*blocks)[0];

		if (!persist->persistModelHandleRange(first, first + blocks->size(), &scope))
			result = false;
	}

	return result;
}

void BridgeScene::serializeFields(Persist *persist, int version) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultZeroInt = 0;

	persist->persistPointer("pCameraController", &_cameraController);
	persist->comment("member: type=%s, owner type=%s", "CameraAngle", "BridgeScene");
	_pendingNotify.persistWithoutAutoSend(persist, "mExternalNotify");
	persistBlockHandles(persist, "bridgeBlocks", &_bridgeBlocks, 1);
	Persist::persistBool(persist, "bGabeAnimating", &_gabeAnimating);
	Persist::persistBool(persist, "bBlockAnimating", &_blockAnimating);
	Persist::persistBool(persist, "bGlimmerOn", &_glimmerOn);
	Persist::persistBool(persist, "bGlimmerStart", &_glimmerStart);
	Persist::persistBool(persist, "bApproachedPuzzle", &_approachedPuzzle);
	Persist::persistValue(persist, "startTime", &_startTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "beginTime", &_beginTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "checkTime", &_checkTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "timeBetweenTiles", &_timeBetweenTiles, &defaultZeroInt);
	Persist::persistValue(persist, "oldCurTile", &_oldCurTile, &defaultZeroInt);
	Persist::persistValue(persist, "stillGlowing", &_stillGlowing, &defaultZeroInt);
	Persist::persistValue(persist, "curBlockPos", &_curBlockPos, &defaultZeroInt);
	persist->serializeIntVectorRange("showtile", _showTile, _showTile + 9, 1);
}

void BridgeScene::init() {
	createBridgeBlocks();
	_stillGlowing = -1;
	_curBlockPos = -1;
	_oldCurTile = 10;
	_gabeAnimating = false;
	_blockAnimating = false;
	_glimmerOn = false;
	_glimmerStart = false;
	_approachedPuzzle = false;
	_startTime = 0;
	_beginTime = 0;
	_checkTime = 0;
}

void BridgeScene::shutdown() {
}

void BridgeScene::setupCamera() {
}

Viewport *BridgeScene::createViewport() {
	BridgeViewport *viewport = new BridgeViewport(getSceneData(), &_rect);

	viewport->setScene(this);
	return viewport;
}

void BridgeScene::onCameraMotionBegin() {
}

void BridgeScene::onCameraMotionEnd() {
}

void BridgeScene::onCameraChanged() {
	Scene::onCameraChanged();
}

bool BridgeScene::getBlockHandle(int index, const char *function, int *handle) const {
	if (index < 0 || index >= (int)_bridgeBlocks.size()) {
		warning("BridgeScene::%s(): block index %d is out of range", function, index);
		return false;
	}

	*handle = _bridgeBlocks[index];
	return true;
}

void BridgeScene::createBridgeBlocks() {
	for (int i = 0; i < 9; i++) {
		Common::String name = Common::String::format("TE5SQ%02d", i + 1);
		int handle = g_engine->findOrCreateModelHandle(name.c_str(), -1, 0);

		_bridgeBlocks.push_back(handle);
		static_cast<GModelX *>(g_engine->getModel(handle))->setFixedLighting();
	}

	for (int i = 0; i < 9; i++) {
		Matrix4x3 matrix = Matrix4x3::identity;

		matrix.translateX = kBlockOffsets[i].x + matrix.translateX;
		matrix.translateY = kBlockOffsets[i].y + matrix.translateY;
		matrix.translateZ = kBlockOffsets[i].z + matrix.translateZ;
		g_engine->setModelTransform(_bridgeBlocks[i], &matrix, -1);
		g_engine->setModelVisible(_bridgeBlocks[i], false);
	}
}

void BridgeScene::resetGabeToStand() {
	Notify standNotify(getHandle(), 1);

	g_engine->getApp()->getAnimator()->startAnimByName("GabTe5Stand", false, &standNotify, true, true, false);
	_glimmerOn = false;
	_glimmerStart = false;
}

void BridgeScene::refreshHover() {
	Point mouse;
	Common::String modelName;
	Vec3 hit;

	g_engine->getMousePosition(&mouse);

	if (getViewport()->pickObject(&mouse, &modelName, nullptr, &hit))
		onModelHover(&mouse, &modelName);
}

Common::String BridgeScene::getTurnAnimName(int index, bool flag) {
	if (index == 10)
		return Common::String();

	Common::String name = "GabTe1TurnC";

	if ((index > 19 && !flag) || (index < 20 && flag))
		name += "C";

	switch (index % 10) {
	case 1:
		name += "26";
		break;
	case 2:
		name += "45";
		break;
	case 3:
		name += "63";
		break;
	case 4:
		name += "90";
		break;
	case 5:
		name += "116";
		break;
	case 6:
		name += "135";
		break;
	case 7:
		name += "153";
		break;
	case 8:
		name += "180";
		break;
	default:
		break;
	}

	return name;
}

void BridgeScene::callSceneFunction(Notify *notify, const char *name) {
	if (scumm_stricmp(name, "restart") == 0) {
		resetGabeToStand();
		return;
	}

	if (!notify) {
		warning("BridgeScene::callSceneFunction(): no notify for scene function '%s'", name);
		return;
	}

	_pendingNotify.setTarget(notify->getTarget());
	_pendingNotify.setCode(notify->getCode());

	if (scumm_stricmp(name, "BridgeStart") != 0) {
		if (Notify::isValid(notify))
			g_engine->postNotify(notify);
	} else if (Notify::isValid(&_pendingNotify)) {
		g_engine->postNotify(&_pendingNotify);
	}
}

void BridgeScene::update(uint32 time) {
	Scene::update(time);

	if (_glimmerOn) {
		if (_glimmerStart) {
			int tiles[9];

			for (int i = 0; i < 9; i++)
				tiles[i] = i;

			int remaining = 8;

			for (int i = 0; i < 9; i++) {
				int pick = (int)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(remaining + 1));

				_showTile[i] = tiles[pick];

				for (int j = pick; j < remaining; j++)
					tiles[j] = tiles[j + 1];

				remaining--;
			}

			_glimmerStart = false;
			_startTime = time;
		}

		int slot = (int)((time - _startTime) / 425);

		if (slot >= 9) {
			_glimmerStart = true;
		} else if (slot != _oldCurTile) {
			int tile = _showTile[slot];

			if (tile != _curBlockPos) {
				Common::String animName = Common::String::format("te5glint%02d", tile + 1);
				Notify glintNotify(getHandle(), tile + 10);

				g_engine->setModelVisible(_bridgeBlocks[tile], true);
				g_engine->getApp()->getAnimator()->startAnimByName(animName.c_str(), false, &glintNotify, true, true, false);
			}

			_oldCurTile = slot;
		}
	} else if (_curBlockPos == -1) {
		Actor *ego = getEgo();
		Position *startPoint = Gk3Engine::getPositionByName("STARTPOINT");

		if (time - _checkTime > 1000 && ego && startPoint) {
			_checkTime = time;

			const Vec3 *egoPosition = ego->getWalkerMgr()->getCurPos();
			int deltaX = ABS((int)egoPosition->x - (int)startPoint->getPosition().x);
			int deltaZ = ABS((int)egoPosition->z - (int)startPoint->getPosition().z);

			if (deltaX + deltaZ < 30 && time - _beginTime > 4000) {
				_beginTime = time;

				Notify glintNotify(getHandle(), 10);

				g_engine->setModelVisible(_bridgeBlocks[0], true);
				g_engine->getApp()->getAnimator()->startAnimByName("te5glint01", false, &glintNotify, true, false, false);

				if (!_approachedPuzzle) {
					g_engine->getApp()->getActionMgr()->playSheepFunction("te5", "PreFirstJump", false, nullptr);
					_approachedPuzzle = true;
				}
			}
		}
	}
}

void BridgeScene::onNotifyTarget(int code) {
	if (code > 30 && Gk3Engine::isDeveloperMode())
		debug("BridgeScene::onNotifyTarget(): notifying with code %d", code);

	if (code == 1) {
		_gabeAnimating = false;

		if (_stillGlowing != -1) {
			int handle = 0;

			if (getBlockHandle(_stillGlowing, "onNotifyTarget", &handle))
				g_engine->setModelVisible(handle, false);

			_stillGlowing = -1;
		}

		refreshHover();
		return;
	}

	if (code >= 20) {
		if (code < 30) {
			int block = code - 20;
			int handle = 0;

			if (_gabeAnimating) {
				_stillGlowing = block;
			} else {
				if (getBlockHandle(block, "onNotifyTarget", &handle))
					g_engine->setModelVisible(handle, false);

				refreshHover();
			}

			if (!_gabeAnimating && _curBlockPos == block) {
				_curBlockPos = -1;
				g_engine->getApp()->getActionMgr()->playSheepFunction("te5", "FallDie", false, nullptr);
				_gabeAnimating = true;
			}

			return;
		}

		if (code == 31) {
			_curBlockPos = -1;
			g_engine->getApp()->getActionMgr()->playSheepFunction("te5", "BishopFallDie", false, nullptr);
			return;
		}

		Common::String animName;
		Notify nextNotify;

		if (code < 2000) {
			nextNotify.setTarget(getHandle());
			nextNotify.setCode(code + 1000);
			animName = getTurnAnimName((code - 1000) / 10, false);

			if (animName.empty()) {
				if (Notify::isValid(&nextNotify))
					g_engine->postNotify(&nextNotify);

				return;
			}

			g_engine->getApp()->getAnimator()->startAnimByName(animName.c_str(), false, &nextNotify, true, true, false);
			return;
		}

		if (code >= 3000) {
			if (code < 4000) {
				nextNotify.setTarget(getHandle());
				nextNotify.setCode(code + 1000);
				g_engine->getApp()->getAnimator()->startAnimByName("GabTe5Stand", false, &nextNotify, true, true, false);

				if (_curBlockPos < 0)
					return;

				if (_curBlockPos >= 9) {
					g_engine->getApp()->getFlagMgr()->setFlagTrue(185);
					g_engine->getApp()->getActionMgr()->playSheepFunction("te5", "GabeCrossedBridge$", false, nullptr);
					return;
				}

				g_engine->setModelVisible(_bridgeBlocks[_curBlockPos], true);
				refreshHover();

				Common::String glowName = Common::String::format("te5glow%02d", _curBlockPos + 1);
				Notify glowNotify(getHandle(), _curBlockPos + 20);

				g_engine->getApp()->getAnimator()->startAnimByName(glowName.c_str(), false, &glowNotify, true, false, false);
				return;
			}

			if (code >= 5000)
				return;

			animName = getTurnAnimName((code - 4000) / 10, true);
			nextNotify.setTarget(getHandle());
			nextNotify.setCode(1);

			if (animName.empty()) {
				if (Notify::isValid(&nextNotify))
					g_engine->postNotify(&nextNotify);

				return;
			}
		} else {
			animName = "GabTe5Jump";
			nextNotify.setTarget(getHandle());
			nextNotify.setCode(code + 1000);

			switch ((code - 2000) % 10) {
			case 1:
				animName += "01sq";
				break;
			case 2:
				animName += "45";
				break;
			case 3:
				animName += "26Knight";
				break;
			case 4:
				animName += "02sq";
				break;
			default:
				break;
			}
		}

		g_engine->getApp()->getAnimator()->startAnimByName(animName.c_str(), false, &nextNotify, true, true, false);
		return;
	}

	if (code - 10 != _curBlockPos) {
		int handle = 0;

		if (getBlockHandle(code - 10, "onNotifyTarget", &handle))
			g_engine->setModelVisible(handle, false);

		refreshHover();
	}
}

bool BridgeScene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	if (_gabeAnimating)
		return true;

	int code = 0;

	if (modelName->hasPrefix("TE5SQ")) {
		int target = atoi(modelName->c_str() + 5) - 1;

		switch (_curBlockPos) {
		case -1:
			if (target != 0)
				return true;

			{
				Actor *ego = getEgo();
				Position *startPoint = Gk3Engine::getPositionByName("STARTPOINT");

				g_engine->getApp()->getCameraAngleMgr()->cutTo("TILES", false, true);

				if (ego && startPoint)
					ego->getWalkerMgr()->setPositionAndHeading(startPoint->getPosition(), startPoint->getHeading());
			}

			code = 1101;
			_glimmerOn = true;
			_glimmerStart = true;
			break;
		case 0:
			if (target == 1)
				code = 1122;
			else if (target == 2)
				code = 1213;
			else
				code = 31;

			break;
		case 1:
			if (target == 0)
				code = 1262;
			else if (target == 2)
				code = 1233;
			else
				code = 31;

			break;
		case 2:
			if (target == 1)
				code = 1153;
			else if (target == 3)
				code = 1104;
			else
				code = 31;

			break;
		case 3:
			if (target == 2)
				code = 1184;
			else if (target == 4)
				code = 1122;
			else
				code = 31;

			break;
		case 4:
			if (target == 3)
				code = 1262;
			else if (target == 5)
				code = 1113;
			else
				code = 31;

			break;
		case 5:
			if (target == 4)
				code = 1273;
			else if (target == 6)
				code = 1233;
			else
				code = 31;

			break;
		case 6:
			if (target == 5)
				code = 1153;
			else if (target == 7)
				code = 1101;
			else if (target == 8)
				code = 1113;
			else
				code = 31;

			break;
		case 7:
			if (target == 6)
				code = 1181;
			else if (target == 8)
				code = 1122;
			else
				code = 31;

			break;
		case 8:
			if (target == 6)
				code = 1273;
			else if (target == 7)
				code = 1262;
			else
				code = 31;

			break;
		default:
			return true;
		}

		_gabeAnimating = true;
		_curBlockPos = target;

		Notify clickNotify(getHandle(), code);

		if (Notify::isValid(&clickNotify))
			g_engine->postNotify(&clickNotify);

		return true;
	}

	if ((uint32)_curBlockPos > 8)
		return false;

	if (modelName->equalsIgnoreCase("te5_hittest_floor")) {
		_gabeAnimating = true;
		code = 31;
	} else if (modelName->equalsIgnoreCase("te5hittestend") || modelName->equalsIgnoreCase("CS5_FAR_FLOOR_BAD_")) {
		if (_curBlockPos == 7) {
			_glimmerOn = false;
			_glimmerStart = false;
			_curBlockPos = 9;
			code = 1113;
		} else if (_curBlockPos == 8) {
			_glimmerOn = false;
			_glimmerStart = false;
			_curBlockPos = 9;
			code = 1101;
		} else {
			code = 31;
		}

		_gabeAnimating = true;
	} else if (modelName->equalsIgnoreCase("te5_floor")) {
		if (_curBlockPos == 0) {
			code = 1181;
		} else if (_curBlockPos == 1) {
			code = 1273;
		} else {
			return true;
		}

		_curBlockPos = -1;
		_glimmerOn = false;
		_glimmerStart = false;
		_gabeAnimating = true;
	} else {
		return true;
	}

	Notify floorNotify(getHandle(), code);

	if (Notify::isValid(&floorNotify))
		g_engine->postNotify(&floorNotify);

	return true;
}

bool BridgeScene::onModelHover(const Point *point, const Common::String *modelName) {
	bool handled = false;

	if (!modelName->hasPrefix("TE5SQ") || _gabeAnimating) {
		if (modelName->equalsIgnoreCase("te5_hittest_floor"))
			setCursorByName("c_point");
	} else {
		handled = true;
		setCursorByName("c_zoom");
	}

	return handled;
}

BridgeViewport::BridgeViewport(SceneData *sceneData, const Rect *rect) : Viewport(sceneData, rect), _scene(nullptr) {
	ClassInfo::registerObject("BridgeViewport", this);
}

BridgeViewport::BridgeViewport(int dynamicCtor) : Viewport(dynamicCtor), _scene(nullptr) {
	ClassInfo::registerObject("BridgeViewport", this);
}

BridgeViewport::~BridgeViewport() {
	ClassInfo::unregisterObject("BridgeViewport", this);
}

void *BridgeViewport::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "BridgeViewport", kInstanceKindHeap);
}

void BridgeViewport::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *BridgeViewport::initClassInfo() {
	static const char *const parents[] = {"Viewport"};

	return new ClassInfo("BridgeViewport", 1, 60, 500, reinterpret_cast<CreateInstanceFunction>(&BridgeViewport::createInstance), reinterpret_cast<PersistCallbackFunction>(&BridgeViewport::serializeFieldsCallback), nullptr, 1, parents);
}

BridgeViewport *BridgeViewport::createInstance() {
	return new BridgeViewport(0);
}

void BridgeViewport::serializeFieldsCallback(BridgeViewport *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void BridgeViewport::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("pScene", (void **)&_scene, ClassInfo::findByName("BridgeScene"));
}

void BridgeViewport::addExtraModels(ModelDirtyCollector *collector) {
	for (uint32 i = 0; i < _scene->_bridgeBlocks.size(); i++)
		collector->addHandle(_scene->_bridgeBlocks[i], false);
}

void BridgeViewport::refreshExtraModels(ModelRectRecorder *recorder) {
	for (uint32 i = 0; i < _scene->_bridgeBlocks.size(); i++)
		recorder->recordHandle(_scene->_bridgeBlocks[i]);
}

int BridgeViewport::pickObject(const Point *point, Common::String *outName1, Common::String *outName2, Vec3 *outPosition) {
	int result = Viewport::pickObject(point, outName1, outName2, outPosition);
	Common::Array<int> blocks = _scene->_bridgeBlocks;
	const int *models = nullptr;
	Vec3 hit;

	if (!blocks.empty())
		models = &blocks[0];

	int picked = g_engine->pickModel(models, (int32)blocks.size(), point, &hit);

	if (picked && outName1) {
		char name[32];

		g_engine->getModelName(picked, name, 32);
		*outName1 = name;
		return 1;
	}

	return result;
}

} // End of namespace Gk3
