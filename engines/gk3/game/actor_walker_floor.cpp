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
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vector3.h"
#include "gk3/events/action_event.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_record.h"
#include "gk3/game/animator.h"
#include "gk3/game/character_data.h"
#include "gk3/game/collision.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/scene_flag_scope.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_morph.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const float kTwoPi = 6.2831855f;
static const int kHeadingModelNoun = 79;
static const uint32 kClownShoeColor = 2039778;
static const float kClownShoesScaleX = 1.5f;
static const float kClownShoesScaleY = 2.4f;
static const float kClownShoesScaleZ = 1.5f;

bool ActorWalker::hasValidSceneData() {
	Scene *scene = g_engine->getCurrentScene();
	return scene && scene->getSceneData();
}

bool ActorWalker::isPositionWalkable(const float *position) {
	Collision *collision = g_engine->getCurrentScene()->getCollision();
	if (!collision)
		return true;

	return collision->isWalkable(position);
}

bool ActorWalker::isAngleNearZero(float angle) {
	return fabs(angle) < 0.0099999998f || fabs(angle - kTwoPi) < 0.0099999998f;
}

float ActorWalker::calcCollisionRadius(GModel *model) {
	BoundingBox *bounds = model->getBounds();
	Vector3 pair[2];

	pair[0].x = bounds->min.x;
	pair[0].y = bounds->min.y;
	pair[0].z = bounds->min.z;
	pair[1].x = bounds->max.x;
	pair[1].y = bounds->max.y;
	pair[1].z = bounds->max.z;

	float span[3];
	float half[3];

	pair[0].spanOfPair(span);
	Vector3::multiply(half, span, 0.5f);

	double result = sqrt((double)half[2] * half[2] + (double)half[0] * half[0]);
	if (result > 36.0)
		return 36.0f;

	return (float)result;
}

void ActorWalker::resetTurnSpeed() {
	_turnSpeed = _defaultTurnSpeed;
}

void ActorWalker::adjustTurnSpeed(float distance) {
	if (distance < 16.0f) {
		if (distance > 3.0f) {
			if (distance > 6.0f) {
				if (distance <= 12.0f)
					_turnSpeed = _defaultTurnSpeed * 3.5f;
				else
					_turnSpeed = _defaultTurnSpeed + _defaultTurnSpeed;
			} else {
				_turnSpeed = _defaultTurnSpeed * 5.0f;
			}
		} else {
			_turnSpeed = _defaultTurnSpeed * 6.0f;
		}
	}
}

void ActorWalker::getShoePosition(bool right, float *destination) {
	if (right)
		_animHi.model->getMeshGroupVertices(_characterData->rShoeAxesMeshIndex, _characterData->rShoeAxesGroupIndex, (Vec3 *)destination, _characterData->rShoeAxesPointIndex, 1, true);
	else
		_animHi.model->getMeshGroupVertices(_characterData->lShoeAxesMeshIndex, _characterData->lShoeAxesGroupIndex, (Vec3 *)destination, _characterData->lShoeAxesPointIndex, 1, true);
}

