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
#include "common/endian.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/vector3.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_lod_key.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/graphics/mesh_diffs.h"
#include "gk3/graphics/model_diffs.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const uint32 kModelMagic = 0x4D4F444C;
static const uint32 kModelSmoothingMagic = 0x4D4F4458;
static const uint32 kModelVersion = 265;
static const float kLightColorTolerance = 1e-6f;
static const float kVertexSearchInitialBest = -99999.0f;
static const uint32 kEngineFlagShowBoundBoxes = 0x80000;
static const uint32 kEngineFlagShowTexSizes = 0x1000000;
static const uint32 kWireframeColor = 0xFFB400B4;
static const float kByteToUnit = 0.0039215689f;
static const uint32 kActionMagic = 0x41435448;
static const uint32 kActionVersion = 258;
static const uint32 kEngineFlagDisableVerifyAction = 0x200;

struct ModelHeader {
	uint32 magic;
	uint32 version;
	int32 meshCount;
	int32 dataSize;
	float lodDistance;
	int32 unused20;
	int32 isBillboard;
	int32 hasForwardCenter;
	Vec3 forwardCenter;
	int32 hasSmoothing;
};

GModel::GModel(const char *name, int type) : GResource(name) {
	_shadowTexture = 0;
	initMembers();
	_type = type;
}

GModel::GModel(GModel *source, const char *name) : GResource(source, name) {
	_shadowTexture = 0;
	initMembers();

	source->lock();
	_flags = source->_flags;
	_shadowTexture = source->_shadowTexture;
	_shadowPos = source->_shadowPos;
	_lodDistance = source->_lodDistance;
	_ambientRange = source->_ambientRange;
	_swAmbientRange = source->_swAmbientRange;
	_lightColor = source->_lightColor;
	_transform = source->_transform;
	_forwardCenter = source->_forwardCenter;
	_meshCount = source->_meshCount;
	_type = source->_type;
	_meshes = new GMesh *[_meshCount];

	for (int32 i = 0; i < _meshCount; i++)
		_meshes[i] = new GMesh(*source->_meshes[i], this);

	source->unlock();
}

GModel::GModel(void *unused, const char *name, int type) : GResource(unused, name) {
	_shadowTexture = 0;
	initMembers();
	_type = type;
}

GModel::~GModel() {
	unlockAll();
	GModel::unload();
}

GModel *GModel::clone(const char *name) {
	return new GModel(this, name);
}

void GModel::initMembers() {
	_flags = 0;
	_shadowTexture = 0;
	_shadowPos = Vec3::zero;
	_lodDistance = 0.0f;
	_ambientRange = 0.3f;
	_swAmbientRange = 0.07f;
	_lightColor.x = 0.5f;
	_lightColor.y = 0.5f;
	_lightColor.z = 0.5f;
	_transform = Matrix4x3::identity;
	_forwardCenter = Vec3::zero;
	_meshes = nullptr;
	_meshCount = 0;
	_appliedAction = nullptr;
	_dirtyFlags = 0xFFFFFFFF;
}

const char *GModel::getTypeName() {
	return "model";
}

void GModel::setAutoSmoothing(bool enable) {
	if (((_flags & 8) != 0) != enable) {
		if (enable)
			_flags |= 8;
		else
			_flags &= ~8;

		_dirtyFlags |= 2;
	}
}

void GModel::setVisible(bool visible) {
	if (isVisible() != visible) {
		if (visible)
			_flags |= 1;
		else
			_flags &= ~1;

		if (visible)
			touch();

		_dirtyFlags |= 2;
	}
}

void GModel::setShadowEnabled(bool enable) {
	if (((_flags & 0x10) != 0) != enable) {
		if (enable)
			_flags |= 0x10;
		else
			_flags &= ~0x10;

		_dirtyFlags |= 2;
	}
}

void GModel::buildDiffs(ModelDiffs *diffs) {
	diffs->flags |= 0xF;
	diffs->meshes.resize(_meshCount);

	for (int32 i = 0; i < _meshCount; i++)
		_meshes[i]->initDiff(&diffs->meshes[i]);
}

void GModel::serializeDiffs(Persist *persist, const ModelDiffs *diffs) {
	const uint32 defaultZeroUnsigned = 0;
	const int defaultZeroHandle = 0;
	const float defaultZeroFloat = 0.0f;

	touch();

	bool autoSmoothing = (_flags & 8) != 0;

	if ((diffs->flags & 1) != 0)
		Persist::persistHexValue(persist, "m_Flags", &_flags, &defaultZeroUnsigned);

	if ((diffs->flags & 2) != 0) {
		persist->persistTextureHandle("m_ShadowTexture", &_shadowTexture, &defaultZeroHandle);
		Persist::persistVec3(persist, "m_ShadowPos", &_shadowPos, &Vec3::zero);
		Persist::persistValue(persist, "m_LodDistance", &_lodDistance, &defaultZeroFloat);
	}

	if ((diffs->flags & 4) != 0) {
		Persist::persistValue(persist, "m_AmbientRange", &_ambientRange, &defaultZeroFloat);
		Persist::persistValue(persist, "m_SWAmbientRange", &_swAmbientRange, &defaultZeroFloat);
		Persist::persistVec3(persist, "m_LightColor", &_lightColor, &Vec3::zero);
	}

	if ((diffs->flags & 8) != 0) {
		Persist::persistMatrix4x3(persist, "m_Transform", &_transform);
		Persist::persistVec3(persist, "m_ForwardCenter", &_forwardCenter, &Vec3::zero);
	}

	for (int32 i = 0; i < _meshCount; i++) {
		GMesh *mesh = _meshes[i];

		mesh->persist(persist, Gk3Engine::toString(i).c_str(), const_cast<MeshDiffs *>(&diffs->meshes[i]));
		mesh->_flags |= 0x10;
		mesh->_totalFlags |= 0x10;
	}

	if (!persist->isSaving() && ((_flags & 8) != 0) != autoSmoothing) {
		if (autoSmoothing)
			_flags |= 8;
		else
			_flags &= ~8;

		_dirtyFlags |= 2;
	}

	_dirtyFlags = 0xFFFFFFFF;
	getBounds();
}

bool GModel::save(const char *name, bool useName) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	char path[300];
	const char *target = name;

	touch();

	if (!useName) {
		if (!fileMgr->findResourcePath(name, path, 300) || !path[0])
			return false;

		target = path;
	}

	int handleStorage = 0;
	int file = *fileMgr->open(&handleStorage, target, 2);

	if (!file)
		return false;

	SaveFileStream stream(file);
	bool result = write(&stream);

	fileMgr->close(file);
	return result;
}

void GModel::loadFromStream(GStream *stream, const char *name) {
	if (!_loaded) {
		GResource::load();
		read(stream, name);
	}
}

bool GModel::write(GOutputStream *stream) {
	stream->seek(48, 0);

	for (int32 i = 0; i < _meshCount; i++) {
		if (!_meshes[i]->write(stream))
			return false;
	}

	uint32 smoothingMagic = kModelSmoothingMagic;

	if (stream->write(&smoothingMagic, 4, 1) != 1)
		return false;

	buildSmoothingLists();

	for (int32 i = 0; i < _meshCount; i++) {
		for (int32 j = 0; j < _meshes[i]->getGroupCount(); j++) {
			if (!_meshes[i]->getGroup(j)->writeSmoothingLists(stream))
				return false;
		}
	}

	int32 endPosition = stream->getPosition();
	ModelHeader header;

	memset(&header, 0, sizeof(header));
	header.magic = kModelMagic;
	header.version = kModelVersion;
	header.meshCount = _meshCount;
	header.dataSize = stream->getPosition() - 48;
	header.lodDistance = _lodDistance;
	header.isBillboard = _flags & 2;
	header.hasForwardCenter = _flags & 4;
	header.forwardCenter = _forwardCenter;
	header.hasSmoothing = _flags & 8;
	stream->rewind();

	bool result = stream->write(&header, 48, 1) == 1;

	stream->seek(endPosition, 0);
	return result;
}

