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
#include "gk3/base/rect.h"
#include "gk3/game/actor_face_eye_spec_map.h"
#include "gk3/game/actor_face_eyes.h"
#include "gk3/game/actor_face_eyes_glance_event.h"
#include "gk3/game/actor_face_eyes_look_at_event.h"
#include "gk3/game/look_target.h"
#include "gk3/graphics/g_sprite.h"

namespace Gk3 {

static const float kEyeAngleHalfPi = 1.5707964f;
static const float kEyeAnglePi = 3.1415927f;
static const float kEyeAngleTwoPi = 6.2831855f;

ActorFaceEyes::ActorFaceEyes(int16 type, int flags) : ActorFaceComponent(type, flags), _lookQueue(this), _jitterOffset(0, 0), _jitterDisabled(false), _nextJitterTime(0), _leftEyeSprite(0, 0), _rightEyeSprite(0, 0) {
	addChild(&_leftEyeSprite);
	addChild(&_rightEyeSprite);
	_leftEyePos.x = 0.0f;
	_leftEyePos.y = 0.0f;
	_leftEyePos.z = 0.0f;
	_rightEyePos.x = 0.0f;
	_rightEyePos.y = 0.0f;
	_rightEyePos.z = 0.0f;
	_leftLook = Vec2::zero;
	_rightLook = Vec2::zero;
}

ActorFaceEyes::~ActorFaceEyes() {
}

void ActorFaceEyes::acquireTexture(const char *name) {
}

void ActorFaceEyes::releaseTexture(const char *name) {
}

bool ActorFaceEyes::attach(Actor *owner, const RefPtr<FaceData> &faceData) {
	if (!ActorFaceComponent::attach(owner, faceData))
		return false;

	if (owner && faceData->eyes.leftEyeName.size() != 0 && faceData->eyes.rightEyeName.size() != 0) {
		float halfSeparation = faceData->eyes.eyeSeparation * 0.5f;
		float depth = (float)sqrt((double)faceData->eyes.headRadius * faceData->eyes.headRadius - (double)halfSeparation * halfSeparation);

		_leftEyePos.x = -halfSeparation;
		_leftEyePos.y = 0.0f;
		_leftEyePos.z = depth;
		_rightEyePos.x = halfSeparation;
		_rightEyePos.y = 0.0f;
		_rightEyePos.z = depth;
		setSprites(faceData->eyes.leftEyeName.c_str(), faceData->eyes.rightEyeName.c_str());
		setLook(&Vec2::zero, &Vec2::zero, false);
	} else {
		_leftEyeSprite.setSpriteHandle(0);
		_rightEyeSprite.setSpriteHandle(0);
	}

	return true;
}

void ActorFaceEyes::resetJitterTimer() {
	_nextJitterTime = 0;
}

bool ActorFaceEyes::checkLookLimits(const float *direction, const float *fov, Vec2 *outOvershoot) {
	Vec2 outLeft;
	Vec2 outRight;
	bool inRange = true;
	Vec2 overshoot = Vec2::zero;

	directionToEyeAngles(direction, &outLeft, &outRight);

	float halfX = fov[0] * 0.5f;
	float halfY = fov[1] * 0.5f;
	float lowX = -halfX;
	if (outLeft.x < lowX || outRight.x < lowX) {
		float rightDelta = outRight.x - lowX;
		float leftDelta = outLeft.x - lowX;

		inRange = false;
		overshoot.x = leftDelta > rightDelta ? rightDelta : leftDelta;
	} else if (outLeft.x > halfX || outRight.x > halfX) {
		float rightDelta = outRight.x - halfX;
		float leftDelta = outLeft.x - halfX;

		inRange = false;
		overshoot.x = leftDelta < rightDelta ? rightDelta : leftDelta;
	}

	float lowY = -halfY;
	if (outLeft.y < lowY || outRight.y < lowY) {
		float rightDelta = outRight.y - lowY;
		float leftDelta = outLeft.y - lowY;

		inRange = false;
		overshoot.y = leftDelta > rightDelta ? rightDelta : leftDelta;
	} else if (outLeft.y > halfY || outRight.y > halfY) {
		float rightDelta = outRight.y - halfY;
		float leftDelta = outLeft.y - halfY;

		inRange = false;
		overshoot.y = leftDelta < rightDelta ? rightDelta : leftDelta;
	}

	if (outOvershoot)
		*outOvershoot = overshoot;

	return inRange;
}

void ActorFaceEyes::directionToEyeAngles(const float *direction, Vec2 *outLeft, Vec2 *outRight) {
	float minDistance = (float)(getFaceDataRef()->eyes.headRadius * 1.5);

	outLeft->x = _leftEyePos.yawTo(direction, minDistance);
	outRight->x = _rightEyePos.yawTo(direction, minDistance);

	if (-kEyeAngleHalfPi > outLeft->x) {
		outLeft->x = -kEyeAngleHalfPi;
		outRight->x = -kEyeAngleHalfPi;
	}

	if (outLeft->x > kEyeAngleHalfPi) {
		outLeft->x = kEyeAngleHalfPi;
		outRight->x = kEyeAngleHalfPi;
	}

	outLeft->y = -_leftEyePos.pitchTo(direction, minDistance);
	outRight->y = -_rightEyePos.pitchTo(direction, minDistance);

	if (outLeft->y > kEyeAngleHalfPi)
		outLeft->y = kEyeAnglePi - outLeft->y;

	if (-kEyeAngleHalfPi > outLeft->y)
		outLeft->y = -kEyeAnglePi - outLeft->y;

	if (outRight->y > kEyeAngleHalfPi)
		outRight->y = kEyeAnglePi - outRight->y;

	if (-kEyeAngleHalfPi > outRight->y)
		outRight->y = -kEyeAnglePi - outRight->y;
}

bool ActorFaceEyes::computeEyeAngles(const float *direction, Vec2 *outLeft, Vec2 *outRight, const Vec2 *ratio) {
	directionToEyeAngles(direction, outLeft, outRight);

	const FaceEyesData *eyes = &getFaceDataRef()->eyes;
	double fovX = eyes->eyeFieldOfView.x;
	double fovY = eyes->eyeFieldOfView.y;
	double halfX = fovX * 0.5;
	double halfY = fovY * 0.5;
	float value = (float)(halfX - outLeft->x);
	while (value < -kEyeAnglePi)
		value += kEyeAngleTwoPi;

	while (value > kEyeAnglePi)
		value -= kEyeAngleTwoPi;

	outLeft->x = value;

	value = (float)(halfX - outRight->x);
	while (value < -kEyeAnglePi)
		value += kEyeAngleTwoPi;

	while (value > kEyeAnglePi)
		value -= kEyeAngleTwoPi;

	outRight->x = value;

	value = (float)(halfY - outLeft->y);
	while (value < -kEyeAnglePi)
		value += kEyeAngleTwoPi;

	while (value > kEyeAnglePi)
		value -= kEyeAngleTwoPi;

	outLeft->y = value;

	value = (float)(halfY - outRight->y);
	while (value < -kEyeAnglePi)
		value += kEyeAngleTwoPi;

	while (value > kEyeAnglePi)
		value -= kEyeAngleTwoPi;

	outRight->y = value;

	float lowX = (float)(-((ratio->x - 1.0) * halfX));
	float lowY = (float)(-((ratio->y - 1.0) * halfY));
	float highX = (float)(fovX - lowX);
	float highY = (float)(fovY - lowY);
	float scaleX = (float)(1.0 / halfX);
	float scaleY = (float)(1.0 / (float)halfY);
	bool leftYawInRange = true;
	bool rightYawInRange = true;
	bool leftPitchInRange = true;
	bool rightPitchInRange = true;

	outLeft->x = (float)clampScaleRange(&leftYawInRange, outLeft->x, eyes->maxLookDistance.x, scaleX, lowX, highX);
	outRight->x = (float)clampScaleRange(&rightYawInRange, outRight->x, eyes->maxLookDistance.x, scaleX, lowX, highX);
	outLeft->y = (float)clampScaleRange(&leftPitchInRange, outLeft->y, eyes->maxLookDistance.y, scaleY, lowY, highY);
	outRight->y = (float)clampScaleRange(&rightPitchInRange, outRight->y, eyes->maxLookDistance.y, scaleY, lowY, highY);

	Vec2 swapped = *outLeft;

	*outLeft = *outRight;
	*outRight = swapped;
	return leftYawInRange || rightYawInRange;
}

double ActorFaceEyes::clampScaleRange(bool *inRange, float value, float maxLook, float scale, float low, float high) {
	double clamped = value;

	if (value >= (double)low) {
		if (clamped > high) {
			*inRange = false;
			clamped = high;
		}
	} else {
		*inRange = false;
		clamped = low;
	}

	return clamped * maxLook * scale - maxLook;
}

void ActorFaceEyes::setJitterDisabled(bool disabled) {
	if (_jitterDisabled != disabled) {
		_nextJitterTime = 0;
		_jitterDisabled = disabled;

		if (disabled)
			jitter(true);
	}
}

void ActorFaceEyes::jitter(bool reset) {
	Point offset(0, 0);

	if (!reset) {
		const Point *maxJitter = &getFaceDataRef()->eyes.maxJitterDistance;

		offset.x = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(2 * maxJitter->x + 1)) - maxJitter->x;
		offset.y = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(2 * maxJitter->y + 1)) - maxJitter->y;
	}

	if (_jitterOffset.x != offset.x || _jitterOffset.y != offset.y) {
		_jitterOffset = offset;
		refreshLook();
	}
}