void ActorWalker::updateFloorHeight(bool clamp) {
	float rightShoe[3];
	float leftShoe[3];

	getAnimHiPositionAndHeading(&_animHi, &_curPos.x, &_curHeading);
	getShoePosition(true, rightShoe);
	getShoePosition(false, leftShoe);

	uint32 floorClamp = _floorClamp;
	if (floorClamp != 5 || !_animHi.headingModelUsed) {
		float lowest = rightShoe[1];

		if (rightShoe[1] >= leftShoe[1])
			lowest = leftShoe[1];

		_curPos.y = lowest - _characterData->shoeThickness;
	}

	const Common::String &floorName = g_engine->getCurrentScene()->getSceneData()->getFloorName();
	const char *filter = floorName.empty() ? "" : floorName.c_str();

	_lastFloorPos = _curPos;

	if (clamp && floorClamp) {
		float y = _curPos.y;

		if (_parent->getNoun() == kHeadingModelNoun && floorClamp == 5 && _animHi.headingModelUsed) {
			float point[3];

			if (findFloor(&_curPos.x, filter, point, &_curFloorName)) {
				bool resolved = false;

				point[1] = point[1] - _characterData->shoeThickness;

				if (!_modelAnimFlag && _curWalkAnim) {
					Common::Array<Vec3> *origins = nullptr;

					if (_curWalkAnimType == kWalkAnimStart)
						origins = &_startOriginPositions;
					else if (_curWalkAnimType == kWalkAnimCont)
						origins = &_contOriginPositions;

					if (origins) {
						int32 frame = _curWalkAnim->getCurFrame();
						int32 count = (int32)origins->size();
						if (frame >= 0 && frame + 1 < count) {
							y = ((*origins)[frame + 1].y - (*origins)[frame].y) * _curWalkAnim->getInterp() + (*origins)[frame].y + point[1];
							resolved = true;
						} else if (count >= frame) {
							warning("ActorWalker::updateFloorHeight(): frame %d is outside the %d cached origin positions", frame, count);
						}
					}
				}

				if (!resolved)
					y = point[1] + _animHi.startWalkFrame0Pos.y;
			}
		} else {
			Common::String rightName;
			Common::String leftName;
			float rightFloor[3];
			float leftFloor[3];

			bool foundRight = findFloor(rightShoe, filter, rightFloor, &rightName);
			bool foundLeft = findFloor(leftShoe, filter, leftFloor, &leftName);
			if (!foundRight && !foundLeft) {
				foundRight = findFloor(rightShoe, nullptr, rightFloor, &rightName);
				foundLeft = findFloor(leftShoe, nullptr, leftFloor, &leftName);
			}

			if (foundRight) {
				if (foundLeft) {
					if (_floorClamp == 1) {
						if (rightFloor[1] <= leftFloor[1]) {
							_curFloorName = leftName;
							y = leftFloor[1];
						} else {
							_curFloorName = rightName;
							y = rightFloor[1];
						}
					} else if (_floorClamp != 2) {
						_curFloorName = rightName;
						y = (leftFloor[1] + rightFloor[1]) * 0.5f;
					} else if (rightFloor[1] >= leftFloor[1]) {
						_curFloorName = leftName;
						y = leftFloor[1];
					} else {
						_curFloorName = rightName;
						y = rightFloor[1];
					}
				} else {
					y = rightFloor[1];
					_curFloorName = rightName;
				}
			} else if (foundLeft) {
				y = leftFloor[1];
				_curFloorName = leftName;
			} else {
				y = 0.0f;
			}
		}

		float difference = y - _curPos.y;
		if (fabs(difference) >= 0.000001f) {
			_curPos.y = y;
			translateModelsY(difference);
		}
	}
}

bool ActorWalker::findFloor(const float *position, const char *filter, float *outPoint, Common::String *outName) {
	bool found = false;

	if (hasValidSceneData()) {
		Vec3 start;
		Vec3 end;
		char textureName[32];

		start.x = position[0];
		start.y = _characterData->walkerHeight + position[1];
		start.z = position[2];
		end.x = start.x;
		end.y = position[1] - 2147483648.0f;
		end.z = position[2];
		textureName[0] = 0;

		bool saved = g_engine->swapIgnoreSceneChanged(true);

		{
			SceneFlagScope scope;

			if (filter && *filter)
				scope.set(filter, 1, 0);

			int scene = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();

			found = g_engine->traceSceneRay(scene, &start, &end, nullptr, 31, (Vec3 *)outPoint, filter, nullptr, nullptr, textureName) != 0;
			*outName = textureName;

			if (found)
				outPoint[1] = _characterData->shoeThickness + outPoint[1];
		}

		g_engine->swapIgnoreSceneChanged(saved);
	} else {
		outPoint[0] = position[0];
		outPoint[1] = position[1];
		outPoint[2] = position[2];
		outPoint[1] = 0.0f;
		outName->clear();
	}

	return found;
}

