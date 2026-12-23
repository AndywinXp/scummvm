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
#include "gk3/anim/g_anim.h"
#include "gk3/game/anim_blend.h"
#include "gk3/game/head_turn.h"
#include "gk3/game/head_turn_look_angle_event.h"
#include "gk3/game/head_turn_look_at_event.h"
#include "gk3/game/head_turn_turn_event.h"
#include "gk3/game/look_target.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/persist/class_info.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

static const float kHeadTurnPi = 3.1415927f;
static const float kHeadTurnTwoPi = 6.2831855f;
static const float kHeadTurnHalfPi = 1.5707964f;
static const float kHeadTurnAngleThreshold = 0.15000001f;
static const float kHeadTurnPercentToFraction = 0.0099999998f;
static const double kHeadTurnEpsilon = 0.0000009999999974752427;
static const float kHeadTurnUnsetPosition = 2147483648.0f;
static const int kHeadTurnCodeLookAt = 3;
static const int kHeadTurnCodeTurn = 4;

HeadTurn::HeadTurn() : _animHorizNeg(nullptr), _animHorizPos(nullptr), _animVertNeg(nullptr), _animVertPos(nullptr), _curAnimHoriz(nullptr), _curAnimVert(nullptr), _angleHoriz(0.0f), _angleVert(0.0f), _dirty(true), _disabled(false), _framesPerRadHorizNeg(0.0f), _framesPerRadVertNeg(0.0f), _framesPerRadHorizPos(0.0f), _framesPerRadVertPos(0.0f), _mode(0), _scale(0.0f), _heading(kHeadTurnUnsetPosition), _model(nullptr), _vertexMesh(-1), _flag4Group(-1), _flag4VertexCount(-1), _forwardGroup(-1), _forwardVertex(-1), _pendingNotify(0, 0) {
	ClassInfo::registerObject("HeadTurn", this);
	_turnLimits = Vec4::zero;
	_lookLimits = Vec4::zero;
	_targetPos.x = 0.0f;
	_targetPos.y = 0.0f;
	_targetPos.z = 0.0f;
	_headOffset = Vec3::zero;
	_eyePos.x = kHeadTurnUnsetPosition;
	_eyePos.y = kHeadTurnUnsetPosition;
	_eyePos.z = kHeadTurnUnsetPosition;
}

HeadTurn::~HeadTurn() {
	ClassInfo::unregisterObject("HeadTurn", this);
	clear();
}

ClassInfo *HeadTurn::initClassInfo() {
	return new ClassInfo("HeadTurn", 1, 236, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

void *HeadTurn::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "HeadTurn", kInstanceKindTransient);
}

void HeadTurn::clear() {
	delete _animHorizNeg;
	_animHorizNeg = nullptr;
	delete _animHorizPos;
	_animHorizPos = nullptr;
	delete _animVertNeg;
	_animVertNeg = nullptr;
	delete _animVertPos;
	_animVertPos = nullptr;
}

void HeadTurn::assignAnimBlend(AnimBlend **slot, AnimBlend *blend) {
	if (*slot != blend) {
		if (*slot)
			(*slot)->unlockEntries();

		*slot = blend;

		if (blend)
			blend->lockEntries();
	}
}