void GModel::buildSmoothingLists() {
	touch();

	for (int32 i = 0; i < _meshCount; i++) {
		int32 groupCount = _meshes[i]->getGroupCount();

		for (int32 j = 0; j < groupCount; j++)
			_meshes[i]->getGroup(j)->buildSmoothingLists(_meshes, _meshCount, i, j);
	}
}

int GModel::load() {
	if (!_loaded) {
		FileMgr *fileMgr = g_engine->getFileMgr();

		GResource::load();

		Common::String fileName = Common::String(_name) + ".mod";
		int handleStorage = 0;
		int file = *fileMgr->open(&handleStorage, fileName.c_str(), 1);

		if (!file) {
			g_engine->reportMissingResource(getTypeName(), fileName.c_str());
			fileName = "default.mod";
			file = *fileMgr->open(&handleStorage, fileName.c_str(), 1);

			if (!file)
				error("Error opening %s", fileName.c_str());
		}

		GFileStream stream(file);

		read(&stream, fileName.c_str());

		if (file)
			fileMgr->close(file);
	}

	return 0;
}

int GModel::unload() {
	if (_meshes) {
		for (int32 i = 0; i < _meshCount; i++)
			delete _meshes[i];

		delete[] _meshes;
	}

	initMembers();
	return GResource::unload();
}

int GModel::lock() {
	int result = GResource::lock();

	if (result == 1) {
		for (int32 i = 0; i < _meshCount; i++)
			_meshes[i]->lock();

		if (_shadowTexture)
			g_engine->getTexture(_shadowTexture)->lock();
	}

	return result;
}

int GModel::unlock() {
	int result = GResource::unlock();

	if (!result) {
		for (int32 i = 0; i < _meshCount; i++)
			_meshes[i]->unlock();

		if (_shadowTexture)
			g_engine->getTexture(_shadowTexture)->unlock();
	}

	return result;
}

void GModel::serializeFields(Persist *persist) {
	if (!persist->isSaving() && _loaded)
		unload();

	GResource::serializeFields(persist);

	ModelDiffs diffs;

	if (persist->isSaving())
		buildDiffs(&diffs);

	diffs.persist(persist, "Differences");
	serializeDiffs(persist, &diffs);
}

void GModel::resetFrameFlags() {
	if (_loaded) {
		if (isVisible()) {
			for (int32 i = 0; i < _meshCount; i++)
				_meshes[i]->resetFrameFlags();
		}
	}
}

void GModel::setShadowTexture(int texture) {
	touch();

	if (_shadowTexture != texture) {
		if (_lockCount > 0) {
			if (texture)
				g_engine->getTexture(texture)->lock();

			if (_shadowTexture)
				g_engine->getTexture(_shadowTexture)->unlock();
		}

		_shadowTexture = texture;
		_dirtyFlags |= 2;
	}
}

void GModel::setLightColor(const Vec3 *color) {
	if (fabs(_lightColor.x - color->x) >= kLightColorTolerance
		|| fabs(_lightColor.y - color->y) >= kLightColorTolerance
		|| fabs(_lightColor.z - color->z) >= kLightColorTolerance) {
		_lightColor.x = color->x;
		_lightColor.y = color->y;
		_dirtyFlags |= 2;
		_lightColor.z = color->z;
	}
}

void GModel::setGroupTexture(int mesh, int group, int texture) {
	touch();
	_meshes[mesh]->replaceGroupTexture(group, texture);
}

void GModel::setTransform(const Matrix4x3 *matrix, int mesh) {
	touch();

	if (mesh < 0)
		_transform = *matrix;
	else
		_meshes[mesh]->_matrix = *matrix;

	_dirtyFlags = 0xFFFFFFFF;
}

void GModel::setMeshGroupVertices(int mesh, int group, const Vec3 *source, int32 first, int32 count) {
	touch();
	_meshes[mesh]->setGroupVertices(group, source, first, count);
	_dirtyFlags = 0xFFFFFFFF;
}

void GModel::setLodDistance(float distance) {
	touch();
	_lodDistance = distance;
}

bool GModel::isVisible() {
	if ((_flags & 1) == 0)
		return false;

	for (int32 i = 0; i < _meshCount; i++) {
		if (_meshes[i]->isVisible(-1))
			return true;
	}

	return false;
}

int32 GModel::getFaceCount() {
	int32 result = 0;

	touch();

	for (int32 i = 0; i < _meshCount; i++)
		result += _meshes[i]->getFaceCount();

	return result;
}

void GModel::appendPolygons(BoundaryMesh *boundaryMesh) {
	touch();

	for (int32 i = 0; i < _meshCount; i++)
		_meshes[i]->collectTriangles(boundaryMesh);
}

int32 GModel::getMeshGroupCount(int mesh) {
	touch();
	return _meshes[mesh]->getGroupCount();
}

GMeshGroup *GModel::getMeshGroup(int mesh, int group) {
	touch();
	return _meshes[mesh]->getGroup(group);
}

int32 GModel::getMeshGroupVertexCount(int mesh, int group) {
	touch();
	return _meshes[mesh]->getGroupVertexCount(group);
}

void GModel::getMeshGroupVertices(int mesh, int group, Vec3 *destination, int32 first, int32 count, bool transform) {
	touch();
	_meshes[mesh]->getGroupVertices(group, destination, first, count, transform);
}

void GModel::getTransform(Matrix4x3 *destination, int mesh) {
	touch();

	if (mesh < 0)
		*destination = _transform;
	else
		*destination = _meshes[mesh]->_matrix;
}

Matrix4x3 *GModel::getTransformPtr(int mesh) {
	touch();

	if (mesh < 0)
		return &_transform;

	return &_meshes[mesh]->_matrix;
}

BoundingBox *GModel::getBounds() {
	touch();

	if ((_dirtyFlags & 1) == 0)
		return &_bounds;

	bool modelIsIdentity = memcmp(&_transform, &Matrix4x3::identity, sizeof(Matrix4x3)) == 0;

	_bounds = BoundingBox();

	for (int32 i = 0; i < _meshCount; i++) {
		GMesh *mesh = _meshes[i];

		if (!mesh->isVisible(-1))
			continue;

		BoundingBox *meshBox = mesh->getBoundingBox();
		Matrix4x3 matrix = Matrix4x3::identity;
		Vec3 corners[8];

		corners[0].x = meshBox->min.x;
		corners[0].y = meshBox->min.y;
		corners[0].z = meshBox->min.z;
		corners[1].x = meshBox->min.x;
		corners[1].y = meshBox->min.y;
		corners[1].z = meshBox->max.z;
		corners[2].x = meshBox->min.x;
		corners[2].y = meshBox->max.y;
		corners[2].z = meshBox->min.z;
		corners[3].x = meshBox->min.x;
		corners[3].y = meshBox->max.y;
		corners[3].z = meshBox->max.z;
		corners[4].x = meshBox->max.x;
		corners[4].y = meshBox->min.y;
		corners[4].z = meshBox->min.z;
		corners[5].x = meshBox->max.x;
		corners[5].y = meshBox->min.y;
		corners[5].z = meshBox->max.z;
		corners[6].x = meshBox->max.x;
		corners[6].y = meshBox->max.y;
		corners[6].z = meshBox->min.z;
		corners[7].x = meshBox->max.x;
		corners[7].y = meshBox->max.y;
		corners[7].z = meshBox->max.z;

		if (memcmp(&mesh->_matrix, &Matrix4x3::identity, sizeof(Matrix4x3)) != 0)
			matrix = mesh->_matrix;
		else if (!modelIsIdentity)
			warning("GModel::getBounds(): the model transform is applied to a mesh without a transform of its own");

		if (!modelIsIdentity)
			matrix.multiply(&_transform);

		if (memcmp(&matrix, &Matrix4x3::identity, sizeof(Matrix4x3)) == 0) {
			_bounds.min = Vec3::minimum(_bounds.min, meshBox->min);
			_bounds.max = Vec3::maximum(_bounds.max, meshBox->max);
		} else {
			matrix.transformPoints(&corners[0].x, &corners[0].x, 8, 12);

			for (int32 corner = 0; corner < 8; corner++) {
				_bounds.min = Vec3::minimum(_bounds.min, corners[corner]);
				_bounds.max = Vec3::maximum(_bounds.max, corners[corner]);
			}
		}
	}

	_dirtyFlags &= ~1;
	return &_bounds;
}