void ActorFaceEyes::glance(int32 x, int32 y, int32 durationMs, int priority, const Notify *notify) {
	Point look(x, y);

	glance(&look.x, &look.x, durationMs, priority, notify);
}

void ActorFaceEyes::glance(const int32 *left, const int32 *right, int32 durationMs, int priority, const Notify *notify) {
	const FaceEyesData *eyes = &getFaceDataRef()->eyes;
	RefPtr<ActorFaceEyesGlanceEvent> event(new ActorFaceEyesGlanceEvent());
	Vec2 leftLook;
	Vec2 rightLook;

	leftLook.x = (float)((double)-left[0] * eyes->maxLookDistance.x * 0.0099999998);
	leftLook.y = (float)((double)-left[1] * eyes->maxLookDistance.y * 0.0099999998);
	rightLook.x = (float)((double)-right[0] * eyes->maxLookDistance.x * 0.0099999998);
	rightLook.y = (float)((double)-right[1] * eyes->maxLookDistance.y * 0.0099999998);
	event->setLooks(&leftLook, &rightLook);
	event->setEndTime(0);
	event->setDuration(durationMs);

	Notify eventNotify(static_cast<EventQueue *>(&_lookQueue), event->getNotifyCode());

	event->setNotify(&eventNotify);

	RefPtr<ActorFaceEvent> current = _lookQueue.getCurrentOrNextEvent();
	if (notify && !notify->getTarget() && current.get() && current->getType() == kActorFaceEventGlance && static_cast<ActorFaceEyesGlanceEvent *>(current.get())->getNotify()->getTarget()) {
		ActorFaceEyesGlanceEvent *existing = static_cast<ActorFaceEyesGlanceEvent *>(current.get());

		existing->assignFrom(event.get());
		existing->setLooks(&event->leftLook, &event->rightLook);

		Notify existingNotify(static_cast<EventQueue *>(&_lookQueue), existing->getNotifyCode());

		existing->setNotify(&existingNotify);
		setLook(&existing->leftLook, &existing->rightLook, false);
		return;
	}

	int notifyTarget = 0;
	int notifyCode = 0;

	if (notify) {
		notifyTarget = notify->getTarget();
		notifyCode = notify->getCode();
	}

	_lookQueue.queueEvent(event, priority, 0, notifyTarget, notifyCode);
}