const char *ActorWalker::getFloorName() {
	if (_curWalkState == kWalkStateDone && !_curWalkAnimType) {
		float point[3];

		findFloor(&_curPos.x, nullptr, point, &_curFloorName);
	}

	return _curFloorName.c_str();
}

void ActorWalker::moveBy(const float *offset, float angle, bool floorUpdate) {
	moveModels(offset, angle);
	updateFloorHeight(floorUpdate);
}

void ActorWalker::moveModels(const float *offset, float angle) {
	for (uint32 i = 0; i < _animHi.curWalkAnimModelList.size(); i++)
		moveModel(_animHi.curWalkAnimModelList[i], offset, angle);
}

void ActorWalker::moveModel(GModel *model, const float *offset, float angle) {
	Matrix4x3 transform;

	model->getTransform(&transform, -1);

	if (angle == 0.0f) {
		transform.translateBy(offset);
	} else {
		Vector3 current(_curPos.x, _curPos.y, _curPos.z);
		float negated[3];
		float sum[3];

		current.negated(negated);
		transform.translateBy(negated);
		transform.rotateY(angle);
		Vector3::add(sum, &_curPos.x, offset);
		transform.translateBy(sum);
	}

	model->setTransform(&transform, -1);
}

void ActorWalker::translateModelsY(float offset) {
	for (uint32 i = 0; i < _animHi.curWalkAnimModelList.size(); i++) {
		GModel *model = _animHi.curWalkAnimModelList[i];
		Matrix4x3 transform;
		float translation[3];

		model->getTransform(&transform, -1);
		translation[0] = 0.0f;
		translation[1] = offset;
		translation[2] = 0.0f;
		transform.translateBy(translation);
		model->setTransform(&transform, -1);
	}
}

void ActorWalker::setModelTransforms(const Matrix4x3 *matrix) {
	if (_animHi.curWalkAnimModelList.size()) {
		for (uint32 i = 0; i < _animHi.curWalkAnimModelList.size(); i++)
			_animHi.curWalkAnimModelList[i]->setTransform(matrix, -1);
	} else {
		_animHi.model->setTransform(matrix, -1);
	}
}

void ActorWalker::resetModelTransforms() {
	setModelTransforms(&Matrix4x3::identity);
}

void ActorWalker::advanceWalkAnimation(int elapsed) {
	if (_modelAnimFlag) {
		if (_modelAnim)
			_modelAnim->advance(elapsed);
	} else if (_curWalkAnim) {
		_curWalkAnim->advance(elapsed, 0);
	}

	updateFloorHeight(true);
}

void ActorWalker::stopWalkAnimation() {
	if (_modelAnimFlag) {
		if (_modelAnim) {
			_modelAnim->finish(0);
			delete _modelAnim;
		}
	} else if (_curWalkAnim) {
		_curWalkAnim->stop(0xFFFF, 0);
	}

	_curWalkAnimType = kWalkAnimNone;
	_curWalkAnim = nullptr;
	_modelAnim = nullptr;
	_modelAnimFlag = false;
	rebuildAnimHiModelList(nullptr, &_animHi);
}

void ActorWalker::finishWalkState() {
	stopWalkAnimation();
	updateFloorHeight(true);
	_havePendingWalkTo = false;
	_curWalkState = kWalkStateDone;
	Gk3Engine::sendEventToInterface(ActionEvent::create(15));
	setNotify(nullptr);
}

void ActorWalker::finishWalkAndSetActorOther() {
	finishWalkState();
	_parent->setState(3);
}

void ActorWalker::finishWalkAndGotoDefaultPose() {
	if (_curWalkState != kWalkStateDone) {
		finishWalkAndSetActorOther();
		gotoDefaultPose();
	}
}

