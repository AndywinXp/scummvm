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
#include "gk3/anim/anim_type_registry.h"
#include "gk3/anim/g_anim.h"
#include "gk3/engine/g_pause_cookie.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/hw_renderer/g_scene_hw.h"
#include "gk3/graphics/model_type_registry.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_progress.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/resources/g_file_mgr.h"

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

void Gk3Engine::serializeGEngineFields(Persist *persist, int version) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultZeroInt = 0;
	const int defaultZeroHandle = 0;
	const int defaultShadowType = 0;
	const bool defaultFalse = false;
	const Point defaultOrigin(0, 0);

	if (persist->isTextFormat() && persist->isSaving()) {
		Common::String buildDate = isDeveloperMode() ? "Oct 28 1999" : "Oct 29 1999";

		persist->persistString("GEngine Version", &buildDate, false);
	}

	persist->persistInstanceReference("gFileMgr", (void **)&_fileMgr, ClassInfo::findByName("GFileMgr"));
	Persist::persistValue(persist, "gFrame", &_frameCounter, &defaultZeroUnsigned);
	Persist::persistValue(persist, "gPrevFrame", &_lastIdleFrameCounter, &defaultZeroUnsigned);
	persist->persistInstanceReference("m_PauseCookie", (void **)&_pauseCookie, ClassInfo::findByName("GPauseCookie"));
	persist->persistInstanceReference("m_Camera", (void **)&_camera, ClassInfo::findByName("GCamera"));
	Persist::persistValue(persist, "m_FrameRate", &_frameRate, &defaultZeroInt);

	PersistScope queueScope(persist, "m_NotifyQueue", kScopeMember);

	persist->persistNotifyQueueCount(&_notifyQueue, &queueScope);
	persist->persistNotifyQueueElements(_notifyQueue.begin(), _notifyQueue.end(), &queueScope);
	Persist::persistPointOrBytes(persist, "m_ViewportOrigin", &_viewportOrigin.x, &defaultOrigin.x);
	Persist::persistVec3(persist, "m_LightPos", &_lightPosition, &Vec3::zero);
	Persist::persistVec3(persist, "m_ShadowLightPos", &_shadowLightPosition, &Vec3::zero);
	persist->persistShadowType("m_ShadowType", &_shadowType, &defaultShadowType);
	persist->persistTextureHandle("m_ShadowTex", &_shadowTexture, &defaultZeroHandle);
	Persist::persistBool(persist, "m_UsedDefaultRes", &_usedDefaultRes, &defaultFalse);
	Persist::persistValue(persist, "m_LastLocalUpdateTime", &_lastLocalUpdateTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "m_TimeOffset", &_timeOffset, &defaultZeroInt);
	Persist::persistValue(persist, "m_TimeFreezeTime", &_timeFreezeTime, &defaultZeroInt);

	uint32 elapsedSinceStart = g_system->getMillis() - _win32TimeOffset;

	Persist::persistValue(persist, "win32TimeOffset", &elapsedSinceStart, &defaultZeroUnsigned);

	if (!persist->isSaving())
		_win32TimeOffset = g_system->getMillis() - elapsedSinceStart;
}

void Gk3Engine::serializeResources(Persist *persist, PersistProgress *progress) {
	persist->comment("%s", "");
	persist->comment("%s", "");
	persist->comment("%s", "");
	persist->comment("%s", "--- GEngine resource persistence begins here ---");
	persist->comment("%s", "");
	serializeResourceTables(persist, progress);
	persist->comment("%s", "");
	persist->comment("%s", "--- GEngine resource persistence ends here ---");
	persist->comment("%s", "");
	persist->comment("%s", "");
	persist->comment("%s", "");

	if (persist->isSaving())
		return;

	Rect viewport;
	float nearDistance;
	float farDistance;
	float fov;

	getViewport(&viewport, &nearDistance, &farDistance, &fov);

	int32 left = viewport.left >= 0 ? viewport.left : 0;
	int32 top = viewport.top >= 0 ? viewport.top : 0;
	int32 right = _startupWidth >= viewport.right ? viewport.right : _startupWidth;
	int32 bottom = _startupHeight >= viewport.bottom ? viewport.bottom : _startupHeight;
	if (left >= right || top >= bottom) {
		left = 0;
		top = 0;
		right = 0;
		bottom = 0;
	}

	Rect clamped(left, top, right, bottom);

	setViewport(&clamped, nearDistance, farDistance, fov, 1);
}

