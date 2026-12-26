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

#include "common/endian.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/links.h"
#include "zerocomico/e3d/mesh.h"

namespace ZeroComico {
namespace E3d {

static int32 readInt32(const uint8 *data) {
	return (int32)READ_LE_UINT32(data);
}

static float readFloat32(const uint8 *data) {
	uint32 bits = READ_LE_UINT32(data);
	float value;

	memcpy(&value, &bits, sizeof(value));

	return value;
}

static Material *materialAtIndex(ObjectList *materials, int index) {
	if (!materials->count)
		return nullptr;

	int position = index % materials->count;

	if (materials->indexTable)
		return static_cast<Material *>(materials->indexTable[position]);

	ObjectNode *node = materials->head;
	int walked = 0;

	if (!node)
		return nullptr;

	while (position != walked) {
		node = node->_nextLink;
		walked++;

		if (!node)
			return nullptr;
	}

	return static_cast<Material *>(node);
}

Mesh::Mesh() : _properties(false, nullptr) {
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_api = nullptr;
	_position.set(0.0f, 0.0f, 0.0f);
	_scale.set(0.0f, 0.0f, 0.0f);
	_pivot.set(0.0f, 0.0f, 0.0f);
	_loadedOffset.set(0.0f, 0.0f, 0.0f);
	_scaledCenter.set(0.0f, 0.0f, 0.0f);
	_boundCenter.set(0.0f, 0.0f, 0.0f);
	_workTranslation.set(0.0f, 0.0f, 0.0f);
	_projectedMin.set(0.0f, 0.0f, 0.0f);
	_projectedMax.set(0.0f, 0.0f, 0.0f);
	reset();
}

int Mesh::reset() {
	_status = 0;
	_backupVertices = nullptr;
	_morphPartnerA = nullptr;
	_morphPartnerB = nullptr;
	_flags = 0;
	_faceCount = 0;
	_vertexCount = 0;
	_groupCount = 0;
	_flags2 = 0;
	_groups = nullptr;
	_vertices = nullptr;
	_normals = nullptr;
	_lightAccumulators = nullptr;
	_viewNormals = nullptr;
	_faceVertexIndices = nullptr;
	_outcodes = nullptr;
	_faceUvs = nullptr;
	_faceFlags = nullptr;
	_triangleSortRecords = nullptr;
	_normalInfo = nullptr;
	_attachment = nullptr;
	_userData = nullptr;
	_lightingFlags = 0;
	_currentPass = 0;
	_faceNormalIndices = nullptr;
	_faceNormals = nullptr;
	_currentProjectedVertices = nullptr;
	_projectedVertices[0] = nullptr;
	_projectedVertices[1] = nullptr;
	_projectedVertices[2] = nullptr;
	_position.set(0.0f, 0.0f, 0.0f);
	_workTranslation.set(0.0f, 0.0f, 0.0f);
	_pivot.set(0.0f, 0.0f, 0.0f);
	_scale.set(1.0f, 1.0f, 1.0f);
	_vertexRunLengths = nullptr;
	_passFlags[0] = 0;
	_passFlags[1] = 0;
	_passFlags[2] = 0;
	_meshId = 0;
	_subPrefix[0] = 0;
	_boundPart = nullptr;

	return 0;
}

bool Mesh::setBlend(Mesh *partnerA, Mesh *partnerB, double weight) {
	_morphWeight = weight;
	_morphPartnerA = partnerA;
	_morphPartnerB = partnerB;

	if (partnerA == this && (weight <= 0.0 || partnerB == this))
		_morphPartnerB = nullptr;

	if (!_backupVertices) {
		uint32 byteCount = 12 * (_vertexCount + 8);

		if (!_vertices) {
			warning("Mesh::setBlend(): mesh %s has no vertices", _name);

			return false;
		}

		_backupVertices = static_cast<float *>(malloc(byteCount));
		if (!_backupVertices)
			return false;

		memcpy(_backupVertices, _vertices, 4 * (byteCount >> 2));
	}

	return true;
}

bool Mesh::applyBlend() {
	if (!_morphPartnerA)
		return true;

	if (!_morphPartnerB) {
		memcpy(_vertices, _backupVertices, 12 * (_vertexCount + 8));
		_morphPartnerA = nullptr;

		return true;
	}

	float *baseVertices = _backupVertices;

	if (_morphPartnerA != this)
		baseVertices = _morphPartnerA->_vertices;

	float *otherVertices = _backupVertices;

	if (_morphPartnerB != this)
		otherVertices = _morphPartnerB->_vertices;

	if (baseVertices != otherVertices) {
		float inverseWeight = (float)(1.0 - _morphWeight);
		float weight = (float)_morphWeight;

		for (int i = 0; i < _vertexCount + 8; i++) {
			Vec3 baseVertex;
			Vec3 otherVertex;
			Vec3 scaledOther;
			Vec3 scaledBase;
			Vec3 blended;

			baseVertex.set(baseVertices[3 * i], baseVertices[3 * i + 1], baseVertices[3 * i + 2]);
			otherVertex.set(otherVertices[3 * i], otherVertices[3 * i + 1], otherVertices[3 * i + 2]);
			otherVertex.scale(&scaledOther, weight);
			baseVertex.scale(&scaledBase, inverseWeight);
			scaledBase.add(&blended, &scaledOther);
			_vertices[3 * i] = blended._x;
			_vertices[3 * i + 1] = blended._y;
			_vertices[3 * i + 2] = blended._z;
		}

		computeNormals();
		computeBounds();
	}

	return true;
}

int Mesh::clearFlags(uint32 mask) {
	uint32 oldFlags = _flags;
	if ((oldFlags & 0x100) != 0 && (mask & 0x100) != 0) {
		_vertexCount -= 8;
		_faceCount -= 12;
	}

	int result = (int)~mask;

	_flags = oldFlags & ~mask;

	if (_currentPass < 0 || _currentPass > 2) {
		warning("Mesh::clearFlags(): invalid pass %d", _currentPass);

		return result;
	}

	_passFlags[_currentPass] &= ~mask;

	return result;
}

uint32 *Mesh::setFlags(uint32 mask) {
	uint32 oldFlags = _flags;
	if ((oldFlags & 0x100) == 0 && (mask & 0x100) != 0) {
		_vertexCount += 8;
		_faceCount += 12;
	}

	_flags = mask | oldFlags;

	if (_currentPass < 0 || _currentPass > 2) {
		warning("Mesh::setFlags(): invalid pass %d", _currentPass);

		return nullptr;
	}

	_passFlags[_currentPass] |= mask;

	return &_passFlags[_currentPass];
}

char *Mesh::loadPayload(Scene *scene, void *payload) {
	uint8 *data = static_cast<uint8 *>(payload);
	float matrix[9];

	_rotation.setIdentity();
	_workMatrix.setIdentity();
	_flags |= (uint32)readInt32(data);
	_pivot.set(readFloat32(data + 4), readFloat32(data + 8), readFloat32(data + 12));
	_position.set(0.0f, 0.0f, 0.0f);
	matrix[0] = readFloat32(data + 16);
	matrix[3] = readFloat32(data + 20);
	matrix[6] = readFloat32(data + 24);
	matrix[1] = readFloat32(data + 28);
	matrix[4] = readFloat32(data + 32);
	matrix[7] = readFloat32(data + 36);
	matrix[2] = readFloat32(data + 40);
	matrix[5] = readFloat32(data + 44);
	matrix[8] = readFloat32(data + 48);
	memcpy(_rotation._m, matrix, sizeof(matrix));
	_position.set(readFloat32(data + 52), readFloat32(data + 56), readFloat32(data + 60));
	_scale.set(readFloat32(data + 64), readFloat32(data + 68), readFloat32(data + 72));

	uint8 *cursor = data + 76;

	if ((int32)_flags < 0) {
		_flags2 |= 0x80000000;
		_flags &= 0x7FFFFFFF;

		SensorSphere *sphere = new SensorSphere();

		sphere->_mesh = this;
		sphere->_enabled = 1;
		sphere->_mode = 0;
		sphere->_center.set(0.0f, 0.0f, 0.0f);
		sphere->_fileVector.set(0.0f, 0.0f, 0.0f);
		sphere->_hitPoint.set(0.0f, 0.0f, 0.0f);
		sphere->_centerPointer = nullptr;
		sphere->_tickStamp = -1.0f;
		_attachment = sphere;
		sphere->_fileValue = readFloat32(cursor);
		sphere->_radius = readFloat32(data + 80);
		sphere->_radiusSquared = sphere->_radius * sphere->_radius;
		sphere->_fileVector.set(readFloat32(data + 84), readFloat32(data + 88), readFloat32(data + 92));
		sphere->_center.set(readFloat32(data + 96), readFloat32(data + 100), readFloat32(data + 104));
		cursor = data + 108;
		_flags |= 6;
	}

	if ((_flags & 0x20000) != 0) {
		_faceCount = 0;
		_groupCount = 0;

		SkinBone *skinBone = new SkinBone();

		_attachment = skinBone;
		skinBone->_bone = this;
		Common::strlcpy(skinBone->_name, reinterpret_cast<const char *>(cursor), sizeof(skinBone->_name));
		_vertexCount = readInt32(cursor + 32);
		cursor += 36;
		skinBone->allocateWeights(_vertexCount);
		_flags |= 1;
	} else {
		if ((_flags & 0x10000) != 0) {
			_position.set(0.0f, 0.0f, 0.0f);
			_rotation.setIdentity();
			_workMatrix.setIdentity();
			_normalizedRotation.setIdentity();

			Skin *skin = new Skin();

			_attachment = skin;
			skin->_flesh = this;
			skin->_flesh->_flags |= 0x80000;
		}

		_vertexCount = readInt32(cursor);
		_faceCount = readInt32(cursor + 4);
		_groupCount = readInt32(cursor + 8);
		cursor += 12;
	}

	if (!allocate(_vertexCount, _faceCount, _groupCount)) {
		warning("Mesh::loadPayload(): cannot allocate mesh %s", _name);

		return nullptr;
	}

	if ((_flags & 0x10000) == 0) {
		for (int i = 0; i < _vertexCount; i++) {
			Vec3 vertex;
			Vec3 shifted;
			Vec3 result;

			vertex.set(readFloat32(cursor), readFloat32(cursor + 4), readFloat32(cursor + 8));
			cursor += 12;
			vertex.add(&shifted, &_position);
			shifted.sub(&result, &_pivot);
			_vertices[3 * i] = result._x;
			_vertices[3 * i + 1] = result._y;
			_vertices[3 * i + 2] = result._z;
		}
	}

	if ((_flags & 0x20000) != 0) {
		SkinBone *skinBone = static_cast<SkinBone *>(_attachment);
		uint32 *weightWords = reinterpret_cast<uint32 *>(skinBone->_weights);

		for (int i = 0; i < 2 * _vertexCount; i++)
			weightWords[i] = READ_LE_UINT32(cursor + 4 * i);

		cursor += 8 * _vertexCount;
	}

	_loadedOffset.set(readFloat32(cursor), readFloat32(cursor + 4), readFloat32(cursor + 8));
	cursor += 12;

	if ((_flags & 0x20000) == 0) {
		for (int i = 0; i < 3 * _faceCount; i++)
			_faceVertexIndices[i] = READ_LE_UINT16(cursor + 2 * i);

		cursor += 6 * _faceCount;

		MeshGroup *groupArray = static_cast<MeshGroup *>(_groups);

		for (int i = 0; i < _groupCount; i++) {
			Common::strlcpy(groupArray[i].materialName, reinterpret_cast<const char *>(cursor), sizeof(groupArray[i].materialName));
			groupArray[i].firstIndexOffset = 6 * readInt32(cursor + 32);
			groupArray[i].faceCount = readInt32(cursor + 36);
			cursor += 40;
		}

		if ((_flags & 0x20) != 0) {
			for (int i = 0; i < 6 * _faceCount; i++)
				_faceUvs[i] = readFloat32(cursor + 4 * i);

			cursor += 24 * _faceCount;
		}
	}

	int32 loadedVertexCount = _vertexCount;

	if ((_flags & 0x40) != 0) {
		int32 loadedNormalCount = readInt32(cursor);

		_normalCount = loadedNormalCount;
		cursor += 4;
		allocateNormalBuffers(loadedVertexCount, loadedNormalCount);

		for (int i = 0; i < 3 * _normalCount; i++)
			_normals[i] = readFloat32(cursor + 4 * i);

		cursor += 12 * _normalCount;
		memcpy(_vertexRunLengths, cursor, _vertexCount);
		cursor += _vertexCount;

		for (int i = 0; i < 3 * _faceCount; i++)
			_faceNormalIndices[i] = READ_LE_UINT16(cursor + 2 * i);

		cursor += 6 * _faceCount;
	} else {
		_faceNormalIndices = _faceVertexIndices;
		_normalCount = loadedVertexCount;
	}

	computeBounds();

	while (readInt32(cursor) != -4864)
		cursor += 4;

	return reinterpret_cast<char *>(cursor + 4);
}

int Mesh::allocate(int newVertexCount, int newFaceCount, int newGroupCount) {
	int result;
	int groupsWanted = newGroupCount;

	_vertexCount = newVertexCount;
	_faceCount = newFaceCount;
	_groupCount = newGroupCount;

	int32 vertexSlots = newVertexCount + 8;
	int32 faceSlots = newFaceCount + 12;

	if (newVertexCount != -8) {
		if (_vertices)
			free(_vertices);

		_vertices = static_cast<float *>(malloc(12 * vertexSlots));
		if (!_vertices)
			return 0;

		if (_projectedVertices[0])
			free(_projectedVertices[0]);

		uint8 *projected = static_cast<uint8 *>(malloc(48 * vertexSlots));
		if (!projected)
			return 0;

		memset(projected, 0, 4 * ((uint32)(48 * vertexSlots) >> 2));

		for (int pass = 0; pass < 3; pass++) {
			_projectedVertices[pass] = projected;
			projected += 16 * vertexSlots;
		}

		if ((_flags & 0x40) == 0)
			_normalCount = _vertexCount;
	}

	if (faceSlots) {
		if (_faceVertexIndices)
			free(_faceVertexIndices);

		_faceVertexIndices = static_cast<uint16 *>(malloc(6 * faceSlots));
		if (!_faceVertexIndices)
			return 0;

		if ((_flags & 0x40) != 0) {
			if (_faceNormalIndices)
				free(_faceNormalIndices);

			_faceNormalIndices = static_cast<uint16 *>(malloc(6 * faceSlots));
			if (!_faceNormalIndices)
				return 0;
		} else {
			_faceNormalIndices = _faceVertexIndices;
		}

		if (_outcodes)
			free(_outcodes);

		_outcodes = static_cast<uint8 *>(malloc(3 * faceSlots));
		if (!_outcodes)
			return 0;

		memset(_outcodes, 0, 3 * faceSlots);

		if ((_flags & 0x20) != 0) {
			if (_faceUvs)
				free(_faceUvs);

			_faceUvs = static_cast<float *>(malloc(24 * faceSlots));
			if (!_faceUvs)
				return 0;
		}
	}

	if (!groupsWanted)
		return 1;

	if (_groups)
		free(_groups);

	_groups = malloc(44 * groupsWanted);
	result = _groups != nullptr;

	return result;
}

int Mesh::computeBounds() {
	if ((_flags & 0x100) != 0)
		clearFlags(256);

	Vec3 minimum;
	Vec3 maximum;

	minimum.set(9.9999999e36f, 9.9999999e36f, 9.9999999e36f);
	maximum.set(-9.9999999e36f, -9.9999999e36f, -9.9999999e36f);

	for (int i = 0; i < _vertexCount; i++) {
		Vec3 vertex;
		Vec3 low;
		Vec3 high;

		vertex.set(_vertices[3 * i], _vertices[3 * i + 1], _vertices[3 * i + 2]);
		minimum.min(&low, &vertex);
		minimum = low;
		maximum.max(&high, &vertex);
		maximum = high;
	}

	Vec3 sum;
	Vec3 center;

	maximum.add(&sum, &minimum);
	sum.scale(&center, 0.5f);

	float extentX = maximum._x - minimum._x;
	float extentY = maximum._y - minimum._y;

	_boundCenter = center;

	float extentZ = maximum._z - minimum._z;
	float lengthSquared = extentZ * extentZ + extentY * extentY + extentX * extentX;
	float length;

	if (lengthSquared == 0.0f)
		length = 0.0f;
	else
		length = (float)sqrt(lengthSquared);

	float radius = length * 0.5f;

	_boundRadius = radius;
	_boundRadiusSquared = radius * radius;

	uint16 *indices = makeBoundingBox(&_vertices[3 * _vertexCount], &_faceVertexIndices[3 * _faceCount], &minimum._x, &maximum._x, (int16)_vertexCount);

	return indices != nullptr;
}

int Mesh::allocateNormalBuffers(int newVertexCount, int newNormalCount) {
	_normalCount = newNormalCount;

	int32 slots = newNormalCount + 8;

	if (_normalInfo)
		free(_normalInfo);

	uint32 infoBytes = 8 * slots;

	_normalInfo = malloc(infoBytes);

	if (_normals)
		free(_normals);

	uint32 normalBytes = 12 * slots;

	_normals = static_cast<float *>(malloc(normalBytes));

	if (_viewNormals)
		free(_viewNormals);

	uint32 viewBytes = 16 * slots;

	_viewNormals = static_cast<float *>(malloc(viewBytes));

	if (_lightAccumulators)
		free(_lightAccumulators);

	_lightAccumulators = static_cast<float *>(malloc(16 * slots));

	if ((_flags & 0x40) != 0) {
		if (_vertexRunLengths)
			free(_vertexRunLengths);

		_vertexRunLengths = static_cast<uint8 *>(malloc(slots + 8));
		if (!_vertexRunLengths)
			return 0;
	}

	if ((_flags & 0x10000) != 0)
		static_cast<Skin *>(_attachment)->_normalsCopy = static_cast<float *>(malloc(12 * slots));

	if (!_normalInfo || !_normals || !_viewNormals || !_lightAccumulators)
		return 0;

	for (int i = 0; i < slots; i++) {
		_lightAccumulators[4 * i + 3] = 1.0f;
		_lightAccumulators[4 * i] = 1.0f;
		_lightAccumulators[4 * i + 1] = 1.0f;
		_lightAccumulators[4 * i + 2] = 1.0f;
	}

	memset(_normalInfo, 0, infoBytes);
	memset(_normals, 0, normalBytes);
	memset(_viewNormals, 0, viewBytes);

	return 1;
}

int Mesh::buildNormalInfo(Scene *scene) {
	int32 slots = _normalCount + 8;

	if ((_flags & 0x40) == 0) {
		int allocated = allocateNormalBuffers(_vertexCount, _normalCount);
		if (!allocated)
			return allocated;
	}

	MeshGroup *groupArray = static_cast<MeshGroup *>(_groups);
	ObjectList *materials = &scene->_mainRenderInterface->_materials;
	NormalInfo *info = static_cast<NormalInfo *>(_normalInfo);
	uint16 *faceNormalCursor = _faceNormalIndices;

	_lightingFlags = 0;

	for (int groupIndex = 0; groupIndex < _groupCount; groupIndex++) {
		Material *material = materialAtIndex(materials, groupArray[groupIndex].materialIndex);
		if (!material) {
			warning("Mesh::buildNormalInfo(): material %d of mesh %s not found", groupArray[groupIndex].materialIndex, _name);
			faceNormalCursor += 3 * groupArray[groupIndex].faceCount;

			continue;
		}

		for (int i = 0; i < groupArray[groupIndex].faceCount; i++) {
			int combined = 0;
			SubMaterial *sub = material->_subMaterialHead;
			while (sub) {
				Material *subMaterial = materialAtIndex(materials, sub->index);

				sub = sub->next;

				if (!subMaterial) {
					warning("Mesh::buildNormalInfo(): submaterial of %s not found", material->_name);

					continue;
				}

				combined |= subMaterial->_flagsA;
			}

			uint16 first = faceNormalCursor[0];
			uint16 second = faceNormalCursor[1];
			uint16 third = faceNormalCursor[2];

			faceNormalCursor += 3;
			info[first].lightingFlags |= (uint16)combined | material->_flagsA;
			info[second].lightingFlags |= (uint16)combined | material->_flagsA;
			info[third].lightingFlags |= (uint16)combined | material->_flagsA;
			_lightingFlags |= combined | material->_flagsA;
		}
	}

	uint16 *faceNormalIdx = _faceNormalIndices;

	for (int j = 0; j < _faceCount; j++) {
		uint16 first = faceNormalIdx[0];
		uint16 second = faceNormalIdx[1];
		uint16 third = faceNormalIdx[2];

		faceNormalIdx += 3;
		info[first].inverseShareCount = info[first].inverseShareCount + 1.0;
		info[second].inverseShareCount = info[second].inverseShareCount + 1.0;
		info[third].inverseShareCount = info[third].inverseShareCount + 1.0;
	}

	for (int k = 0; k < slots; k++) {
		if (info[k].inverseShareCount != 0.0)
			info[k].inverseShareCount = 1.0 / info[k].inverseShareCount;
	}

	_flags |= 8;

	return 1;
}

int Mesh::computeNormals() {
	uint16 *indices = _faceVertexIndices;

	if ((_flags & 0x40) != 0)
		return 1;

	if (!_normals)
		return 1;

	for (int i = 0; i < _vertexCount + 8; i++) {
		_normals[3 * i + 2] = 0.0f;
		_normals[3 * i + 1] = 0.0f;
		_normals[3 * i] = 0.0f;
	}

	for (int face = 0; face < _faceCount; face++) {
		int first = 3 * indices[0];
		int second = 3 * indices[1];
		int third = 3 * indices[2];
		float edgeOneX = _vertices[second] - _vertices[first];
		float edgeTwoX = _vertices[third] - _vertices[first];
		float edgeOneY = _vertices[second + 1] - _vertices[first + 1];
		float edgeTwoY = _vertices[third + 1] - _vertices[first + 1];
		float edgeOneZ = _vertices[second + 2] - _vertices[first + 2];
		float edgeTwoZ = _vertices[third + 2] - _vertices[first + 2];
		float normalX = edgeOneZ * edgeTwoY - edgeTwoZ * edgeOneY;
		float normalY = edgeTwoZ * edgeOneX - edgeOneZ * edgeTwoX;
		float normalZ = edgeOneY * edgeTwoX - edgeTwoY * edgeOneX;
		float length = (float)sqrt(normalZ * normalZ + normalY * normalY + normalX * normalX);
		if (length != 0.0f)
			length = 1.0f / length;

		float unitX = length * normalX;
		float unitY = length * normalY;
		float unitZ = normalZ * length;

		indices += 3;
		_normals[first] = unitX + _normals[first];
		_normals[3 * indices[-3] + 1] = unitY + _normals[3 * indices[-3] + 1];
		_normals[3 * indices[-3] + 2] = unitZ + _normals[3 * indices[-3] + 2];
		_normals[3 * indices[-2]] = unitX + _normals[3 * indices[-2]];
		_normals[3 * indices[-2] + 1] = unitY + _normals[3 * indices[-2] + 1];
		_normals[3 * indices[-2] + 2] = unitZ + _normals[3 * indices[-2] + 2];
		_normals[3 * indices[-1]] = unitX + _normals[3 * indices[-1]];
		_normals[3 * indices[-1] + 1] = unitY + _normals[3 * indices[-1] + 1];
		_normals[3 * indices[-1] + 2] = unitZ + _normals[3 * indices[-1] + 2];
	}

	if (!_normalInfo) {
		warning("Mesh::computeNormals(): mesh %s has no normal info", _name);

		return 1;
	}

	NormalInfo *info = static_cast<NormalInfo *>(_normalInfo);

	for (int k = 0; k < _vertexCount + 8; k++) {
		_normals[3 * k] = info[k].inverseShareCount * _normals[3 * k];
		_normals[3 * k + 1] = info[k].inverseShareCount * _normals[3 * k + 1];
		_normals[3 * k + 2] = info[k].inverseShareCount * _normals[3 * k + 2];
	}

	return 1;
}

int Mesh::prepare(Scene *scene) {
	ObjectList *materials = &scene->_mainRenderInterface->_materials;

	if ((_flags & 0x80) != 0)
		return 1;

	if ((scene->_flags & 8) == 0) {
		Mesh *other = static_cast<Mesh *>(scene->_meshes.head);
		while (other) {
			if ((other->_flags & 0x20000) != 0) {
				SkinBone *skinBone = static_cast<SkinBone *>(other->_attachment);

				skinBone->_flesh = scene->findMesh(skinBone->_name);
				if (!skinBone->_flesh)
					return _api->_debugLog.error("Can't find Flesh mesh %s", skinBone->_name);

				if (!skinBone->_flesh->_attachment)
					return _api->_debugLog.showMessage("Bone %s has an invalid Flesh (%s), CHECK the c3d Conversion Project", other->_name, skinBone->_name);

				Common::strlcpy(skinBone->_name, other->_name, sizeof(skinBone->_name));

				Skin *skin = static_cast<Skin *>(skinBone->_flesh->_attachment);
				if (skin->_bones) {
					skin->_lastBone->_next = skinBone;
					skinBone->_prev = skin->_lastBone;
					skinBone->_next = nullptr;
					skin->_lastBone = skinBone;
					skin->_boneCount++;
				} else {
					skin->_bones = skinBone;
					skin->_lastBone = skinBone;
					skinBone->_next = nullptr;
					skinBone->_prev = nullptr;
					skin->_boneCount = 1;
				}
			}

			other = static_cast<Mesh *>(other->_nextLink);
		}

		scene->_flags |= 8;
	}

	if ((_flags & 0x20000) != 0) {
		_flags |= 0x80;

		return 1;
	}

	MeshGroup *groupArray = static_cast<MeshGroup *>(_groups);
	uint32 normalFlag = 0;

	for (int groupIndex = 0; groupIndex < _groupCount; groupIndex++) {
		if (_subPrefix[0]) {
			char cloneName[256];

			Common::strlcpy(cloneName, Scene::makeCloneName(_api, groupArray[groupIndex].materialName, _subPrefix), sizeof(cloneName));

			ObjectNode *candidate = materials->head;
			while (candidate) {
				if (!scumm_stricmp(cloneName, candidate->_name)) {
					Common::strlcpy(groupArray[groupIndex].materialName, cloneName, sizeof(groupArray[groupIndex].materialName));

					break;
				}

				candidate = candidate->_nextLink;
			}
		}

		int found = -1;
		Material *material = nullptr;
		ObjectNode *candidate = materials->head;
		int walked = 0;

		while (candidate) {
			if (!scumm_stricmp(groupArray[groupIndex].materialName, candidate->_name)) {
				found = walked;
				material = static_cast<Material *>(candidate);

				break;
			}

			candidate = candidate->_nextLink;
			walked++;
		}

		groupArray[groupIndex].materialIndex = found;

		if (found < 0)
			return _api->_debugLog.error("Error nei mat gruppi non trovo %s nella scena %s", groupArray[groupIndex].materialName, scene->_name);

		material->_flagsB |= 0x10;

		if (material->_flagsA)
			normalFlag |= 8;

		if ((material->_flagsB & 0x800) != 0)
			normalFlag |= 8;

		SubMaterial *sub = material->_subMaterialHead;
		while (sub) {
			Material *subMaterial = materialAtIndex(materials, sub->index);
			if (!subMaterial) {
				warning("Mesh::prepare(): submaterial of %s not found", material->_name);
			} else {
				subMaterial->_flagsB |= 0x10;

				if (subMaterial->_flagsA)
					normalFlag |= 8;
			}

			sub = sub->next;
		}
	}

	if ((((_flags & 8) == 0 && (normalFlag & 8) != 0) || (_flags & 0x4000) != 0) && !buildNormalInfo(scene))
		return _api->_debugLog.error("errore nelle normali");

	if ((_flags & 0x800) != 0) {
		if (!_triangleSortRecords) {
			_triangleSortRecords = malloc(_faceCount * sizeof(TriangleSortRecord));
			if (!_triangleSortRecords)
				return _api->_debugLog.error("errore allocando per il sorting");
		}

		TriangleSortRecord *records = static_cast<TriangleSortRecord *>(_triangleSortRecords);
		int faceIndex = 0;

		for (int groupIndex = 0; groupIndex < _groupCount; groupIndex++) {
			int materialIndex = groupArray[groupIndex].materialIndex;
			Material *material = materialAtIndex(materials, materialIndex);
			if (!material) {
				warning("Mesh::prepare(): material %d of mesh %s not found", materialIndex, _name);

				break;
			}

			material->_flagsB |= 0x10;

			for (int i = 0; i < groupArray[groupIndex].faceCount; i++) {
				records[faceIndex].depthKey = 0;
				records[faceIndex].materialIndex = materialIndex;
				records[faceIndex].indexOffset = 6 * faceIndex;
				records[faceIndex].mesh = this;
				faceIndex++;
			}
		}
	}

	if ((_flags & 0x10000) != 0) {
		Skin *skin = static_cast<Skin *>(_attachment);
		SkinBone *firstBone = skin->_bones;
		if (!firstBone) {
			warning("Mesh::prepare(): skin %s has no bones", _name);

			return _api->_debugLog.error("Error preparing flesh&bones linking with body struct. %s", _name);
		}

		Body *body = static_cast<Body *>(scene->_bodies.head);
		if (!body)
			return _api->_debugLog.error("Error preparing flesh&bones linking with body struct. %s", _name);

		bool linked = false;
		while (!linked) {
			const char *boneName = firstBone->_bone->_name;
			ObjectNode *part = body->_parts.head;
			while (part) {
				if (!scumm_stricmp(boneName, part->_name)) {
					linked = true;

					break;
				}

				part = part->_nextLink;
			}

			if (linked)
				break;

			body = static_cast<Body *>(body->_nextLink);
			if (!body)
				return _api->_debugLog.error("Error preparing flesh&bones linking with body struct. %s", _name);
		}

		skin->_owner = body;
	}

	_flags |= 0x100080;

	return 1;
}

void Mesh::resetLightAccumulators() {
	if (!_lightAccumulators)
		return;

	for (int i = 0; i < _normalCount; i++) {
		_lightAccumulators[4 * i + 2] = 0.0f;
		_lightAccumulators[4 * i + 1] = 0.0f;
		_lightAccumulators[4 * i] = 0.0f;
	}
}

void Mesh::updateTransform(Scene *scene, Camera *camera) {
	double depth;

	if ((_flags & 0x10000) != 0)
		static_cast<Skin *>(_attachment)->deform(scene, camera);

	if (_currentPass == 2 || !camera) {
		_workTranslation = _position;
		memcpy(_workMatrix._m, _rotation._m, sizeof(_workMatrix._m));
	} else {
		if ((_flags & 0x40000) != 0) {
			depth = static_cast<MeshSprite *>(_attachment)->update(scene, camera);
			if (depth > camera->_farDepth)
				camera->_farDepth = (float)depth;

			return;
		}

		Vec3 delta;

		_position.sub(&delta, &camera->_source);
		_workTranslation = delta;
		_workTranslation.mulMat3(&camera->_viewMatrix);
		_workMatrix.multiply(camera->_viewMatrix._m, _rotation._m);
		_workMatrix._m[0] = camera->_focal * _workMatrix._m[0];
		_workMatrix._m[1] = camera->_focal * _workMatrix._m[1];
		_workMatrix._m[2] = camera->_focal * _workMatrix._m[2];
		_workMatrix._m[3] = camera->_focalAspect * _workMatrix._m[3];
		_workMatrix._m[4] = camera->_focalAspect * _workMatrix._m[4];
		_workMatrix._m[5] = camera->_focalAspect * _workMatrix._m[5];
		_workTranslation._x = _workTranslation._x * camera->_focal;
		_workTranslation._y = _workTranslation._y * camera->_focalAspect;
	}

	if ((_flags & 0x20000) == 0) {
		depth = projectBounds(camera);
		if (camera && depth > camera->_farDepth)
			camera->_farDepth = (float)depth;
	}
}

double Mesh::projectBounds(Camera *camera) {
	if (!_currentProjectedVertices || _vertexCount == 0) {
		setFlags(1024);

		return -1.0;
	}

	if (_currentPass < 0 || _currentPass > 2) {
		warning("Mesh::projectBounds(): invalid pass %d", _currentPass);
		setFlags(1024);

		return -1.0;
	}

	float *corners = &_vertices[3 * _vertexCount];
	int32 cornerOffset = 16 * _vertexCount;
	ProjectedVertex *worldCorners = reinterpret_cast<ProjectedVertex *>(static_cast<uint8 *>(_projectedVertices[2]) + cornerOffset);
	ProjectedVertex *passCorners = reinterpret_cast<ProjectedVertex *>(static_cast<uint8 *>(_projectedVertices[_currentPass]) + cornerOffset);
	Vec3 screen;
	float maxDepth = -9.9999999e36f;
	float minDepth = 9.9999999e36f;
	int allOutside = -1;
	int anyOutside = 0;
	bool trackExtent;

	screen.set(0.0f, 0.0f, 0.0f);
	clearFlags(1536);

	if ((_flags & 0x2000) != 0 || _currentPass == 1) {
		_projectedMin.set(9.9999999e36f, 9.9999999e36f, 9.9999999e36f);
		trackExtent = true;
		_projectedMax.set(-9.9999999e36f, -9.9999999e36f, -9.9999999e36f);
	} else {
		trackExtent = false;
	}

	for (int i = 0; i < 8; i++) {
		Vec3 corner;
		Vec3 transformed;
		Vec3 viewPoint;
		Vec3 worldPoint;

		corner.set(corners[3 * i], corners[3 * i + 1], corners[3 * i + 2]);
		corner.mulMat3To(&transformed, &_workMatrix);
		transformed.add(&viewPoint, &_workTranslation);
		passCorners[i].x = viewPoint._x;
		passCorners[i].y = viewPoint._y;
		passCorners[i].w = viewPoint._z;
		corner.mulMat3To(&transformed, &_rotation);
		transformed.add(&worldPoint, &_position);
		worldCorners[i].x = worldPoint._x;
		worldCorners[i].y = worldPoint._y;
		worldCorners[i].w = worldPoint._z;

		int code = 0;
		float depth = passCorners[i].w;
		if (camera && (camera->_flags & 0x400) != 0 && depth >= (double)camera->_fogEnd)
			code = 32;

		if (depth > (double)_api->_currentClipFront) {
			if (depth > (double)maxDepth)
				maxDepth = depth;

			if (depth < (double)minDepth)
				minDepth = depth;

			float inverseDepth = 1.0f / depth;

			screen._z = inverseDepth;
			screen._x = inverseDepth * passCorners[i].x + _api->_viewport.centerX;
			screen._y = screen._z * passCorners[i].y + _api->_viewport.centerY;

			if (screen._x < (double)_api->_viewport.x0) {
				code |= 1;
				screen._x = _api->_viewport.x0;
			}

			if (screen._x > (double)_api->_viewport.x1) {
				code |= 2;
				screen._x = _api->_viewport.x1;
			}

			if (screen._y < (double)_api->_viewport.y0) {
				code |= 4;
				screen._y = _api->_viewport.y0;
			}

			if (screen._y > (double)_api->_viewport.y1) {
				code |= 8;
				screen._y = _api->_viewport.y1;
			}

			if (trackExtent) {
				Vec3 low;
				Vec3 high;

				_projectedMin.min(&low, &screen);
				_projectedMin = low;
				_projectedMax.max(&high, &screen);
				_projectedMax = high;
			}
		} else {
			code |= 0x10;
		}

		anyOutside |= code;
		allOutside &= code;
	}

	(&_maxZ._x)[_currentPass] = maxDepth;
	(&_minZ._x)[_currentPass] = minDepth;
	(&_midZ._x)[_currentPass] = (minDepth + maxDepth) * 0.5f;

	Vec3 cornerSum;
	Vec3 firstWorld;
	Vec3 secondWorld;

	firstWorld.set(worldCorners[3].x, worldCorners[3].y, worldCorners[3].w);
	secondWorld.set(worldCorners[5].x, worldCorners[5].y, worldCorners[5].w);
	firstWorld.add(&cornerSum, &secondWorld);
	cornerSum.scale(&_scaledCenter, 0.5f);

	if (_currentPass == 2)
		return maxDepth;

	if (allOutside) {
		setFlags(1024);

		return 0.0;
	}

	if ((anyOutside & 0xFFFFFFDF) != 0)
		setFlags(512);

	return maxDepth;
}

uint32 Mesh::transformVertices(Scene *scene, Camera *camera) {
	if ((_flags & 0x10000) != 0) {
		static_cast<Skin *>(_attachment)->updateNormals(scene, camera);
		_flags &= ~0x100000u;
	}

	if ((_flags & 0x100000) != 0) {
		computeNormals();
		_flags &= ~0x100000u;
	}

	if (_currentPass != 2 && (_flags & 0x40000) != 0) {
		if (!camera) {
			warning("Mesh::transformVertices(): sprite %s without camera", _name);

			return 0;
		}

		memcpy(_workMatrix._m, _rotation._m, sizeof(_workMatrix._m));
		_workMatrix._m[0] = camera->_focal * _workMatrix._m[0];
		_workMatrix._m[1] = camera->_focal * _workMatrix._m[1];
		_workMatrix._m[2] = camera->_focal * _workMatrix._m[2];
		_workMatrix._m[3] = camera->_focalAspect * _workMatrix._m[3];
		_workMatrix._m[4] = camera->_focalAspect * _workMatrix._m[4];
		_workMatrix._m[5] = camera->_focalAspect * _workMatrix._m[5];
		_workTranslation._x = _workTranslation._x * camera->_focal;
		_workTranslation._y = _workTranslation._y * camera->_focalAspect;
	}

	float inverseFar = 1.0f;

	if (camera)
		inverseFar = camera->_invFarDepth;

	if (_currentPass == 2)
		inverseFar = 1.0f;

	void *projected = _currentProjectedVertices;

	if (!_vertices)
		return _api->_debugLog.error("Error! Mesh %s without objvertex", _name);

	if (!_currentProjectedVertices)
		return _api->_debugLog.error("Error! Mesh %s without destvertex", _name);

	for (int i = 0; i < 9; i++)
		_workMatrix._m[i] = inverseFar * _workMatrix._m[i];

	_workTranslation._x = inverseFar * _workTranslation._x;
	_workTranslation._y = inverseFar * _workTranslation._y;
	_workTranslation._z = inverseFar * _workTranslation._z;
	_rotation.normalizeRows(_normalizedRotation._m);

	if (_currentPass == 2) {
		Vec3 origin;

		_api->_vertexTransform._transformVerticesFn(_api, _workMatrix._m, &_workTranslation._x, _vertexCount, _vertices, projected);
		origin.set(0.0f, 0.0f, 0.0f);

		if (_viewNormals)
			_api->_vertexTransform._transformVerticesFn(_api, _normalizedRotation._m, &origin._x, _normalCount, _normals, _viewNormals);
	} else if ((_flags & 0x200) != 0) {
		_api->_vertexTransform._projectVerticesClippedFn(_api, _workMatrix._m, &_workTranslation._x, _vertexCount + 8, _vertices, projected);
	} else {
		_api->_vertexTransform._projectVerticesFn(_api, _workMatrix._m, &_workTranslation._x, _vertexCount + 8, _vertices, projected);
	}

	_flags &= 0xFFEFFFFF;
	_status = 1;

	return _flags;
}

int Mesh::collectSortedTriangles(int *count, void *records) {
	uint8 *codes = _outcodes;
	ProjectedVertex *projected = static_cast<ProjectedVertex *>(_currentProjectedVertices);
	TriangleSortRecord *sortRecords = static_cast<TriangleSortRecord *>(_triangleSortRecords);
	uint16 *indices = _faceVertexIndices;
	int collected = *count;
	TriangleSortRecord **list = static_cast<TriangleSortRecord **>(records) + collected;

	for (int i = 0; i < _faceCount; i++) {
		ProjectedVertex *first = &projected[indices[0]];
		ProjectedVertex *second = &projected[indices[1]];
		ProjectedVertex *third = &projected[indices[2]];
		int combined = third->outcode | second->outcode | first->outcode;
		if ((second->outcode & first->outcode & third->outcode) == 0 && (combined & 0x10) == 0
			&& (second->y - third->y) * (first->x - third->x) - (second->x - third->x) * (first->y - third->y) < 0.0f) {
			*codes = combined;

			float depthSum = third->w + second->w + first->w;
			float divisor = (float)((double)depthSum * 0.3333333);
			int64 key = 0;

			if (divisor == 0.0f)
				warning("Mesh::collectSortedTriangles(): zero depth in mesh %s", _name);
			else
				key = (int64)(4095.0f - 4096.0f / divisor);

			sortRecords[i].depthKey = (uint16)(key & 0xFFF);
			*list = &sortRecords[i];
			collected++;
			list++;
		}

		indices += 3;
		codes += 3;
	}

	*count = collected;

	return collected;
}

int MeshSprite::create(Mesh *source) {
	_mesh = source;

	if (!source->_vertices && !source->allocate(5, 4, 1))
		source->_api->_debugLog.fatalError("Error creating the meshsprite %s", source->_name);

	if (source->_vertexCount < 5)
		source->_api->_debugLog.fatalError("Error creating the sprite %s", source->_name);

	source->_vertexCount = 5;
	source->_faceCount = 4;

	uint16 *indices = _mesh->_faceVertexIndices;

	if (!source->_faceUvs)
		source->_faceUvs = static_cast<float *>(malloc(0x78));

	float *uvs = source->_faceUvs;

	indices[0] = 1;
	indices[1] = 0;
	indices[2] = 2;
	uvs[0] = 0.001f;
	uvs[4] = 0.99f;
	uvs[1] = 0.001f;
	uvs[5] = 0.001f;
	uvs[2] = 0.5f;
	uvs[3] = 0.5f;
	indices[3] = 2;
	indices[4] = 0;
	indices[5] = 4;
	uvs[6] = 0.99f;
	uvs[7] = 0.001f;
	uvs[8] = 0.5f;
	uvs[10] = 0.99f;
	uvs[9] = 0.5f;
	uvs[11] = 0.99f;
	indices[6] = 4;
	indices[7] = 0;
	indices[8] = 3;
	uvs[12] = 0.99f;
	uvs[13] = 0.99f;
	uvs[16] = 0.001f;
	uvs[14] = 0.5f;
	uvs[15] = 0.5f;
	uvs[17] = 0.99f;
	indices[9] = 3;
	indices[10] = 0;
	indices[11] = 1;
	uvs[20] = 0.5f;
	uvs[21] = 0.5f;
	uvs[18] = 0.001f;
	uvs[22] = 0.001f;
	uvs[19] = 0.99f;
	uvs[23] = 0.001f;
	source->_groupCount = 1;

	if (!source->_groups)
		source->_groups = malloc(0x2C);

	MeshGroup *groupArray = static_cast<MeshGroup *>(source->_groups);

	groupArray[0].firstIndexOffset = 0;
	groupArray[0].faceCount = 4;

	int result = source->_api->_verboseLogging;
	if (result)
		return source->_api->_debugLog.error("Ok Sprite %s", source->_name);

	return result;
}

double MeshSprite::update(Scene *scene, Camera *camera) {
	float halfWidth = _width * 0.5f;
	float centerX = 0.0f;
	float centerY = 0.0f;
	float halfHeight = -(_height * 0.5f);
	Vec3 delta;

	_mesh->clearFlags(1536);

	if (_useUvRect) {
		camera->_target.sub(&delta, &camera->_source);
		_mesh->_workTranslation.set(0.0f, 0.0f, 0.0f);
		halfWidth = (_uvRect[2] - _uvRect[0]) * 0.005f;
		centerX = _uvRect[0] * 0.01f + halfWidth;
		halfHeight = (_uvRect[3] - _uvRect[1]) * 0.005f;
		centerY = _uvRect[1] * 0.01f + halfHeight;
	} else {
		_mesh->_position.sub(&delta, &camera->_source);
		_mesh->_workTranslation = delta;
		_mesh->_workTranslation.mulMat3(&camera->_viewMatrix);
	}

	_mesh->_rotation.setIdentity();
	_mesh->_rotation._m[0] = _mesh->_scale._x;
	_mesh->_rotation._m[4] = _mesh->_scale._y;

	float *vertices = _mesh->_vertices;

	vertices[0] = centerX;
	vertices[1] = centerY;
	vertices[2] = 0.0f;

	float left = centerX - halfWidth;
	float top = centerY - halfHeight;

	vertices[3] = left;
	vertices[4] = top;
	vertices[5] = 0.0f;

	float right = centerX + halfWidth;

	vertices[6] = right;
	vertices[7] = top;
	vertices[8] = 0.0f;
	vertices[9] = left;

	float bottom = centerY + halfHeight;

	vertices[10] = bottom;
	vertices[11] = 0.0f;
	vertices[12] = right;
	vertices[13] = bottom;
	vertices[14] = 0.0f;

	double result = _mesh->_workTranslation._z;
	if (result < 0.0 || ((camera->_flags & 0x400) != 0 && result >= camera->_fogEnd)) {
		_mesh->setFlags(1024);

		return 0.0;
	}

	return result;
}

void SkinBone::freeWeights() {
	if ((_bone->_flags2 & 1) == 0 && _weights) {
		free(_weights);
		_weights = nullptr;
	}
}

bool SkinBone::allocateWeights(int32 count) {
	if (_weights)
		free(_weights);

	_weights = static_cast<float *>(malloc(8 * count));

	return _weights != nullptr;
}

int SkinBone::applyToFlesh(Scene *scene, Camera *camera) {
	_bone->_workTranslation = _bone->_position;
	memcpy(_bone->_workMatrix._m, _bone->_rotation._m, sizeof(_bone->_workMatrix._m));
	accumulateBoneVertices(0, _bone->_workMatrix._m, &_bone->_workTranslation._x, _bone->_vertexCount, _weights, _bone->_vertices, _flesh->_vertices);

	return 0;
}

double Skin::deform(Scene *scene, Camera *camera) {
	memset(_flesh->_vertices, 0, 12 * _flesh->_vertexCount);

	for (SkinBone *skinBone = _bones; skinBone; skinBone = skinBone->_next)
		skinBone->applyToFlesh(scene, camera);

	_flesh->computeBounds();
	_flesh->_position.set(0.0f, 0.0f, 0.0f);
	_flesh->_rotation.setIdentity();

	return -1.0e37f;
}

uint32 Skin::updateNormals(Scene *scene, Camera *camera) {
	uint32 result = 0;

	if (!camera)
		return result;

	if ((_flesh->_flags & 0x100000) != 0) {
		result = _flesh->computeNormals();

		if (_normalsCopy && _flesh->_normals)
			memcpy(_normalsCopy, _flesh->_normals, 12 * _flesh->_normalCount);
	}

	if ((_flesh->_flags & 0x80000) != 0) {
		if (_flesh->_currentPass != 1)
			return _flesh->computeNormals();
	} else {
		Vec3 origin;

		origin.set(0.0f, 0.0f, 0.0f);
		_flesh->_api->_vertexTransform._transformVerticesFn(_flesh->_api, _flesh->_normalizedRotation._m, &origin._x, _flesh->_normalCount, _normalsCopy, _flesh->_normals);

		return 0;
	}

	return result;
}

int Mesh::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];