void ActorWalker::gotoDefaultPose() {
	playWalkAnim(kWalkAnimStart, 0, false);
	stopWalkAnimation();
}

void ActorWalker::playWalkAnim(int animType, int frame, bool morph) {
	GAnim *anim = _anims[animType];

	stopWalkAnimation();

	if (_animHi.headingModel) {
		Matrix4x3 transform;

		_animHi.model->getTransform(&transform, -1);
		_animHi.headingModel->setTransform(&transform, -1);
	}

	if (morph) {
		bool headTurning = _parent->isHeadTurning();
		if (headTurning)
			_parent->disableHeadTurn();

		Matrix4x3 transform = Matrix4x3::identity;
		float offset[3];

		offset[0] = -_animHi.startWalkFrame0Pos.x;
		offset[1] = 0.0f;
		offset[2] = -_animHi.startWalkFrame0Pos.z;
		transform.translateBy(offset);
		transform.rotateY(_curHeading - _animHi.startWalkFrame0Dir);
		transform.translateBy(&_curPos.x);
		_modelAnim = g_engine->playMorph(anim, frame, 4, &transform, nullptr);
		_modelAnimFlag = true;

		if (headTurning)
			_parent->enableHeadTurn();
	} else {
		_curWalkAnim = anim;
		anim->play(0, nullptr);
		_curWalkAnim->setFlags(_curWalkAnim->getFlags() | 0x20);
		_curWalkAnim->advance(0, 0);
		_curWalkAnim->advance(0, 0);

		if (frame)
			anim->advanceToFrame(frame, -2);
	}

	rebuildAnimHiModelList(anim, &_animHi);
	resetModelTransforms();

	if (_animHi.headingModelUsed)
		updateHeadingModelAdjust(&_animHi);

	_curWalkAnimType = animType;
	_lastUpdateWalkTime = g_engine->getTime();
	_headingAtAnimStart = _curHeading;
	_headingAdjustedSinceAnimStart = 0.0f;
	updatePositionFromAnimHi();
}

void ActorWalker::updatePositionFromAnimHi() {
	Vec3 previousPosition = _curPos;
	float previousHeading = _curHeading;
	float offset[3];

	getAnimHiPositionAndHeading(&_animHi, &_curPos.x, &_curHeading);
	previousHeading = previousHeading - _curHeading;
	Vector3::subtract(offset, &previousPosition.x, &_curPos.x);
	moveBy(offset, previousHeading, true);
}

void ActorWalker::skipToViewIfWalking() {
	if (_curWalkState < kWalkStateStop)
		skipToView(false);
}

void ActorWalker::restartCurrentWalk() {
	if (_curWalkState != kWalkStateDone)
		startWalk(&_currWalkToInfo, false);
}

void ActorWalker::setSavedPosition(bool save) {
	if (_curWalkState != kWalkStateDone)
		finishWalkAndSetActorOther();

	if (save) {
		updateFloorHeight(false);
		_savedPos = _curPos;
		_savedHeading = _curHeading;
	} else {
		_savedPos.y = 2147483648.0f;
	}
}

void ActorWalker::restoreSavedPosition() {
	if (_savedPos.y != 2147483648.0f) {
		float offset[3];

		updateFloorHeight(false);
		Vector3::subtract(offset, &_savedPos.x, &_curPos.x);
		moveBy(offset, Gk3Engine::angleDifference(_savedHeading, _curHeading), false);
	}
}

void ActorWalker::setPositionAndHeading(const float *position, float heading) {
	if (_curWalkState != kWalkStateDone)
		finishWalkAndSetActorOther();

	int state = _parent->getState();
	if (state && state != 2 && !g_engine->getApp()->getAnimator()->isActorAnimating(_parent))
		gotoDefaultPose();

	updateFloorHeight(false);

	bool valid = hasValidSceneData();
	float delta = heading - _curHeading;
	float offset[3];

	Vector3::subtract(offset, position, &_curPos.x);
	moveBy(offset, delta, valid);
	_savedPos = _curPos;
	_savedHeading = _curHeading;
	static_cast<GModelX *>(_animHi.model)->updateLightFromFloor();
}