void ActorFaceEyes::lookAt(const RefPtr<LookTarget> &target, bool lowPriority, int priority) {
	const FaceData *face = getFaceDataRef().get();
	RefPtr<ActorFaceEyesLookAtEvent> event(new ActorFaceEyesLookAtEvent(this));

	event->target = target;

	if (lowPriority) {
		event->lookRatio.x = face->eyes.eyeFieldOfView.x / face->eyes.eyeShortFieldOfView.x;
		event->lookRatio.y = face->eyes.eyeFieldOfView.y / face->eyes.eyeShortFieldOfView.y;
	} else {
		event->lookRatio = Vec2::one;
	}

	event->suppressLimitWarning = false;

	RefPtr<ActorFaceEvent> current = _lookQueue.getCurrentOrNextEvent();
	if (current.get() && current->getType() == kActorFaceEventLookAt)
		static_cast<ActorFaceEyesLookAtEvent *>(current.get())->assignFrom(event.get());
	else
		_lookQueue.queueEvent(event, priority, 0, 0, 0);
}

void ActorFaceEyes::cancelLookAt() {
	RefPtr<ActorFaceEvent> current = _lookQueue.getCurrentOrNextEvent();
	if (current.get()) {
		int32 type = current->getType();
		if (type == kActorFaceEventLookAtOffset || type == kActorFaceEventLookAt)
			_lookQueue.stop(0, nullptr);
	}
}

