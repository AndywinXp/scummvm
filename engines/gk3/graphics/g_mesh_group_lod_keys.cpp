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

#include "gk3/base/matrix4x3.h"
#include "gk3/graphics/g_lod_builder.h"
#include "gk3/graphics/g_lod_key.h"
#include "gk3/graphics/g_mesh_group.h"

namespace Gk3 {

void GMeshGroup::buildLodKeys(float error, int32 levels, const Matrix4x3 *worldMatrix) {
	for (int32 i = 0; i < _lodKeyCount; i++)
		delete _lodKeys[i];

	delete[] _lodKeys;
	_lodKeys = nullptr;
	_lodKeyCount = 0;

	if (levels == 0)
		return;

	Common::Array<Vec3> positions;

	positions.resize(_vertexCount);

	for (int32 i = 0; i < _vertexCount; i++)
		positions[i] = _vertices[i];

	Vec3 *positionData = positions.data();
	if (positionData)
		worldMatrix->transformPoints(&positionData->x, &positionData->x, _vertexCount, 12);

	GLodBuilder builder(positionData, _vertexCount, _faces, _faceCount);

	builder.initQuadrics();
	builder.buildEdges();

	_lodKeyCount = levels + 1;
	_lodKeys = new GLodKey *[_lodKeyCount];
	memset(_lodKeys, 0, sizeof(GLodKey *) * _lodKeyCount);
	_lodKeys[0] = new GLodKey();

	int32 level = 1;
	while (level <= levels) {
		Common::Array<uint32> morphPairs;

		builder.collapseEdgesBelow(error, &morphPairs);

		int32 faceCount = builder.getFaceCount();
		if (!faceCount) {
			_lodKeyCount = level;
			break;
		}

		GLodKey *key = new GLodKey();
		GLodKey *previous = _lodKeys[level - 1];

		_lodKeys[level] = key;
		key->_faces = new uint16[4 * faceCount];

		int32 faceIndex = 0;

		for (const GLodFace *face = builder.getFaceHead()->next; face != builder.getFaceHead(); face = face->next) {
			key->_faces[4 * faceIndex] = builder.getVertexIndex(face->v[0]);
			key->_faces[4 * faceIndex + 1] = builder.getVertexIndex(face->v[1]);
			key->_faces[4 * faceIndex + 2] = builder.getVertexIndex(face->v[2]);
			faceIndex++;
		}

		key->_faceCount = faceCount;

		int32 pairCount = 0;

		if (morphPairs.size() != 0) {
			pairCount = morphPairs.size();
			previous->_morphPairs = new uint16[2 * pairCount];

			for (int32 i = 0; i < pairCount; i++) {
				previous->_morphPairs[2 * i] = morphPairs[i] & 0xFFFF;
				previous->_morphPairs[2 * i + 1] = morphPairs[i] >> 16;
			}
		}

		previous->_morphPairCount = pairCount;
		error = error * 4.0f;
		level++;
	}

	for (int32 index = 1; index < _lodKeyCount; index++) {
		GLodKey *key = _lodKeys[index];
		Common::Array<uint16> remap;

		key->_vertexCount = 0;
		remap.resize(_vertexCount);

		for (int32 i = 0; i < _vertexCount; i++)
			remap[i] = 0xFFFF;

		for (int32 face = 0; face < key->_faceCount; face++) {
			for (int32 corner = 0; corner < 3; corner++) {
				uint16 vertex = key->_faces[4 * face + corner];
				if (remap[vertex] == 0xFFFF) {
					remap[vertex] = key->_vertexCount;
					key->_vertexCount++;
				}
			}
		}

		key->_vertexMap = new uint16[key->_vertexCount];

		for (int32 i = 0; i < _vertexCount; i++) {
			if (remap[i] != 0xFFFF)
				key->_vertexMap[remap[i]] = i;
		}

		for (int32 face = 0; face < key->_faceCount; face++) {
			key->_faces[4 * face] = remap[key->_faces[4 * face]];
			key->_faces[4 * face + 1] = remap[key->_faces[4 * face + 1]];
			key->_faces[4 * face + 2] = remap[key->_faces[4 * face + 2]];
		}

		key->_morphPairCount = 0;
	}
}

} // End of namespace Gk3
