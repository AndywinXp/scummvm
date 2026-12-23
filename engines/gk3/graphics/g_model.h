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

#ifndef GK3_GRAPHICS_G_MODEL_H
#define GK3_GRAPHICS_G_MODEL_H

#include "common/scummsys.h"

#include "gk3/base/matrix4x3.h"
#include "gk3/base/rect.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_resource.h"

namespace Gk3 {

class BoundaryMesh;
class GMesh;
class GMeshGroup;
class GModelAction;
class GOutputStream;
class GStream;
class ModelDiffs;

class GModel : public GResource {
public:
	GModel(const char *name, int type);
	GModel(GModel *source, const char *name);
	GModel(void *unused, const char *name, int type);
	~GModel() override;

	virtual GModel *clone(const char *name);
	virtual void setLightColor(const Vec3 *color);
	virtual bool intersectRay(const Vec3 *start, const Vec3 *end, float *maxDistance, Vec3 *hit);
	virtual void draw(Rect *outRect);

	const char *getTypeName() override;
	int load() override;
	int unload() override;
	int lock() override;
	int unlock() override;
	void serializeFields(Persist *persist) override;

	void setAutoSmoothing(bool enable);
	virtual void setVisible(bool visible);
	void setShadowEnabled(bool enable);
	void buildDiffs(ModelDiffs *diffs);
	void serializeDiffs(Persist *persist, const ModelDiffs *diffs);
	bool save(const char *name, bool useName);
	void loadFromStream(GStream *stream, const char *name);
	bool write(GOutputStream *stream);
	void buildSmoothingLists();
	void buildLodKeys(float distance, int32 count);
	void resetFrameFlags();
	void setShadowTexture(int texture);
	void setGroupTexture(int mesh, int group, int texture);
	void setTransform(const Matrix4x3 *matrix, int mesh);
	void setMeshGroupVertices(int mesh, int group, const Vec3 *source, int32 first, int32 count);
	void setLodDistance(float distance);
	bool isVisible();
	int32 getFaceCount();
	void appendPolygons(BoundaryMesh *boundaryMesh);
	int32 getMeshGroupCount(int mesh);
	GMeshGroup *getMeshGroup(int mesh, int group);
	int32 getMeshGroupVertexCount(int mesh, int group);
	void getMeshGroupVertices(int mesh, int group, Vec3 *destination, int32 first, int32 count, bool transform);
	void getTransform(Matrix4x3 *destination, int mesh);
	Matrix4x3 *getTransformPtr(int mesh);
	BoundingBox *getBounds();
	Vec3 *getForwardCenter();
	float getLodDistance();
	bool hasLodKeys();
	bool findGroupWithFlag4(int mesh, int *outGroup, int32 *outCount);
	bool findForwardVertex(int mesh, int *outGroup, int *outVertex);
	bool findVertexInDirection(int mesh, const Vec3 *direction, int *outGroup, int *outVertex);
	void read(GStream *stream, const char *name);
	void applyCameraYawAboutCenter();
	void drawShadow(Rect *outRect);

	uint32 getFlags() const { return _flags; }
	uint32 getDirtyFlags() const { return _dirtyFlags; }
	void setDirtyFlags(uint32 flags) { _dirtyFlags = flags; }
	int getType() const { return _type; }
	int32 getMeshCount() const { return _meshCount; }
	GMesh *getMesh(int32 index) const { return _meshes[index]; }
	GModelAction *getAppliedAction() const { return _appliedAction; }
	int getShadowTexture() const { return _shadowTexture; }
	const Vec3 *getShadowPos() const { return &_shadowPos; }
	const Vec3 *getLightColor() const { return &_lightColor; }
	float getAmbientRange() const { return _ambientRange; }
	float getSwAmbientRange() const { return _swAmbientRange; }

protected:
	friend class GAnim;
	friend class GMesh;
	friend class GModelAction;
	friend class GModelX;
	friend class GMorph;
	friend class Generics;
	friend class ModelObject;
	friend class Primitive;
	friend class Gk3Engine;

	void initMembers();

	uint32 _flags;
	int _shadowTexture;
	Vec3 _shadowPos;
	float _lodDistance;
	float _ambientRange;
	float _swAmbientRange;
	Vec3 _lightColor;
	Matrix4x3 _transform;
	Vec3 _forwardCenter;
	GMesh **_meshes;
	int32 _meshCount;
	int _type;
	GModelAction *_appliedAction;
	uint32 _dirtyFlags;
	BoundingBox _bounds;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_MODEL_H