int32 Gk3Engine::serializeResourceTables(Persist *persist, PersistProgress *progress) {
	bool countOnly = progress == nullptr;

	if (progress) {
		persistSpriteTable(persist, _spriteTable, progress, false, false);
		persistTextureTable(persist, _textureTable, progress, false, false);
		persistBitmap8Table(persist, _bitmap8Table, progress, false, false);
	}

	int32 count = persistModelTable(persist, _modelTable, getModelTypeRegistry(), progress, countOnly, true);

	count += persistAnimTable(persist, _animTable, getAnimTypeRegistry(), progress, countOnly, true);

	if (_hardwareRenderer)
		return persistSceneTableHardware(persist, _sceneTable, progress, countOnly, true) + count;

	return persistSceneTableSoftware(persist, _sceneTable, progress, countOnly, true) + count;
}

int32 Gk3Engine::countSceneResources(Persist *persist) {
	return serializeResourceTables(persist, nullptr);
}

void Gk3Engine::broadcastToTable(PtrArray *table, Persist *persist) {
	int32 count = table->getCount();
	for (int32 i = 0; i < count; i++) {
		GResource *resource = (GResource *)*table->elementAt(i);
		if (resource)
			resource->postLoad(persist);
	}
}

void Gk3Engine::broadcastToResources(Persist *persist) {
	broadcastToTable(_spriteTable, persist);
	broadcastToTable(_textureTable, persist);
	broadcastToTable(_bitmap8Table, persist);
	broadcastToTable(_modelTable, persist);
	broadcastToTable(_animTable, persist);
	broadcastToTable(_effectTable, persist);
	broadcastToTable(_sceneTable, persist);
}

int32 Gk3Engine::persistSpriteTable(Persist *persist, GResourceTable *table, PersistProgress *progress, bool countOnly, bool tick) {
	return persistResourceTable(persist, table, kResourceTableSprite, nullptr, nullptr, progress, countOnly, tick);
}

int32 Gk3Engine::persistTextureTable(Persist *persist, GResourceTable *table, PersistProgress *progress, bool countOnly, bool tick) {
	return persistResourceTable(persist, table, kResourceTableTexture, nullptr, nullptr, progress, countOnly, tick);
}

int32 Gk3Engine::persistBitmap8Table(Persist *persist, GResourceTable *table, PersistProgress *progress, bool countOnly, bool tick) {
	return persistResourceTable(persist, table, kResourceTableBitmap8, nullptr, nullptr, progress, countOnly, tick);
}

int32 Gk3Engine::persistModelTable(Persist *persist, GResourceTable *table, ModelTypeRegistry *registry, PersistProgress *progress, bool countOnly, bool tick) {
	return persistResourceTable(persist, table, kResourceTableModel, registry, nullptr, progress, countOnly, tick);
}

int32 Gk3Engine::persistAnimTable(Persist *persist, GResourceTable *table, AnimTypeRegistry *registry, PersistProgress *progress, bool countOnly, bool tick) {
	return persistResourceTable(persist, table, kResourceTableAnim, nullptr, registry, progress, countOnly, tick);
}

int32 Gk3Engine::persistSceneTableHardware(Persist *persist, GResourceTable *table, PersistProgress *progress, bool countOnly, bool tick) {
	return persistResourceTable(persist, table, kResourceTableSceneHardware, nullptr, nullptr, progress, countOnly, tick);
}