	if ((scene->_flags & 0x10) != 0)
		clearFlags(0x10002001);

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{"))
			continue;

		if (!scumm_stricmp(token, "two_side")) {
			_flags |= 0x4000000;
		} else if (!scumm_stricmp(token, "one_side")) {
			_flags &= ~0x4000000u;
		} else if (!scumm_stricmp(token, "outer_surface")) {
			_flags |= 0x40000000;
		} else if (!scumm_stricmp(token, "normal_surface")) {
			_flags &= ~0x40000000u;
		} else if (!scumm_stricmp(token, "pickable")) {
			_flags |= 0x2000;
			scene->_flags |= 0x8000;
		} else if (!scumm_stricmp(token, "static")) {
			_flags |= 0x4000;
			scene->_flags |= 0x8000;
		} else if (!scumm_stricmp(token, "dinamic")) {
			_flags &= ~0x4000u;
		} else if (!scumm_stricmp(token, "background_level")) {
			_flags |= 0x200000;
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues(&_userData, 0);
		} else if (!scumm_stricmp(token, "Material")) {
			if (_groups) {
				MeshGroup *groupArray = static_cast<MeshGroup *>(_groups);
				char materialToken[1024];

				tokenizer->getToken(0, materialToken);
				Common::strlcpy(groupArray[0].materialName, scene->prefixName(materialToken), sizeof(groupArray[0].materialName));
			}
		} else if (!scumm_stricmp(token, "Position")) {
			if (tokenizer->readFloat(&_position._x, 0) && tokenizer->readFloat(&_position._y, 0))
				tokenizer->readFloat(&_position._z, 0);
		} else if (!scumm_stricmp(token, "no_recalc_normals")) {
			_flags &= ~0x80000u;
		} else if (!scumm_stricmp(token, "recalc_normals")) {
			_flags |= 0x80000;
		} else if (!scumm_stricmp(token, "hidden")) {
			_flags |= 1;
		} else if (!scumm_stricmp(token, "visible")) {
			_flags &= ~1u;
		} else if (!scumm_stricmp(token, "fake")) {
			_flags |= 0x10000000;
		} else if (!scumm_stricmp(token, "nofake")) {
			_flags &= 0xEFFFFFFF;
		} else if ((_flags & 0x40000) != 0) {
			MeshSprite *sprite = static_cast<MeshSprite *>(_attachment);

			if (!scumm_stricmp(token, "Size")) {
				if (tokenizer->readFloat(&sprite->_width, 0) && tokenizer->readFloat(&sprite->_height, 0))
					tokenizer->readFloat(&sprite->_sizeAspectValues[0], 0);
			} else if (!scumm_stricmp(token, "Aspect")) {
				if (tokenizer->readFloat(&sprite->_sizeAspectValues[1], 0) && tokenizer->readFloat(&sprite->_sizeAspectValues[2], 0))
					tokenizer->readFloat(&sprite->_sizeAspectValues[3], 0);
			} else if (!scumm_stricmp(token, "locked")) {
				sprite->_useUvRect = 1;
			} else if (!scumm_stricmp(token, "rect")) {
				tokenizer->readFloat(&sprite->_uvRect[0], 0);
				tokenizer->readFloat(&sprite->_uvRect[1], 0);
				tokenizer->readFloat(&sprite->_uvRect[2], 0);
				tokenizer->readFloat(&sprite->_uvRect[3], 0);
			}
		}
	}

