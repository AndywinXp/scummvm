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

#ifndef GK3_GRAPHICS_MESH_H
#define GK3_GRAPHICS_MESH_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/graphics/resource.h"

namespace Gk3 {

class BoundaryMesh;
class GAnim;
struct GLodFace;
class GMeshGroup;
class GModel;
class GOutputStream;
class GStream;
class GTexture;
struct GVertex;
class MeshDiffs;
class Persist;

class GMesh {
public:
	explicit GMesh(GModel *owner);
	GMesh(GMesh &source, GModel *owner);
	~GMesh();

	void lock();
	void unlock();
	void replaceGroupTexture(int group, int texture);
	int32 getGroupVertexCount(int group);
	int32 getFaceCount();
	void collectTriangles(BoundaryMesh *boundaryMesh);
	void setGroupVertices(int group, const Vec3 *source, int32 first, int32 count);
	void getGroupVertices(int group, Vec3 *destination, int32 first, int32 count, bool transform);
	void show(int group);
	void hide(int group);
	bool isVisible(int group);
	Vec3 *getGroupVertexArray(int group);
	void resetFrameFlags();
	bool read(GStream *stream);
	void initDiff(MeshDiffs *diffs);
	void persist(Persist *persist, const char *name, MeshDiffs *diffs);
	bool write(GOutputStream *stream);
	bool intersectRay(const Vec3 *origin, const Vec3 *direction, float *distance, Vec3 *hit);
	void buildLodKeys(float error, int32 levels);
	bool hasLodKeys();
	void computeBoundingBox(BoundingBox *box);
	void updateBoundingBox();
	void checkBoundingBox();
	BoundingBox *getBoundingBox();
	void updateTransformedVertices();
	void computeFaceNormals();
	void computeSmoothedNormals();
	void draw(const Matrix4x3 *modelMatrix, const Matrix4x3 *modelView);

	int32 getGroupCount() const { return _groupCount; }
	GMeshGroup *getGroup(int32 index) const { return _groups[index]; }
	const Matrix4x3 *getMatrix() const { return &_matrix; }

private:
	friend class AnimBlend;
	friend class AnimBlendEntry;
	friend class GModel;
	friend class GModelAction;
	friend class GMorph;
	friend class ActorWalker;

	void initMembers(GModel *owner);

	bool _locked;
	uint8 _flags;
	uint8 _totalFlags;
	Matrix4x3 _matrix;
	GModel *_owner;
	GMeshGroup **_groups;
	int32 _groupCount;
	BoundingBox _box;
	uint8 _animated;
};

class GQuadric {
public:
	GQuadric();
	GQuadric(float a, float b, float c, float d, float weightValue);

	GQuadric &operator+=(const GQuadric &other);
	GQuadric &operator*=(float scale);
	float evaluate(float x, float y, float z) const;

	static GQuadric sum(const GQuadric &first, const GQuadric &second);

	float q[10];
	float weight;
};

struct GLodVertex {
	GLodVertex() : boundary(false) {
		pos.x = 0.0f;
		pos.y = 0.0f;
		pos.z = 0.0f;
	}

	Vec3 pos;
	GQuadric quadric;
	bool boundary;
	Common::Array<GLodFace *> faces;
};

struct GLodFace {
	GLodFace *next = nullptr;
	GLodFace *prev = nullptr;
	GLodVertex *v[3] = {};
	Plane plane;
};

struct GLodEdge {
	void computeCost();

	GLodVertex *v1 = nullptr;
	GLodVertex *v2 = nullptr;
	float cost = 0.0f;
};

struct GLodEdgeNode {
	GLodEdgeNode *next = nullptr;
	GLodEdgeNode *prev = nullptr;
	GLodEdge edge;
};

class GLodBuilder {
public:
	GLodBuilder(const Vec3 *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount);
	~GLodBuilder();

	void initQuadrics();
	void buildEdges();
	bool hasEdge(const GLodVertex *first, const GLodVertex *second) const;
	bool collapseEdge(GLodEdgeNode *edge);
	void collapseEdgesBelow(float maxCost, Common::Array<uint32> *morphPairs);

	int32 getFaceCount() const { return _faceCount; }
	const GLodFace *getFaceHead() const { return _faceHead; }
	int32 getVertexIndex(const GLodVertex *vertex) const;

private:
	static void addEdgeConstraint(GLodVertex *first, GLodVertex *second);

	Common::Array<GLodVertex> _vertices;
	GLodFace *_faceHead;
	int32 _faceCount;
	GLodEdgeNode *_edgeHead;
	int32 _edgeCount;
};

class GLodKey {
public:
	GLodKey();
	GLodKey(const GLodKey &source);
	~GLodKey();

	bool read(GStream *stream);
	bool write(GOutputStream *stream);

	static void morphVertices(GLodKey *lodKey, GVertex *vertices, float t, int flags);

private:
	friend class GMeshGroup;

	GLodKey &operator=(const GLodKey &source);

	uint16 *_faces;
	int32 _faceCount;
	uint16 *_vertexMap;
	int32 _vertexCount;
	uint16 *_morphPairs;
	int32 _morphPairCount;
};

struct GFaceRef {
	uint8 meshIndex = 0;
	uint8 groupIndex = 0;
	uint16 faceIndex = 0;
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

class GMorph : public GResource {
public:
	GMorph(GAnim *anim, int32 targetFrame, int32 frameCount, const Matrix4x3 *transform);
	~GMorph() override;

	const char *getTypeName() override;
	int load() override;
	int unload() override;
	int lock() override;
	int unlock() override;

	void start(const Notify *notify);
	void finish(int notify);
	void advance(int32 delta);
	void updateVertices();

	int32 getCurrentFrame() const { return _currentFrame; }
	int32 getFrameCount() const { return _frameCount; }

private:
	friend class GAnim;
	friend class Gk3Engine;

	GAnim *_anim;
	int32 _targetFrame;
	Matrix4x3 _transform;
	bool _hasTransform;
	int32 _currentFrame;
	int32 _frameCount;
	int32 _elapsed;
	Notify _endNotify;
	int32 _frameRate;
	bool _playing;
	Common::Array<GModel *> _models;
	Matrix4x3 *_meshInverseTransforms;
	Vec3 **_groupVertices;
	Vec3 **_groupStartVertices;
	Vec3 **_groupEndVertices;
	int32 *_groupVertexCounts;
	int32 *_groupMeshIndices;
	int32 _meshCount;
	int32 _groupCount;
};

class GMorphList : public PtrArray {
public:
	explicit GMorphList(int32 growStep);
	~GMorphList() override;

	void deleteItem(void *item) override;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_MESH_H