Vec3 *GModel::getForwardCenter() {
	touch();
	return &_forwardCenter;
}

float GModel::getLodDistance() {
	touch();
	return _lodDistance;
}

bool GModel::hasLodKeys() {
	touch();

	for (int32 i = 0; i < _meshCount; i++) {
		if (_meshes[i]->hasLodKeys())
			return true;
	}

	return false;
}

bool GModel::intersectRay(const Vec3 *start, const Vec3 *end, float *maxDistance, Vec3 *hit) {
	bool result = false;

	touch();

	BoundingBox box = *getBounds();
	Vec3 boxHit;

	if (!Gk3Engine::segmentBoxIntersect(start, end, &box, &boxHit))
		return false;

	float deltaY = boxHit.y - start->y;
	float deltaZ = boxHit.z - start->z;
	float deltaX = boxHit.x - start->x;

	if (sqrt((double)(deltaZ * deltaZ + deltaX * deltaX + deltaY * deltaY)) > *maxDistance)
		return false;

	for (int32 i = 0; i < _meshCount; i++) {
		GMesh *mesh = _meshes[i];

		if (mesh->isVisible(-1)) {
			if (mesh->intersectRay(start, end, maxDistance, hit))
				result = true;
		}
	}

	return result;
}

bool GModel::findGroupWithFlag4(int mesh, int *outGroup, int32 *outCount) {
	touch();

	GMesh *meshPointer = _meshes[mesh];
	int32 groupCount = meshPointer->getGroupCount();

	*outGroup = 0;

	if (groupCount <= 0)
		return false;

	while (true) {
		GMeshGroup *group = meshPointer->getGroup(*outGroup);

		if ((group->getFlags() & 4) != 0)
			break;

		(*outGroup)++;

		if (*outGroup >= groupCount)
			return false;
	}

	*outCount = meshPointer->getGroup(*outGroup)->getVertexCount() - 4;
	return true;
}

bool GModel::findForwardVertex(int mesh, int *outGroup, int *outVertex) {
	Vec3 direction;

	direction.x = 0.0f;
	direction.y = 0.0f;
	direction.z = -1.0f;
	return findVertexInDirection(mesh, &direction, outGroup, outVertex);
}

bool GModel::findVertexInDirection(int mesh, const Vec3 *direction, int *outGroup, int *outVertex) {
	int group;
	int32 outCount;
	bool result = findGroupWithFlag4(mesh, &group, &outCount);

	*outGroup = 0;
	*outVertex = 0;

	if (result) {
		Matrix4x3 savedTransform;
		Vec3 reference;

		getTransform(&savedTransform, -1);
		setTransform(&Matrix4x3::identity, -1);
		getMeshGroupVertices(mesh, group, &reference, outCount, 1, true);

		int32 groupCount = getMeshGroupCount(mesh);
		float best = kVertexSearchInitialBest;

		for (int32 i = 0; i < groupCount; i++) {
			int32 vertexCount = getMeshGroupVertexCount(mesh, i);

			if ((_meshes[mesh]->getGroup(i)->getFlags() & 4) != 0)
				vertexCount -= 4;

			for (int32 j = 0; j < vertexCount; j++) {
				Vec3 offset;

				getMeshGroupVertices(mesh, i, &offset, j, 1, true);
				offset.x = offset.x - reference.x;
				offset.y = offset.y - reference.y;

				float deltaZ = offset.z - reference.z;

				offset.z = deltaZ;

				if (sqrt((double)(deltaZ * offset.z + offset.x * offset.x)) >= 1.0) {
					Vector3 unit(offset.x, offset.y, offset.z);

					unit.normalize();
					offset.x = unit.x;
					offset.y = unit.y;
					offset.z = unit.z;

					float dot = offset.y * direction->y + offset.z * direction->z + offset.x * direction->x;

					if (dot > best) {
						best = dot;
						*outGroup = i;
						*outVertex = j;
					}
				}
			}
		}

		setTransform(&savedTransform, -1);
	}

	return result;
}

void GModel::read(GStream *stream, const char *name) {
	ModelHeader header;

	if (stream->read(&header, 48, 1) != 1 || header.magic != kModelMagic)
		g_engine->fatalReadError(name);

	switch (header.version) {
	case 0x106:
		stream->seek(-4, 1);
		header.isBillboard = (_flags & 2) != 0;
		header.version = 263;
		// fall through
	case 0x107:
		stream->seek(-20, 1);
		header.forwardCenter = _forwardCenter;
		header.hasForwardCenter = (_flags & 4) != 0;
		header.lodDistance = 0.0f;
		header.hasSmoothing = g_engine->isHardwareRenderer();
		header.version = 265;
		break;
	case 0x108:
		header.lodDistance = 0.0f;
		header.version = 265;
		break;
	default:
		if (header.version != 265)
			error("Model %s uses an unrecognized file version %d.%02d.  Expected: %d.%02d", _name, (int)(header.version >> 8), (int)(uint8)header.version, 1, 9);

		break;
	}

	_lodDistance = header.lodDistance;

	if (header.isBillboard)
		_flags |= 2;
	else
		_flags &= ~2;

	if (header.hasForwardCenter)
		_flags |= 4;
	else
		_flags &= ~4;

	_forwardCenter = header.forwardCenter;

	if (g_engine->isHardwareRenderer() && header.hasSmoothing)
		_flags |= 8;

	_meshCount = header.meshCount;
	_meshes = new GMesh *[_meshCount];

	for (int32 i = 0; i < _meshCount; i++) {
		_meshes[i] = new GMesh(this);

		if (!_meshes[i]->read(stream))
			error("Error reading %s, mesh %d", name, i);
	}

	if (g_engine->isHardwareRenderer()) {
		uint32 magic;

		if (stream->read(&magic, 4, 1) == 1 && magic == kModelSmoothingMagic) {
			for (int32 i = 0; i < _meshCount; i++) {
				int32 groupCount = _meshes[i]->getGroupCount();

				for (int32 j = 0; j < groupCount; j++)
					_meshes[i]->getGroup(j)->readSmoothingLists(stream);
			}
		} else {
			buildSmoothingLists();
		}
	}

	_dirtyFlags = 0xFFFFFFFF;
}

void GModel::applyCameraYawAboutCenter() {
	Matrix4x3 matrix = Matrix4x3::identity;
	Vec3 center;

	if ((_flags & 4) != 0) {
		center = _forwardCenter;
	} else {
		_dirtyFlags = 0xFFFFFFFF;

		BoundingBox *bounds = getBounds();
		float sumX = bounds->max.x + bounds->min.x;
		float sumY = bounds->max.y + bounds->min.y;
		float sumZ = bounds->max.z + bounds->min.z;

		center.x = sumX / 2.0f;
		center.y = sumY / 2.0f;
		center.z = sumZ / 2.0f;
		_forwardCenter = center;
		_flags |= 4;
	}

	float negativeY = -center.y;
	float negativeZ = -center.z;

	matrix.translateX = matrix.translateX - center.x;
	matrix.translateY = negativeY + matrix.translateY;
	matrix.translateZ = negativeZ + matrix.translateZ;
	matrix.rotateY(g_engine->getCameraHeading());
	matrix.translateX = center.x + matrix.translateX;
	matrix.translateY = center.y + matrix.translateY;
	matrix.translateZ = center.z + matrix.translateZ;

	if (memcmp(&matrix, &_transform, sizeof(Matrix4x3)) != 0) {
		_dirtyFlags = 0xFFFFFFFF;
		_transform = matrix;
	}
}

uint32 Gk3Engine::packColor(const Vec3 *rgb) {
	uint32 red = (uint8)(int64)(rgb->x * 255.0);
	uint32 green = (uint8)(int64)(rgb->y * 255.0);
	uint32 blue = (uint8)(int64)(rgb->z * 255.0);
	return 0xFF000000 | (red << 16) | (green << 8) | blue;
}

