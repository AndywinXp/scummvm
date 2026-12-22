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

#include "gk3/gk3.h"
#include "gk3/base/vector3.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/g_lod_key.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/plane.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const uint32 kMeshGroupMagic = 0x4D475250;
static const uint32 kSmoothingListsMagic = 0x47525058;
static const uint8 kFaceListTerminator = 0xFF;
static const int32 kMaxFacesPerVertex = 20;
static const float kLongEdgeLengthSquared = 324.0f;
static const float kPositionTolerance = 1e-6f;

struct MeshGroupHeader {
	uint32 magic;
	char textureName[32];
	uint32 color;
	uint32 hasNormals;
	int32 vertexCount;
	int32 faceCount;
	int32 lodKeyCount;
	uint32 hasTrailingVertices;
};

struct SmoothingListsHeader {
	uint32 magic;
	int32 vertexCount;
};

GMeshGroup::GMeshGroup() {
	init();
}

GMeshGroup::GMeshGroup(const GMeshGroup &source) {
	init();

	_texture = source._texture;
	_lodKeyCount = source._lodKeyCount;
	_vertexCount = source._vertexCount;
	_faceCount = source._faceCount;
	_color = source._color;
	_flags = source._flags;

	if (source._vertices) {
		_vertices = new Vec3[_vertexCount];
		memcpy(_vertices, source._vertices, sizeof(Vec3) * _vertexCount);
	}

	if (source._transformedVertices) {
		_transformedVertices = new Vec3[_vertexCount];
		memcpy(_transformedVertices, source._transformedVertices, sizeof(Vec3) * _vertexCount);
	}

	if (source._normals) {
		_normals = new Vec3[_vertexCount];
		memcpy(_normals, source._normals, sizeof(Vec3) * _vertexCount);
	}

	if (source._faceNormals) {
		_faceNormals = new Vec3[_faceCount];
		memcpy(_faceNormals, source._faceNormals, sizeof(Vec3) * _faceCount);
	}

	if (source._uvs) {
		_uvs = new Vec2[_vertexCount];
		memcpy(_uvs, source._uvs, sizeof(Vec2) * _vertexCount);
	}

	if (source._faces) {
		_faces = new uint16[4 * _faceCount];
		memcpy(_faces, source._faces, 8 * _faceCount);
	}

	if (source._lodKeys) {
		_lodKeys = new GLodKey *[_lodKeyCount];

		for (int32 i = 0; i < _lodKeyCount; i++)
			_lodKeys[i] = new GLodKey(*source._lodKeys[i]);
	}

	if (source._vertexFaceLists) {
		_vertexFaceLists = new GFaceRef *[_vertexCount];

		for (int32 i = 0; i < _vertexCount; i++) {
			int32 count = 0;
			const GFaceRef *entry = source._vertexFaceLists[i];

			if (entry->meshIndex != kFaceListTerminator) {
				do {
					entry++;
					count++;
				} while (entry->meshIndex != kFaceListTerminator);
			}

			_vertexFaceLists[i] = new GFaceRef[count + 1];
			memcpy(_vertexFaceLists[i], source._vertexFaceLists[i], sizeof(GFaceRef) * (count + 1));
		}
	}
}

GMeshGroup::~GMeshGroup() {
	freeData();
}

void GMeshGroup::init() {
	_flags = 8;
	_texture = nullptr;
	_color = 0;
	_vertices = nullptr;
	_transformedVertices = nullptr;
	_normals = nullptr;
	_uvs = nullptr;
	_faces = nullptr;
	_faceNormals = nullptr;
	_lodKeys = nullptr;
	_vertexFaceLists = nullptr;
	_lodKeyCount = 0;
	_vertexCount = 0;
	_faceCount = 0;
}

