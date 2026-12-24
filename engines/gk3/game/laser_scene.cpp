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
#include "gk3/base/math_types.h"
#include "gk3/base/timers.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/camera.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/puzzle_scenes.h"
#include "gk3/game/scene.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kTwoPi = 6.2831855f;
static const float kTurnMsPerRadian = 1333.3333f;
static const float kHeadAimHeight = 57.0f;
static const float kCenterScale = 0.2f;
static const float kRadiansToDegrees = 57.29578f;
static const float kRayLength = 1000.0f;
static const float kBeamOffset = 3.0f;
static const float kBeamWidthScale = 0.2f;
static const float kBeamLengthScale = 0.01f;

static const Vec3 kHeadPositions[5] = {
	{ 77.026f, 51.944f, 124.426f },
	{ 127.718f, 51.944f, -19.289f },
	{ 5.607f, 51.944f, -110.376f },
	{ -118.223f, 51.944f, -22.235f },
	{ -72.012f, 51.944f, 121.967f }
};

LaserScene::LaserScene() : Scene(), GNotifyTarget(), _externalNotify(), _localTimer(nullptr), _grace(0), _turnLeft(true), _animFinished(true), _lasersOn(true), _turnHead(0), _currHead(0), _lastUpdate(0), _turnRate(0.0f), _currHeading(0.0f), _tgtHeading(0.0f) {
	ClassInfo::registerObject("LaserScene", this);

	for (int i = 0; i < 6; i++)
		_hitModels[i] = 0;
}

LaserScene::LaserScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _externalNotify(), _localTimer(nullptr), _grace(0), _turnLeft(false), _animFinished(false), _lasersOn(false), _turnHead(0), _currHead(0), _lastUpdate(0), _turnRate(0.0f), _currHeading(0.0f), _tgtHeading(0.0f) {
	ClassInfo::registerObject("LaserScene", this);

	for (int i = 0; i < 6; i++)
		_hitModels[i] = 0;
}

LaserScene::~LaserScene() {
	ClassInfo::unregisterObject("LaserScene", this);
}

ClassInfo *LaserScene::initClassInfo() {
	static const char *const parents[] = {"Scene", "GNotifyTarget"};

	return new ClassInfo("LaserScene", 1, 696, 500, reinterpret_cast<CreateInstanceFunction>(&LaserScene::createInstance), reinterpret_cast<PersistCallbackFunction>(&LaserScene::serializeFieldsCallback), nullptr, 2, parents);
}

void *LaserScene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LaserScene", kInstanceKindHeap);
}

void LaserScene::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

LaserScene *LaserScene::createInstance() {
	return new LaserScene(0);
}