void GModel::draw(Rect *outRect) {
	ModelDrawState *state = g_engine->getModelDrawState();
	GRenderOptions *renderOptions = g_engine->getRenderOptions();

	touch();
	state->lodDistance = renderOptions->getLodScale() * _lodDistance;
	state->modelLightColor = _lightColor;
	state->wireframeColor = kWireframeColor;
	state->modelAmbientRange = _ambientRange;

	if (g_engine->isSoftwareRenderer() && state->modelAmbientRange > _swAmbientRange)
		state->modelAmbientRange = _swAmbientRange;

	bool lighting2xSupported = g_engine->isSoftwareRenderer() || g_engine->getHwDeviceInfo()->caps.shaders[kShaderTexMod2xDiffuse].supported;

	state->lighting2x = (renderOptions->getFlags() & 2) != 0 && lighting2xSupported;

	if ((renderOptions->getFlags() & 2) != 0) {
		if (lighting2xSupported) {
			state->lighting2x = true;
			state->modelAmbientRange = state->modelAmbientRange * 0.5;

			if (state->modelLightColor.x > renderOptions->getMaxLighting2x())
				state->modelLightColor.x = renderOptions->getMaxLighting2x();

			if (state->modelLightColor.y > renderOptions->getMaxLighting2x())
				state->modelLightColor.y = renderOptions->getMaxLighting2x();

			if (state->modelLightColor.z > renderOptions->getMaxLighting2x())
				state->modelLightColor.z = renderOptions->getMaxLighting2x();
		} else {
			state->modelLightColor.x = state->modelLightColor.x + state->modelLightColor.x;
			state->modelLightColor.y = state->modelLightColor.y + state->modelLightColor.y;
			state->modelLightColor.z = state->modelLightColor.z + state->modelLightColor.z;
		}
	}

	g_engine->resetDrawnExtents();
	_dirtyFlags &= ~2;

	switch (state->curModelShadeMode) {
	case 0:
		return;
	case 1:
	case 2:
	case 3:
		state->meshLightingMode = 0;
		break;
	case 4:
		state->meshLightingMode = 2;
		break;
	case 5:
		if (g_engine->isHardwareRenderer()) {
			touch();
			state->meshLightingMode = (~_flags & 2) | 1;
		} else {
			state->meshLightingMode = 2;
		}

		break;
	default:
		break;
	}

	touch();

	if ((_flags & 2) != 0)
		applyCameraYawAboutCenter();

	Matrix4x3 modelView;
	Matrix4x3 *modelMatrix;

	if (memcmp(&_transform, &Matrix4x3::identity, sizeof(Matrix4x3)) == 0) {
		modelView = state->viewMatrix;
		modelMatrix = nullptr;
	} else {
		modelView = _transform;
		modelView.multiply(&state->viewMatrix);
		modelMatrix = &_transform;
	}

	BoundingBox *bounds = getBounds();
	Vec3 minimum = bounds->min;
	Vec3 maximum = bounds->max;
	Vec3 corners[8];

	corners[0].x = minimum.x;
	corners[0].y = minimum.y;
	corners[0].z = minimum.z;
	corners[1].x = minimum.x;
	corners[1].y = minimum.y;
	corners[1].z = maximum.z;
	corners[2].x = maximum.x;
	corners[2].y = minimum.y;
	corners[2].z = maximum.z;
	corners[3].x = maximum.x;
	corners[3].y = minimum.y;
	corners[3].z = minimum.z;
	corners[4].x = minimum.x;
	corners[4].y = maximum.y;
	corners[4].z = minimum.z;
	corners[5].x = minimum.x;
	corners[5].y = maximum.y;
	corners[5].z = maximum.z;
	corners[6] = maximum;
	corners[7].x = maximum.x;
	corners[7].y = maximum.y;
	corners[7].z = minimum.z;
	state->viewMatrix.transformPoints(&corners[0].x, &corners[0].x, 8, 12);

	if (Gk3Engine::getClipFlags(&corners[0].x, 8, 12) == 255) {
		g_engine->zeroSoftExtents();

		if (outRect) {
			outRect->bottom = 0;
			outRect->right = 0;
			outRect->top = 0;
			outRect->left = 0;
		}

		return;
	}

	if ((g_engine->getEngineFlags() & kEngineFlagShowBoundBoxes) != 0)
		Gk3Engine::drawWireBox(corners, 0xFFFFFFFF);

	Vec3 sum;

	sum.x = maximum.x + minimum.x;
	sum.y = maximum.y + minimum.y;
	sum.z = maximum.z + minimum.z;

	Vec3 center;

	center.x = sum.x * 0.5f;
	center.y = sum.y * 0.5f;
	center.z = sum.z * 0.5f;

	const Vec3 *lightPosition = g_engine->getLightPosition();
	float rayZ = center.z - lightPosition->z;
	float rayY = center.y - lightPosition->y;
	float rayX = center.x - lightPosition->x;
	Vector3 ray(rayX, rayY, rayZ);

	ray.normalize();
	state->lightRayDirection.x = ray.x;
	state->lightRayDirection.y = ray.y;
	state->lightRayDirection.z = ray.z;

	float nearestZ = 2147483648.0f;

	for (int32 i = 0; i < 8; i++) {
		if (nearestZ > corners[i].z)
			nearestZ = corners[i].z;
	}

	if (nearestZ < state->nearClipZ)
		nearestZ = state->nearClipZ;

	state->softMipLevel = 0;

	if (state->lodDistance <= 0.0f) {
		state->lodLevel = 0.0f;
	} else {
		double level = log((double)(nearestZ / state->lodDistance)) / log(2.0) + 1.0;

		state->lodLevel = level;

		if (level < 0.0)
			state->lodLevel = 0.0f;
	}

	for (int32 i = 0; i < _meshCount; i++) {
		GMesh *mesh = _meshes[i];

		if (mesh->isVisible(-1)) {
			mesh->updateTransformedVertices();

			if ((_flags & 8) != 0 && state->curModelShadeMode >= 4)
				mesh->computeFaceNormals();

			mesh->draw(modelMatrix, &modelView);
		}
	}

	if (outRect)
		*outRect = g_engine->getDrawnExtents();

	if ((_flags & 0x10) != 0 && g_engine->getShadowType()) {
		Rect shadowRect;

		drawShadow(&shadowRect);

		if (!outRect)
			return;

		if (shadowRect.left < shadowRect.right && shadowRect.top < shadowRect.bottom)
			outRect->unite(&shadowRect);
	}

	if (outRect) {
		outRect->left = outRect->left - 1;
		outRect->top = outRect->top - 1;
		outRect->right = outRect->right + 2;
		outRect->bottom = outRect->bottom + 2;
	}
}

void GMesh::draw(const Matrix4x3 *modelMatrix, const Matrix4x3 *modelView) {
	ModelDrawState *state = g_engine->getModelDrawState();
	Matrix4x3 meshView = _matrix;

	meshView.multiply(modelView);

	BoundingBox *box = getBoundingBox();
	Vec3 corners[8];

	corners[0].x = box->min.x;
	corners[0].y = box->min.y;
	corners[0].z = box->min.z;
	corners[1].x = box->min.x;
	corners[1].y = box->min.y;
	corners[1].z = box->max.z;
	corners[2].x = box->max.x;
	corners[2].y = box->min.y;
	corners[2].z = box->max.z;
	corners[3].x = box->max.x;
	corners[3].y = box->min.y;
	corners[3].z = box->min.z;
	corners[4].x = box->min.x;
	corners[4].y = box->max.y;
	corners[4].z = box->min.z;
	corners[5].x = box->min.x;
	corners[5].y = box->max.y;
	corners[5].z = box->max.z;
	corners[6] = box->max;
	corners[7].x = box->max.x;
	corners[7].y = box->max.y;
	corners[7].z = box->min.z;
	meshView.transformPoints(&corners[0].x, &corners[0].x, 8, 12);

	if ((g_engine->getEngineFlags() & kEngineFlagShowBoundBoxes) != 0)
		Gk3Engine::drawWireBox(corners, 0xFFFFFF80);

	int32 clipFlags = Gk3Engine::getClipFlags(&corners[0].x, 8, 12);

	if (clipFlags == 255)
		return;

	if (state->meshLightingMode == 3) {
		if ((_owner->_flags & 8) != 0) {
			computeSmoothedNormals();
		} else {
			Matrix4x3 inverse = _matrix;

			if (modelMatrix)
				inverse.multiply(modelMatrix);

			inverse.invert();

			Matrix4x3 rotation = inverse;

			rotation.translateX = 0.0f;
			rotation.translateY = 0.0f;
			rotation.translateZ = 0.0f;
			rotation.transformPoints(&state->lightRayDirection.x, &state->lightRayDirection.x, 1, 12);
		}
	}

	for (int32 i = 0; i < _groupCount; i++) {
		GMeshGroup *group = _groups[i];

		if ((group->_flags & 8) != 0)
			group->draw(&meshView, clipFlags);
	}
}