void GMeshGroup::freeData() {
	delete[] _vertices;
	delete[] _transformedVertices;
	delete[] _normals;
	delete[] _uvs;
	delete[] _faces;
	delete[] _faceNormals;
	_vertices = nullptr;
	_transformedVertices = nullptr;
	_normals = nullptr;
	_uvs = nullptr;
	_faces = nullptr;
	_faceNormals = nullptr;

	if (_lodKeys) {
		for (int32 i = 0; i < _lodKeyCount; i++)
			delete _lodKeys[i];
	}

	delete[] _lodKeys;
	_lodKeys = nullptr;
	_lodKeyCount = 0;

	if (_vertexFaceLists) {
		for (int32 i = 0; i < _vertexCount; i++)
			delete[] _vertexFaceLists[i];

		delete[] _vertexFaceLists;
		_vertexFaceLists = nullptr;
	}
}

void GMeshGroup::initDiff(uint32 *diff) {
	*diff |= 1;
}

void GMeshGroup::persistGroup(Persist *persist, const char *name, const uint32 *diff) {
	const uint32 defaultZeroUnsigned = 0;
	void *const defaultTexture = nullptr;

	persist->enterState4((Common::String("mesh group ") + name).c_str());

	if ((*diff & 1) != 0) {
		void *texture = _texture;

		persist->persistTexture("m_Texture", &texture, &defaultTexture);
		_texture = static_cast<GTexture *>(texture);
		Persist::persistHexValue(persist, "m_Color", &_color, &defaultZeroUnsigned);
		Persist::persistHexValue(persist, "m_Flags", &_flags, &defaultZeroUnsigned);
	}

	persist->leaveState4();

	if ((*diff & 2) != 0)
		persist->persistBinary((Common::String("vertices ") + name).c_str(), _vertices, 12 * _vertexCount);
}

bool GMeshGroup::intersectRay(const Vec3 *origin, const Vec3 *direction, float *distance, Vec3 *hit, const Matrix4x3 *matrix) {
	bool result = false;

	matrix->transformPoints(&_transformedVertices->x, &_vertices->x, _vertexCount, 12);

	if (!_faceCount)
		return false;

	int32 faceIndex = 0;

	do {
		const uint16 *face = &_faces[4 * faceIndex];
		Vec3 corners[3];

		for (int32 i = 0; i < 3; i++)
			corners[i] = _transformedVertices[face[i]];

		Plane plane;

		Gk3Engine::planeFromTriangle(&plane, &corners[0], &corners[1], &corners[2]);

		float side = plane.normal.x * origin->x + plane.normal.y * origin->y + plane.normal.z * origin->z + plane.distance;

		if (side > 0.001f) {
			Vec2 faceUvs[3];
			const Vec2 *uvPointer = nullptr;

			if (_texture && (_texture->getSurface(0)->getFlags() & GSurface::kFlagTransparent) != 0) {
				uvPointer = faceUvs;
				faceUvs[0] = _uvs[face[0]];
				faceUvs[1] = _uvs[face[1]];
				faceUvs[2] = _uvs[face[2]];
			}

			Vec3 hitPoint;
			Vec2 hitUv;

			if (Gk3Engine::segmentPolygonIntersect(origin, direction, corners, 3, &plane, &hitPoint, uvPointer, &hitUv)) {
				bool hitCounts = true;

				if (uvPointer) {
					GSurface *surface = _texture->getSurface(0);
					int32 width = surface->getWidth();
					int32 height = surface->getHeight();
					float scaledU = (double)width * hitUv.x;
					float scaledV = (double)height * hitUv.y;
					int32 texelX = (int32)scaledU;
					int32 texelY = (int32)scaledV;

					hitCounts = !_texture->getSurface(0)->isTransparentAt(texelX & (width - 1), texelY & (height - 1));
				}

				if (hitCounts) {
					float deltaZ = hitPoint.z - origin->z;
					float deltaY = hitPoint.y - origin->y;
					float deltaX = hitPoint.x - origin->x;
					double length = sqrt((double)(deltaZ * deltaZ + deltaY * deltaY + deltaX * deltaX));

					if (length < *distance) {
						*distance = length;

						if (hit)
							*hit = hitPoint;

						result = true;
					}
				}
			}
		}

		faceIndex++;
	} while (faceIndex < _faceCount);

	return result;
}