bool HeadTurn::init(GModel *model, const RefPtr<CharacterData> &character, const Vec3 *headOffset, float scale) {
	clear();

	Common::String baseName = character->modelName;
	Common::String animNames[4];

	animNames[0] = baseName + "TurnHeadL";
	animNames[1] = baseName + "TurnHeadR";
	animNames[2] = baseName + "TurnHeadUp";
	animNames[3] = baseName + "TurnHeadDown";

	if (Gk3Engine::isDeveloperMode()) {
		Common::String missing;

		for (int i = 0; i < 4; i++) {
			if (!g_engine->getFileMgr()->fileExists((animNames[i] + g_engine->getAnimDefaultExtension()).c_str()))
				missing += " " + animNames[i] + g_engine->getAnimDefaultExtension();
		}

		if (missing.size() != 0) {
			warning("Missing the following head turn animations:%s", missing.c_str());
			return false;
		}
	}

	_model = model;
	_vertexMesh = character->headMeshIndex;
	_animHorizNeg = AnimBlend::create(animNames[0].c_str(), false);
	_animHorizPos = AnimBlend::create(animNames[1].c_str(), false);
	_animVertNeg = AnimBlend::create(animNames[2].c_str(), false);
	_animVertPos = AnimBlend::create(animNames[3].c_str(), false);
	_animHorizNeg->setModel(_model);
	_animHorizPos->setModel(_model);
	_animVertNeg->setModel(_model);
	_animVertPos->setModel(_model);
	_headOffset = *headOffset;
	_scale = scale;
	_model->findGroupWithFlag4(_vertexMesh, &_flag4Group, &_flag4VertexCount);
	_model->findForwardVertex(_vertexMesh, &_forwardGroup, &_forwardVertex);

	float left = -_animHorizNeg->getMaxYawChange();
	float right = _animHorizPos->getMaxYawChange();
	float up = -_animVertNeg->getMaxPitchChange();
	float down = _animVertPos->getMaxPitchChange();

	if (left < 0.0f)
		left = -left;

	if (right < 0.0f)
		right = -right;

	if (up < 0.0f)
		up = -up;

	if (down < 0.0f)
		down = -down;

	if (left > kHeadTurnHalfPi)
		left = kHeadTurnHalfPi;

	if (right > kHeadTurnHalfPi)
		right = kHeadTurnHalfPi;

	if (up > kHeadTurnHalfPi)
		up = kHeadTurnHalfPi;

	if (down > kHeadTurnHalfPi)
		down = kHeadTurnHalfPi;

	_turnLimits = character->headFov;
	if (_turnLimits.minY > (double)up && fabs(_turnLimits.minY - up) >= kHeadTurnEpsilon) {
		if (Gk3Engine::isDeveloperMode())
			warning("HeadTurn::Init: Model(%s) look up FOV(%5.3f) exceeds animation range(%5.3f)", _model->getName(), _turnLimits.minY * 57.295776, up * 57.295776);

		_turnLimits.minY = up;
	}

	if (_turnLimits.maxY > (double)down && fabs(_turnLimits.maxY - down) >= kHeadTurnEpsilon) {
		if (Gk3Engine::isDeveloperMode())
			warning("HeadTurn::Init: Model(%s) look down FOV(%5.3f) exceeds animation range(%5.3f)", _model->getName(), _turnLimits.maxY * 57.295776, down * 57.295776);

		_turnLimits.maxY = down;
	}

	if (_turnLimits.minX > (double)left && fabs(_turnLimits.minX - left) >= kHeadTurnEpsilon) {
		if (Gk3Engine::isDeveloperMode())
			warning("HeadTurn::Init: Model(%s) look left FOV(%5.3f) exceeds animation range(%5.3f)", _model->getName(), _turnLimits.minX * 57.295776, left * 57.295776);

		_turnLimits.minX = left;
	}

	if (_turnLimits.maxX > (double)right && fabs(_turnLimits.maxX - right) >= kHeadTurnEpsilon) {
		if (Gk3Engine::isDeveloperMode())
			warning("HeadTurn::Init: Model(%s) look right FOV(%5.3f) exceeds animation range(%5.3f)", _model->getName(), _turnLimits.maxX * 57.295776, right * 57.295776);

		_turnLimits.maxX = right;
	}

	const Vec4 *comfortable = &character->headComfortableFov;

	_lookLimits.minX = _turnLimits.minX < (double)comfortable->minX ? _turnLimits.minX : comfortable->minX;
	_lookLimits.maxX = _turnLimits.maxX < (double)comfortable->maxX ? _turnLimits.maxX : comfortable->maxX;
	_lookLimits.minY = _turnLimits.minY < (double)comfortable->minY ? _turnLimits.minY : comfortable->minY;
	_lookLimits.maxY = _turnLimits.maxY < (double)comfortable->maxY ? _turnLimits.maxY : comfortable->maxY;
	_turnLimits.minX = -_turnLimits.minX;
	_turnLimits.minY = -_turnLimits.minY;
	_lookLimits.minX = -_lookLimits.minX;
	_lookLimits.minY = -_lookLimits.minY;

	_animHorizNeg->touch();
	_framesPerRadHorizNeg = chopDiv(_animHorizNeg->getNumFrames() - 1, left);
	_animHorizPos->touch();
	_framesPerRadHorizPos = chopDiv(_animHorizPos->getNumFrames() - 1, right);
	_animVertNeg->touch();
	_framesPerRadVertNeg = chopDiv(_animVertNeg->getNumFrames() - 1, up);
	_animVertPos->touch();
	_framesPerRadVertPos = chopDiv(_animVertPos->getNumFrames() - 1, down);
	_nodeTransforms.capture(_model);
	return true;
}