void GMeshGroup::draw(const Matrix4x3 *modelView, int32 clipFlags) {
	ModelDrawState *state = g_engine->getModelDrawState();
	const uint16 *faces = _faces;
	int32 faceCount = _faceCount;
	const uint16 *vertexMap = nullptr;
	int32 vertexCount = _vertexCount;

	if ((_flags & 4) != 0)
		vertexCount = _vertexCount - 4;

	state->scratchVertices.resize(_vertexCount);
	state->scratchColors.resize(_faceCount);

	if (_lodKeyCount) {
		int32 index = (int32)(int64)state->lodLevel;

		if (_lodKeyCount - 1 < index)
			index = _lodKeyCount - 1;

		GLodKey *lodKey = _lodKeys[index];

		if (lodKey) {
			vertexMap = lodKey->_vertexMap;

			if (vertexMap)
				vertexCount = lodKey->_vertexCount;

			if (lodKey->_faces) {
				faces = lodKey->_faces;
				faceCount = lodKey->_faceCount;
			}
		}
	}

	GVertex *vertices = state->scratchVertices.data();
	uint32 *colors = state->scratchColors.data();

	for (int32 i = 0; i < vertexCount; i++) {
		int32 source = vertexMap ? vertexMap[i] : i;

		modelView->transformPoints(&vertices[i].x, &_vertices[source].x, 1, 12);
		vertices[i].u = _uvs[source].x;
		vertices[i].v = _uvs[source].y;
	}

	state->meshBaseColor.x = (double)(_color & 0xFF) * kByteToUnit;
	state->meshBaseColor.y = (double)((_color >> 8) & 0xFF) * kByteToUnit;
	state->meshBaseColor.z = (double)((_color >> 16) & 0xFF) * kByteToUnit;

	int32 lightingMode = state->meshLightingMode;

	if (lightingMode == 3) {
		if ((_flags & 1) != 0) {
			for (int32 i = 0; i < vertexCount; i++) {
				int32 source = vertexMap ? vertexMap[i] : i;
				float dot = -(state->lightRayDirection.z * _normals[source].z + state->lightRayDirection.y * _normals[source].y + state->lightRayDirection.x * _normals[source].x);
				if (dot < 0.0f)
					dot = 0.0f;

				float scale = (dot + dot - 1.0f) * state->modelAmbientRange;
				Vec3 rgb;

				rgb.x = state->meshBaseColor.x * (state->modelLightColor.x + scale);
				rgb.y = state->meshBaseColor.y * (state->modelLightColor.y + scale);
				rgb.z = state->meshBaseColor.z * (state->modelLightColor.z + scale);

				if (rgb.x < 0.0f)
					rgb.x = 0.0f;

				if (rgb.y < 0.0f)
					rgb.y = 0.0f;

				if (rgb.z < 0.0f)
					rgb.z = 0.0f;

				if (rgb.x > 1.0f)
					rgb.x = 1.0f;

				if (rgb.y > 1.0f)
					rgb.y = 1.0f;

				if (rgb.z > 1.0f)
					rgb.z = 1.0f;

				vertices[i].color = Gk3Engine::packColor(&rgb);
			}
		} else {
			lightingMode = 2;
		}
	}

	if (lightingMode == 0 || lightingMode == 1) {
		Vec3 rgb;

		if (lightingMode == 0) {
			rgb = state->meshBaseColor;
		} else {
			rgb.x = state->modelLightColor.x * state->meshBaseColor.x;
			rgb.y = state->meshBaseColor.y * state->modelLightColor.y;
			rgb.z = state->meshBaseColor.z * state->modelLightColor.z;
		}

		if (state->lighting2x) {
			rgb.x = rgb.x * 0.5;
			rgb.y = rgb.y * 0.5;
			rgb.z = rgb.z * 0.5;
		}

		if (rgb.x < 0.0f)
			rgb.x = 0.0f;

		if (rgb.y < 0.0f)
			rgb.y = 0.0f;

		if (rgb.z < 0.0f)
			rgb.z = 0.0f;

		if (rgb.x > 1.0f)
			rgb.x = 1.0f;

		if (rgb.y > 1.0f)
			rgb.y = 1.0f;

		if (rgb.z > 1.0f)
			rgb.z = 1.0f;

		uint32 color = 0xFF000000 | ((uint32)(uint8)(int64)(rgb.x * 255.0) << 16) | ((uint32)(uint8)(int64)(rgb.y * 255.0) << 8) | (uint32)(uint8)(int64)(rgb.z * 255.0);

		for (int32 i = 0; i < faceCount; i++)
			colors[i] = color;
	} else if (lightingMode == 2) {
		for (int32 i = 0; i < faceCount; i++) {
			const uint16 *face = &faces[4 * i];
			Vec3 normal;

			if (vertexMap)
				Gk3Engine::triangleNormal(&normal, &_transformedVertices[vertexMap[face[0]]], &_transformedVertices[vertexMap[face[1]]], &_transformedVertices[vertexMap[face[2]]]);
			else
				Gk3Engine::triangleNormal(&normal, &_transformedVertices[face[0]], &_transformedVertices[face[1]], &_transformedVertices[face[2]]);

			float dot = -(normal.z * state->lightRayDirection.z + normal.y * state->lightRayDirection.y + normal.x * state->lightRayDirection.x);
			if (dot < 0.0f)
				dot = 0.0f;

			float scale = (dot + dot - 1.0f) * state->modelAmbientRange;
			Vec3 rgb;

			rgb.x = state->meshBaseColor.x * (scale + state->modelLightColor.x);
			rgb.y = state->meshBaseColor.y * (scale + state->modelLightColor.y);
			rgb.z = state->meshBaseColor.z * (scale + state->modelLightColor.z);

			if (rgb.x < 0.0f)
				rgb.x = 0.0f;

			if (rgb.y < 0.0f)
				rgb.y = 0.0f;

			if (rgb.z < 0.0f)
				rgb.z = 0.0f;

			if (rgb.x > 1.0f)
				rgb.x = 1.0f;

			if (rgb.y > 1.0f)
				rgb.y = 1.0f;

			if (rgb.z > 1.0f)
				rgb.z = 1.0f;

			colors[i] = Gk3Engine::packColor(&rgb);
		}
	}

	GTexture *texture = _texture;

	state->currentTexture = _texture;

	if (_texture && (g_engine->getEngineFlags() & kEngineFlagShowTexSizes) != 0) {
		GSurface *surface = _texture->getSurface(0);

		texture = g_engine->getTexMgrDebugTexture(surface->getWidth(), surface->getHeight());
		state->currentTexture = texture;
	}

	if (g_engine->isHardwareRenderer()) {
		if (lightingMode == 3)
			Gk3Engine::drawFacesHardware(vertices, vertexCount, faces, faceCount, clipFlags, nullptr, false);
		else
			Gk3Engine::drawFacesHardware(vertices, vertexCount, faces, faceCount, clipFlags, colors, false);
	} else if (texture) {
		if ((_flags & 2) != 0)
			Gk3Engine::drawPerspectiveTriangles(vertices, vertexCount, faces, faceCount, clipFlags, colors, false);
		else
			Gk3Engine::drawAffineTriangles(vertices, vertexCount, faces, faceCount, clipFlags, colors);
	} else {
		Gk3Engine::drawFlatTriangles(vertices, vertexCount, faces, faceCount, clipFlags, colors);
	}
}

ActionTransformSlot::ActionTransformSlot() : frame(-1) {
}

ActionTransformSlot::~ActionTransformSlot() {
}

void ActionTransformSlot::resetTransform() {
	transform = DecomposedTransform();
	frame = -1;
}

