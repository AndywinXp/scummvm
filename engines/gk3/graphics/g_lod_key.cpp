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

#include "gk3/graphics/g_lod_key.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const uint32 kLodKeyMagic = 0x4C4F444B;

struct LodKeyHeader {
	uint32 magic;
	int32 faceCount;
	int32 morphPairCount;
	int32 vertexCount;
};

GLodKey::GLodKey() {
	_faces = nullptr;
	_faceCount = 0;
	_vertexMap = nullptr;
	_vertexCount = 0;
	_morphPairs = nullptr;
	_morphPairCount = 0;
}

GLodKey::GLodKey(const GLodKey &source) {
	_faces = nullptr;
	_faceCount = 0;
	_vertexMap = nullptr;
	_vertexCount = 0;
	_morphPairs = nullptr;
	_morphPairCount = 0;

	_faceCount = source._faceCount;
	_vertexCount = source._vertexCount;
	_morphPairCount = source._morphPairCount;

	if (source._faces) {
		_faces = new uint16[4 * _faceCount];
		memcpy(_faces, source._faces, 8 * _faceCount);
	}

	if (source._vertexMap) {
		_vertexMap = new uint16[_vertexCount];
		memcpy(_vertexMap, source._vertexMap, 2 * _vertexCount);
	}

	if (source._morphPairs) {
		_morphPairs = new uint16[2 * _morphPairCount];
		memcpy(_morphPairs, source._morphPairs, 4 * _morphPairCount);
	}
}

GLodKey::~GLodKey() {
	delete[] _faces;
	delete[] _vertexMap;
	delete[] _morphPairs;
}

bool GLodKey::read(GStream *stream) {
	LodKeyHeader header;

	if (stream->read(&header, 16, 1) != 1 || header.magic != kLodKeyMagic)
		return false;

	_faceCount = header.faceCount;
	_vertexCount = header.vertexCount;
	_morphPairCount = header.morphPairCount;

	if (header.faceCount) {
		_faces = new uint16[4 * _faceCount];

		if (stream->read(_faces, 8, _faceCount) != _faceCount)
			return false;
	} else {
		_faces = nullptr;
	}

	if (header.vertexCount) {
		_vertexMap = new uint16[_vertexCount];

		if (stream->read(_vertexMap, 2, _vertexCount) != _vertexCount)
			return false;
	} else {
		_vertexMap = nullptr;
	}

	if (_morphPairCount) {
		_morphPairs = new uint16[2 * _morphPairCount];

		if (stream->read(_morphPairs, 4, _morphPairCount) != _morphPairCount)
			return false;
	} else {
		_morphPairs = nullptr;
	}

	return true;
}

bool GLodKey::write(GOutputStream *stream) {
	LodKeyHeader header;

	header.magic = kLodKeyMagic;
	header.faceCount = _faceCount;
	header.morphPairCount = _morphPairCount;
	header.vertexCount = _vertexCount;

	if (stream->write(&header, 16, 1) != 1)
		return false;

	if (_faces) {
		if (stream->write(_faces, 8, _faceCount) != _faceCount)
			return false;
	}

	if (_vertexMap) {
		if (stream->write(_vertexMap, 2, _vertexCount) != _vertexCount)
			return false;
	}

	return !_morphPairCount || stream->write(_morphPairs, 4, _morphPairCount) == _morphPairCount;
}

void GLodKey::morphVertices(GLodKey *lodKey, GVertex *vertices, float t, int flags) {
	const uint16 *morphPairs = lodKey->_morphPairs;

	if (!morphPairs || lodKey->_morphPairCount <= 0)
		return;

	bool morphUv = (flags & 1) != 0;
	bool morphColor = (flags & 2) != 0;

	for (int32 i = 0; i < lodKey->_morphPairCount; i++) {
		GVertex *destination = &vertices[morphPairs[0]];
		const GVertex *source = &vertices[morphPairs[1]];

		destination->x = (source->x - destination->x) * t + destination->x;
		destination->y = (source->y - destination->y) * t + destination->y;
		destination->z = (source->z - destination->z) * t + destination->z;

		if (morphUv) {
			destination->u = (source->u - destination->u) * t + destination->u;
			destination->v = (source->v - destination->v) * t + destination->v;
		}

		if (morphColor) {
			uint32 destinationColor = destination->color;
			uint32 sourceColor = source->color;
			uint32 red = (uint8)(int64)((double)((int)((sourceColor >> 16) & 0xFF) - (int)((destinationColor >> 16) & 0xFF)) * t + (double)((destinationColor >> 16) & 0xFF));
			uint32 green = (uint8)(int64)((double)((int)((sourceColor >> 8) & 0xFF) - (int)((destinationColor >> 8) & 0xFF)) * t + (double)((destinationColor >> 8) & 0xFF));
			uint32 blue = (uint8)(int64)((double)((int)(sourceColor & 0xFF) - (int)(destinationColor & 0xFF)) * t + (double)(destinationColor & 0xFF));
			uint32 alpha = (uint8)(int64)((double)((int)(sourceColor >> 24) - (int)(destinationColor >> 24)) * t + (double)(destinationColor >> 24));

			destination->color = (alpha << 24) | (red << 16) | (green << 8) | blue;
		}

		morphPairs += 2;
	}
}

} // End of namespace Gk3