Vec2 *HeadTurn::computeLookAngles(Vec2 *out, const float *target) {
	float yaw = _eyePos.headingTo(target) - _heading;
	if (yaw < -kHeadTurnPi) {
		do {
			yaw = yaw + kHeadTurnTwoPi;
		} while (yaw < -kHeadTurnPi);
	}

	if (yaw > kHeadTurnPi) {
		do {
			yaw = yaw - kHeadTurnTwoPi;
		} while (yaw > kHeadTurnPi);
	}

	Vector3 delta;

	Vector3::subtract(&delta.x, target, &_eyePos.x);

	double pitch = delta.getPitch();
	while (pitch < -kHeadTurnPi)
		pitch = pitch + kHeadTurnTwoPi;

	while (pitch > kHeadTurnPi)
		pitch = pitch - kHeadTurnTwoPi;

	out->x = yaw;
	out->y = (float)pitch;
	return out;
}

bool HeadTurn::checkLookLimits(const Vec2 *delta, const Vec4 *limits, Vec2 *outOvershoot) {
	bool inRange = true;
	float horizontal = _angleHoriz + delta->x;
	float vertical = _angleVert + delta->y;
	Vec2 overshoot = Vec2::zero;

	if (horizontal < limits->minX) {
		overshoot.x = horizontal - limits->minX;
		inRange = false;
	} else if (horizontal > limits->maxX) {
		overshoot.x = horizontal - limits->maxX;
		inRange = false;
	}

	float limit = -limits->maxY;
	if (vertical < limit) {
		overshoot.y = vertical - limit;
	} else {
		limit = -limits->minY;
		if (vertical > limit)
			overshoot.y = vertical - limit;
	}

	if (outOvershoot)
		*outOvershoot = overshoot;

	return inRange;
}

void HeadTurn::setLookAtTarget(const RefPtr<LookTarget> &target, const Notify *notify) {
	_mode = 1;
	_targetRef = target;

	const float *position = _targetRef->getPosition();
	Vector3 current;

	current.x = position[0];
	current.y = position[1];
	current.z = position[2];

	if (!_targetPos.approxEquals(&current.x)) {
		_targetPos.x = 0.0f;
		_targetPos.y = 0.0f;
		_targetPos.z = 0.0f;
		_dirty = true;
	}

	setPendingNotify(notify);
}

void HeadTurn::setPendingNotify(const Notify *notify) {
	Notify previous(_pendingNotify.getTarget(), _pendingNotify.getCode());

	g_engine->postNotify(&previous);

	if (notify) {
		_pendingNotify.setTarget(notify->getTarget());
		_pendingNotify.setCode(notify->getCode());
	} else {
		_pendingNotify.setTarget(0);
		_pendingNotify.setCode(0);
	}
}

