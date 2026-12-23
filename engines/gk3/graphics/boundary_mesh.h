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

#ifndef GK3_GRAPHICS_BOUNDARY_MESH_H
#define GK3_GRAPHICS_BOUNDARY_MESH_H

#include "common/scummsys.h"

#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/plane.h"

namespace Gk3 {

class GModel;
class GTexture;

class BoundaryMesh {
public:
	BoundaryMesh();
	~BoundaryMesh();

	void clear();
	void build(GModel *model, bool withUvs, int32 userValue);
	void addTriangle(const Vec3 *vertices, const Vec2 *uvs, GTexture *texture, int32 vertexCount);
	float getHeightAt(const Vec3 *position, float maxY, Plane *outPlane);
	bool intersectSphere(Vec3 *center, float radius, Plane *outPlane);

	int32 getTriangleCount() const { return _numTriangles; }
	const Plane *getPlanes() const { return _planes; }
	const Vec3 *getTriangles() const { return _triangles; }
	const BoundingBox *getBox() const { return &_box; }
	int32 getUserValue() const { return _userValue; }
	void setUserValue(int32 value) { _userValue = value; }

private:
	int32 _numTriangles;
	int32 _capacity;
	Plane *_planes;
	Vec3 *_triangles;
	Vec2 *_triangleUvs;
	GTexture **_triangleTextures;
	BoundingBox _box;
	int32 _userValue;
	BoundingBox *_triBounds;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_BOUNDARY_MESH_H
