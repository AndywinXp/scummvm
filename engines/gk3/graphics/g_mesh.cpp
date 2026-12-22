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
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/mesh_diffs.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const uint32 kMeshMagic = 0x4D455348;
static const double kBoundingBoxCheckTolerance = 0.0010000000474974513;

struct MeshHeader {
	uint32 magic;
	Matrix4x3 matrix;
	int32 groupCount;
	BoundingBox box;
};

GMesh::GMesh(GModel *owner) {
	initMembers(owner);
}

GMesh::GMesh(GMesh &source, GModel *owner) {
	initMembers(owner);

	bool wasLocked = source._locked;

	if (!source._locked)
		source.lock();

	_groupCount = source._groupCount;
	_box = source._box;
	_matrix = source._matrix;
	_flags = source._flags;
	_totalFlags = source._totalFlags;
	_groups = new GMeshGroup *[_groupCount];

	for (int32 i = 0; i < _groupCount; i++)
		_groups[i] = new GMeshGroup(*source._groups[i]);

	if (!wasLocked)
		source.unlock();
}

GMesh::~GMesh() {
	unlock();

	if (_groups) {
		for (int32 i = 0; i < _groupCount; i++) {
			if (_groups[i]) {
				_groups[i]->freeData();
				delete _groups[i];
			}
		}

		delete[] _groups;
	}
}

void GMesh::initMembers(GModel *owner) {
	_owner = owner;
	_locked = false;
	_groups = nullptr;
	_groupCount = 0;
	_box = BoundingBox();
	_matrix = Matrix4x3::identity;
	_flags = 32;
	_totalFlags = 32;
	_animated = 0;
}

void GMesh::lock() {
	if (!_locked) {
		for (int32 i = 0; i < _groupCount; i++) {
			GTexture *texture = _groups[i]->_texture;

			if (texture)
				texture->lock();
		}

		_locked = true;
	}
}

void GMesh::unlock() {
	if (_locked) {
		for (int32 i = 0; i < _groupCount; i++) {
			GTexture *texture = _groups[i]->_texture;

			if (texture)
				texture->unlock();
		}

		_locked = false;
	}
}

void GMesh::replaceGroupTexture(int group, int texture) {
	GTexture *oldTexture = nullptr;

	if (group != -1)
		oldTexture = _groups[group]->_texture;

	GTexture *newTexture = nullptr;

	if (texture)
		newTexture = g_engine->getTexture(texture);

	for (int32 i = 0; i < _groupCount; i++) {
		if (group != -1 && _groups[i]->_texture != oldTexture)
			continue;

		_groups[i]->_texture = newTexture;
		_owner->_dirtyFlags |= 2;

		if (_locked) {
			if (newTexture)
				newTexture->lock();

			if (oldTexture)
				oldTexture->unlock();
		}
	}
}

int32 GMesh::getGroupVertexCount(int group) {
	return _groups[group]->_vertexCount;
}

int32 GMesh::getFaceCount() {
	int32 result = 0;

	for (int32 i = 0; i < _groupCount; i++)
		result += _groups[i]->_faceCount;

	return result;
}

void GMesh::collectTriangles(BoundaryMesh *boundaryMesh) {
	Matrix4x3 modelTransform;

	_owner->getTransform(&modelTransform, -1);

	Matrix4x3 combined = _matrix;

	combined.multiply(&modelTransform);

	for (int32 i = 0; i < _groupCount; i++)
		_groups[i]->collectTriangles(boundaryMesh, &combined);
}

void GMesh::setGroupVertices(int group, const Vec3 *source, int32 first, int32 count) {
	_groups[group]->setVertices(source, first, count);
}

void GMesh::getGroupVertices(int group, Vec3 *destination, int32 first, int32 count, bool transform) {
	_groups[group]->getVertices(destination, first, count);

	if (transform) {
		Matrix4x3 modelTransform;

		_owner->getTransform(&modelTransform, -1);

		Matrix4x3 combined = _matrix;

		combined.multiply(&modelTransform);
		combined.transformPoints(&destination->x, &destination->x, count, 12);
	}
}

void GMesh::show(int group) {
	if (group == -1) {
		_flags |= 0x20;
		_totalFlags |= 0x20;
	} else {
		_groups[group]->_flags |= 8;
		_flags |= 0x10;
		_totalFlags |= 0x10;
	}
}