void HeadTurn::turn(int32 horizontalPercent, int32 verticalPercent, int32 duration, int priority, const Notify *notify) {
	float horizontal;
	float vertical;

	if (horizontalPercent <= 0)
		horizontal = chopMul(chopMul(horizontalPercent, _turnLimits.minX), -kHeadTurnPercentToFraction);
	else
		horizontal = chopMul(chopMul(horizontalPercent, _turnLimits.maxX), kHeadTurnPercentToFraction);

	if (verticalPercent <= 0)
		vertical = chopMul(chopMul(verticalPercent, _turnLimits.maxY), -kHeadTurnPercentToFraction);
	else
		vertical = chopMul(chopMul(verticalPercent, _turnLimits.minY), kHeadTurnPercentToFraction);

	RefPtr<HeadTurnTurnEvent> event(new HeadTurnTurnEvent(this));

	event->turnHoriz = horizontal;
	event->turnVert = vertical;
	event->setEndTime(0);
	event->setDuration(duration);

	Notify eventNotify(this, kHeadTurnCodeTurn);

	event->setNotify(&eventNotify);

	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (notify && !notify->getTarget() && current.get() && current->getType() == kHeadTurnEventTurn && static_cast<HeadTurnTurnEvent *>(current.get())->getNotify()->getTarget()) {
		HeadTurnTurnEvent *existing = static_cast<HeadTurnTurnEvent *>(current.get());
		Vec2 angles;

		existing->assignFrom(event.get());
		existing->turnHoriz = event->turnHoriz;
		existing->turnVert = event->turnVert;
		existing->owner = event->owner;
		angles.x = existing->turnHoriz;
		angles.y = existing->turnVert;
		setTargetAngles(&angles, nullptr);
		return;
	}

	int notifyTarget = 0;
	int notifyCode = 0;

	if (notify) {
		notifyTarget = notify->getTarget();
		notifyCode = notify->getCode();
	}

	queueEvent(event, priority, 0, notifyTarget, notifyCode);
}

void HeadTurn::clearTarget(const Notify *notify) {
	_mode = 0;
	_targetPos.x = 0.0f;
	_targetPos.y = 0.0f;
	_targetPos.z = 0.0f;
	_dirty = true;
	setPendingNotify(notify);
}

void HeadTurn::setAnglesAndQueueIdle(const Vec2 *angles, int priority, int deadline, const Notify *notify) {
	setTargetAngles(angles, nullptr);
	queueIdleEvent(priority, deadline, notify);
}

void HeadTurn::turnByOffset(const Vec2 *delta, int priority, int deadline, const Notify *notify) {
	Vec2 angles;

	angles.y = _angleVert + delta->y;
	angles.x = _angleHoriz + delta->x;
	setAnglesAndQueueIdle(&angles, priority, deadline, notify);
}

void HeadTurn::lookAtAngles(const Vec2 *angles, bool lowPriority, int priority, bool noHorizontalLimit) {
	RefPtr<HeadTurnLookAngleEvent> event(new HeadTurnLookAngleEvent(this));

	event->horizAngle = angles->x;
	event->vertAngle = angles->y;

	if (g_engine->getDebugManagerFlag(26))
		noHorizontalLimit = true;

	const Vec4 *limits = lowPriority ? &_lookLimits : &_turnLimits;
	if (event->vertAngle >= (double)limits->minY) {
		if (event->vertAngle > (double)limits->maxY)
			event->vertAngle = limits->maxY;
	} else {
		event->vertAngle = limits->minY;
	}

	if (!noHorizontalLimit) {
		if (event->horizAngle < (double)limits->minX)
			event->horizAngle = limits->minX;
		else if (event->horizAngle > (double)limits->maxX)
			event->horizAngle = limits->maxX;
	}

	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getType() == kHeadTurnEventLookAngle) {
		HeadTurnLookAngleEvent *existing = static_cast<HeadTurnLookAngleEvent *>(current.get());
		Vec2 newAngles;

		existing->horizAngle = event->horizAngle;
		existing->vertAngle = event->vertAngle;
		existing->owner = event->owner;
		newAngles.x = event->horizAngle;
		newAngles.y = event->vertAngle;
		setTargetAngles(&newAngles, nullptr);
	} else {
		queueEvent(event, priority, 0, 0, 0);
	}
}

void HeadTurn::stopLookAt() {
	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get()) {
		int32 type = current->getType();
		if (type >= kHeadTurnEventLookAt && type <= kHeadTurnEventLookAngle)
			stop(0, nullptr);
	}
}

void HeadTurn::onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) {
	int32 type = event->getType();
	if (type == kHeadTurnEventTurn || (type > kActorFaceEventLookAtOffset && type <= kHeadTurnEventLookAngle)) {
		clearTarget(nullptr);
		advance();
	}
}

void HeadTurn::onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) {
	int32 type = event->getType();
	if (type == kHeadTurnEventTurn || (type > kActorFaceEventLookAtOffset && type <= kHeadTurnEventLookAngle)) {
		clearTarget(nullptr);
		advance();
	}
}