	if ((!_vertexCount || !_faceCount) && (_flags & 0x60000) == 0)
		_api->_debugLog.showMessage("Del tuo! la mesh %s esiste solo nel .scn...piallala!!!", _name);

	return 1;
}

int Mesh::computeFaceNormals() {
	if (_currentPass != 2)
		return 0;

	if ((_flags & 0x10000) != 0)
		return 0;

	if (!_faceNormals) {
		_faceNormals = static_cast<float *>(malloc(12 * (_faceCount + 12)));
		if (!_faceNormals)
			return 0;
	}

	ProjectedVertex *projected = static_cast<ProjectedVertex *>(_currentProjectedVertices);

	for (int i = 0; i < _faceCount + 12; i++) {
		uint16 *indices = &_faceVertexIndices[3 * i];
		Vec3 pointA;
		Vec3 pointB;
		Vec3 pointC;
		Vec3 edgeAC;
		Vec3 edgeAB;
		Vec3 cross;
		Vec3 unit;

		pointA.set(projected[indices[0]].x, projected[indices[0]].y, projected[indices[0]].w);
		pointB.set(projected[indices[1]].x, projected[indices[1]].y, projected[indices[1]].w);
		pointC.set(projected[indices[2]].x, projected[indices[2]].y, projected[indices[2]].w);
		pointC.sub(&edgeAC, &pointA);
		pointB.sub(&edgeAB, &pointA);
		edgeAB.cross(&cross, &edgeAC);
		cross.normalizeTo(&unit);
		_faceNormals[3 * i] = unit._x;
		_faceNormals[3 * i + 1] = unit._y;
		_faceNormals[3 * i + 2] = unit._z;
	}

	return 1;
}