void GMesh::hide(int group) {
	if (group == -1) {
		_flags &= ~0x20;
	} else {
		_groups[group]->_flags &= ~8;
		_flags |= 0x10;
		_totalFlags |= 0x10;
	}
}

bool GMesh::isVisible(int group) {
	if (group != -1)
		return (_groups[group]->_flags & 8) != 0;

	if ((_flags & 0x20) != 0) {
		for (int32 i = 0; i < _groupCount; i++) {
			if ((_groups[i]->_flags & 8) != 0)
				return true;
		}
	}

	return false;
}

Vec3 *GMesh::getGroupVertexArray(int group) {
	return _groups[group]->_vertices;
}

void GMesh::resetFrameFlags() {
	if (isVisible(-1)) {
		uint8 mask = 32;

		if (_animated)
			mask = 48;

		_flags &= mask;
	}
}

bool GMesh::read(GStream *stream) {
	MeshHeader header;

	if (stream->read(&header, 80, 1) != 1 || header.magic != kMeshMagic)
		return false;

	_matrix = header.matrix;
	_box = header.box;
	_groupCount = header.groupCount;

	Vec3 minimum = Vec3::minimum(_box.min, _box.max);
	Vec3 maximum = Vec3::maximum(_box.min, _box.max);

	_box.min = minimum;
	_box.max = maximum;
	_groups = new GMeshGroup *[_groupCount];

	for (int32 i = 0; i < _groupCount; i++) {
		_groups[i] = new GMeshGroup();

		if (!_groups[i]->read(stream, &_matrix))
			return false;
	}

	_flags |= 6;
	checkBoundingBox();
	return true;
}

void GMesh::initDiff(MeshDiffs *diffs) {
	diffs->flags |= 3;
	diffs->groups.resize(_groupCount);

	for (int32 i = 0; i < _groupCount; i++) {
		_groups[i]->initDiff(&diffs->groups[i]);

		if ((_totalFlags & 0xD) != 0)
			diffs->groups[i] |= 2;
	}
}

void GMesh::persist(Persist *persist, const char *name, MeshDiffs *diffs) {
	const uint8 defaultByteZero = 0;
	const bool defaultFalse = false;

	persist->enterState4((Common::String("mesh ") + name).c_str());

	if ((diffs->flags & 1) != 0) {
		Persist::persistBool(persist, "m_IsLocked", &_locked, &defaultFalse);
		Persist::persistByte(persist, "m_MeshFlags", &_flags, &defaultByteZero);
		Persist::persistByte(persist, "m_TotalMeshFlags", &_totalFlags, &defaultByteZero);
	}

	if ((diffs->flags & 2) != 0)
		Persist::persistMatrix4x3(persist, "m_Transform", &_matrix);

	persist->leaveState4();

	for (int32 i = 0; i < _groupCount; i++) {
		GMeshGroup *group = _groups[i];
		Common::String groupName = Common::String(name) + "-" + Gk3Engine::toString(i);

		group->persistGroup(persist, groupName.c_str(), &diffs->groups[i]);

		if (!persist->isSaving())
			group->flagLongEdges(&_matrix);
	}
}

bool GMesh::write(GOutputStream *stream) {
	MeshHeader header;

	header.magic = kMeshMagic;
	header.matrix = _matrix;
	header.box = _box;
	header.groupCount = _groupCount;

	if (stream->write(&header, 80, 1) != 1)
		return false;

	for (int32 i = 0; i < _groupCount; i++) {
		if (!_groups[i]->write(stream))
			return false;
	}

	return true;
}

bool GMesh::intersectRay(const Vec3 *origin, const Vec3 *direction, float *distance, Vec3 *hit) {
	bool result = false;
	Matrix4x3 matrix;

	_owner->getTransform(&matrix, -1);

	if (memcmp(&matrix, &Matrix4x3::identity, sizeof(Matrix4x3)) == 0) {
		matrix = _matrix;
	} else {
		Matrix4x3 modelTransform = matrix;

		matrix = _matrix;
		matrix.multiply(&modelTransform);
	}

	for (int32 i = 0; i < _groupCount; i++) {
		GMeshGroup *group = _groups[i];

		if ((group->_flags & 8) != 0 && group->intersectRay(origin, direction, distance, hit, &matrix))
			result = true;
	}

	return result;
}

bool GMesh::hasLodKeys() {
	for (int32 i = 0; i < _groupCount; i++) {
		if (_groups[i]->_lodKeyCount)
			return true;
	}

	return false;
}