int32 Gk3Engine::persistSceneTableSoftware(Persist *persist, GResourceTable *table, PersistProgress *progress, bool countOnly, bool tick) {
	return persistResourceTable(persist, table, kResourceTableSceneSoftware, nullptr, nullptr, progress, countOnly, tick);
}

int32 Gk3Engine::persistResourceTable(Persist *persist, GResourceTable *table, int kind, ModelTypeRegistry *modelRegistry, AnimTypeRegistry *animRegistry, PersistProgress *progress, bool countOnly, bool tick) {
	static const char *const kKindNames[7] = { "sprite", "texture", "bitmap8", "model", "animation", "scene", "scene" };

	const int32 defaultZero = 0;
	const Common::String defaultName;
	bool hasType = kind == kResourceTableModel || kind == kResourceTableAnim;
	int32 count = 0;

	if (!countOnly)
		persist->enterState2((Common::String("GEngine ") + kKindNames[kind]).c_str());

	if (!persist->isSaving()) {
		Persist::persistValue(persist, "@ Instance Count", &count, &defaultZero);
		for (int32 i = 0; i < count; i++) {
			persist->enterState3(i);

			Common::String name;
			int32 type = -1;

			Persist::persistString(persist, "@ Object Name", &name, &defaultName);

			if (hasType)
				Persist::persistValue(persist, "@ Dynamic Type", &type, &defaultZero);

			int32 index = -1;
			GResource *item = table->findByName(name.c_str(), &index);
			if (!item) {
				switch (kind) {
				case kResourceTableSprite:
					item = new GSprite(0, name.c_str());
					break;
				case kResourceTableTexture:
					item = new GTexture(nullptr, name.c_str());
					break;
				case kResourceTableBitmap8:
					item = new GBitmap8(nullptr, name.c_str());
					break;
				case kResourceTableModel:
					item = modelRegistry->create(name.c_str(), type, 1);
					break;
				case kResourceTableAnim:
					item = animRegistry->create(name.c_str(), type, 1);
					break;
				case kResourceTableSceneHardware:
					item = new GSceneHW((void *)nullptr, name.c_str());
					break;
				default:
					item = new GSceneSW((void *)nullptr, name.c_str());
					break;
				}

				if (index == -1)
					table->add(item);
				else if (*table->elementAt(index))
					table->add(item);
				else
					table->setAtGrow(index, item);
			}

			item->serializeFields(persist);
			persist->leaveState3();

			if (tick)
				progress->step();
		}

		persist->leaveState2();
		return count;
	}

	int32 total = table->getCount();
	for (int32 i = 0; i < total; i++) {
		GResource *item = (GResource *)*table->elementAt(i);
		if (item && item->isLocked())
			count++;
	}

	if (!countOnly) {
		Persist::persistValue(persist, "@ Instance Count", &count, &defaultZero);

		int32 serial = 0;

		for (int32 i = 0; i < total; i++) {
			GResource *item = (GResource *)*table->elementAt(i);
			if (!item || !item->isLocked())
				continue;

			persist->enterState3(serial);

			Common::String name = item->getName();

			Persist::persistString(persist, "@ Object Name", &name, &defaultName);

			if (kind == kResourceTableModel) {
				int32 type = static_cast<GModel *>(item)->getType();

				Persist::persistValue(persist, "@ Dynamic Type", &type, &defaultZero);
			} else if (kind == kResourceTableAnim) {
				int32 type = static_cast<GAnim *>(item)->getFactoryId();

				Persist::persistValue(persist, "@ Dynamic Type", &type, &defaultZero);
			}

			item->serializeFields(persist);
			serial++;
			persist->leaveState3();

			if (tick)
				progress->step();
		}

		persist->leaveState2();
	}

	return count;
}

} // End of namespace Gk3
