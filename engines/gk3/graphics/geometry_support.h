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

#ifndef GK3_GRAPHICS_GEOMETRY_SUPPORT_H
#define GK3_GRAPHICS_GEOMETRY_SUPPORT_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/math_types.h"

namespace Gk3 {

class GModel;
class GTexture;
class Persist;

class Boundary {
public:
	Boundary();

	bool persist(Persist *persist, const char *objectName);

	Common::String name;
	Vec2 size;
	Vec2 offset;
};

class BoundingBox {
public:
	BoundingBox();
	BoundingBox(const Vec3 *minimum, const Vec3 *maximum);

	BoundingBox &unionWith(const BoundingBox &other);

	Vec3 min;
	Vec3 max;
};

struct BspTraceEntry {
	BspTraceEntry();
	BspTraceEntry(int nodeIndex, const Vec3 *segmentStart, const Vec3 *segmentEnd);
	BspTraceEntry(int nodeIndex, const Vec3 *hitPoint, int planeSide);

	int kind;
	int node;
	Vec3 start;
	Vec3 end;
	int side;
};

struct BspWalkEntry {
	BspWalkEntry();
	BspWalkEntry(uint16 entryKind, uint16 nodeIndex, uint32 clipFlagsValue);

	uint16 kind;
	uint16 node;
	uint32 clipFlags;
};

class DecomposedTransform {
public:
	DecomposedTransform();

	void fromMatrix(const Matrix4x3 *matrix);
	void interpolate(float t, const DecomposedTransform *other, DecomposedTransform *out) const;
	void interpolateToMatrix(float t, const DecomposedTransform *other, Matrix4x3 *outMatrix) const;
	void interpolateWithMatrix(float t, const Matrix4x3 *matrix, Matrix4x3 *outMatrix) const;
	void toMatrix(Matrix4x3 *outMatrix) const;

	Vec3 scale;
	Quaternion rotation;
	Vec3 translation;
};

struct GVertex {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float rhw = 0.0f;
	uint32 color = 0;
	float u = 0.0f;
	float v = 0.0f;
	float u2 = 0.0f;
	float v2 = 0.0f;
};

class GlobalLight {
public:
	bool persist(Persist *archive, const char *name);

	Vec3 pos;
};

struct Plane {
	Vec3 normal;
	float distance = 0.0f;
};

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

#endif // GK3_GRAPHICS_GEOMETRY_SUPPORT_H
