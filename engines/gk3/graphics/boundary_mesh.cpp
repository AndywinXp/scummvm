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

#include "gk3/gk3.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/g_model.h"

namespace Gk3 {

BoundaryMesh::BoundaryMesh() {
	_numTriangles = 0;
	_capacity = 0;
	_planes = nullptr;
	_triangles = nullptr;
	_triangleUvs = nullptr;
	_triangleTextures = nullptr;
	_userValue = 0;
	_triBounds = nullptr;
}

BoundaryMesh::~BoundaryMesh() {
	clear();
}

void BoundaryMesh::clear() {
	delete[] _planes;
	delete[] _triangles;
	delete[] _triangleUvs;
	delete[] _triangleTextures;
	delete[] _triBounds;
	_planes = nullptr;
	_triangles = nullptr;
	_triangleUvs = nullptr;
	_triangleTextures = nullptr;
	_triBounds = nullptr;
}

void BoundaryMesh::build(GModel *model, bool withUvs, int32 userValue) {
	_userValue = userValue;
	clear();
	_capacity = model->getFaceCount();
	_numTriangles = 0;
	_planes = new Plane[_capacity];
	_triangles = new Vec3[3 * _capacity];
	_triBounds = new BoundingBox[_capacity];

	if (withUvs) {
		_triangleUvs = new Vec2[3 * _capacity];
		_triangleTextures = new GTexture *[_capacity];
	}

	model->appendPolygons(this);
	_box = BoundingBox();

	for (int32 i = 0; i < 3 * _numTriangles; i++) {
		_box.min = Vec3::minimum(_box.min, _triangles[i]);
		_box.max = Vec3::maximum(_box.max, _triangles[i]);
	}
}

void BoundaryMesh::addTriangle(const Vec3 *vertices, const Vec2 *uvs, GTexture *texture, int32 vertexCount) {
	memcpy(&_triangles[3 * _numTriangles], vertices, sizeof(Vec3) * 3);

	if (uvs && _triangleUvs)
		memcpy(&_triangleUvs[3 * _numTriangles], uvs, sizeof(Vec2) * 3);

	if (_triangleTextures)
		_triangleTextures[_numTriangles] = texture;

	Plane plane;

	Gk3Engine::planeFromTriangle(&plane, &vertices[0], &vertices[1], &vertices[2]);
	_planes[_numTriangles] = plane;
	_triBounds[_numTriangles] = BoundingBox();

	BoundingBox *bounds = &_triBounds[_numTriangles];

	for (int32 i = 0; i < vertexCount; i++) {
		bounds->min = Vec3::minimum(bounds->min, vertices[i]);
		bounds->max = Vec3::maximum(bounds->max, vertices[i]);
	}

	_numTriangles++;
}

float BoundaryMesh::getHeightAt(const Vec3 *position, float maxY, Plane *outPlane) {
	if (position->x < _box.min.x || position->x > _box.max.x || position->z < _box.min.z || position->z > _box.max.z)
		return -2147483648.0f;

	float best = -2147483648.0f;

	for (int32 i = 0; i < _numTriangles; i++) {
		const Plane *plane = &_planes[i];

		if (plane->normal.y > 0.0f) {
			float height = -((plane->normal.z * position->z + plane->normal.x * position->x + plane->distance) / plane->normal.y);

			if (height > best && height < maxY) {
				Vec3 point;

				point.x = position->x;
				point.y = height;
				point.z = position->z;

				if (Gk3Engine::pointInTriangle(&point, &_triangles[3 * i], plane, 0, 0)) {
					best = height;

					if (outPlane)
						*outPlane = *plane;
				}
			}
		}
	}

	return best;
}

bool BoundaryMesh::intersectSphere(Vec3 *center, float radius, Plane *outPlane) {
	bool result = false;
	Vec3 sphereMin;
	Vec3 sphereMax;

	sphereMin.x = center->x - radius;
	sphereMin.y = center->y - radius;
	sphereMin.z = center->z - radius;
	sphereMax.x = radius + center->x;
	sphereMax.y = radius + center->y;
	sphereMax.z = radius + center->z;

	if (sphereMax.x <= _box.min.x || sphereMax.y <= _box.min.y || sphereMax.z <= _box.min.z
		|| sphereMin.x >= _box.max.x || sphereMin.y >= _box.max.y || sphereMin.z >= _box.max.z)
		return false;

	for (int32 i = 0; i < _numTriangles; i++) {
		const BoundingBox *bounds = &_triBounds[i];

		if (!(sphereMax.x < bounds->min.x) && sphereMax.y >= bounds->min.y && sphereMax.z >= bounds->min.z
			&& sphereMin.x <= bounds->max.x && sphereMin.y <= bounds->max.y && sphereMin.z <= bounds->max.z) {
			if (Gk3Engine::pushSphereOutOfTriangleFace(center, radius, &_planes[i], &_triangles[3 * i])) {
				if (outPlane)
					*outPlane = _planes[i];

				result = true;
			}
		}
	}

	for (int32 i = 0; i < _numTriangles; i++) {
		const BoundingBox *bounds = &_triBounds[i];

		if (!(sphereMax.x < bounds->min.x) && sphereMax.y >= bounds->min.y && sphereMax.z >= bounds->min.z
			&& sphereMin.x <= bounds->max.x && sphereMin.y <= bounds->max.y && sphereMin.z <= bounds->max.z) {
			if (Gk3Engine::pushSphereOutOfTriangleEdges(center, radius, &_planes[i], &_triangles[3 * i])) {
				if (outPlane)
					*outPlane = _planes[i];

				result = true;
			}
		}
	}

	return result;
}

} // End of namespace Gk3