void LaserScene::serializeFieldsCallback(LaserScene *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LaserScene::serializeFields(Persist *persist, int version) {
	const int defaultModelRef = 0;
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;
	const bool defaultFalse = false;

	persist->persistLaserDataRange("mHeads", _heads, _heads + 5, 1);
	_externalNotify.persistWithoutAutoSend(persist, "mExternalNotify");
	persist->persistInstanceReference("mpLocalTimer", (void **)&_localTimer, ClassInfo::findByName("Timer"));
	persist->persistModelHandle("grace", &_grace, &defaultModelRef);
	persist->persistModelHandleRange("hitmodels", _hitModels, _hitModels + 6, 1);
	Persist::persistBool(persist, "turnLeft", &_turnLeft);
	Persist::persistBool(persist, "animFinished", &_animFinished);
	Persist::persistBool(persist, "lasersOn", &_lasersOn, &defaultFalse);
	Persist::persistValue(persist, "turnHead", &_turnHead, &defaultZeroInt);
	Persist::persistValue(persist, "currHead", &_currHead, &defaultZeroInt);
	Persist::persistValue(persist, "lastUpdate", &_lastUpdate, &defaultZeroUnsigned);
	Persist::persistValue(persist, "turnRate", &_turnRate, &defaultZeroFloat);
	Persist::persistValue(persist, "currHeading", &_currHeading, &defaultZeroFloat);
	Persist::persistValue(persist, "tgtHeading", &_tgtHeading, &defaultZeroFloat);
}

void LaserScene::setupCamera() {
	g_engine->getApp()->getCamera()->setFov(getSceneData()->getDefaultFov());
}

void LaserScene::init() {
	App *app = g_engine->getApp();
	FlagMgr *flagMgr = app->getFlagMgr();
	Vec3 sum = Vec3::zero;

	_currHead = -1;
	_lasersOn = false;

	for (int head = 0; head < 5; head++) {
		Common::String headName = Common::String::format("cs2head0%d", head + 1);
		Common::String laserName = Common::String::format("cs2laser_0%d", head + 1);
		LaserData *data = &_heads[head];

		data->headPos = kHeadPositions[head];
		data->beam = g_engine->findOrCreateModel(laserName.c_str(), -1, 0);
		g_engine->setModelVisible(data->beam, false);
		data->model = g_engine->findOrCreateModel(headName.c_str(), -1, 0);
		_hitModels[head] = data->model;
		data->beamStart = data->headPos;
		data->beamStart.y = kHeadAimHeight;
		sum.x = sum.x + data->beamStart.x;
		sum.y = sum.y + data->beamStart.y;
		sum.z = sum.z + data->beamStart.z;

		if (flagMgr->getGlobalIntVar(37)) {
			data->turn = flagMgr->getGlobalIntVar(32 + head);
		} else {
			data->turn = 2;

			for (int variable = 32; variable <= 36; variable++)
				flagMgr->setGlobalIntVar(variable, 2);
		}
	}

	Vec3 center;

	center.x = sum.x * kCenterScale;
	center.y = sum.y * kCenterScale;
	center.z = sum.z * kCenterScale;
	flagMgr->setGlobalIntVar(37, 1);

	if (Gk3Engine::isDeveloperMode())
		debug("Center of heads = (%0.2f,%0.2f,%0.2f)", center.x, center.y, center.z);

	for (int head = 0; head < 5; head++) {
		LaserData *data = &_heads[head];

		for (int turn = 0; turn < 5; turn++) {
			Vec3 target = center;

			if (turn == 0)
				target = _heads[(head + 1) % 5].beamStart;
			else if (turn == 1)
				target = _heads[(head + 2) % 5].beamStart;
			else if (turn == 3)
				target = _heads[(head + 3) % 5].beamStart;
			else if (turn == 4)
				target = _heads[(head + 4) % 5].beamStart;

			Vec3 direction;

			Vector3::subtract(&direction.x, &target.x, &data->beamStart.x);
			data->heading[turn] = atan2((double)direction.x, (double)direction.z);

			if (Gk3Engine::isDeveloperMode())
				debug("Head %d, turn %d, angle= %0.2f", head, turn, data->heading[turn] * (double)kRadiansToDegrees);
		}

		Matrix4x3 matrix = Matrix4x3::identity;

		matrix.rotateY(data->heading[data->turn]);
		matrix.translateBy(&data->headPos.x);
		g_engine->setModelTransform(data->model, &matrix, -1);
	}

	_hitModels[5] = g_engine->findOrCreateModel("gra", -1, 0);
	_localTimer = new Timer();
	_localTimer->setParentToDefaultTimeSource();

	Notify none;

	app->getAnimator()->startAnimByName("cs2lasersOff", false, &none, false, false, false);
}

void LaserScene::shutdown() {
	_localTimer->destroy();
}

void LaserScene::update(uint32 time) {
	Scene::update(time);

	if (_lasersOn) {
		for (int i = 0; i < 5; i++)
			updateBeam(i);
	}

	if (_currHead < 0)
		return;

	Matrix4x3 matrix = Matrix4x3::identity;

	matrix.rotateY(_currHeading);
	matrix.translateBy(&_heads[_currHead].headPos.x);
	g_engine->setModelTransform(_heads[_currHead].model, &matrix, -1);

	float step = 0.0f;

	if (_lastUpdate) {
		int32 elapsed = time - _lastUpdate;

		step = (float)elapsed * _turnRate;
	}

	float difference = _currHeading - _tgtHeading;

	_lastUpdate = time;

	if (ABS(step) >= ABS(difference)) {
		_currHeading = _tgtHeading;
		_currHead = -1;

		if (Gk3Engine::isDeveloperMode())
			debug("Finished turning head");

		int turn = _heads[0].turn;
		if (turn == 1 || turn == 3) {
			int count = 1;
			while (count < 5 && _heads[count].turn == turn)
				count++;

			if (count == 5) {
				g_engine->getApp()->getFlagMgr()->setFlag(18, true);

				if (Gk3Engine::isDeveloperMode())
					debug("Play and wait for staircase opening here.");
			}
		}

		if (_animFinished && Notify::isValid(&_externalNotify))
			g_engine->postNotify(&_externalNotify);
	} else {
		_currHeading = step + _currHeading;

		while (_currHeading < 0.0f)
			_currHeading = _currHeading + kTwoPi;

		while (_currHeading > kTwoPi)
			_currHeading = _currHeading - kTwoPi;
	}
}

bool LaserScene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	return false;
}

