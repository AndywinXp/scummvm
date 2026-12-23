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
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vector3.h"
#include "gk3/graphics/g_lod_builder.h"
#include "gk3/graphics/g_lod_key.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const float kEdgeConstraintWeight = 1000.0f;
static const float kBoundaryCost = 1.0000000200408773e+20f;
static const uint32 kLodKeyMagic = 0x4C4F444B;

struct LodKeyHeader {
	uint32 magic;
	int32 faceCount;
	int32 morphPairCount;
	int32 vertexCount;
};

GQuadric::GQuadric() : weight(0.0f) {
	for (int32 i = 0; i < 10; i++)
		q[i] = 0.0f;
}

GQuadric::GQuadric(float a, float b, float c, float d, float weightValue) {
	weight = weightValue;
	q[0] = a * a;
	q[1] = a * b;
	q[2] = a * c;
	q[3] = a * d;
	q[4] = b * b;
	q[5] = b * c;
	q[6] = b * d;
	q[7] = c * c;
	q[8] = c * d;
	q[9] = d * d;
}

GQuadric &GQuadric::operator+=(const GQuadric &other) {
	for (int32 i = 0; i < 10; i++)
		q[i] = other.q[i] + q[i];

	weight = other.weight + weight;
	return *this;
}

GQuadric &GQuadric::operator*=(float scale) {
	for (int32 i = 0; i < 10; i++)
		q[i] = scale * q[i];

	return *this;
}

float GQuadric::evaluate(float x, float y, float z) const {
	float first = (y * q[5] + x * q[2] + q[8]) * z;
	float second = (x * q[1] + q[6]) * y;
	float sum = first + first + second + second + z * q[7] * z + y * q[4] * y + x * q[0] * x;
	float linear = x * q[3];
	return sum + linear + linear + q[9];
}

GQuadric GQuadric::sum(const GQuadric &first, const GQuadric &second) {
	GQuadric result = first;

	result += second;
	return result;
}

void GLodEdge::computeCost() {
	GQuadric combined = GQuadric::sum(v1->quadric, v2->quadric);
	float firstCost = combined.evaluate(v1->pos.x, v1->pos.y, v1->pos.z);

	if (v2->boundary)
		firstCost = kBoundaryCost;

	double secondCost = combined.evaluate(v2->pos.x, v2->pos.y, v2->pos.z);
	GLodVertex *previous = v1;

	if (v1->boundary)
		secondCost = kBoundaryCost;

	if (firstCost >= secondCost) {
		v1 = v2;
		v2 = previous;
		cost = secondCost;
	} else {
		cost = firstCost;
	}
}

GLodBuilder::GLodBuilder(const Vec3 *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount) : _faceCount(0), _edgeCount(0) {
	_vertices.resize(vertexCount < 0 ? 0 : vertexCount);

	_faceHead = new GLodFace();
	_faceHead->next = _faceHead;
	_faceHead->prev = _faceHead;

	_edgeHead = new GLodEdgeNode();
	_edgeHead->next = _edgeHead;
	_edgeHead->prev = _edgeHead;

	for (int32 i = 0; i < vertexCount; i++)
		_vertices[i].pos = vertices[i];

	for (int32 i = 0; i < faceCount; i++) {
		GLodFace *face = new GLodFace();

		face->v[0] = &_vertices[faces[4 * i]];
		face->v[1] = &_vertices[faces[4 * i + 1]];
		face->v[2] = &_vertices[faces[4 * i + 2]];
		face->plane.normal = Vec3::zero;
		face->plane.distance = 0.0f;
		face->next = _faceHead;
		face->prev = _faceHead->prev;
		_faceHead->prev->next = face;
		_faceHead->prev = face;
		_faceCount++;
	}
}

GLodBuilder::~GLodBuilder() {
	GLodEdgeNode *edge = _edgeHead->next;
	while (edge != _edgeHead) {
		GLodEdgeNode *following = edge->next;

		delete edge;
		edge = following;
	}

	delete _edgeHead;

	GLodFace *face = _faceHead->next;
	while (face != _faceHead) {
		GLodFace *following = face->next;

		delete face;
		face = following;
	}

	delete _faceHead;
}

int32 GLodBuilder::getVertexIndex(const GLodVertex *vertex) const {
	return (int32)(vertex - &_vertices[0]);
}