RefPtr<SubSpriteSheet> ActorFaceEyes::loadEyeSprite(const char *name) {
	RefPtr<SubSpriteSheet> result;
	ActorFaceEyeSpecMap *specs = g_engine->getActorFaceEyeSpecs();
	if (specs) {
		ActorFaceEyeSpecMap::iterator spec = specs->find(Common::String(name));
		if (spec == specs->end()) {
			if (Gk3Engine::isDeveloperMode())
				warning("Cannot find eye sprite '%s' in faces.txt (the [EYES] section).", name);
		} else {
			if (!spec->second.sheet.get()) {
				int spriteHandle = g_engine->getSprite(name, 0, 1);

				spec->second.sheet.reset(new SubSpriteSheet(spriteHandle, &spec->second.grid, spec->second.upsample, 1));
				g_engine->getSpriteObject(spec->second.sheet->getSheetSprite())->setVisible(false);
			}

			result = spec->second.sheet;
		}
	}

	return result;
}

void ActorFaceEyes::adjustHideCount(bool enable) {
	SpriteNode::adjustHideCount(enable);
	_leftEyeSprite.adjustHideCount(enable);
	_rightEyeSprite.adjustHideCount(enable);
}

void ActorFaceEyes::setSprites(const char *left, const char *right) {
	const FaceData *face = getFaceDataRef().get();
	RefPtr<SubSpriteSheet> leftSheet;
	RefPtr<SubSpriteSheet> rightSheet;
	bool changed = false;

	if (left)
		leftSheet = loadEyeSprite(left);

	if (right)
		rightSheet = loadEyeSprite(right);

	if (leftSheet.get() && _leftEyeSpec.get() != leftSheet.get()) {
		_leftEyeSpec = leftSheet;

		Rect rect(face->eyes.leftEyeOffset.x, face->eyes.leftEyeOffset.y, face->eyes.leftEyeOffset.x + _leftEyeSpec->getCellWidth(), face->eyes.leftEyeOffset.y + _leftEyeSpec->getCellHeight());

		_leftEyeSprite.setRect(&rect);
		_leftEyeSprite.setSpriteHandle(_leftEyeSpec->getSheetSprite());
		changed = true;
	}

	if (rightSheet.get() && _rightEyeSpec.get() != rightSheet.get()) {
		_rightEyeSpec = rightSheet;

		Rect rect(face->eyes.rightEyeOffset.x, face->eyes.rightEyeOffset.y, face->eyes.rightEyeOffset.x + _rightEyeSpec->getCellWidth(), face->eyes.rightEyeOffset.y + _rightEyeSpec->getCellHeight());

		_rightEyeSprite.setRect(&rect);
		_rightEyeSprite.setSpriteHandle(_rightEyeSpec->getSheetSprite());
		changed = true;
	}

	if (changed)
		refreshLook();

	if (!leftSheet.get() && !rightSheet.get()) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: bad eye sprite names: '%s' and '%s'.", left ? left : "", right ? right : "");

		attach(nullptr, RefPtr<FaceData>());
	}
}

void ActorFaceEyes::setLook(const Vec2 *left, const Vec2 *right, bool force) {
	const FaceEyesData *eyes = &getFaceDataRef()->eyes;
	Vec2 leftLook = *left;
	Vec2 rightLook = *right;
	float maxX = eyes->maxLookDistance.x;
	float maxY = eyes->maxLookDistance.y;

	if (leftLook.x >= -maxX) {
		if (leftLook.x > maxX)
			leftLook.x = maxX;
	} else {
		leftLook.x = -maxX;
	}

	if (leftLook.y >= -maxY) {
		if (leftLook.y > maxY)
			leftLook.y = maxY;
	} else {
		leftLook.y = -maxY;
	}

	if (rightLook.x >= -maxX) {
		if (rightLook.x > maxX)
			rightLook.x = maxX;
	} else {
		rightLook.x = -maxX;
	}

	if (rightLook.y >= -maxY) {
		if (rightLook.y > maxY)
			rightLook.y = maxY;
	} else {
		rightLook.y = -maxY;
	}

	leftLook.x = leftLook.x + eyes->leftEyeBias.x;
	leftLook.y = leftLook.y + eyes->leftEyeBias.y;
	rightLook.x = rightLook.x + eyes->rightEyeBias.x;
	rightLook.y = rightLook.y + eyes->rightEyeBias.y;

	if (force || !leftLook.isApproxEqual(&_leftLook) || !rightLook.isApproxEqual(&_rightLook))
		applyLook(&leftLook, &rightLook);
}

