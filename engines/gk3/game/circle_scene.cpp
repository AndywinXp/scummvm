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
#include "gk3/anim/g_anim.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/notify.h"
#include "gk3/base/timer.h"
#include "gk3/base/vector3.h"
#include "gk3/config/config_file.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/circle_scene.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/position.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/state_lock.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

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
	for (int i = 0; i < kBlockCount; i++)
		_blocks[i] = 0;
}

CircleScene::CircleScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _gabeState(0), _lastState(0), _currState(0), _predState(0), _tempTimer(nullptr), _onPendAnim(nullptr), _offPendAnim(nullptr), _actionLock(nullptr), _pendulum(0), _gabe(0), _gabePend(0), _normPend(0), _lastUpdate(0), _startCycle(0), _lastTime(0), _currTarget(0), _predTarget(0), _tgtBlock(0), _timeDelta(0), _gabeBlock(0), _angRamp(0), _frame(0), _pendOn(false), _gabeWillHit(false), _gabeWillGrab(false), _gabeWasHit(false), _high(false), _canFall(false), _timeLeft(0), _startTime(0), _startJumpRingTime(0), _nextUpdate(0), _pendAngle(0.0f), _pendSpd(0.0f), _pendHeight(0.0f), _floorRot(0.0f), _floorDelta(0.0f), _pendMult(0.0f), _pendInit(0.0f), _pendSwing(0.0f), _gabeHt(0.0f), _predRot(0.0f), _predAng(0.0f), _highDSStart(0.0f), _highDSEnd(0.0f), _lowUSStart(0.0f), _lowUSEnd(0.0f), _lowDSStart(0.0f), _lowDSEnd(0.0f), _highUSStart(0.0f), _highUSEnd(0.0f), _startSafe(0.0f), _endSafe(0.0f), _landDist(0.0f), _pendDecel(0.0f), _gabeAngV(0.0f), _totAng(0.0f) {
	for (int i = 0; i < kBlockCount; i++)
		_blocks[i] = 0;
}