ActionMeshPose::ActionMeshPose() {
	scale.x = 1.0f;
	scale.y = 1.0f;
	scale.z = 1.0f;
}

GModelAction::GModelAction() {
	initMembers();
	reset();
}

GModelAction::GModelAction(const char *name) {
	initMembers();
	reset();
	Gk3Engine::copyStringTruncating(_name, name, 32, -1);
	load();
}

GModelAction::GModelAction(const GModelAction &source) {
	initMembers();
	reset();
	Common::strlcpy(_name, source._name, 32);
	_currentFrame = source._currentFrame;
	_blendFactor = source._blendFactor;
	_meshPoses = source._meshPoses;
	_meshBounds = source._meshBounds;

	Common::String actionName(_name);

	readHeader(&actionName);
}

GModelAction::GModelAction(const GModelAction &source, const char *name) {
	initMembers();
	reset();
	Common::strlcpy(_name, name ? name : source._name, 32);
	_currentFrame = source._currentFrame;
	_blendFactor = source._blendFactor;
	_meshPoses = source._meshPoses;
	_meshBounds = source._meshBounds;

	Common::String actionName(source._name);

	readHeader(&actionName);
}

GModelAction::~GModelAction() {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (_frameTableView) {
		fileMgr->closeView(_frameTableView);
		_frameTableView = 0;
	}

	if (_frameMemHandle) {
		fileMgr->closeView(_frameMemHandle);
		_frameMemHandle = 0;
	}

	if (_fileHandle) {
		fileMgr->close(_fileHandle);
		_fileHandle = 0;
	}
}

GModelAction *GModelAction::clone(const char *name) {
	return new GModelAction(*this, name);
}

void GModelAction::initMembers() {
	_fileHandle = 0;
	_frameTableView = 0;
	_frameMemHandle = 0;
}

void GModelAction::reset() {
	_name[0] = 0;
	_frameOffsets = nullptr;
	_frameCount = 0;
	_meshCount = 0;
	_model = nullptr;
	_lastMappedFrame = -1;
	_currentFrame = -1;
	_blendFactor = 0.0f;
	_meshPoses.clear();
	_meshBounds.clear();
}

void GModelAction::resetPose() {
	_currentFrame = -1;

	for (int32 i = 0; i < _meshCount; i++) {
		ActionMeshPose *pose = &_meshPoses[i];

		pose->scale.x = 1.0f;
		pose->scale.y = 1.0f;
		pose->scale.z = 1.0f;
		pose->from.resetTransform();
		pose->to.resetTransform();
		_meshBounds[i] = BoundingBox();
	}
}

void GModelAction::setModel(GModel *model) {
	if (_model) {
		_model->touch();
		model->touch();
	}

	_model = model;
}

const byte *GModelAction::getMeshChunk(const byte *frameData, int32 mesh) {
	if (mesh < 0 || mesh >= _meshCount)
		return nullptr;

	const byte *result;
	int32 remaining = mesh + 1;

	do {
		result = frameData;
		remaining--;
		frameData += READ_LE_UINT32(frameData + 2) + 6;
	} while (remaining);

	return result;
}

bool GModelAction::isMeshAnimated(int32 mesh) {
	Matrix4x3 firstTransform;

	getMeshTransform(&firstTransform, 0, mesh);

	for (int32 frame = 1; frame < _frameCount; frame++) {
		const byte *chunk = getMeshChunk(getFrameData(frame), mesh);

		if (chunk) {
			const byte *end = chunk + READ_LE_UINT32(chunk + 2);
			const byte *entry = chunk + 6;

			if (entry < end) {
				while (true) {
					byte type = *entry;

					if (type == 0 || type == 1)
						return true;

					if (type == 2) {
						if (memcmp(entry + 5, &firstTransform, 48) != 0)
							return true;
					}

					entry += 5 + READ_LE_UINT32(entry + 1);

					if (entry >= end)
						break;
				}
			}
		}
	}

	return false;
}

bool GModelAction::applyFrame(int32 frame) {
	if (frame >= _frameCount)
		return false;

	_blendFactor = 0.0f;

	if (!frame)
		resetPose();

	GModelAction *applied = _model->_appliedAction;

	if (applied && frame && applied != this)
		g_engine->errorBox(Common::String::format("WARNING: Attempt to apply multiple actions.  Model=%s, prev action=%s, current action=%s", _model->getName(), applied->_name, _name));

	const byte *chunk = getFrameData(frame);

	for (int32 i = 0; i < _meshCount; i++) {
		const byte *end = chunk + READ_LE_UINT32(chunk + 2) + 6;

		applyMeshChunks(i, chunk + 6, end);
		chunk = end;
	}

	_currentFrame = frame;
	_model->_appliedAction = this;
	return true;
}

void GModelAction::applyMeshChunks(int32 mesh, const byte *start, const byte *end) {
	_model->touch();

	GMesh *meshPointer = _model->_meshes[mesh];
	int32 poseFrame = _currentFrame + 1;
	uint8 resultFlags = 0;

	if (start < end) {
		const byte *entry = start;

		while (true) {
			const byte *payload = entry + 5;

			switch (*entry) {
			case 0:
				applyVertexSet(meshPointer, payload);
				resultFlags |= 4;
				break;
			case 1:
				if (addVertexDeltas(meshPointer, payload))
					resultFlags |= 1;

				break;
			case 2: {
				Matrix4x3 matrix;

				memcpy(&matrix, payload, 48);
				_meshPoses[mesh].from.frame = poseFrame;
				_meshPoses[mesh].from.transform.fromMatrix(&matrix);
				meshPointer->_matrix = matrix;
				resultFlags |= 2;
				break;
			}
			case 3: {
				BoundingBox bounds;

				memcpy(&bounds, payload, 24);
				_meshBounds[mesh] = bounds;

				BoundingBox ordered;

				ordered.min = Vec3::minimum(bounds.min, bounds.max);
				ordered.max = Vec3::maximum(bounds.min, bounds.max);
				meshPointer->_box = ordered;
				break;
			}
			default:
				break;
			}

			entry = payload + READ_LE_UINT32(entry + 1);

			if (entry >= end)
				break;
		}
	}

	meshPointer->_flags |= resultFlags;
	meshPointer->_totalFlags |= resultFlags;
	_model->_dirtyFlags = 0xFFFFFFFF;
}

void GModelAction::applyDeltas(int32 frame, int32 mesh, bool subtract) {
	const byte *chunk = getMeshChunk(getFrameData(frame), mesh);

	if (!chunk)
		return;

	_model->touch();

	GMesh *meshPointer = _model->_meshes[mesh];
	const byte *end = chunk + READ_LE_UINT32(chunk + 2);
	const byte *entry = chunk + 6;

	if (entry < end) {
		while (true) {
			if (*entry == 1) {
				if (subtract)
					subtractVertexDeltas(meshPointer, entry + 5);
				else
					addVertexDeltas(meshPointer, entry + 5);
			}

			entry += 5 + READ_LE_UINT32(entry + 1);

			if (entry >= end)
				break;
		}
	}
}

void GModelAction::blendFrame(float t) {
	int32 frame = _currentFrame + 1;

	if (frame < _frameCount) {
		GModelAction *applied = _model->_appliedAction;

		if (applied && frame && applied != this)
			g_engine->errorBox(Common::String::format("WARNING: Attempt to apply multiple actions.  Model=%s, prev action=%s, current action=%s", _model->getName(), applied->_name, _name));

		const byte *chunk = getFrameData(frame);

		for (int32 i = 0; i < _meshCount; i++) {
			const byte *end = chunk + READ_LE_UINT32(chunk + 2) + 6;

			blendMeshChunks(t, i, chunk + 6, end);
			chunk = end;
		}

		_model->_appliedAction = this;

		if (t < 1.0f) {
			_blendFactor = t;
		} else {
			_blendFactor = 0.0f;
			_currentFrame = _currentFrame + 1;
		}
	}
}