void GLodBuilder::initQuadrics() {
	for (uint32 i = 0; i < _vertices.size(); i++)
		_vertices[i].quadric = GQuadric();

	for (GLodFace *face = _faceHead->next; face != _faceHead; face = face->next) {
		Vec3 corner0 = face->v[0]->pos;
		Vec3 corner1 = face->v[1]->pos;
		Vec3 corner2 = face->v[2]->pos;
		Plane plane;

		Gk3Engine::planeFromTriangle(&plane, &corner0, &corner1, &corner2);
		face->plane = plane;

		Vector3 edge2;
		Vector3 edge1;
		Vector3 cross;

		edge2.x = corner2.x - corner0.x;
		edge2.y = corner2.y - corner0.y;
		edge2.z = corner2.z - corner0.z;
		edge1.x = corner1.x - corner0.x;
		edge1.y = corner1.y - corner0.y;
		edge1.z = corner1.z - corner0.z;
		Vector3::cross(&cross.x, &edge1.x, &edge2.x);

		float area = sqrt((double)(cross.x * cross.x + cross.y * cross.y + cross.z * cross.z));
		GQuadric quadric(face->plane.normal.x, face->plane.normal.y, face->plane.normal.z, face->plane.distance, area);

		quadric *= quadric.weight;
		face->v[0]->quadric += quadric;
		face->v[1]->quadric += quadric;
		face->v[2]->quadric += quadric;

		for (int32 corner = 0; corner < 3; corner++) {
			GLodVertex *vertex = face->v[corner];
			bool found = false;

			for (uint32 k = 0; k < vertex->faces.size(); k++) {
				if (vertex->faces[k] == face) {
					found = true;
					break;
				}
			}

			if (!found)
				vertex->faces.push_back(face);
		}
	}
}

bool GLodBuilder::hasEdge(const GLodVertex *first, const GLodVertex *second) const {
	for (GLodEdgeNode *node = _edgeHead->next; node != _edgeHead; node = node->next) {
		if (node->edge.v1 == first && node->edge.v2 == second)
			return true;

		if (node->edge.v1 == second && node->edge.v2 == first)
			return true;
	}

	return false;
}

void GLodBuilder::addEdgeConstraint(GLodVertex *first, GLodVertex *second) {
	const GLodFace *shared[2] = { nullptr, nullptr };
	int32 sharedCount = 0;

	for (uint32 i = 0; i < first->faces.size(); i++) {
		const GLodFace *face = first->faces[i];
		if (face->v[0] == second || face->v[1] == second || face->v[2] == second) {
			if (sharedCount == 2)
				return;

			shared[sharedCount] = face;
			sharedCount++;
		}
	}

	float weight = kEdgeConstraintWeight;
	Vector3 reference;

	if (sharedCount == 2) {
		const Vec3 *normal1 = &shared[0]->plane.normal;
		const Vec3 *normal2 = &shared[1]->plane.normal;
		float dot = normal1->z * normal2->z + normal1->y * normal2->y + normal2->x * normal1->x;
		if (dot > 0.0f)
			return;

		reference.x = normal1->x - normal2->x;
		reference.y = normal1->y - normal2->y;
		reference.z = normal1->z - normal2->z;
		weight = -(dot * kEdgeConstraintWeight);
	} else {
		if (sharedCount == 0) {
			warning("GLodBuilder::addEdgeConstraint(): edge without a face");
			return;
		}

		reference.x = shared[0]->plane.normal.x;
		reference.y = shared[0]->plane.normal.y;
		reference.z = shared[0]->plane.normal.z;
		first->boundary = true;
		second->boundary = true;
	}

	Vector3 direction;
	Vector3 normal;

	direction.x = second->pos.x - first->pos.x;
	direction.y = second->pos.y - first->pos.y;
	direction.z = second->pos.z - first->pos.z;
	Vector3::cross(&normal.x, &direction.x, &reference.x);
	normal.normalize();

	float distance = -(normal.y * first->pos.y + normal.z * first->pos.z + normal.x * first->pos.x);
	Vector3 delta;

	delta.x = first->pos.x - second->pos.x;
	delta.y = first->pos.y - second->pos.y;
	delta.z = first->pos.z - second->pos.z;

	float squaredLength = delta.z * delta.z + delta.y * delta.y + delta.x * delta.x;
	GQuadric other(normal.x, normal.y, normal.z, distance, squaredLength);
	float scale = other.weight * weight;

	other *= scale;
	first->quadric += other;
	second->quadric += other;
}

void GLodBuilder::buildEdges() {
	for (GLodFace *face = _faceHead->next; face != _faceHead; face = face->next) {
		for (int32 i = 0; i < 3; i++) {
			GLodVertex *current = face->v[i];
			GLodVertex *previous = face->v[(i + 2) % 3];
			if (!hasEdge(current, previous)) {
				GLodEdgeNode *node = new GLodEdgeNode();

				node->edge.v1 = current;
				node->edge.v2 = previous;
				node->edge.cost = 0.0f;
				node->next = _edgeHead;
				node->prev = _edgeHead->prev;
				_edgeHead->prev->next = node;
				_edgeHead->prev = node;
				_edgeCount++;
			}
		}
	}

	for (GLodEdgeNode *node = _edgeHead->next; node != _edgeHead; node = node->next)
		addEdgeConstraint(node->edge.v1, node->edge.v2);

	for (GLodEdgeNode *node = _edgeHead->next; node != _edgeHead; node = node->next)
		node->edge.computeCost();
}

