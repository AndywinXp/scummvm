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
#include "gk3/base/vector3.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/mesh_diffs.h"
#include "gk3/graphics/model_diffs.h"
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

} // End of namespace Gk3