bool GMeshGroup::read(GStream *stream, const Matrix4x3 *matrix) {
	MeshGroupHeader header;

	if (stream->read(&header, 60, 1) != 1 || header.magic != kMeshGroupMagic)
		return false;

	_vertexCount = (uint16)header.vertexCount;
	_color = header.color;
	_faceCount = (uint16)header.faceCount;
	_lodKeyCount = header.lodKeyCount;
	_flags = 8;

	if (header.hasTrailingVertices)
		_flags = 12;

	if (header.hasNormals)
		_flags |= 1;

	char textureName[32];

	Gk3Engine::copyStringTruncating(textureName, header.textureName, 32, -1);

	_vertices = new Vec3[_vertexCount];
	_transformedVertices = new Vec3[_vertexCount];
	_normals = new Vec3[_vertexCount];
	_uvs = new Vec2[_vertexCount];
	_faces = new uint16[4 * _faceCount];
	_faceNormals = new Vec3[_faceCount];

	if (stream->read(_vertices, 12, _vertexCount) != _vertexCount)
		return false;

	if (stream->read(_normals, 12, _vertexCount) != _vertexCount)
		return false;

	if (stream->read(_uvs, 8, _vertexCount) != _vertexCount)
		return false;

	if (stream->read(_faces, 8, _faceCount) != _faceCount)
		return false;

	if (_lodKeyCount) {
		_lodKeys = new GLodKey *[_lodKeyCount];

		for (int32 i = 0; i < _lodKeyCount; i++) {
			_lodKeys[i] = new GLodKey();

			if (!_lodKeys[i]->read(stream))
				return false;
		}
	}

	if (textureName[0]) {
		int textureHandle = g_engine->loadTexture(textureName, 0, 1, 2);

		_texture = g_engine->getTexture(textureHandle);
		_color = 0xFFFFFF;
		flagLongEdges(matrix);
	}

	return true;
}

bool GMeshGroup::write(GOutputStream *stream) {
	MeshGroupHeader header;

	memset(&header, 0, sizeof(header));
	header.magic = kMeshGroupMagic;

	if (_texture)
		Common::strlcpy(header.textureName, _texture->getName(), 32);

	header.color = _color;
	header.hasNormals = _flags & 1;
	header.vertexCount = _vertexCount;
	header.faceCount = _faceCount;
	header.lodKeyCount = _lodKeyCount;
	header.hasTrailingVertices = (_flags >> 2) & 1;

	if (stream->write(&header, 60, 1) != 1)
		return false;

	if (stream->write(_vertices, 12, _vertexCount) != _vertexCount)
		return false;

	if (stream->write(_normals, 12, _vertexCount) != _vertexCount)
		return false;

	if (stream->write(_uvs, 8, _vertexCount) != _vertexCount)
		return false;

	if (stream->write(_faces, 8, _faceCount) != _faceCount)
		return false;

	for (int32 i = 0; i < _lodKeyCount; i++) {
		if (!_lodKeys[i]->write(stream))
			return false;
	}

	return true;
}

void GMeshGroup::collectTriangles(BoundaryMesh *boundaryMesh, const Matrix4x3 *matrix) {
	for (int32 faceIndex = 0; faceIndex < _faceCount; faceIndex++) {
		const uint16 *face = &_faces[4 * faceIndex];
		Vec3 corners[3];
		Vec2 faceUvs[3];

		for (int32 i = 0; i < 3; i++) {
			corners[i] = _vertices[face[i]];
			faceUvs[i] = _uvs[face[i]];
		}

		matrix->transformPoints(&corners[0].x, &corners[0].x, 3, 12);
		boundaryMesh->addTriangle(corners, faceUvs, _texture, 3);
	}
}

void GMeshGroup::setVertices(const Vec3 *source, int32 first, int32 count) {
	memcpy(&_vertices[first], source, sizeof(Vec3) * count);
}

void GMeshGroup::getVertices(Vec3 *destination, int32 first, int32 count) {
	memcpy(destination, &_vertices[first], sizeof(Vec3) * count);
}