void ActorWalker::setPositionAndHeading(const Vec3 &position, float heading) {
	setPositionAndHeading(&position.x, heading);
}

GAnim *ActorWalker::getEgoAnimation() {
	Animator *animator = g_engine->getApp()->getAnimator();

	if (_parent->getNoun() == g_engine->getApp()->getStageMgr()->getEgo() && _parent->getFidgetState() != 1) {
		AnimRecord *record = animator->findRecordByActor(_parent);
		if (record && record->getHandle())
			return g_engine->getAnim(record->getHandle());
	}

	return nullptr;
}

void ActorWalker::setInterpolationEnabled(bool enabled) {
	for (int i = 0; i < 5; i++) {
		if (_anims[i])
			_anims[i]->setInterpolationEnabled(enabled);
	}
}

float *ActorWalker::getCurrentAnimReferencePoint(float *outPosition, float *outHeading) {
	return getAnimHiReferencePoint(&_animHi, outPosition, outHeading);
}

bool ActorWalker::isPositionVisible(const float *position) {
	float radius = _characterData->walkerHeight * 0.5f;
	float source[3];
	Vec3 destination;

	source[0] = position[0];
	source[2] = position[2];
	source[1] = position[1] + radius;
	g_engine->getModelDrawState()->viewMatrix.transformPoints(&destination.x, source, 1, 12);
	return Gk3Engine::isSphereInFrustum(&destination, radius);
}

void ActorWalker::setDestHeading(float heading) {
	_currWalkToInfo.destHeading = heading;
}

float ActorWalker::calcWalkSpeed(GAnim *anim, GModel *model) {
	float travel[3];

	anim->touch();

	int32 frames = anim->getNumFrames();
	int32 duration = frames * anim->getFrameRate();
	return calcAnimTravel(travel, anim, model, frames - 1)[2] / (double)duration * 1000.0;
}

float *ActorWalker::calcAnimTravel(float *out, GAnim *anim, GModel *model, int frame) {
	float startPosition[3];
	float startHeading;
	float endPosition[3];
	float endHeading;
	float difference[3];

	getAnimStateAtFrame(anim, model, 0, startPosition, &startHeading);
	getAnimStateAtFrame(anim, model, frame, endPosition, &endHeading);
	Vector3::subtract(difference, endPosition, startPosition);

	float depth = difference[2];
	if (depth < 0.0f)
		depth = -depth;

	out[0] = difference[0];
	out[1] = difference[1];
	out[2] = depth;
	return out;
}

void ActorWalker::getAnimStateAtFrame(GAnim *anim, GModel *model, int frame, float *outPosition, float *outHeading) {
	if (anim) {
		Matrix4x3 transform = Matrix4x3::identity;
		int mesh = 0;

		if (model == _animHi.model)
			mesh = _characterData->hipAxesMeshIndex;

		anim->getModelActionTransform(&transform, model, frame, mesh);
		outPosition[0] = transform.translateX;
		outPosition[1] = transform.translateY;
		outPosition[2] = transform.translateZ;

		float heading = getHeadingFromTransform(&transform);

		*outHeading = heading;

		if (model == _animHi.model)
			*outHeading = heading + _animHi.headingAdjust + 3.1415927f;

		if (*outHeading < 0.0f) {
			do {
				*outHeading = *outHeading + kTwoPi;
			} while (*outHeading < 0.0f);
		}

		if (*outHeading > kTwoPi) {
			do {
				*outHeading = *outHeading - kTwoPi;
			} while (*outHeading > kTwoPi);
		}
	} else {
		outPosition[0] = Vec3::zero.x;
		outPosition[1] = Vec3::zero.y;
		outPosition[2] = Vec3::zero.z;
		*outHeading = 0.0f;
	}
}