void GMesh::computeBoundingBox(BoundingBox *box) {
	*box = BoundingBox();

	for (int32 i = 0; i < _groupCount; i++) {
		GMeshGroup *group = _groups[i];

		if ((group->_flags & 8) != 0) {
			int32 vertexCount = group->_vertexCount;

			if ((group->_flags & 4) != 0)
				vertexCount -= 4;

			for (int32 j = 0; j < vertexCount; j++) {
				box->min = Vec3::minimum(box->min, group->_vertices[j]);
				box->max = Vec3::maximum(box->max, group->_vertices[j]);
			}
		}
	}
}

void GMesh::updateBoundingBox() {
	computeBoundingBox(&_box);

	if (!_animated)
		_flags &= ~0x10;

	Vec3 center;

	center.x = (_box.min.x + _box.max.x) / 2.0f;
	center.y = (_box.min.y + _box.max.y) / 2.0f;
	center.z = (_box.min.z + _box.max.z) / 2.0f;

	Vec3 offset;

	offset.x = _box.min.x - center.x;
	offset.y = _box.min.y - center.y;
	offset.z = _box.min.z - center.z;

	Vec3 scaled;

	scaled.x = offset.x * 1.1f;
	scaled.y = offset.y * 1.1f;
	scaled.z = offset.z * 1.1f;
	_box.min.x = scaled.x + center.x;
	_box.min.y = scaled.y + center.y;
	_box.min.z = scaled.z + center.z;

	offset.x = _box.max.x - center.x;
	offset.y = _box.max.y - center.y;
	offset.z = _box.max.z - center.z;
	_box.max.x = center.x + 1.1f * offset.x;
	_box.max.y = center.y + 1.1f * offset.y;
	_box.max.z = center.z + 1.1f * offset.z;
	_owner->_dirtyFlags = 0xFFFFFFFF;
}

void GMesh::checkBoundingBox() {
	if (Gk3Engine::getExecutableMode() == kExecutableModeRelease && _groupCount && isVisible(-1)) {
		BoundingBox computed;

		computeBoundingBox(&computed);

		double differenceX = fabs(_box.min.x - computed.min.x);
		bool notBelow = (differenceX < kBoundingBoxCheckTolerance || _box.min.x >= computed.min.x)
			&& (fabs(_box.min.y - computed.min.y) < kBoundingBoxCheckTolerance || _box.min.y >= computed.min.y)
			&& (fabs(_box.min.z - computed.min.z) < kBoundingBoxCheckTolerance || _box.min.z >= computed.min.z);
		bool notAbove = (differenceX < kBoundingBoxCheckTolerance || _box.min.x <= computed.min.x)
			&& (fabs(_box.min.y - computed.min.y) < kBoundingBoxCheckTolerance || _box.min.y <= computed.min.y)
			&& (fabs(_box.min.z - computed.min.z) < kBoundingBoxCheckTolerance || _box.min.z <= computed.min.z);

		if (notBelow && notAbove)
			warning("%s has an invalid boundary box", _owner->getName());
	}
}

BoundingBox *GMesh::getBoundingBox() {
	if ((_flags & 0x10) != 0)
		updateBoundingBox();

	checkBoundingBox();
	return &_box;
}

void GMesh::updateTransformedVertices() {
	Matrix4x3 matrix;

	_owner->getTransform(&matrix, -1);

	if (memcmp(&matrix, &Matrix4x3::identity, sizeof(Matrix4x3)) == 0) {
		matrix = _matrix;
	} else {
		Matrix4x3 modelTransform = matrix;

		matrix = _matrix;
		matrix.multiply(&modelTransform);
	}

	for (int32 i = 0; i < _groupCount; i++) {
		GMeshGroup *group = _groups[i];

		matrix.transformPoints(&group->_transformedVertices->x, &group->_vertices->x, group->_vertexCount, 12);
	}
}

void GMesh::computeFaceNormals() {
	for (int32 i = 0; i < _groupCount; i++)
		_groups[i]->computeFaceNormals();
}

void GMesh::computeSmoothedNormals() {
	_owner->touch();

	GMesh **meshes = _owner->_meshes;

	_owner->touch();

	int32 meshCount = _owner->_meshCount;

	for (int32 i = 0; i < _groupCount; i++)
		_groups[i]->computeSmoothedNormals(meshes, meshCount);
}

} // End of namespace Gk3
