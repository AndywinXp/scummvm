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

#ifndef GK3_GRAPHICS_G_MESH_H
#define GK3_GRAPHICS_G_MESH_H

#include "common/scummsys.h"

#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/bounding_box.h"

namespace Gk3 {

class BoundaryMesh;
class GMeshGroup;
class GModel;
class GOutputStream;
class GStream;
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

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_MESH_H
