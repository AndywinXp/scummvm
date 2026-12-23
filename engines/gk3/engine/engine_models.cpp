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
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/model_type_registry.h"

namespace Gk3 {

GModel *Gk3Engine::getModel(int handle) {
	int32 index = handle & 0xFFFF;
	if (index >= _modelTable->getCount())
		error("Gk3Engine::getModel(): the handle %d is outside the table of %d entries", handle, _modelTable->getCount());

	return (GModel *)getHandleObject(_modelTable, handle, "getModel");
}

GAnim *Gk3Engine::getAnim(int handle) {
	int32 index = handle & 0xFFFF;
	if (index >= _animTable->getCount())
		error("Gk3Engine::getAnim(): the handle %d is outside the table of %d entries", handle, _animTable->getCount());

	return (GAnim *)getHandleObject(_animTable, handle, "getAnim");
}

ModelTypeRegistry *Gk3Engine::getModelTypeRegistry() {
	if (!_modelTypeRegistry)
		_modelTypeRegistry = new ModelTypeRegistry();

	return _modelTypeRegistry;
}

int Gk3Engine::findOrCreateModel(const char *name, int type, int loadNow) {
	int32 index;
	GModel *model = (GModel *)_modelTable->findByName(name, &index);
	if (!model) {
		model = getModelTypeRegistry()->create(name, type, 0);

		if (index == -1)
			index = _modelTable->add(model);
		else
			_modelTable->setAtGrow(index, model);
	}

	if (loadNow)
		model->load();

	return makeResourceHandle(model, index);
}

int Gk3Engine::findOrCreateModelHandle(const char *name, int type, int loadNow) {
	return findOrCreateModel(name, type, loadNow);
}

int Gk3Engine::cloneModel(int sourceHandle, const char *newName) {
	int32 index;
	GModel *model = (GModel *)_modelTable->findByName(newName, &index);
	if (!model) {
		model = getModel(sourceHandle)->clone(newName);

		if (index == -1)
			index = _modelTable->add(model);
		else
			_modelTable->setAtGrow(index, model);
	}

	return makeResourceHandle(model, index);
}

int Gk3Engine::lockModel(int model) {
	return getModel(model)->lock();
}

int Gk3Engine::unlockModel(int model) {
	return getModel(model)->unlock();
}

int Gk3Engine::unloadModel(int model) {
	GModel *object = getModel(model);
	if (object->getLockCount() <= 0)
		return object->unload();

	return 0;
}

void Gk3Engine::setModelVisible(int model, bool visible) {
	getModel(model)->setVisible(visible);
}

void Gk3Engine::setMeshVisible(int model, int mesh, bool visible) {
	GModel *object = getModel(model);

	object->touch();

	if (visible)
		object->getMesh(mesh)->show(-1);
	else
		object->getMesh(mesh)->hide(-1);
}

void Gk3Engine::setMeshGroupVisible(int model, int mesh, int group, bool visible) {
	GModel *object = getModel(model);

	object->touch();

	if (visible)
		object->getMesh(mesh)->show(group);
	else
		object->getMesh(mesh)->hide(group);
}

int Gk3Engine::isMeshVisible(int model, int mesh) {
	GModel *object = getModel(model);

	object->touch();
	return object->getMesh(mesh)->isVisible(-1);
}

int Gk3Engine::isMeshGroupVisible(int model, int mesh, int group) {
	GModel *object = getModel(model);

	object->touch();
	return object->getMesh(mesh)->isVisible(group);
}

int Gk3Engine::isModelVisible(int model) {
	return getModel(model)->isVisible();
}

void Gk3Engine::setModelGroupTexture(int model, int mesh, int group, int texture) {
	getModel(model)->setGroupTexture(mesh, group, texture);
}

void Gk3Engine::setModelTransform(int model, const Matrix4x3 *matrix, int mesh) {
	getModel(model)->setTransform(matrix, mesh);
}

void Gk3Engine::getModelTransform(int model, Matrix4x3 *destination, int mesh) {
	getModel(model)->getTransform(destination, mesh);
}

void Gk3Engine::getModelMeshGroupVertices(int model, int mesh, int group, Vec3 *destination, int32 first, int32 count, bool transform) {
	getModel(model)->getMeshGroupVertices(mesh, group, destination, first, count, transform);
}

void Gk3Engine::getModelName(int model, char *destination, int32 size) {
	copyStringTruncating(destination, getModel(model)->getName(), size, -1);
}

int32 Gk3Engine::getModelMeshCount(int model) {
	GModel *object = getModel(model);

	object->touch();
	return object->getMeshCount();
}

int32 Gk3Engine::getModelMeshGroupCount(int model, int mesh) {
	return getModel(model)->getMeshGroupCount(mesh);
}

BoundaryMesh *Gk3Engine::createBoundaryMesh(int model, int buildFlag) {
	GModel *object = getModel(model);
	BoundaryMesh *boundaryMesh = new BoundaryMesh();

	boundaryMesh->build(object, buildFlag != 0, 0);
	return boundaryMesh;
}

int Gk3Engine::pickModel(const int *models, int32 count, const Point *screenPoint, Vec3 *hit) {
	int picked = 0;
	float distance = 2147483648.0f;
	Vec3 nearPoint;
	Vec3 farPoint;

	unprojectScreenPoint(screenPoint, &nearPoint, &farPoint);

	for (int32 i = 0; i < count; i++) {
		GModel *object = getModel(models[i]);
		if (object->isVisible() && object->intersectRay(&nearPoint, &farPoint, &distance, hit))
			picked = models[i];
	}

	return picked;
}

int Gk3Engine::pickModelBySegment(const int *models, int32 count, const Vec3 *start, const Vec3 *end, Vec3 *hit) {
	int picked = 0;
	float distance = 2147483648.0f;

	for (int32 i = 0; i < count; i++) {
		GModel *object = getModel(models[i]);
		if (object->isVisible() && object->intersectRay(start, end, &distance, hit))
			picked = models[i];
	}

	return picked;
}

void Gk3Engine::setModelLodDistance(int model, float distance) {
	getModel(model)->setLodDistance(distance);
}

float Gk3Engine::getModelLodDistance(int model) {
	return getModel(model)->getLodDistance();
}

void Gk3Engine::buildModelLodKeys(int model, float distance, int32 count) {
	getModel(model)->buildLodKeys(distance, count);
}

int Gk3Engine::hasModelLodKeys(int model) {
	return getModel(model)->hasLodKeys();
}

void Gk3Engine::saveModel(int model, int useName) {
	GModel *object = getModel(model);
	Common::String fileName = Common::String(object->getName()) + ".mod";

	if (!object->save(fileName.c_str(), useName != 0))
		errorBox(Common::String::format("Error writing %s", fileName.c_str()));
}

void Gk3Engine::setModelSWAmbientRange(int model, float range) {
	GModel *object = getModel(model);
	if (object->_swAmbientRange != range) {
		object->_swAmbientRange = range;
		object->_dirtyFlags |= 2;
	}
}

void Gk3Engine::setModelShadowEnabled(int model, bool enabled) {
	GModel *object = getModel(model);

	object->touch();

	if (((object->_flags & 0x20) != 0) != enabled) {
		if (enabled)
			object->_flags |= 0x20;
		else
			object->_flags &= ~0x20u;

		object->_dirtyFlags |= 2;
	}
}

void Gk3Engine::setModelShadowTexture(int model, int texture) {
	getModel(model)->setShadowTexture(texture);
}

BoundingBox *Gk3Engine::getModelBoundingBox(int model) {
	return getModel(model)->getBounds();
}

void Gk3Engine::unloadUnlockedModels() {
	for (int32 i = 0; i < _modelTable->getCount(); i++) {
		GModel *object = (GModel *)*_modelTable->elementAt(i);
		if (object && object->getLockCount() <= 0)
			object->unload();
	}
}

void Gk3Engine::refreshModelTexture(int model, int texture) {
	GModel *object = getModel(model);

	object->_dirtyFlags |= 2;

	GTexture *textureObject = getTexture(texture);
	if (!textureObject) {
		warning("Gk3Engine::refreshModelTexture(): the texture handle %d is invalid", texture);
		return;
	}

	textureObject->markDirty();
}

int Gk3Engine::isModelBillboard(int model) {
	GModel *object = getModel(model);

	object->touch();
	return (object->_flags >> 1) & 1;
}

void Gk3Engine::setModelAutoSmoothing(int model, bool enabled) {
	GModel *object = getModel(model);
	if (((object->_flags & 8) != 0) != enabled) {
		if (enabled)
			object->_flags |= 8;
		else
			object->_flags &= ~8u;

		object->_dirtyFlags |= 2;
	}
}

int Gk3Engine::forEachModelHandle(ModelHandleCallback callback, void *argument) {
	for (int32 i = 0; i < _modelTable->getCount(); i++) {
		GResource *object = (GResource *)*_modelTable->elementAt(i);
		if (object) {
			int handle = makeResourceHandle(object, i);

			if (!callback(handle, argument))
				return 0;
		}
	}

	return 1;
}

int Gk3Engine::forEachModel(ModelCallback callback, void *argument) {
	for (int32 i = 0; i < _modelTable->getCount(); i++) {
		GModel *object = (GModel *)*_modelTable->elementAt(i);
		if (object && !callback(object, argument))
			return 0;
	}

	return 1;
}

void Gk3Engine::drawModels(const int *handles, int32 count, Rect *outRects, int unused) {
	_frameLoopStarted = true;

	if (!count)
		return;

	Rect viewport;

	getViewport(&viewport, nullptr, nullptr, nullptr);
	lockSoftwareBuffers();

	for (int32 i = 0; i < count; i++) {
		GModel *object = getModel(handles[i]);

		if (outRects) {
			Rect *out = &outRects[i];

			*out = Rect::zero;

			if (object->isVisible()) {
				object->draw(out);
				if (out->left < out->right && out->top < out->bottom) {
					if (out->left < viewport.left)
						out->left = viewport.left;

					if (out->top < viewport.top)
						out->top = viewport.top;

					if (viewport.right < out->right)
						out->right = viewport.right;

					if (viewport.bottom < out->bottom)
						out->bottom = viewport.bottom;

					if (out->left >= out->right || out->top >= out->bottom)
						*out = Rect::zero;
				}
			}
		} else if (object->isVisible()) {
			object->draw(nullptr);
		}
	}

	unlockSoftwareBuffers();
}

} // End of namespace Gk3