void HeadTurn::startEvent(const RefPtr<ActorFaceEvent> &event) {
	Vec2 angles;

	switch (event->getType()) {
	case kHeadTurnEventTurn: {
		HeadTurnTurnEvent *turnEvent = static_cast<HeadTurnTurnEvent *>(event.get());

		turnEvent->setEndTime(0);
		angles.x = turnEvent->turnHoriz;
		angles.y = turnEvent->turnVert;
		setTargetAngles(&angles, nullptr);
		break;
	}

	case kHeadTurnEventLookAt: {
		HeadTurnLookAtEvent *lookAtEvent = static_cast<HeadTurnLookAtEvent *>(event.get());

		lookAtEvent->setEndTime(0);
		setLookAtTarget(lookAtEvent->target, nullptr);
		break;
	}

	case kHeadTurnEventLookAngle: {
		HeadTurnLookAngleEvent *angleEvent = static_cast<HeadTurnLookAngleEvent *>(event.get());

		angles.x = angleEvent->horizAngle;
		angles.y = angleEvent->vertAngle;
		setTargetAngles(&angles, nullptr);
		break;
	}

	default:
		break;
	}
}

void HeadTurn::update(int32 elapsed) {
	if (_disabled)
		return;

	updateTime(g_engine->getTime());
	_nodeTransforms.capture(_model);

	if (_mode == 1) {
		const float *position = _targetRef->getPosition();
		Vector3 current;

		current.x = position[0];
		current.y = position[1];
		current.z = position[2];

		if (!_targetPos.approxEquals(&current.x)) {
			_dirty = true;
			_targetPos = current;
		}
	}

	if (_dirty) {
		applyTarget();
		_dirty = false;
	}

	if (_curAnimHoriz)
		_curAnimHoriz->advance(elapsed);

	if (_curAnimVert)
		_curAnimVert->advance(elapsed);

	if (_pendingNotify.getTarget() && _mode) {
		bool horizontalDone = !_curAnimHoriz || !_curAnimHoriz->getCurrentFrame();
		bool verticalDone = !_curAnimVert || !_curAnimVert->getCurrentFrame();
		if (horizontalDone && verticalDone)
			setPendingNotify(nullptr);
	}
}

void HeadTurn::finishUpdate() {
	if (_curAnimHoriz)
		_curAnimHoriz->visitEntriesNop();

	if (_curAnimVert)
		_curAnimVert->visitEntriesNop();
}

void HeadTurn::setHorizontalFrames(int32 frames) {
	AnimBlend *current = _curAnimHoriz;
	int32 targetFrames = frames;

	if (current && current->getCurrentFrame() > 0) {
		if (!frames || (frames > 0 && current == _animHorizNeg) || (frames < 0 && current == _animHorizPos)) {
			Notify notify(this, 1);

			current->resetBlend(&notify);
			return;
		}
	}

	if (frames < 0) {
		assignAnimBlend(&_curAnimHoriz, _animHorizNeg);
		targetFrames = -frames;
		_curAnimHoriz->setTargetFrame(targetFrames, nullptr);
	} else if (frames > 0) {
		assignAnimBlend(&_curAnimHoriz, _animHorizPos);
		_curAnimHoriz->setTargetFrame(targetFrames, nullptr);
	} else if (current) {
		if (current->getCurrentFrame())
			current->setTargetFrame(0, nullptr);
		else
			assignAnimBlend(&_curAnimHoriz, nullptr);
	}
}

void HeadTurn::setVerticalFrames(int32 frames) {
	AnimBlend *current = _curAnimVert;
	int32 targetFrames = frames;

	if (current && current->getCurrentFrame() > 0) {
		if (!frames || (frames < 0 && current == _animVertPos) || (frames > 0 && current == _animVertNeg)) {
			Notify notify(this, 2);

			current->resetBlend(&notify);
			return;
		}
	}

	if (frames > 0) {
		assignAnimBlend(&_curAnimVert, _animVertPos);
		_curAnimVert->setTargetFrame(targetFrames, nullptr);
	} else if (frames < 0) {
		assignAnimBlend(&_curAnimVert, _animVertNeg);
		targetFrames = -frames;
		_curAnimVert->setTargetFrame(targetFrames, nullptr);
	} else if (current) {
		if (current->getCurrentFrame())
			current->setTargetFrame(0, nullptr);
		else
			assignAnimBlend(&_curAnimVert, nullptr);
	}
}