void ActorWalker::saveOrRestoreMeshPair(bool save, GMeshGroup *group, void **savedTexture, uint32 *savedColor) {
	if (save) {
		*savedColor = group->_color;
		*savedTexture = group->_texture;
		group->_texture = nullptr;
		group->_color = kClownShoeColor;
	} else {
		group->_color = *savedColor;
		group->_texture = (GTexture *)*savedTexture;
	}
}

void ActorWalker::saveOrRestoreMeshBlock(bool save, GMesh *mesh, MeshBackup *backup) {
	int32 count = mesh->_groupCount;

	if (save) {
		backup->transform = mesh->_matrix;
		backup->savedMeshPointers.resize(count);
		backup->savedMeshValues.resize(count);
	} else {
		mesh->_matrix = backup->transform;

		if ((int32)backup->savedMeshPointers.size() < count || (int32)backup->savedMeshValues.size() < count) {
			warning("ActorWalker::saveOrRestoreMeshBlock(): the backup holds %d groups, the mesh has %d", (int)backup->savedMeshPointers.size(), count);
			return;
		}
	}

	for (int32 i = 0; i < count; i++)
		saveOrRestoreMeshPair(save, mesh->_groups[i], &backup->savedMeshPointers[i], &backup->savedMeshValues[i]);
}

void ActorWalker::setClownShoes(bool enable) {
	if (_clownShoes != enable) {
		GModel *model = _animHi.model;

		model->touch();
		saveOrRestoreMeshBlock(enable, model->getMesh(_characterData->rShoeAxesMeshIndex), &_rightShoeBackup);
		model = _animHi.model;
		model->touch();
		saveOrRestoreMeshBlock(enable, model->getMesh(_characterData->lShoeAxesMeshIndex), &_leftShoeBackup);
		_clownShoes = enable;

		if (enable)
			_parent->setShoeType(Common::String("Clown"));
		else
			_parent->setShoeType(Common::String("Default"));
	}
}

void ActorWalker::applyClownShoesScale() {
	if (!_clownShoes)
		return;

	const float scale[3] = { kClownShoesScaleX, kClownShoesScaleY, kClownShoesScaleZ };

	for (int shoe = 0; shoe < 2; shoe++) {
		int meshIndex = shoe == 0 ? _characterData->rShoeAxesMeshIndex : _characterData->lShoeAxesMeshIndex;
		GModel *model = _animHi.model;

		model->touch();

		GMesh *mesh = model->getMesh(meshIndex);
		Matrix4x3 matrix = *mesh->getMatrix();
		float scaleFactors[3];
		float rotation[4];
		float translation[3];

		matrix.decompose(scaleFactors, rotation, translation);

		if (fabs(scaleFactors[0] - scale[0]) >= 0.1f || fabs(scaleFactors[1] - scale[1]) >= 0.1f || fabs(scaleFactors[2] - scale[2]) >= 0.1f) {
			translation[2] = scale[2] * _characterData->shoeThickness + translation[2];
			matrix.compose(scale, rotation, translation);
			mesh->_matrix = matrix;
			mesh->_flags |= 2;
			mesh->_totalFlags |= 2;
		}
	}
}

const char *ActorWalker::walkStateToString(int state) {
	static const char *const kNames[6] = { "kWalkStateMorphToStart", "kWalkStateTakeOff", "kWalkStateWalking", "kWalkStateStop", "kWalkStateCollision", "kWalkStateDone" };

	if (state > 5)
		return "Bogus WalkState";

	return kNames[state];
}

const char *ActorWalker::walkAnimTypeToString(int type) {
	static const char *const kNames[5] = { "kWalkAnimNone", "kWalkAnimStart", "kWalkAnimStartTurnLeft", "kWalkAnimStartTurnRight", "kWalkAnimCont" };

	if (type >= 5)
		return "Bogus anim type";

	return kNames[type];
}

} // End of namespace Gk3
