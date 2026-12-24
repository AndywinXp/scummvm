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

#ifndef GK3_GRAPHICS_MODEL_SUPPORT_H
#define GK3_GRAPHICS_MODEL_SUPPORT_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/graphics/geometry_support.h"

namespace Gk3 {

class Actor;
class GModel;
class GTexture;
class ModelObject;
class Persist;
class RectList;
class Viewport;

class MeshBackup {
public:
	MeshBackup() : transform(Matrix4x3::identity) {}

	Matrix4x3 transform;
	Common::Array<void *> savedMeshPointers;
	Common::Array<uint32> savedMeshValues;
};

class MeshDiffs {
public:
	MeshDiffs() : flags(0) {}

	bool persist(Persist *persist, const char *name);

	uint32 flags;
	Common::Array<uint32> groups;
};

class ModelDiffs {
public:
	ModelDiffs() : flags(0) {}

	bool persist(Persist *persist, const char *name);

	uint32 flags;
	Common::Array<MeshDiffs> meshes;
};

class ModelDirtyCollector {
public:
	ModelDirtyCollector(Viewport *viewport, RectList *clipRects, RectList *dirtyRects, bool incremental);

	void addModel(ModelObject *model);
	void addActor(Actor *actor);
	void addHandle(int handle, bool second);
	void finish();

private:
	Viewport *_viewport;
	uint32 _expiryFrame;
	int _currentPage;
	int _otherPage;
	RectList *_clipRects;
	RectList *_dirtyRects;
	bool _incremental;
	Common::Array<int> _handles;
};

struct ModelDrawState {
	ModelDrawState() : curModelShadeMode(0), meshLightingMode(0), modelLightColor(), modelAmbientRange(0.0f), meshBaseColor(), lightRayDirection(), lighting2x(false), wireframeColor(0), lodDistance(0.0f), lodLevel(0.0f), softMipLevel(0), currentTexture(nullptr), viewMatrix(), nearClipZ(0.0f) {}

	int32 curModelShadeMode;
	int32 meshLightingMode;
	Vec3 modelLightColor;
	float modelAmbientRange;
	Vec3 meshBaseColor;
	Vec3 lightRayDirection;
	bool lighting2x;
	uint32 wireframeColor;
	float lodDistance;
	float lodLevel;
	int32 softMipLevel;
	GTexture *currentTexture;
	Matrix4x3 viewMatrix;
	float nearClipZ;
	Common::Array<GVertex> scratchVertices;
	Common::Array<uint32> scratchColors;
};

class ModelGroup {
public:
	bool persist(Persist *persist, const char *objectName);

	Common::String name;
	Common::Array<Common::String> modelNames;
};

class ModelRectRecorder {
public:
	ModelRectRecorder(Viewport *viewport, RectList *clipRects, RectList *dirtyRects, bool incremental);

	void recordModel(ModelObject *model);
	void recordHandle(int handle);

private:
	Viewport *_viewport;
	uint32 _expiryFrame;
	int _currentPage;
	RectList *_clipRects;
	RectList *_dirtyRects;
	Rect _viewportRect;
	bool _incremental;
};

class ModelSpec {
public:
	ModelSpec();

	bool persist(Persist *persist, const char *name);
	bool preload();
	bool operator==(const ModelSpec &other) const;

	Common::String model;
	int noun;
	int type;
	int verb;
	bool hidden;
	bool fixedLight;
	Vec3 fullLight;
	float ambientRange;
	float swAmbientRange;
	bool shadow;
	Common::String shadowTexture;
	Common::String initAnim;
	Common::String gasFile;
};

typedef GModel *(*ModelCreator)(const char *name, int type, bool persistConstructor);

struct ModelTypeEntry {
	int type = 0;
	ModelCreator create = nullptr;
	void *extra = nullptr;
};

class ModelTypeRegistry {
public:
	ModelTypeRegistry();

	GModel *create(const char *name, int type, int persistConstructor);

	Common::Array<ModelTypeEntry> creators;
	bool hasDefaultType;
	int defaultType;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_MODEL_SUPPORT_H