void HeadTurn::setTargetAngles(const Vec2 *angles, const Notify *notify) {
	_mode = 2;

	if (fabs(angles->x - _angleHoriz) >= kHeadTurnEpsilon || fabs(angles->y - _angleVert) >= kHeadTurnEpsilon) {
		_angleHoriz = angles->x;
		_angleVert = angles->y;
		_dirty = true;
	}

	setPendingNotify(notify);
}

void HeadTurn::applyTarget() {
	if (!_mode) {
		setHorizontalFrames(0);
		setVerticalFrames(0);
		_angleHoriz = 0.0f;
		_angleVert = 0.0f;
		return;
	}

	bool inRange = true;

	if (_mode == 1) {
		Vec2 target;

		computeLookAngles(&target, &_targetPos.x);

		if (!(kHeadTurnAngleThreshold > fabs(_angleHoriz - target.x)))
			_angleHoriz = target.x;

		if (fabs(_angleVert - target.y) >= 0.15000001)
			_angleVert = target.y;
	}

	int32 horizontalFrames = 0;

	if (_angleHoriz > kHeadTurnEpsilon) {
		if (_angleHoriz > _turnLimits.maxX)
			inRange = false;
		else
			horizontalFrames = horizontalFramesPositive(_angleHoriz);
	} else if (_angleHoriz < kHeadTurnEpsilon) {
		if (_angleHoriz < _turnLimits.minX)
			inRange = false;
		else
			horizontalFrames = horizontalFramesNegative(_angleHoriz);
	}

	if (!inRange && Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(26))
		warning("Warning: model %s unable to turn head - horiz angle of %.2f exceeds limits", _model->getName(), _angleHoriz * 57.295776);

	int32 verticalFrames = 0;

	if (inRange) {
		bool verticalInRange = true;

		if (_angleVert > kHeadTurnEpsilon) {
			if (_angleVert > _turnLimits.maxY)
				verticalInRange = false;
			else
				verticalFrames = verticalFramesPositive(_angleVert);
		} else if (_angleVert < kHeadTurnEpsilon) {
			if (_angleVert < _turnLimits.minY)
				verticalInRange = false;
			else
				verticalFrames = verticalFramesNegative(_angleVert);
		}

		if (!verticalInRange && Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(26))
			warning("Warning: model %s unable to turn head - vert angle of %.2f exceeds limits", _model->getName(), _angleVert * 57.295776);
	}

	setHorizontalFrames(horizontalFrames);
	setVerticalFrames(verticalFrames);
}

void HeadTurn::setEyePosAndHeading(const float *eyePos, float heading) {
	Vector3 eye;

	eye.x = eyePos[0];
	eye.y = eyePos[1];
	eye.z = eyePos[2];

	float headingDelta = heading - _heading;
	if (eye.distanceSquaredTo(&_eyePos.x) > 4.0 || fabs(headingDelta) > 0.1) {
		_eyePos = eye;
		_heading = heading;
		_dirty = true;
	}
}

void HeadTurn::getHeadPosition(Vec3 *out) {
	_model->touch();

	GMesh *mesh = nullptr;

	if (_vertexMesh >= 0 && _vertexMesh < _model->getMeshCount())
		mesh = _model->getMesh(_vertexMesh);
	else
		warning("HeadTurn::getHeadPosition(): head mesh %d is out of range", _vertexMesh);

	if (mesh) {
		const Matrix4x3 *matrix = mesh->getMatrix();
		BoundingBox *bounds = mesh->getBoundingBox();

		out->x = matrix->translateX;
		out->y = matrix->translateY;
		out->z = matrix->translateZ;
		out->x = out->x + (bounds->min.x + bounds->max.x) / 2.0f;
		out->y = (bounds->min.y + bounds->max.y) / 2.0f + out->y;
		out->z = (bounds->min.z + bounds->max.z) / 2.0f + out->z;
	} else {
		out->x = 0.0f;
		out->y = 0.0f;
		out->z = 0.0f;
	}

	out->x = _headOffset.x + out->x;
	out->y = _headOffset.y + out->y;
	out->z = _headOffset.z + out->z;
}