void GModelAction::blendMeshChunks(float t, int32 mesh, const byte *start, const byte *end) {
	_model->touch();

	GMesh *meshPointer = _model->_meshes[mesh];
	int32 poseFrame = _currentFrame + 1;
	bool complete = t >= 1.0f;
	uint8 resultFlags = 0;

	if (start < end) {
		const byte *entry = start;

		while (true) {
			const byte *payload = entry + 5;

			switch (*entry) {
			case 0:
				blendVertexSet(t, meshPointer, payload);
				resultFlags |= 4;
				break;
			case 1:
				if (blendVertexDeltas(t, meshPointer, payload))
					resultFlags |= 1;

				break;
			case 2:
				if (complete) {
					Matrix4x3 matrix;

					memcpy(&matrix, payload, 48);
					meshPointer->_matrix = matrix;
					_meshPoses[mesh].from.frame = poseFrame;
					_meshPoses[mesh].from.transform.fromMatrix(&matrix);
					resultFlags |= 2;
				} else {
					ActionMeshPose *pose = &_meshPoses[mesh];

					if (pose->to.frame != poseFrame) {
						Matrix4x3 matrix;

						pose->to.frame = poseFrame;
						memcpy(&matrix, payload, 48);
						pose->to.transform.fromMatrix(&matrix);
					}

					Matrix4x3 blended;

					pose->from.transform.interpolateToMatrix(t, &pose->to.transform, &blended);
					meshPointer->_matrix = blended;
					resultFlags |= 2;
				}

				break;
			case 3: {
				BoundingBox bounds;

				memcpy(&bounds, payload, 24);

				BoundingBox ordered;

				ordered.min = Vec3::minimum(bounds.min, bounds.max);
				ordered.max = Vec3::maximum(bounds.min, bounds.max);

				if (complete) {
					_meshBounds[mesh] = bounds;
				} else {
					BoundingBox previous = _meshBounds[mesh];
					BoundingBox previousOrdered;

					previousOrdered.min = Vec3::minimum(previous.min, previous.max);
					previousOrdered.max = Vec3::maximum(previous.min, previous.max);
					ordered.min = Vec3::minimum(ordered.min, previousOrdered.min);
					ordered.max = Vec3::maximum(ordered.max, previousOrdered.max);
				}

				meshPointer->_box = ordered;
				break;
			}
			default:
				break;
			}

			entry = payload + READ_LE_UINT32(entry + 1);

			if (entry >= end)
				break;
		}
	}

	meshPointer->_flags |= resultFlags;
	meshPointer->_totalFlags |= resultFlags;
	_model->_dirtyFlags = 0xFFFFFFFF;
}

void GModelAction::blendVertexSet(float t, GMesh *mesh, const byte *payload) {
	float factor = t - _blendFactor;
	int32 count = READ_LE_UINT16(payload + 2);
	int32 group = READ_LE_UINT16(payload);
	Vec3 *vertices = mesh->getGroupVertexArray(group);
	const byte *source = payload + 4;

	if (count + 1 > mesh->getGroupVertexCount(group))
		debug(1, "GModelAction::blendVertexSet(): the original blends one vertex past the group; limited to %d", (int)count);

	for (int32 i = 0; i < count; i++) {
		float deltaX = READ_LE_FLOAT32(source);
		float deltaY = READ_LE_FLOAT32(source + 4);
		float deltaZ = READ_LE_FLOAT32(source + 8);

		vertices[i].x = factor * deltaX + vertices[i].x;
		vertices[i].y = factor * deltaY + vertices[i].y;
		vertices[i].z = factor * deltaZ + vertices[i].z;
		source += 12;
	}
}

bool GModelAction::blendVertexDeltas(float t, GMesh *mesh, const byte *payload) {
	Vec3 *vertices = mesh->getGroupVertexArray(READ_LE_UINT16(payload));
	float factor = t - _blendFactor;
	int32 count = READ_LE_UINT16(payload + 2);
	const byte *data = payload + (count >> 2) + 5;
	bool result = false;

	for (int32 i = 0; i < count; i++) {
		uint32 code = (payload[4 + (i >> 2)] >> (2 * (i & 3))) & 3;

		if (code == 1) {
			float deltaZ = getVertexDelta(data[2]);
			float deltaY = getVertexDelta(data[1]);
			float deltaX = getVertexDelta(data[0]);

			data += 3;
			vertices[i].x = deltaX * factor + vertices[i].x;
			vertices[i].y = deltaY * factor + vertices[i].y;
			vertices[i].z = deltaZ * factor + vertices[i].z;
			result = true;
		} else if (code == 2) {
			float deltaZ = readPackedDelta(data + 4);
			float deltaY = readPackedDelta(data + 2);
			float deltaX = readPackedDelta(data);

			data += 6;
			result = true;
			vertices[i].x = deltaX * factor + vertices[i].x;
			vertices[i].y = deltaY * factor + vertices[i].y;
			vertices[i].z = deltaZ * factor + vertices[i].z;
		} else if (code == 3) {
			float deltaX = READ_LE_FLOAT32(data);
			float deltaY = READ_LE_FLOAT32(data + 4);
			float deltaZ = READ_LE_FLOAT32(data + 8);

			data += 12;
			vertices[i].x = deltaX * factor + vertices[i].x;
			vertices[i].y = deltaY * factor + vertices[i].y;
			vertices[i].z = deltaZ * factor + vertices[i].z;
			result = true;
		}
	}

	return result;
}

void GModelAction::getMeshTransform(Matrix4x3 *out, int32 frame, int32 mesh) {
	if (frame >= _frameCount)
		frame = _frameCount - 1;

	while (true) {
		const byte *chunk = getFrameData(frame);
		const byte *entry = nullptr;
		const byte *end = nullptr;

		for (int32 i = 0; i < _meshCount; i++) {
			const byte *start = chunk + 6;

			end = start + READ_LE_UINT32(chunk + 2);

			if (i == mesh) {
				entry = start;
				break;
			}

			chunk = end;
		}

		if (entry && entry < end) {
			bool found = false;

			while (true) {
				if (*entry == 2) {
					memcpy(out, entry + 5, 48);
					found = true;
					break;
				}

				entry += 5 + READ_LE_UINT32(entry + 1);

				if (entry >= end)
					break;
			}

			if (found)
				return;
		}

		frame--;

		if (frame < 0)
			error("Mesh %d not found in action %s", mesh, _name);
	}
}

const byte *GModelAction::getFrameData(int32 frame) {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (frame > _lastMappedFrame) {
		int32 size = -1;

		_lastMappedFrame = frame;

		if (frame < _frameCount - 1)
			size = READ_LE_INT32(_frameOffsets + 4 * (frame + 1));

		if (_frameMemHandle) {
			fileMgr->closeView(_frameMemHandle);
			_frameMemHandle = 0;
		}

		int viewStorage = 0;

		_frameMemHandle = *fileMgr->createView(&viewStorage, _fileHandle, 0, size);
	}

	if (!_frameMemHandle)
		error("GModelAction::GetFrameData(%d) '%s' has a NULL m_FrameMemHandle\nLast Mapped Frame(%d)", frame, _name, _lastMappedFrame);

	return static_cast<const byte *>(fileMgr->getViewPointer(_frameMemHandle, nullptr)) + READ_LE_INT32(_frameOffsets + 4 * frame);
}

int GModelAction::openFile(Common::String *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;

	*name += ".act";
	_fileHandle = *fileMgr->open(&handleStorage, name->c_str(), 1);

	if (!_fileHandle) {
		g_engine->reportMissingResource("Model action", name->c_str());
		*name = "default";
		*name += ".act";
		_fileHandle = *fileMgr->open(&handleStorage, name->c_str(), 1);
	}

	return _fileHandle;
}

