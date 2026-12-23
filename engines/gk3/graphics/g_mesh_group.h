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

#ifndef GK3_GRAPHICS_G_MESH_GROUP_H
#define GK3_GRAPHICS_G_MESH_GROUP_H

#include "common/scummsys.h"

#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"

namespace Gk3 {

class BoundaryMesh;
class GLodKey;
class GMesh;
class GOutputStream;
class GStream;
class GTexture;
class Persist;

struct GFaceRef {
	uint8 meshIndex;
	uint8 groupIndex;
	uint16 faceIndex;
};

class GMeshGroup {
public:
	GMeshGroup();
	GMeshGroup(const GMeshGroup &source);
	~GMeshGroup();

	void init();
	void freeData();
	void initDiff(uint32 *diff);
	void persistGroup(Persist *persist, const char *name, const uint32 *diff);
	bool intersectRay(const Vec3 *origin, const Vec3 *direction, float *distance, Vec3 *hit, const Matrix4x3 *matrix);
	bool read(GStream *stream, const Matrix4x3 *matrix);
	bool write(GOutputStream *stream);
	void collectTriangles(BoundaryMesh *boundaryMesh, const Matrix4x3 *matrix);
	void setVertices(const Vec3 *source, int32 first, int32 count);
	void getVertices(Vec3 *destination, int32 first, int32 count);
	void buildSmoothingLists(GMesh **meshes, int32 meshCount, int32 meshIndex, int32 groupIndex);
	bool readSmoothingLists(GStream *stream);
	bool writeSmoothingLists(GOutputStream *stream);
	int32 findFacesAtPosition(const Vec3 *position, GFaceRef *out, int32 maxOut, uint8 meshIndex, uint8 groupIndex);
	void flagLongEdges(const Matrix4x3 *matrix);
	void computeFaceNormals();
	void computeSmoothedNormals(GMesh **meshes, int32 meshCount);
	void draw(const Matrix4x3 *modelView, int32 clipFlags);
	void buildLodKeys(float error, int32 levels, const Matrix4x3 *worldMatrix);
	uint16 *getShadowOutline(const Matrix4x3 *matrix, Vec2 *out2D, int32 maxVertices, int32 *vertexCount, int32 *faceCount);

	GTexture *getTexture() const { return _texture; }
	uint32 getFlags() const { return _flags; }
	void setFlags(uint32 flags) { _flags = flags; }
	uint16 getVertexCount() const { return _vertexCount; }
	uint16 getFaceCount() const { return _faceCount; }
	int32 getLodKeyCount() const { return _lodKeyCount; }
	Vec3 *getVertexArray() const { return _vertices; }
	void setTexture(GTexture *texture) { _texture = texture; }

private:
	friend class GMesh;
	friend class ActorWalker;
	friend class Primitive;

	GMeshGroup &operator=(const GMeshGroup &source);

	GTexture *_texture;
	uint32 _color;
	uint32 _flags;
	Vec3 *_vertices;
	Vec3 *_transformedVertices;
	Vec3 *_normals;
	Vec3 *_faceNormals;
	Vec2 *_uvs;
	uint16 *_faces;
	GLodKey **_lodKeys;
	int32 _lodKeyCount;
	uint16 _vertexCount;
	uint16 _faceCount;
	GFaceRef **_vertexFaceLists;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_MESH_GROUP_H