CircleScene::~CircleScene() {
	delete _actionLock;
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
	const int defaultModelRef = -1;

	Persist::persistValue(persist, "gabeBlock", &_gabeBlock, &defaultZeroInt);
	persist->persistGabeStateText("gabeState", &_gabeState, &defaultGabeState);
	persist->persistSwingText("mLastState", &_lastState, &defaultSwingState);
	persist->persistSwingText("mCurrState", &_currState, &defaultSwingState);
	persist->persistSwingText("mPredState", &_predState, &defaultSwingState);
	persist->persistInstanceReference("mpTempTimer", (void **)&_tempTimer, ClassInfo::findByName("Timer"));
	persist->persistAnimRefText("onPendAnim", (void **)&_onPendAnim, &defaultAnimRefNone);
	persist->persistAnimRefText("offPendAnim", (void **)&_offPendAnim, &defaultAnimRefNone);
	persist->persistIntArray("mBlocks", _blocks, _blocks + kBlockCount, 1);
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
		float stepAngle = (float)((double)elapsed * _floorDelta);

		_floorRot = stepAngle + _floorRot;
		_predRot = stepAngle + _predRot;

		if (_floorRot > kTwoPi)
			_floorRot = _floorRot - kTwoPi;

		if (_predRot > kTwoPi)
			_predRot = _predRot - kTwoPi;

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
						weight = ((float)(66 - start) * kWeightSmall + (float)(end - 66) * kWeightMedium) / (float)(int32)step;
				} else if (start > 198) {
					weight = kWeightLarge;
				} else if (start >= 66) {
					weight = ((float)(198 - start) * kWeightMedium + (float)(end - 198) * kWeightLarge) / (float)(int32)step;
				} else {
					weight = ((float)(start - end + step + 132) * kWeightMedium + (float)(66 - start) * kWeightSmall + (float)(end - 198) * kWeightLarge) / (float)(int32)step;
				}

				_angRamp++;

				float ramped = ((float)step * _gabeAngV) * weight;

				_totAng = ramped + _totAng;
				matrix.rotateY(ramped + stepAngle);
				micMatrix.rotateY(ramped + stepAngle);
				bloodMatrix.rotateY(ramped + stepAngle);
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
	float phase = (float)((double)elapsed * _pendMult);

	while (phase < -kTwoPi)
		phase = phase + kTwoPi;

	while (phase > kTwoPi)
		phase = phase - kTwoPi;

	float swung = (float)(cos((double)phase) * _pendSwing);

	_pendSpd = swung - _pendAngle;
	_pendAngle = swung;

	if (_gabeState == 5)
		return;

	Matrix4x3 matrix = Matrix4x3::identity;

	g_engine->getModelTransform(_pendulum, &matrix, -1);
	matrix.translateY = -_pendHeight + matrix.translateY;
	matrix.rotateZ(_pendSpd);
	matrix.translateY = _pendHeight + matrix.translateY;
	g_engine->setModelTransform(_pendulum, &matrix, -1);

	matrix = Matrix4x3::identity;

	float swingX = (float)(sin((double)_pendAngle) * _pendHeight);
	float swingY = (float)((1.0 - cos((double)_pendAngle)) * _pendHeight);

	matrix.translateX = matrix.translateX + swingX;
	matrix.translateY = matrix.translateY + swingY;
	g_engine->setModelTransform(g_engine->findOrCreateModelHandle("sound_bit", -1, 0), &matrix, -1);

	if (_gabeState == 1) {
		int side = 0;

		_lastState = _currState;
		classifyPendulumPhase(phase, &_currState, &side);

		int ringBlock = (int)(_floorRot * kRingBlocksPerRadian);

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

		float predicted = Gk3Engine::wrapAngleTwoPi(_pendMult * 1000.0f + phase);

		classifyPendulumPhase(predicted, &_predState, &side);

		int predictedBlock = (int)(_predRot * kRingBlocksPerRadian);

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
	_pendSwing = _pendSwing - kPendulumGrabSwingStep;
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
		matrix.translateY = -_pendHeight + matrix.translateY;
		matrix.rotateZ(-_pendAngle);
		matrix.rotateY(kPi);
		matrix.rotateZ(_pendAngle);
		matrix.translateY = _pendHeight + matrix.translateY;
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

	float angleDegrees = _pendAngle * kRadiansToDegrees;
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
	int block = 23 - (int)(_floorRot * kRingBlocksPerRadian);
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

	center.x = center.x * kRingLandingRadius;
	center.y = center.y * kRingLandingRadius;
	center.z = center.z * kRingLandingRadius;
	matrix.translateX = center.x + matrix.translateX;
	matrix.translateY = center.y + matrix.translateY;
	matrix.translateZ = center.z + matrix.translateZ;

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
	ego->getWalkerMgr()->setPositionAndHeading(position, (float)(heading + kPi));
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
	_gabeAngV = (float)((double)_gabeAngV / (double)_timeLeft);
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
	float angleDegrees = _pendAngle * kRadiansToDegrees;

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
	float angleDegrees = _pendAngle * kRadiansToDegrees + _pendSpd;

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

	_pendInit = config.getFloat("pendulumAngle", 0.0f) * kDegreesToRadians;
	_pendSwing = _pendInit;
	_timeDelta = (uint32)config.getInt("updateTime", 0);
	_startSafe = config.getFloat("startSafe", 0.0f);
	_endSafe = config.getFloat("endSafe", 0.0f);
	_landDist = config.getFloat("landDist", 0.0f);
	_pendDecel = _pendSwing * kPendulumDecelFactor;

	float periodMilliseconds = (float)circlePeriod * 1000.0f;
	float cycleMilliseconds = ((float)pendulumCycle * periodMilliseconds) * kCycleBlockFraction;

	_floorDelta = kTwoPi / periodMilliseconds;
	_pendMult = kTwoPi / cycleMilliseconds;
	_highDSStart = Gk3Engine::wrapAngleTwoPi(kHighSwingAngle);
	_highDSEnd = Gk3Engine::wrapAngleTwoPi(_highDSStart + kSwingArcMargin);
	_lowUSEnd = Gk3Engine::wrapAngleTwoPi(kLowSwingAngle);
	_lowUSStart = Gk3Engine::wrapAngleTwoPi(_lowUSEnd - kSwingArcMargin);
	_lowDSStart = _lowUSEnd;
	_lowDSEnd = Gk3Engine::wrapAngleTwoPi(_lowUSEnd + kSwingArcMargin);
	_highUSEnd = _highDSStart;
	_highUSStart = Gk3Engine::wrapAngleTwoPi((_highDSStart + kTwoPi) - kSwingArcMargin);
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
	_pendAngle = _pendInit * kDegreesToRadians;
	_pendSpd = 0.0f;
	_floorRot = 0.0f;
	_gabeState = 0;
	_predRot = _floorDelta * 1000.0f;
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