void GModelAction::readHeader(Common::String *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (!openFile(name))
		error("Error opening %s", name->c_str());

	int viewStorage = 0;
	int headerView = *fileMgr->createView(&viewStorage, _fileHandle, 0, 52);
	const byte *header = static_cast<const byte *>(fileMgr->getViewPointer(headerView, nullptr));

	if (READ_LE_UINT32(header) != kActionMagic)
		g_engine->fatalReadError(name->c_str());

	uint32 version = READ_LE_UINT32(header + 4);

	if (version != kActionVersion)
		error("Action %s uses an unrecognized file version %d.%02d.  Expected: %d.%02d", _name, (int)(version >> 8), (int)(uint8)version, 1, 2);

	_frameCount = READ_LE_INT32(header + 8);
	_meshCount = READ_LE_INT32(header + 12);

	int modelHandle = g_engine->findOrCreateModelHandle(reinterpret_cast<const char *>(header + 20), -1, 0);

	_model = g_engine->getModel(modelHandle);
	_frameTableView = *fileMgr->createView(&viewStorage, _fileHandle, 52, 4 * _frameCount);
	_frameOffsets = static_cast<const byte *>(fileMgr->getViewPointer(_frameTableView, nullptr));

	if (headerView)
		fileMgr->closeView(headerView);
}

void GModelAction::load() {
	Common::String actionName(_name);

	readHeader(&actionName);
	_meshPoses.resize(_meshCount);
	_meshBounds.resize(_meshCount);
	resetPose();

	if (Gk3Engine::isDeveloperMode() && (g_engine->getEngineFlags() & kEngineFlagDisableVerifyAction) == 0 && !validate())
		error("Action %s does not match model (or is corrupt).  Please see error log for more info.", actionName.c_str());
}

bool GModelAction::validate() {
	bool result = true;

	_model->touch();

	if (_model->_meshCount != _meshCount) {
		_model->touch();
		warning("Action %s: expected %d meshes, model has %d meshes", _name, _meshCount, _model->_meshCount);
		return false;
	}

	FileMgr *fileMgr = g_engine->getFileMgr();
	int viewStorage = 0;
	int view = *fileMgr->createView(&viewStorage, _fileHandle, 0, -1);
	const byte *base = static_cast<const byte *>(fileMgr->getViewPointer(view, nullptr));
	const byte *cursor = base + 4 * _frameCount + 52;

	for (int32 frame = 0; frame < _frameCount; frame++) {
		if (READ_LE_INT32(_frameOffsets + 4 * frame) != cursor - base) {
			warning("Action %s: invalid frame offset", _name);
			result = false;
			break;
		}

		int32 mesh = 0;

		if (_meshCount > 0) {
			bool mismatch = false;

			while (true) {
				if (mesh != READ_LE_UINT16(cursor)) {
					mismatch = true;
					break;
				}

				if (!validateMeshFrame(cursor, frame)) {
					result = false;
					break;
				}

				mesh++;
				cursor += READ_LE_UINT32(cursor + 2) + 6;

				if (mesh >= _meshCount)
					break;
			}

			if (mismatch) {
				if (view)
					fileMgr->closeView(view);

				return false;
			}
		}
	}

	if (view)
		fileMgr->closeView(view);

	return result;
}

bool GModelAction::validateMeshFrame(const byte *chunk, int32 frame) {
	_model->touch();

	int32 meshIndex = READ_LE_UINT16(chunk);
	GMesh *mesh = _model->_meshes[meshIndex];
	const byte *entry = chunk + 6;
	const byte *end = chunk + READ_LE_UINT32(chunk + 2) + 6;
	int32 groupChunkCount = 0;
	bool hasTrailingGroup = false;

	if (!frame) {
		for (int32 i = 0; i < mesh->getGroupCount(); i++) {
			if ((mesh->getGroup(i)->getFlags() & 4) != 0) {
				hasTrailingGroup = true;
				break;
			}
		}
	}

	if (entry < end) {
		while (true) {
			byte type = *entry;
			const byte *payload = entry + 5;

			if (type == 0 || type == 1) {
				uint16 group = READ_LE_UINT16(payload);

				if (group >= mesh->getGroupCount()) {
					warning("Action %s: invalid group index in mesh %d", _name, meshIndex);
					return false;
				}

				if (READ_LE_UINT16(payload + 2) != mesh->getGroupVertexCount(group)) {
					warning("Action %s: expected %d verts in mesh/group %d/%d, model has %d verts", _name, (int)READ_LE_UINT16(payload + 2), meshIndex, (int)group, (int)mesh->getGroupVertexCount(group));
					return false;
				}

				if (type == 0)
					groupChunkCount++;
			} else if (type != 2 && type != 3) {
				return false;
			}

			entry = payload + READ_LE_UINT32(entry + 1);

			if (entry >= end)
				break;
		}
	}

	if (frame)
		return entry == end;

	if (!hasTrailingGroup)
		return entry == end;

	if (groupChunkCount == mesh->getGroupCount())
		return entry == end;

	warning("Action %s: frame 0 group chunks mismatch in mesh %d. Found %d, expecting %d", _name, meshIndex, groupChunkCount, mesh->getGroupCount());
	return false;
}

void GModelAction::applyVertexSet(GMesh *mesh, const byte *payload) {
	int32 group = READ_LE_UINT16(payload);
	int32 count = READ_LE_UINT16(payload + 2);

	memcpy(mesh->getGroupVertexArray(group), payload + 4, 12 * count);
}

bool GModelAction::addVertexDeltas(GMesh *mesh, const byte *payload) {
	Vec3 *vertices = mesh->getGroupVertexArray(READ_LE_UINT16(payload));
	int32 count = READ_LE_UINT16(payload + 2);
	const byte *data = payload + (count >> 2) + 5;
	bool result = false;

	for (int32 i = 0; i < count; i++) {
		uint32 code = (payload[4 + (i >> 2)] >> (2 * (i & 3))) & 3;

		if (code == 1) {
			vertices[i].x = getVertexDelta(data[0]) + vertices[i].x;
			vertices[i].y = getVertexDelta(data[1]) + vertices[i].y;
			vertices[i].z = getVertexDelta(data[2]) + vertices[i].z;
			data += 3;
			result = true;
		} else if (code == 2) {
			vertices[i].x = readPackedDelta(data) + vertices[i].x;
			vertices[i].y = readPackedDelta(data + 2) + vertices[i].y;
			vertices[i].z = readPackedDelta(data + 4) + vertices[i].z;
			data += 6;
			result = true;
		} else if (code == 3) {
			vertices[i].x = READ_LE_FLOAT32(data) + vertices[i].x;
			vertices[i].y = READ_LE_FLOAT32(data + 4) + vertices[i].y;
			vertices[i].z = READ_LE_FLOAT32(data + 8) + vertices[i].z;
			data += 12;
			result = true;
		}
	}

	return result;
}

bool GModelAction::subtractVertexDeltas(GMesh *mesh, const byte *payload) {
	Vec3 *vertices = mesh->getGroupVertexArray(READ_LE_UINT16(payload));
	int32 count = READ_LE_UINT16(payload + 2);
	const byte *data = payload + (count >> 2) + 5;
	bool result = false;

	for (int32 i = 0; i < count; i++) {
		uint32 code = (payload[4 + (i >> 2)] >> (2 * (i & 3))) & 3;

		if (code == 1) {
			vertices[i].x = vertices[i].x - getVertexDelta(data[0]);
			vertices[i].y = vertices[i].y - getVertexDelta(data[1]);
			vertices[i].z = vertices[i].z - getVertexDelta(data[2]);
			data += 3;
			result = true;
		} else if (code == 2) {
			vertices[i].x = vertices[i].x - readPackedDelta(data);
			vertices[i].y = vertices[i].y - readPackedDelta(data + 2);
			vertices[i].z = vertices[i].z - readPackedDelta(data + 4);
			data += 6;
			result = true;
		} else if (code == 3) {
			vertices[i].x = vertices[i].x - READ_LE_FLOAT32(data);
			vertices[i].y = vertices[i].y - READ_LE_FLOAT32(data + 4);
			vertices[i].z = vertices[i].z - READ_LE_FLOAT32(data + 8);
			data += 12;
			result = true;
		}
	}

	return result;
}

float GModelAction::getVertexDelta(byte code) {
	double value = (double)(code & 0x1F) * 0.03125 + (double)((code >> 5) & 3);

	if ((code & 0x80) != 0)
		value = -value;

	return value;
}

float GModelAction::readPackedDelta(const byte *data) {
	uint16 packed = READ_LE_UINT16(data);
	double value = (double)(uint8)packed * 0.00390625 + (double)((packed >> 8) & 0x7F);

	if ((packed & 0x8000) != 0)
		value = -value;

	return value;
}

} // End of namespace Gk3