bool LaserScene::onModelHover(const Point *point, const Common::String *modelName) {
	return false;
}

void LaserScene::onNotifyTarget(int code) {
	if (code == 1234) {
		prepareTurn();
	} else if (code == 1357) {
		_animFinished = true;

		if (Gk3Engine::isDeveloperMode())
			debug("Finished anim");

		if (_currHead >= 0) {
			Matrix4x3 matrix = Matrix4x3::identity;

			matrix.rotateY(_heads[_currHead].heading[_heads[_currHead].turn]);
			matrix.translateBy(&_heads[_currHead].headPos.x);
			g_engine->setModelTransform(_heads[_currHead].model, &matrix, -1);
			_currHead = -1;
		}

		if (Notify::isValid(&_externalNotify))
			g_engine->postNotify(&_externalNotify);
	}
}

void LaserScene::callSceneFunction(Notify *notify, const char *name) {
	App *app = g_engine->getApp();
	bool turnStarted = false;

	if (scumm_strnicmp(name, "turn", 4) != 0) {
		if (scumm_stricmp(name, "toggleLasers") != 0) {
			Scene::callSceneFunction(notify, name);
			return;
		}

		_lasersOn = !_lasersOn;

		for (int i = 0; i < 5; i++) {
			updateBeam(i);
			g_engine->setModelVisible(_heads[i].beam, _lasersOn);
		}

		Notify none;

		app->getAnimator()->startAnimByName(_lasersOn ? "cs2lasersOn" : "cs2lasersOff", false, &none, false, false, false);
	} else {
		char direction = name[4];
		if (direction != 'l' && direction != 'L' && direction != 'r' && direction != 'R') {
			Scene::callSceneFunction(notify, name);
			return;
		}

		startTurn(notify, direction == 'l' || direction == 'L', name[5] - '1');
		turnStarted = true;

		if (app->getFlagMgr()->isFlagSet(18)) {
			app->getFlagMgr()->setFlag(18, false);

			if (Gk3Engine::isDeveloperMode())
				debug("Play and wait for staircase closing here.");
		}
	}

	if (notify && !turnStarted && Notify::isValid(notify))
		g_engine->postNotify(notify);
}

void LaserScene::startTurn(const Notify *notify, bool left, int index) {
	if (index < 0 || index >= 5) {
		warning("LaserScene::startTurn(): head index %d out of range", index);
		return;
	}

	_turnLeft = left;
	_turnHead = index;

	if (notify) {
		_externalNotify.setTarget(notify->getTarget());
		_externalNotify.setCode(notify->getCode());
	} else {
		warning("LaserScene::startTurn(): no notify given");
		_externalNotify.setTarget(0);
		_externalNotify.setCode(0);
	}

	_localTimer->setPeriod(450);

	Notify *timerNotify = _localTimer->getNotify();

	timerNotify->setTarget(getHandle());
	timerNotify->setCode(1234);
	_localTimer->start();

	int nextTurn;

	if (left)
		nextTurn = _heads[index].turn + 1;
	else
		nextTurn = _heads[index].turn + 4;

	Common::String animName = Common::String::format("GraCs2TrnHead%c%d", left ? 'L' : 'R', nextTurn % 5);

	_animFinished = false;

	Notify finished(this, 1357);

	g_engine->getApp()->getAnimator()->startAnimByName(animName.c_str(), false, &finished, false, false, false);
}

