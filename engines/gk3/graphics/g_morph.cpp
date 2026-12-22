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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_action.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"
#include "gk3/graphics/g_morph.h"

namespace Gk3 {

static const bool kMorphFrameFromElapsedTime = true;

GMorph::GMorph(GAnim *anim, int32 targetFrame, int32 frameCount, const Matrix4x3 *transform) : GResource(anim->getName()) {
	_transform = Matrix4x3::identity;
	_endNotify.setTarget(0);
	_endNotify.setCode(0);

	Common::String morphName = Common::String(anim->getName()) + "Morph";

	copyResourceName(_name, &_nameLength, morphName.c_str());
	_targetFrame = targetFrame;
	_anim = anim;
	_currentFrame = 0;
	_frameCount = frameCount;
	_meshInverseTransforms = nullptr;
	_groupVertices = nullptr;
	_groupStartVertices = nullptr;
	_groupEndVertices = nullptr;
	_groupVertexCounts = nullptr;
	_groupMeshIndices = nullptr;
	_meshCount = 0;
	_groupCount = 0;
	_elapsed = 0;
	_frameRate = 0;
	_playing = false;

	if (transform) {
		_transform = *transform;
		_hasTransform = true;
	} else {
		_transform = Matrix4x3::identity;
		_hasTransform = false;
	}

	_anim->attachMorph(this);
}

GMorph::~GMorph() {
	while (_lockCount > 0)
		GMorph::unlock();

	GMorph::unload();

	if (_anim)
		_anim->detachMorph(this);
}

const char *GMorph::getTypeName() {
	return "morph";
}

void GMorph::start(const Notify *notify) {
	touch();

	if (_frameCount > 0) {
		finish(0);
		lock();

		if (notify) {
			_endNotify.setTarget(notify->getTarget());
			_endNotify.setCode(notify->getCode());
		} else {
			_endNotify.setTarget(0);
			_endNotify.setCode(0);
		}

		_playing = true;
		_currentFrame = -1;
		advance(0);
	}
}

void GMorph::finish(int notify) {
	if (_playing) {
		if (!notify) {
			_endNotify.setTarget(0);
			_endNotify.setCode(0);
		}

		int32 frameRate = _frameRate;

		if (!frameRate)
			frameRate = g_engine->getFrameRate();

		advance(frameRate * (_frameCount - _currentFrame));
		_elapsed = 0;
		_currentFrame = 0;
		_playing = false;
	}
}

void GMorph::advance(int32 delta) {
	if (!_playing)
		return;

	_elapsed = delta + _elapsed;

	uint32 frameRate = _frameRate;

	if (!frameRate)
		frameRate = g_engine->getFrameRate();

	if (kMorphFrameFromElapsedTime) {
		if (!frameRate) {
			warning("GMorph::advance(): the frame rate is zero");
			frameRate = 1;
		}

		int32 frame = (uint32)_elapsed / frameRate;
		int32 lastFrame = _frameCount - 1;

		_currentFrame = frame;

		if (frame >= lastFrame)
			_currentFrame = lastFrame;
	} else {
		_currentFrame++;
	}

	if (_currentFrame < _frameCount)
		updateVertices();

	int32 lastFrame = _frameCount - 1;

	if (_currentFrame >= lastFrame) {
		_currentFrame = lastFrame;
		_elapsed = 0;
		_playing = false;
		g_engine->postNotify(&_endNotify);
		unlock();
	}
}

int GMorph::load() {
	if (_loaded)
		return 0;

	GResource::load();
	_anim->lock();
	_anim->touch();

	int32 actionCount = _anim->getActionCount();

	if (actionCount) {
		for (int32 i = 0; i < actionCount; i++) {
			GModel *model = _anim->getAction(i)->getModelAction()->getModel();

			_models.push_back(model);
			model->touch();

			int32 modelMeshCount = model->getMeshCount();

			_meshCount += modelMeshCount;

			for (int32 j = 0; j < modelMeshCount; j++)
				_groupCount += model->getMeshGroupCount(j);
		}

		_meshInverseTransforms = new Matrix4x3[_meshCount];
		_groupVertices = new Vec3 *[_groupCount];
		_groupStartVertices = new Vec3 *[_groupCount];
		_groupEndVertices = new Vec3 *[_groupCount];
		_groupVertexCounts = new int32[_groupCount];
		_groupMeshIndices = new int32[_groupCount];

		int32 groupSlot = 0;
		int32 meshSlot = 0;
		int32 modelCount = _models.size();

		for (int32 i = 0; i < modelCount; i++) {
			int32 firstGroupSlot = groupSlot;
			int32 firstMeshSlot = meshSlot;
			GModel *model = _models[i];
			Matrix4x3 modelTransform;

			model->getTransform(&modelTransform, -1);
			model->touch();

			int32 modelMeshCount = model->getMeshCount();

			for (int32 j = 0; j < modelMeshCount; j++) {
				model->touch();

				GMesh *mesh = model->getMesh(j);
				Matrix4x3 meshTransform = mesh->_matrix;

				meshTransform.multiply(&modelTransform);

				for (int32 k = 0; k < mesh->getGroupCount(); k++) {
					int32 vertexCount = mesh->getGroupVertexCount(k);

					_groupVertices[groupSlot] = mesh->getGroupVertexArray(k);
					_groupStartVertices[groupSlot] = new Vec3[vertexCount];
					_groupEndVertices[groupSlot] = new Vec3[vertexCount];
					_groupVertexCounts[groupSlot] = vertexCount;
					_groupMeshIndices[groupSlot] = meshSlot;
					meshTransform.transformPoints(&_groupStartVertices[groupSlot]->x, &_groupVertices[groupSlot]->x, vertexCount, 12);
					groupSlot++;
				}

				meshSlot++;
			}

			for (int32 j = 0; j < actionCount; j++) {
				GModelAction *modelAction = _anim->getAction(j)->getModelAction();

				if (modelAction->getModel() == model) {
					GModelAction *copy = modelAction->clone(nullptr);

					if (_targetFrame >= 0) {
						for (int32 frame = 0; frame <= _targetFrame; frame++)
							copy->applyFrame(frame);
					}

					delete copy;
				}
			}

			if (_hasTransform)
				modelTransform = _transform;
			else
				model->getTransform(&modelTransform, -1);

			for (int32 slot = firstGroupSlot; slot < groupSlot; slot++) {
				int32 meshInModel = _groupMeshIndices[slot] - firstMeshSlot;

				model->touch();

				Matrix4x3 matrix = model->getMesh(meshInModel)->_matrix;

				matrix.multiply(&modelTransform);
				matrix.transformPoints(&_groupEndVertices[slot]->x, &_groupVertices[slot]->x, _groupVertexCounts[slot], 12);
				matrix.invert();
				_meshInverseTransforms[_groupMeshIndices[slot]] = matrix;
			}
		}

		_anim->unlock();
	}

	return 0;
}

int GMorph::unload() {
	_models.clear();
	delete[] _meshInverseTransforms;
	delete[] _groupVertices;

	for (int32 i = 0; i < _groupCount; i++) {
		delete[] _groupStartVertices[i];
		delete[] _groupEndVertices[i];
	}

	delete[] _groupStartVertices;
	delete[] _groupEndVertices;
	delete[] _groupVertexCounts;
	delete[] _groupMeshIndices;
	_meshInverseTransforms = nullptr;
	_groupVertices = nullptr;
	_groupStartVertices = nullptr;
	_groupEndVertices = nullptr;
	_groupVertexCounts = nullptr;
	_groupMeshIndices = nullptr;
	_meshCount = 0;
	_groupCount = 0;
	return GResource::unload();
}

int GMorph::lock() {
	int result = GResource::lock();

	if (result == 1) {
		for (uint i = 0; i < _models.size(); i++) {
			GModel *model = _models[i];

			model->touch();

			int32 meshCount = model->getMeshCount();

			for (int32 j = 0; j < meshCount; j++) {
				model->touch();
				model->getMesh(j)->_animated++;
			}
		}

		if (_anim)
			_anim->lock();
	}

	return result;
}

int GMorph::unlock() {
	int result = GResource::unlock();

	if (!result) {
		for (uint i = 0; i < _models.size(); i++) {
			GModel *model = _models[i];

			model->touch();

			int32 meshCount = model->getMeshCount();

			for (int32 j = 0; j < meshCount; j++) {
				model->touch();

				GMesh *mesh = model->getMesh(j);

				if (mesh->_animated)
					mesh->_animated--;
			}
		}

		if (_anim)
			_anim->unlock();
	}

	return result;
}

void GMorph::updateVertices() {
	if (!_models.size())
		return;

	int32 frameRate = _frameRate;

	if (!frameRate)
		frameRate = g_engine->getFrameRate();

	float t = (double)(uint32)_elapsed / (double)frameRate / (double)(_frameCount - 1);

	if (t < 1.0) {
		for (int32 i = 0; i < _groupCount; i++) {
			const Vec3 *start = _groupStartVertices[i];
			const Vec3 *end = _groupEndVertices[i];
			Vec3 *target = _groupVertices[i];
			int32 vertexCount = _groupVertexCounts[i];

			for (int32 j = 0; j < vertexCount; j++) {
				Vec3 delta;

				delta.x = end[j].x - start[j].x;
				delta.y = end[j].y - start[j].y;
				delta.z = end[j].z - start[j].z;
				target[j].x = delta.x * t + start[j].x;
				target[j].y = delta.y * t + start[j].y;
				target[j].z = delta.z * t + start[j].z;
			}

			_meshInverseTransforms[_groupMeshIndices[i]].transformPoints(&target->x, &target->x, vertexCount, 12);
		}
	} else {
		for (int32 i = 0; i < _groupCount; i++) {
			int32 vertexCount = _groupVertexCounts[i];

			memcpy(_groupVertices[i], _groupEndVertices[i], sizeof(Vec3) * vertexCount);
			_meshInverseTransforms[_groupMeshIndices[i]].transformPoints(&_groupVertices[i]->x, &_groupVertices[i]->x, vertexCount, 12);
		}
	}

	for (uint i = 0; i < _models.size(); i++) {
		GModel *model = _models[i];

		model->touch();

		int32 meshCount = model->getMeshCount();

		for (int32 j = 0; j < meshCount; j++) {
			model->touch();

			GMesh *mesh = model->getMesh(j);

			mesh->_flags |= 0x14;
			mesh->_totalFlags |= 0x14;
		}

		model->_dirtyFlags = 0xFFFFFFFF;
	}
}

GMorphList::GMorphList(int32 growStep) : PtrArray(growStep) {
}

GMorphList::~GMorphList() {
	if (getOwnsItems())
		deleteAll();
}

void GMorphList::deleteItem(void *item) {
	delete static_cast<GMorph *>(item);
}

} // End of namespace Gk3