void ActorFaceEyes::applyLook(const Vec2 *left, const Vec2 *right) {
	_leftLook = *left;
	_rightLook = *right;

	float leftY = left->y;
	float leftX = left->x;
	float rightY = right->y;
	float rightX = right->x;
	const float kTruncationBias = 0.99900001f;

	if (0.0f > leftY)
		leftY = leftY - kTruncationBias;

	if (leftX < 0.0f)
		leftX = leftX - kTruncationBias;

	int32 leftPixelX = (int32)leftX;
	int32 leftPixelY = (int32)leftY;

	if (0.0f > rightY)
		rightY = rightY - kTruncationBias;

	if (right->x < 0.0f)
		rightX = right->x - kTruncationBias;

	int32 rightPixelX = (int32)rightX;
	int32 rightPixelY = (int32)rightY;
	int32 leftCellX = (int32)((left->x - leftPixelX) * _leftEyeSpec->getColumns());
	int32 leftCellY = (int32)((left->y - leftPixelY) * _leftEyeSpec->getRows());
	int32 rightCellX = (int32)((right->x - rightPixelX) * _rightEyeSpec->getColumns());
	int32 rightCellY = (int32)((right->y - rightPixelY) * _rightEyeSpec->getRows());

	positionEyeSprites(leftPixelX, leftPixelY, leftCellX, leftCellY, rightPixelX, rightPixelY, rightCellX, rightCellY);
}

void ActorFaceEyes::positionEyeSprites(int32 leftX, int32 leftY, int32 leftCellX, int32 leftCellY, int32 rightX, int32 rightY, int32 rightCellX, int32 rightCellY) {
	if (_jitterOffset.x != 0 || _jitterOffset.y != 0) {
		int32 leftColumns = _leftEyeSpec->getColumns();
		int32 leftRows = _leftEyeSpec->getRows();
		int32 rightColumns = _rightEyeSpec->getColumns();
		int32 rightRows = _rightEyeSpec->getRows();

		rightCellX += _jitterOffset.x;
		leftCellY += _jitterOffset.y;
		rightCellY += _jitterOffset.y;
		leftCellX += _jitterOffset.x;
		while (leftCellX < 0) {
			leftCellX += leftColumns;
			--leftX;
		}

		while (leftCellX >= leftColumns) {
			leftCellX -= leftColumns;
			++leftX;
		}

		while (leftCellY < 0) {
			leftCellY += leftRows;
			--leftY;
		}

		while (leftCellY >= leftRows) {
			leftCellY -= leftRows;
			++leftY;
		}

		while (rightCellX < 0) {
			rightCellX += rightColumns;
			--rightX;
		}

		while (rightCellX >= rightColumns) {
			rightCellX -= rightColumns;
			++rightX;
		}

		while (rightCellY < 0) {
			rightCellY += rightRows;
			--rightY;
		}

		while (rightCellY >= rightRows) {
			rightCellY -= rightRows;
			++rightY;
		}
	}

	int32 leftCellWidth = _leftEyeSpec->getCellWidth();
	int32 leftCellHeight = _leftEyeSpec->getCellHeight();
	Rect leftSource(leftCellX * leftCellWidth, leftCellY * leftCellHeight, leftCellWidth + leftCellX * leftCellWidth, leftCellHeight + leftCellY * leftCellHeight);

	_leftEyeSprite.setSourceRect(&leftSource);

	int32 rightCellWidth = _rightEyeSpec->getCellWidth();
	int32 rightCellHeight = _rightEyeSpec->getCellHeight();
	Rect rightSource(rightCellX * rightCellWidth, rightCellY * rightCellHeight, rightCellWidth + rightCellX * rightCellWidth, rightCellHeight + rightCellY * rightCellHeight);

	_rightEyeSprite.setSourceRect(&rightSource);

	const FaceEyesData *eyes = &getFaceDataRef()->eyes;
	Point leftPosition(leftX + eyes->leftEyeOffset.x, leftY + eyes->leftEyeOffset.y);
	Point rightPosition(rightX + eyes->rightEyeOffset.x, rightY + eyes->rightEyeOffset.y);

	_leftEyeSprite.moveTo(&leftPosition);
	_rightEyeSprite.moveTo(&rightPosition);
}