void LaserScene::prepareTurn() {
	_currHead = _turnHead;

	LaserData *head = &_heads[_turnHead];

	_currHeading = head->heading[head->turn];

	if (_turnLeft)
		head->turn = (head->turn + 1) % 5;
	else
		head->turn = (head->turn + 4) % 5;

	if (_turnHead >= 0 && _turnHead <= 4)
		g_engine->getApp()->getFlagMgr()->setGlobalIntVar(32 + _turnHead, head->turn);

	_tgtHeading = head->heading[head->turn];

	while (_tgtHeading < 0.0f)
		_tgtHeading = _tgtHeading + kTwoPi;

	while (_tgtHeading > kTwoPi)
		_tgtHeading = _tgtHeading - kTwoPi;

	while (_currHeading < 0.0f)
		_currHeading = _currHeading + kTwoPi;

	while (_currHeading > kTwoPi)
		_currHeading = _currHeading - kTwoPi;

	float turnAngle;

	if (_turnLeft) {
		if (_tgtHeading <= _currHeading)
			turnAngle = kTwoPi - _currHeading + _tgtHeading;
		else
			turnAngle = _tgtHeading - _currHeading;
	} else {
		if (_tgtHeading >= _currHeading)
			turnAngle = _tgtHeading - kTwoPi - _currHeading;
		else
			turnAngle = _tgtHeading - _currHeading;
	}

	_lastUpdate = 0;
	_turnRate = turnAngle / kTurnMsPerRadian;
}

void LaserScene::updateBeam(int index) {
	LaserData *head = &_heads[index];
	Matrix4x3 ray = Matrix4x3::identity;

	ray.translateZ = ray.translateZ + kRayLength;

	float angle;

	if (index == _currHead)
		angle = _currHeading;
	else
		angle = head->heading[head->turn];

	ray.rotateY(angle);
	ray.translateBy(&head->beamStart.x);

	Vec3 rayEnd;

	rayEnd.x = ray.translateX;
	rayEnd.y = ray.translateY;
	rayEnd.z = ray.translateZ;

	char hitModelName[32];
	Vec3 hitPoint = rayEnd;
	int traced = g_engine->traceSceneRay(getSceneData()->getGraphicsScene(), &head->beamStart, &rayEnd, hitModelName, 31, &hitPoint, nullptr, nullptr, nullptr, nullptr);
	if (!traced && Gk3Engine::isDeveloperMode())
		warning("LaserScene::updateBeam(): the ray of head %d hits nothing", index);

	Vector3 beamStart(head->beamStart.x, head->beamStart.y, head->beamStart.z);
	Vector3 toHit;

	Vector3::subtract(&toHit.x, &head->beamStart.x, &hitPoint.x);

	float beamLength = (float)toHit.length();

	for (int i = 0; i < 6; i++) {
		Vec3 other;
		int picked = g_engine->pickModelBySegment(&_hitModels[i], 1, &head->beamStart, &rayEnd, &other);
		if (picked && picked != head->model) {
			double distance = beamStart.distanceTo(&other.x);
			if (distance < beamLength)
				beamLength = (float)distance;
		}
	}

	Matrix4x3 beam = Matrix4x3::identity;

	beam.scale(kBeamWidthScale, kBeamWidthScale, (beamLength - kBeamOffset) * kBeamLengthScale);

	if (index == _currHead)
		beam.rotateY(_currHeading);
	else
		beam.rotateY(head->heading[head->turn]);

	Vector3 direction;

	Vector3::subtract(&direction.x, &rayEnd.x, &head->beamStart.x);
	direction.normalize();
	direction.x = direction.x * kBeamOffset;
	direction.y = direction.y * kBeamOffset;
	direction.z = direction.z * kBeamOffset;
	beam.translateBy(&head->beamStart.x);
	beam.translateBy(&direction.x);
	g_engine->setModelTransform(head->beam, &beam, -1);
}

LaserData::LaserData() : beam(0), model(0), beamStart(Vec3::huge), headPos(Vec3::zero), turn(0) {
	for (int i = 0; i < 5; i++)
		heading[i] = 0.0f;
}

bool LaserData::persist(Persist *persist, const char *name) {
	const int defaultModelRef = 0;
	const int defaultZeroInt = 0;
	bool result = true;

	persist->beginObject(name);

	if (!persist->persistModelHandle("beam", &beam, &defaultModelRef))
		result = false;

	if (!persist->persistModelHandle("model", &model, &defaultModelRef))
		result = false;

	if (!Persist::persistVec3(persist, "beamStart", &beamStart, &Vec3::zero))
		result = false;

	if (!Persist::persistVec3(persist, "headPos", &headPos, &Vec3::zero))
		result = false;

	if (!persist->persistFloatRange("heading", heading, heading + 5, 0))
		result = false;

	if (!Persist::persistValue(persist, "turn", &turn, &defaultZeroInt))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
