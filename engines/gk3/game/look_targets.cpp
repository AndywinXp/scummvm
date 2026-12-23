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

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/point.h"
#include "gk3/base/vector3.h"
#include "gk3/game/camera.h"
#include "gk3/game/look_target.h"
#include "gk3/game/model_look_target.h"
#include "gk3/game/mouse_look_target.h"
#include "gk3/game/player_look_target.h"
#include "gk3/game/point_look_target.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"

namespace Gk3 {

LookTarget::LookTarget() : _position(Vec3::zero), _needsUpdate(true), _continuous(false) {
}

LookTarget::~LookTarget() {
}

const float *LookTarget::getPosition() {
	if (_needsUpdate) {
		updatePosition();

		if (!_continuous)
			_needsUpdate = false;
	}

	return &_position.x;
}

void LookTarget::setNeedsUpdate() {
	_needsUpdate = true;
}

void LookTarget::setPosition(const float *position) {
	_position.x = position[0];
	_position.y = position[1];
	_position.z = position[2];
}

void LookTarget::updatePosition() {
}

MouseLookTarget::MouseLookTarget() : LookTarget() {
	_continuous = true;
	setNeedsUpdate();
}

MouseLookTarget::~MouseLookTarget() {
}

void MouseLookTarget::updatePosition() {
	Vec3 nearPoint;
	Vec3 farPoint;
	Point mouse;

	GMouse::instance();
	g_engine->getMousePosition(&mouse);
	Gk3Engine::unprojectScreenPoint(&mouse, &nearPoint, &farPoint);
	setPosition(&nearPoint.x);
}

ModelLookTarget::ModelLookTarget(int model, int mesh, int anchorType, const float *offsetVector) : LookTarget(), _modelHandle(0) {
	_continuous = true;
	setNeedsUpdate();
	_modelHandle = model;
	_meshIndex = mesh;
	_anchor = anchorType;
	_offset.x = offsetVector[0];
	_offset.y = offsetVector[1];
	_offset.z = offsetVector[2];
}

ModelLookTarget::~ModelLookTarget() {
}

void ModelLookTarget::updatePosition() {
	GModel *model = g_engine->getModel(_modelHandle);
	Vector3 pair[2];
	float source[3];

	if (_meshIndex == -1) {
		BoundingBox *bounds = model->getBounds();

		pair[0].x = bounds->min.x;
		pair[0].y = bounds->min.y;
		pair[0].z = bounds->min.z;
		pair[1].x = bounds->max.x;
		pair[1].y = bounds->max.y;
		pair[1].z = bounds->max.z;
		pair[0].midpointOfPair(source);

		if (_anchor - 1 == 0)
			source[1] = pair[1].y;
		else if (_anchor - 1 == 1)
			source[1] = pair[0].y;

		Vector3 offset;

		offset.x = _offset.x;
		offset.y = _offset.y;
		offset.z = _offset.z;

		if (!offset.approxEquals(&Vec3::zero.x)) {
			float destination[3];

			destination[0] = _offset.x;
			destination[1] = _offset.y;
			destination[2] = _offset.z;

			Matrix4x3 *transform = model->getTransformPtr(-1);
			if (memcmp(transform, &Matrix4x3::identity, sizeof(Matrix4x3))) {
				Matrix4x3 rotation = *transform;

				rotation.translateX = Vec3::zero.x;
				rotation.translateY = Vec3::zero.y;
				rotation.translateZ = Vec3::zero.z;
				rotation.transformPoints(destination, destination, 1, 12);
			}

			source[0] = source[0] + destination[0];
			source[1] = destination[1] + source[1];
			source[2] = source[2] + destination[2];
		}

		setPosition(source);
		return;
	}

	model->touch();

	GMesh *mesh = model->getMesh(_meshIndex);
	BoundingBox *box = mesh->getBoundingBox();

	pair[0].x = box->min.x;
	pair[0].y = box->min.y;
	pair[0].z = box->min.z;
	pair[1].x = box->max.x;
	pair[1].y = box->max.y;
	pair[1].z = box->max.z;
	pair[0].midpointOfPair(source);

	float height;

	if (_anchor - 1 == 0)
		height = pair[1].y;
	else if (_anchor - 1 == 1)
		height = pair[0].y;
	else
		height = source[1];

	source[0] = source[0] + _offset.x;
	source[1] = height + _offset.y;
	source[2] = source[2] + _offset.z;

	Matrix4x3 matrix = *mesh->getMatrix();
	Matrix4x3 *transform = model->getTransformPtr(-1);
	if (memcmp(transform, &Matrix4x3::identity, sizeof(Matrix4x3)))
		matrix.multiply(model->getTransformPtr(-1));

	matrix.transformPoints(source, source, 1, 12);
	setPosition(source);
}

PlayerLookTarget::PlayerLookTarget() : LookTarget() {
	_continuous = true;
	setNeedsUpdate();
}

PlayerLookTarget::~PlayerLookTarget() {
}

void PlayerLookTarget::updatePosition() {
	Vec3 focusPoint;

	setPosition(g_engine->getApp()->getCamera()->getFocusPoint(&focusPoint.x));
}

PointLookTarget::PointLookTarget(const float *position) : LookTarget() {
	setPosition(position);
}

PointLookTarget::~PointLookTarget() {
}

} // End of namespace Gk3