void HeadTurn::getCurrentTurn(Vec3 *headPosition, float *yaw, float *pitch) {
	getHeadPosition(headPosition);
	*yaw = 0.0f;
	*pitch = 0.0f;

	if (_curAnimHoriz) {
		double rate = _curAnimHoriz == _animHorizNeg ? -_framesPerRadHorizNeg : _framesPerRadHorizPos;

		*yaw = chopAdd(chopDiv(_curAnimHoriz->getCurrentFrame(), rate), *yaw);
	}

	if (_curAnimVert) {
		double rate = _curAnimVert == _animVertNeg ? -_framesPerRadVertNeg : _framesPerRadVertPos;

		*pitch = chopAdd(chopDiv(_curAnimVert->getCurrentFrame(), rate), *pitch);
	}
}

void HeadTurn::onNotifyTarget(int code) {
	EventQueue::onNotifyTarget(code);

	AnimBlend **slot = nullptr;

	if (code == 1) {
		slot = &_curAnimHoriz;
	} else if (code == 2) {
		slot = &_curAnimVert;
	} else {
		if (code > 2 && code <= 4) {
			RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
			if (current.get()) {
				int32 type = current->getType();
				if (type == kHeadTurnEventTurn || type == kHeadTurnEventLookAt) {
					clearTarget(nullptr);
					advance();
				}
			}
		}

		return;
	}

	AnimBlend *blend = *slot;
	if (blend && !blend->getTargetFrame() && !blend->getCurrentFrame())
		assignAnimBlend(slot, nullptr);

	_dirty = true;
}

int32 HeadTurn::horizontalFramesNegative(float angle) {
	return (int32)chopMul(angle, _framesPerRadHorizNeg);
}

int32 HeadTurn::horizontalFramesPositive(float angle) {
	return (int32)chopMul(angle, _framesPerRadHorizPos);
}

int32 HeadTurn::verticalFramesNegative(float angle) {
	return (int32)chopMul(angle, _framesPerRadVertNeg);
}

int32 HeadTurn::verticalFramesPositive(float angle) {
	return (int32)chopMul(angle, _framesPerRadVertPos);
}

void HeadTurn::disable() {
	if (!_disabled) {
		_disabled = true;

		if (_curAnimHoriz)
			_curAnimHoriz->finishBlend();

		if (_curAnimVert)
			_curAnimVert->finishBlend();
	}
}

void HeadTurn::enable() {
	if (_disabled) {
		_disabled = false;

		if (_curAnimHoriz)
			_curAnimHoriz->resume();

		if (_curAnimVert)
			_curAnimVert->resume();
	}
}

HeadTurnLookAngleEvent::HeadTurnLookAngleEvent(HeadTurn *headTurn) : ActorFaceEvent(kHeadTurnEventLookAngle), horizAngle(0.0f), vertAngle(0.0f), owner(headTurn) {
}

HeadTurnLookAngleEvent::~HeadTurnLookAngleEvent() {
}

HeadTurnLookAtEvent::HeadTurnLookAtEvent(HeadTurn *headTurn) : ActorFaceEyesEvent(kHeadTurnEventLookAt), owner(headTurn) {
}

HeadTurnLookAtEvent::~HeadTurnLookAtEvent() {
}

void HeadTurnLookAtEvent::assignFrom(const HeadTurnLookAtEvent *other) {
	ActorFaceEyesEvent::assignFrom(other);
	target = other->target;
	owner = other->owner;
}

HeadTurnTurnEvent::HeadTurnTurnEvent(HeadTurn *headTurn) : ActorFaceEyesEvent(kHeadTurnEventTurn), turnHoriz(0.0f), turnVert(0.0f), owner(headTurn) {
}

HeadTurnTurnEvent::~HeadTurnTurnEvent() {
}

} // End of namespace Gk3