void GMeshGroup::buildSmoothingLists(GMesh **meshes, int32 meshCount, int32 meshIndex, int32 groupIndex) {
	if (_vertexFaceLists)
		return;

	_vertexFaceLists = new GFaceRef *[_vertexCount];

	for (int32 vertex = 0; vertex < _vertexCount; vertex++) {
		GFaceRef found[kMaxFacesPerVertex];
		int32 count = 0;

		for (int32 mesh = 0; mesh < meshCount; mesh++) {
			int32 groupCount = meshes[mesh]->getGroupCount();

			for (int32 group = 0; group < groupCount; group++) {
				if (count >= kMaxFacesPerVertex)
					break;

				count += meshes[mesh]->getGroup(group)->findFacesAtPosition(&_vertices[vertex], &found[count], kMaxFacesPerVertex - count, (uint8)mesh, (uint8)group);
			}
		}

		_vertexFaceLists[vertex] = new GFaceRef[count + 1];
		memcpy(_vertexFaceLists[vertex], found, sizeof(GFaceRef) * count);
		_vertexFaceLists[vertex][count].meshIndex = kFaceListTerminator;
	}
}

bool GMeshGroup::readSmoothingLists(GStream *stream) {
	SmoothingListsHeader header;

	if (stream->read(&header, 8, 1) != 1 || header.magic != kSmoothingListsMagic || header.vertexCount != _vertexCount)
		return false;

	_vertexFaceLists = new GFaceRef *[_vertexCount];

	if (_vertexCount == 0)
		return true;

	for (int32 vertex = 0; vertex < _vertexCount; vertex++) {
		uint8 count;

		if (stream->read(&count, 1, 1) != 1)
			return false;

		_vertexFaceLists[vertex] = new GFaceRef[count + 1];

		if (stream->read(_vertexFaceLists[vertex], 4, count) != count)
			return false;

		_vertexFaceLists[vertex][count].meshIndex = kFaceListTerminator;
	}

	return true;
}

bool GMeshGroup::writeSmoothingLists(GOutputStream *stream) {
	SmoothingListsHeader header;

	header.magic = kSmoothingListsMagic;
	header.vertexCount = _vertexCount;

	if (stream->write(&header, 8, 1) != 1)
		return false;

	for (int32 vertex = 0; vertex < _vertexCount; vertex++) {
		const GFaceRef *list = _vertexFaceLists[vertex];
		const GFaceRef *entry = list;

		if (entry->meshIndex != kFaceListTerminator) {
			do {
				entry++;
			} while (entry->meshIndex != kFaceListTerminator);
		}

		uint8 count = (uint8)(entry - list);

		if (stream->write(&count, 1, 1) != 1)
			return false;

		if (stream->write(list, 4, count) != count)
			return false;
	}

	return true;
}

int32 GMeshGroup::findFacesAtPosition(const Vec3 *position, GFaceRef *out, int32 maxOut, uint8 meshIndex, uint8 groupIndex) {
	int32 result = 0;
	int32 faceIndex = 0;

	if (_faceCount) {
		while (result < maxOut) {
			const uint16 *face = &_faces[4 * faceIndex];
			const Vec3 *first = &_vertices[face[0]];
			const Vec3 *second = &_vertices[face[1]];
			const Vec3 *third = &_vertices[face[2]];

			if ((fabs(position->x - first->x) < kPositionTolerance && fabs(position->y - first->y) < kPositionTolerance && fabs(position->z - first->z) < kPositionTolerance)
				|| (fabs(position->x - second->x) < kPositionTolerance && fabs(position->y - second->y) < kPositionTolerance && fabs(position->z - second->z) < kPositionTolerance)
				|| (fabs(position->x - third->x) < kPositionTolerance && fabs(position->y - third->y) < kPositionTolerance && fabs(position->z - third->z) < kPositionTolerance)) {
				out[result].meshIndex = meshIndex;
				out[result].groupIndex = groupIndex;
				out[result].faceIndex = (uint16)faceIndex;
				result++;
			}

			faceIndex++;

			if (faceIndex >= _faceCount)
				break;
		}
	}

	return result;
}