void ActorFaceEyes::refreshLook() {
	Vec2 left = _leftLook;
	Vec2 right = _rightLook;

	applyLook(&left, &right);
}

void ActorFaceEyes::getLook(Vec2 *left, Vec2 *right) {
	const FaceEyesData *eyes = &getFaceDataRef()->eyes;

	left->x = _leftLook.x - eyes->leftEyeBias.x;
	left->y = _leftLook.y - eyes->leftEyeBias.y;
	right->x = _rightLook.x - eyes->rightEyeBias.x;
	right->y = _rightLook.y - eyes->rightEyeBias.y;
}

bool ActorFaceEyes::checkEyeFieldOfView(const float *direction, Vec2 *outOvershoot) {
	return checkLookLimits(direction, &getFaceDataRef()->eyes.eyeFieldOfView.x, outOvershoot);
}

bool ActorFaceEyes::checkEyeShortFieldOfView(const float *direction, Vec2 *outOvershoot) {
	return checkLookLimits(direction, &getFaceDataRef()->eyes.eyeShortFieldOfView.x, outOvershoot);
}

void ActorFaceEyes::setTexture(int id, const char *name, const BlitFx *colorKey) {
	if (id == 1)
		setSprites(nullptr, name);
	else
		setSprites(name, nullptr);
}

void ActorFaceEyes::resetTexture(int id) {
	const FaceEyesData *eyes = &getFaceDataRef()->eyes;

	if (id == 1)
		setSprites(nullptr, eyes->rightEyeName.c_str());
	else
		setSprites(eyes->leftEyeName.c_str(), nullptr);
}

void ActorFaceEyes::preloadTexture(const char *name) {
	loadEyeSprite(name);
}

void ActorFaceEyes::updateTime(uint32 time) {
	EventQueue::updateTime(time);
	_lookQueue.EventQueue::updateTime(time);

	if (_owner && _faceData.get()) {
		if (time > _nextJitterTime) {
			if (_nextJitterTime != 0 && !_jitterDisabled)
				jitter(false);

			_nextJitterTime = time + getFaceDataRef()->eyes.getRandomJitterDelay();
		}
	}
}

void ActorFaceEyes::onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) {
	ActorFaceComponent::onSlot10(event, mode);

	if (event->getType() == kActorFaceEventGlance || event->getType() == kActorFaceEventLookAtOffset || event->getType() == kActorFaceEventLookAt) {
		setLook(&Vec2::zero, &Vec2::zero, false);
		_lookQueue.advance();
	}

	_nextJitterTime = 0;
}

void ActorFaceEyes::onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) {
	ActorFaceComponent::onSlot11(event, unused, mode);

	if (event->getType() == kActorFaceEventGlance || event->getType() == kActorFaceEventLookAtOffset || event->getType() == kActorFaceEventLookAt) {
		setLook(&Vec2::zero, &Vec2::zero, false);
		_lookQueue.advance();
	}

	_nextJitterTime = 0;
}

void ActorFaceEyes::startEvent(const RefPtr<ActorFaceEvent> &event) {
	ActorFaceComponent::startEvent(event);

	if (event->getType() == kActorFaceEventGlance) {
		ActorFaceEyesGlanceEvent *glanceEvent = static_cast<ActorFaceEyesGlanceEvent *>(event.get());

		glanceEvent->setEndTime(0);
		setLook(&glanceEvent->leftLook, &glanceEvent->rightLook, false);
	}

	_nextJitterTime = 0;
}

void ActorFaceEyes::onNotifyTarget(int code) {
	ActorFaceComponent::onNotifyTarget(code);
	_lookQueue.EventQueue::onNotifyTarget(code);

	RefPtr<ActorFaceEvent> current = _lookQueue.getCurrentOrNextEvent();
	if (current.get() && current->getNotifyCode() == code) {
		int32 type = current->getType();
		if (type == kActorFaceEventGlance || type == kActorFaceEventLookAtOffset) {
			setLook(&Vec2::zero, &Vec2::zero, false);
			_lookQueue.advance();
			_nextJitterTime = 0;
		}
	}
}

} // End of namespace Gk3