Mesh::~Mesh() {
	ListIterator iterator;

	iterator._list = &_properties;
	iterator._valid = false;
	iterator.init(0, 0, true, 1);

	void **entry = (iterator.*(iterator._nextFunc))();
	for (iterator._valid = entry != nullptr; entry; iterator._valid = entry != nullptr) {
		void *value = entry[1];
		if (value)
			delete static_cast<Property *>(value);

		if (entry != value && (_properties._flags & 2) == 0)
			delete static_cast<ListNode *>(static_cast<void *>(entry));

		entry = (iterator.*(iterator._nextFunc))();
	}

	_properties.clear(false);

	if ((_flags & 0x20000) == 0) {
		if (_viewNormals) {
			free(_viewNormals);
			_viewNormals = nullptr;
		}

		if (_lightAccumulators) {
			free(_lightAccumulators);
			_lightAccumulators = nullptr;
		}

		if (_projectedVertices[0]) {
			free(_projectedVertices[0]);
			_projectedVertices[0] = nullptr;
		}
	}

	if ((_flags & 0x10000) != 0) {
		if (_vertices) {
			free(_vertices);
			_vertices = nullptr;
		}

		if (_normals) {
			free(_normals);
			_normals = nullptr;
		}
	}

	if ((_flags2 & 1) == 0) {
		if (_vertices) {
			free(_vertices);
			_vertices = nullptr;
		}

		if (_projectedVertices[0]) {
			free(_projectedVertices[0]);
			_projectedVertices[0] = nullptr;
		}

		if (_normals) {
			free(_normals);
			_normals = nullptr;
		}

		if (_faceNormals) {
			free(_faceNormals);
			_faceNormals = nullptr;
		}

		if (_normalInfo) {
			free(_normalInfo);
			_normalInfo = nullptr;
		}

		if (_vertexRunLengths) {
			free(_vertexRunLengths);
			_vertexRunLengths = nullptr;
		}

		if (_faceVertexIndices) {
			free(_faceVertexIndices);
			_faceVertexIndices = nullptr;
		}

		if (_faceFlags) {
			free(_faceFlags);
			_faceFlags = nullptr;
		}

		if ((_flags & 0x40) != 0 && _faceNormalIndices) {
			free(_faceNormalIndices);
			_faceNormalIndices = nullptr;
		}

		if (_faceUvs) {
			free(_faceUvs);
			_faceUvs = nullptr;
		}

		if (_triangleSortRecords) {
			free(_triangleSortRecords);
			_triangleSortRecords = nullptr;
		}

		if (_outcodes) {
			free(_outcodes);
			_outcodes = nullptr;
		}

		if (_groups) {
			free(_groups);
			_groups = nullptr;
		}
	}

	if ((_flags & 0x20000) != 0) {
		SkinBone *skinBone = static_cast<SkinBone *>(_attachment);

		skinBone->freeWeights();
		delete skinBone;
	}

	if ((_flags & 0x10000) != 0) {
		Skin *skin = static_cast<Skin *>(_attachment);
		if (skin->_normalsCopy) {
			free(skin->_normalsCopy);
			skin->_normalsCopy = nullptr;
		}

		delete skin;
	}

	if ((_flags & 0x40000) != 0)
		delete static_cast<MeshSprite *>(_attachment);

	if ((_flags2 & 0x80000000) != 0)
		delete static_cast<SensorSphere *>(_attachment);

	_attachment = nullptr;
}

