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
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/vector3.h"
#include "gk3/game/camera.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/bounding_box.h"

namespace Gk3 {

static const float kEnclosureHeightMargin = 50.0f;

void Camera::setUseBoundaries(bool enable) {
	if (enable && g_engine->getCurrentScene()->getSceneData()->getCameraBoundModels()->getCount() <= 0 && _extraBoundaryModels.getCount() <= 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Camera::setUseBoundaries(): attempted to enable camera boundaries when no boundaries exist");
	} else {
		_useBoundaries = enable;
	}
}

void Camera::addExtraBoundaryModel(int model, bool isStatic) {
	if (!hasBoundaryModel(model, false)) {
		_extraBoundaryModels.add((void *)(intptr)model);
		_extraIsStatics.push_back(isStatic);

		BoundaryMesh *mesh = g_engine->createBoundaryMesh((uint16)model, 0);

		mesh->setUserValue(!isStatic);
		_boundaryModels.add(mesh);
	}
}

void Camera::removeExtraBoundaryModel(int model) {
	if (hasBoundaryModel(model, true)) {
		int32 index = _extraBoundaryModels.indexOf((void *)(intptr)model);

		_extraBoundaryModels.removeAt(index);

		if ((uint32)index < _extraIsStatics.size())
			_extraIsStatics.remove_at(index);
		else
			warning("Camera::removeExtraBoundaryModel(): no static flag for the extra boundary model %d", index);

		if (index < _boundaryModels.getCount()) {
			BoundaryMesh *mesh = static_cast<BoundaryMesh *>(*_boundaryModels.elementAt(index));

			delete mesh;
			_boundaryModels.removeAt(index);
		} else {
			warning("Camera::removeExtraBoundaryModel(): no boundary mesh for the extra boundary model %d", index);
		}
	}
}

void Camera::clearExtraBoundaryModels() {
	if (_extraBoundaryModels.getCount() > 0) {
		_extraBoundaryModels.removeAll();
		_extraIsStatics.clear();
		_boundaryModels.deleteAll();
	}
}

bool Camera::hasBoundaryModel(int model, bool extraOnly) {
	void *handle = (void *)(intptr)model;
	int32 index = -1;

	if (!extraOnly)
		index = g_engine->getCurrentScene()->getSceneData()->getCameraBoundModels()->indexOf(handle);

	if (extraOnly || index == -1)
		index = _extraBoundaryModels.indexOf(handle);

	return index != -1;
}

void Camera::constrainToBoundaries(float *position, const float *target) {
	const SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	BoundaryMeshArray meshes;
	ModelHandleArray models;

	meshes.appendArray(sceneData->getCameraBoundMeshes());
	meshes.appendArray(&_boundaryModels);
	models.appendArray(sceneData->getCameraBoundModels());
	models.appendArray(&_extraBoundaryModels);
	Gk3Engine::constrainToBoundaries(position, target, sceneData->getCameraRadius(), &meshes, &models);
}

bool Camera::isPositionInBounds(const float *position) {
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	if (isPointEnclosedByModels(position, &sceneData->_cameraBoundModels) || isPointEnclosedByModels(position, &_extraBoundaryModels)) {
		Vec3 constrained = { position[0], position[1], position[2] };

		constrainToBoundaries(&constrained.x, position);

		Vector3 result(constrained.x, constrained.y, constrained.z);
		if (result.approxEquals(position))
			return true;
	}

	return false;
}

bool Camera::isPathInBounds(const float *end) {
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	Vec3 start;

	_targetAngle.spec.getPosition(&start.x);
	if (segmentCrossingsMatch(&start.x, end, &sceneData->_cameraBoundModels))
		return true;

	if (segmentCrossingsMatch(&start.x, end, &_extraBoundaryModels))
		return true;

	return false;
}

bool Camera::isPointEnclosedByModels(const float *point, PtrArray *models) {
	int32 count = models->getCount();
	bool enclosed = true;
	BoundingBox box;
	Common::Array<int> handles;
	Common::Array<int> visibility;

	for (int32 i = 0; i < count; i++) {
		int handle = (int)(intptr)*models->elementAt(i);

		handles.push_back(handle);
		visibility.push_back(g_engine->isModelVisible((uint16)handle));
		g_engine->setModelVisible((uint16)handle, true);
		box.unionWith(*g_engine->getModelBoundingBox((uint16)handle));
	}

	float top = box.max.y + kEnclosureHeightMargin;
	Vec3 current;
	Vec3 endPoint;
	Vec3 rayStart;
	int picked;

	current.x = point[0];
	current.y = top;
	current.z = point[2];
	endPoint.x = point[0];
	endPoint.y = box.min.y - kEnclosureHeightMargin;
	endPoint.z = point[2];

	while (true) {
		rayStart = current;
		picked = g_engine->pickModelBySegment(handles.data(), count, &rayStart, &endPoint, &current);
		if (!picked) {
			enclosed = false;
			break;
		}

		if (current.y <= point[1])
			break;

		if (memcmp(&current, &rayStart, sizeof(Vec3)) == 0) {
			warning("Camera::isPointEnclosedByModels(): the downward ray does not advance");
			enclosed = false;
			break;
		}
	}

	if (enclosed) {
		endPoint.x = point[0];
		endPoint.y = top;
		endPoint.z = point[2];
		rayStart = current;
		picked = g_engine->pickModelBySegment(handles.data(), count, &rayStart, &endPoint, &current);
		if (!picked || current.y < point[1])
			enclosed = false;
	}

	for (int32 i = 0; i < count; i++)
		g_engine->setModelVisible((uint16)handles[i], visibility[i] != 0);

	return enclosed;
}

bool Camera::segmentCrossingsMatch(const float *start, const float *end, PtrArray *models) {
	if (!isPointEnclosedByModels(end, models))
		return false;

	int32 count = models->getCount();
	BoundingBox box;
	Common::Array<int> handles;
	Common::Array<int> visibility;

	for (int32 i = 0; i < count; i++) {
		int handle = (int)(intptr)*models->elementAt(i);

		handles.push_back(handle);
		visibility.push_back(g_engine->isModelVisible((uint16)handle));
		g_engine->setModelVisible((uint16)handle, true);
		box.unionWith(*g_engine->getModelBoundingBox((uint16)handle));
	}

	Vec3 startPoint;
	Vec3 endPoint;
	Vec3 forward;
	Vec3 backward;
	Vec3 rayStart;
	int32 forwardCount = 0;
	int32 backwardCount = 0;

	startPoint.x = start[0];
	startPoint.y = start[1];
	startPoint.z = start[2];
	endPoint.x = end[0];
	endPoint.y = end[1];
	endPoint.z = end[2];
	forward = startPoint;
	backward = endPoint;

	while (true) {
		rayStart = forward;
		if (!g_engine->pickModelBySegment(handles.data(), count, &rayStart, &endPoint, &forward))
			break;

		forwardCount++;

		if (memcmp(&forward, &rayStart, sizeof(Vec3)) == 0) {
			warning("Camera::segmentCrossingsMatch(): the forward ray does not advance");
			break;
		}
	}

	while (true) {
		rayStart = backward;
		if (!g_engine->pickModelBySegment(handles.data(), count, &rayStart, &startPoint, &backward))
			break;

		backwardCount++;

		if (memcmp(&backward, &rayStart, sizeof(Vec3)) == 0) {
			warning("Camera::segmentCrossingsMatch(): the backward ray does not advance");
			break;
		}
	}

	for (int32 i = 0; i < count; i++)
		g_engine->setModelVisible((uint16)handles[i], visibility[i] != 0);

	return forwardCount == backwardCount;
}

} // End of namespace Gk3