bool GLodBuilder::collapseEdge(GLodEdgeNode *edge) {
	GLodVertex *removed = edge->edge.v2;
	GLodVertex *kept = edge->edge.v1;

	for (uint32 i = 0; i < removed->faces.size(); i++) {
		GLodFace *face = removed->faces[i];
		if (face->v[0] != kept && face->v[1] != kept && face->v[2] != kept) {
			Vec3 corners[3];

			for (int32 k = 0; k < 3; k++) {
				if (face->v[k] == removed)
					corners[k] = kept->pos;
				else
					corners[k] = face->v[k]->pos;
			}

			Vector3 edge2;
			Vector3 edge1;
			Vector3 normal;

			edge2.x = corners[2].x - corners[0].x;
			edge2.y = corners[2].y - corners[0].y;
			edge2.z = corners[2].z - corners[0].z;
			edge1.x = corners[1].x - corners[0].x;
			edge1.y = corners[1].y - corners[0].y;
			edge1.z = corners[1].z - corners[0].z;
			Vector3::cross(&normal.x, &edge1.x, &edge2.x);
			normal.normalize();
			if (!(normal.z * face->plane.normal.z + normal.y * face->plane.normal.y + normal.x * face->plane.normal.x > 0.0f))
				return false;
		}
	}

	kept->quadric += removed->quadric;

	for (uint32 i = 0; i < removed->faces.size(); i++) {
		GLodFace *face = removed->faces[i];
		if (face->v[0] == kept || face->v[1] == kept || face->v[2] == kept) {
			for (int32 k = 0; k < 3; k++) {
				GLodVertex *corner = face->v[k];
				if (corner != removed) {
					for (uint32 j = 0; j < corner->faces.size(); j++) {
						if (corner->faces[j] == face) {
							corner->faces.remove_at(j);
							break;
						}
					}
				}
			}

			face->prev->next = face->next;
			face->next->prev = face->prev;
			delete face;
			_faceCount--;
		} else {
			for (int32 k = 0; k < 3; k++) {
				if (face->v[k] == removed)
					face->v[k] = kept;
			}

			bool found = false;

			for (uint32 j = 0; j < kept->faces.size(); j++) {
				if (kept->faces[j] == face) {
					found = true;
					break;
				}
			}

			if (!found)
				kept->faces.push_back(face);
		}
	}

	GLodEdgeNode *node = _edgeHead->next;
	while (node != _edgeHead) {
		if (node == edge) {
			node = node->next;
			continue;
		}

		bool remove = false;

		if (node->edge.v1 == removed) {
			if (hasEdge(kept, node->edge.v2))
				remove = true;
			else
				node->edge.v1 = kept;
		}

		if (!remove && node->edge.v2 == removed) {
			if (hasEdge(kept, node->edge.v1))
				remove = true;
			else
				node->edge.v2 = kept;
		}

		if (remove) {
			GLodEdgeNode *following = node->next;

			node->prev->next = node->next;
			node->next->prev = node->prev;
			delete node;
			node = following;
			_edgeCount--;
		} else {
			node = node->next;
		}
	}

	for (node = _edgeHead->next; node != _edgeHead; node = node->next) {
		if (node != edge && (node->edge.v1 == kept || node->edge.v2 == kept))
			node->edge.computeCost();
	}

	return true;
}

void GLodBuilder::collapseEdgesBelow(float maxCost, Common::Array<uint32> *morphPairs) {
	GLodEdgeNode *node = _edgeHead->next;
	while (node != _edgeHead) {
		if (!(node->edge.cost > maxCost) && collapseEdge(node)) {
			uint32 value = ((uint32)(uint16)getVertexIndex(node->edge.v1) << 16) | (uint16)getVertexIndex(node->edge.v2);
			GLodEdgeNode *following = node->next;

			morphPairs->push_back(value);
			node->prev->next = node->next;
			node->next->prev = node->prev;
			delete node;
			node = following;
			_edgeCount--;
		} else {
			node = node->next;
		}
	}
}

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

void GMesh::buildLodKeys(float error, int32 levels) {
	Matrix4x3 modelTransform;

	_owner->getTransform(&modelTransform, -1);

	Matrix4x3 combined = _matrix;

	combined.multiply(&modelTransform);

	for (int32 i = 0; i < _groupCount; i++)
		_groups[i]->buildLodKeys(error, levels, &combined);
}

void GModel::buildLodKeys(float distance, int32 count) {
	touch();

	for (int32 i = 0; i < _meshCount; i++)
		_meshes[i]->buildLodKeys(distance, count);
}

} // End of namespace Gk3