Mesh *Mesh::clone(Scene *scene, const char *cloneName, char *prefix, Mesh *target) {
	char sourceName[256];
	Mesh *result = target;

	Common::strlcpy(sourceName, cloneName, sizeof(sourceName));

	if (!result)
		result = scene->createMesh(sourceName);

	memcpy(&result->_flags, &_flags, (char *)(&_projectedMax + 1) - (char *)&_flags);
	result->_flags2 |= 1;
	result->_flags |= 0x100080;

	if ((_flags & 0x20000) != 0) {
		SkinBone *sourceBone = static_cast<SkinBone *>(_attachment);
		SkinBone *newBone = new SkinBone();

		result->_attachment = newBone;
		newBone->_bone = result;
		Common::strlcpy(newBone->_name, Scene::makeCloneName(_api, sourceBone->_flesh->_name, prefix), sizeof(newBone->_name));
		newBone->_weights = sourceBone->_weights;

		char *fleshName = Scene::makeCloneName(_api, sourceBone->_flesh->_name, prefix);
		ObjectNode *existing = scene->_meshes.head;
		while (existing) {
			if (!scumm_stricmp(fleshName, existing->_name))
				break;

			existing = existing->_nextLink;
		}

		if (!existing) {
			Mesh *fleshClone = sourceBone->_flesh->clone(scene, fleshName, prefix, nullptr);
			if (!fleshClone) {
				warning("Mesh::clone(): cannot clone flesh mesh of %s", _name);

				return nullptr;
			}

			Common::strlcpy(fleshClone->_name, fleshName, sizeof(fleshClone->_name));

			if (scene->_meshes.head) {
				scene->_meshes.tail->_nextLink = fleshClone;
				fleshClone->_prevLink = scene->_meshes.tail;
				fleshClone->_nextLink = nullptr;
				scene->_meshes.count++;
				scene->_meshes.tail = fleshClone;
			} else {
				scene->_meshes.head = fleshClone;
				scene->_meshes.tail = fleshClone;
				fleshClone->_nextLink = nullptr;
				fleshClone->_prevLink = nullptr;
				scene->_meshes.count = 1;
			}
		}

		Common::strlcpy(newBone->_name, fleshName, sizeof(newBone->_name));
		newBone->_flesh = scene->findMesh(fleshName);
		if (!newBone->_flesh) {
			_api->_debugLog.error("IMPOSSIBILE! Can't find Flesh mesh %s cloning %s", newBone->_name, _name);

			return nullptr;
		}

		Skin *skin = static_cast<Skin *>(newBone->_flesh->_attachment);
		if (skin->_bones) {
			skin->_lastBone->_next = newBone;
			newBone->_prev = skin->_lastBone;
			newBone->_next = nullptr;
			skin->_lastBone = newBone;
			skin->_boneCount++;

			return result;
		}

		skin->_bones = newBone;
		skin->_lastBone = newBone;
		newBone->_next = nullptr;
		newBone->_prev = nullptr;
		skin->_boneCount = 1;

		return result;
	}

	int32 slots = _vertexCount + 8;
	uint8 *projected = static_cast<uint8 *>(malloc(48 * slots));
	if (!projected)
		return nullptr;

	memset(projected, 0, 4 * ((uint32)(48 * slots) >> 2));

	for (int pass = 0; pass < 3; pass++) {
		result->_projectedVertices[pass] = projected;
		projected += 16 * slots;
	}

	uint32 normalBytes = 16 * (_normalCount + 8);

	_viewNormals = static_cast<float *>(malloc(normalBytes));
	_lightAccumulators = static_cast<float *>(malloc(normalBytes));

	if ((_flags & 0x10000) != 0) {
		Skin *skin = new Skin();

		result->_attachment = skin;
		skin->_flesh = result;
		result->_vertices = static_cast<float *>(malloc(12 * (_vertexCount + 8)));
		if (!result->_vertices)
			return nullptr;

		uint32 copyBytes = 12 * (_normalCount + 8);

		skin->_normalsCopy = static_cast<float *>(malloc(copyBytes));
		result->_normals = static_cast<float *>(malloc(copyBytes));
	}

	if ((_flags & 0x40000) != 0) {
		MeshSprite *sprite = new MeshSprite();

		result->_attachment = sprite;
		*sprite = *static_cast<MeshSprite *>(_attachment);
		sprite->_mesh = result;
	}

	if ((_flags2 & 0x80000000) != 0) {
		SensorSphere *sphere = new SensorSphere();

		result->_attachment = sphere;
		*sphere = *static_cast<SensorSphere *>(_attachment);
		sphere->_mesh = result;
		sphere->_centerPointer = nullptr;
		sphere->_tickStamp = 0.0f;
	}

	return result;
}