void GMeshGroup::flagLongEdges(const Matrix4x3 *matrix) {
	_flags &= ~2;

	if (!_texture)
		return;

	if (!g_engine->isSoftwareRenderer()) {
		_flags |= 2;
		return;
	}

	matrix->transformPoints(&_transformedVertices->x, &_vertices->x, _vertexCount, 12);

	for (int32 faceIndex = 0; faceIndex < _faceCount; faceIndex++) {
		const uint16 *face = &_faces[4 * faceIndex];

		for (int32 edge = 0; edge < 3; edge++) {
			const Vec3 *first = &_transformedVertices[face[edge]];
			const Vec3 *second = &_transformedVertices[face[edge == 2 ? 0 : edge + 1]];
			float deltaX = first->x - second->x;
			float deltaY = first->y - second->y;
			float deltaZ = first->z - second->z;

			if (deltaX * deltaX + deltaZ * deltaZ + deltaY * deltaY > kLongEdgeLengthSquared) {
				_flags |= 2;
				return;
			}
		}
	}
}

void GMeshGroup::computeFaceNormals() {
	for (int32 faceIndex = 0; faceIndex < _faceCount; faceIndex++) {
		const uint16 *face = &_faces[4 * faceIndex];
		Vec3 normal;

		Gk3Engine::triangleNormal(&normal, &_transformedVertices[face[0]], &_transformedVertices[face[1]], &_transformedVertices[face[2]]);
		_faceNormals[faceIndex] = normal;
	}
}

void GMeshGroup::computeSmoothedNormals(GMesh **meshes, int32 meshCount) {
	for (int32 vertex = 0; vertex < _vertexCount; vertex++) {
		Vec3 *normal = &_normals[vertex];
		int32 count = 0;

		normal->z = 0.0f;
		normal->y = 0.0f;
		normal->x = 0.0f;

		const GFaceRef *entry = _vertexFaceLists[vertex];

		if (entry->meshIndex != kFaceListTerminator) {
			do {
				const Vec3 *faceNormal = &meshes[entry->meshIndex]->getGroup(entry->groupIndex)->_faceNormals[entry->faceIndex];

				entry++;
				count++;
				normal->x = normal->x + faceNormal->x;
				normal->y = faceNormal->y + normal->y;
				normal->z = faceNormal->z + normal->z;
			} while (entry->meshIndex != kFaceListTerminator);

			if (count > 1) {
				Vector3 unit(normal->x, normal->y, normal->z);

				unit.normalize();
				normal->x = unit.x;
				normal->y = unit.y;
				normal->z = unit.z;
			}
		}
	}
}

uint16 *GMeshGroup::getShadowOutline(const Matrix4x3 *matrix, Vec2 *out2D, int32 maxVertices, int32 *vertexCount, int32 *faceCount) {
	const uint16 *vertexMap = nullptr;
	uint16 *faces = _faces;
	int32 count = _vertexCount;

	if ((_flags & 4) != 0)
		count -= 4;

	if (_vertexCount > maxVertices)
		return nullptr;

	*faceCount = _faceCount;

	if (_lodKeyCount) {
		GLodKey *lodKey = _lodKeys[_lodKeyCount - 1];

		if (lodKey) {
			vertexMap = lodKey->_vertexMap;

			if (vertexMap) {
				if ((_flags & 4) != 0)
					count = lodKey->_vertexCount - 4;
				else
					count = lodKey->_vertexCount;
			}

			if (lodKey->_faces) {
				faces = lodKey->_faces;
				*faceCount = lodKey->_faceCount;
			}
		}
	}

	if (count > maxVertices)
		return nullptr;

	for (int32 i = 0; i < count; i++) {
		const Vec3 *vertex = vertexMap ? &_vertices[vertexMap[i]] : &_vertices[i];
		Vec3 transformed;

		matrix->transformPoints(&transformed.x, &vertex->x, 1, 12);
		out2D[i].x = transformed.x;
		out2D[i].y = transformed.y;
	}

	*vertexCount = count;
	return faces;
}

} // End of namespace Gk3