MeshPart *Mesh::createPart(int kind, void *owner) {
	MeshPart *part = new MeshPart();

	part->_api = _api;
	part->_kindTag = kTagMesh;
	part->_matrixPointer = _rotation._m;
	part->_positionPointer = &_position._x;
	part->_owner = this;
	part->_object = this;
	part->_objectName = _name;

	if ((_flags & 0x10000) != 0)
		static_cast<Skin *>(_attachment)->_owner = owner;

	return part;
}

uint16 *Mesh::makeBoundingBox(float *boxVertices, uint16 *boxIndices, float *minimum, float *maximum, int16 vertexBase) {
	if (boxVertices) {
		boxVertices[0] = minimum[0];
		boxVertices[1] = maximum[1];
		boxVertices[2] = maximum[2];
		boxVertices[3] = minimum[0];
		boxVertices[4] = maximum[1];
		boxVertices[5] = minimum[2];
		boxVertices[6] = maximum[0];
		boxVertices[7] = maximum[1];
		boxVertices[8] = minimum[2];
		boxVertices[9] = maximum[0];
		boxVertices[10] = maximum[1];
		boxVertices[11] = maximum[2];
		boxVertices[12] = minimum[0];
		boxVertices[13] = minimum[1];
		boxVertices[14] = maximum[2];
		boxVertices[15] = minimum[0];
		boxVertices[16] = minimum[1];
		boxVertices[17] = minimum[2];
		boxVertices[18] = maximum[0];
		boxVertices[19] = minimum[1];
		boxVertices[20] = minimum[2];
		boxVertices[21] = maximum[0];
		boxVertices[22] = minimum[1];
		boxVertices[23] = maximum[2];
	}

	if (!boxIndices)
		return boxIndices;

	static const uint16 boxFaces[36] = {
		0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6,
		1, 5, 6, 1, 6, 2, 0, 3, 7, 0, 7, 4,
		2, 6, 7, 2, 7, 3, 0, 4, 1, 1, 4, 5
	};

	for (int i = 0; i < 36; i++)
		boxIndices[i] = boxFaces[i] + vertexBase;

	return boxIndices + 38;
}

Property *Mesh::findProperty(const char *propertyName) {
	if (!_properties._count)
		initProperties();

	return static_cast<Property *>(_properties.find(propertyName, 2));
}

void *Mesh::initProperties() {
	_properties.append(new Property("position", 262156, &_position._x), 0);
	_properties.append(new Property("posX", 131076, &_position._x), 0);
	_properties.append(new Property("posY", 131076, &_position._y), 0);
	_properties.append(new Property("posZ", 131076, &_position._z), 0);

	return _properties.append(new Property("rotation", 327716, _rotation._m), 0);
}

} // End of namespace E3d
} // End of namespace ZeroComico
