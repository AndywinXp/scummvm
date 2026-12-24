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

#ifndef GK3_GRAPHICS_G_SCENE_H
#define GK3_GRAPHICS_G_SCENE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/graphics/resource.h"

namespace Gk3 {

class GConfigFile;
class GTexture;
struct BspPolygon;

typedef int (*GSceneModelCallback)(const Common::String *name, int visible, void *argument);

struct GSceneSurface {
	GTexture *texture = nullptr;
	float lightMapU0 = 0.0f;
	float lightMapV0 = 0.0f;
	float lightMapUScale = 0.0f;
	float lightMapVScale = 0.0f;
	uint32 detailDistance = 0;
	uint16 modelIndex = 0;
	uint16 flags = 0;
	uint16 lightMapWidth = 0;
	uint16 lightMapHeight = 0;
};

struct BspNode {
	uint16 frontChild = 0;
	uint16 backChild = 0;
	uint16 plane = 0;
	uint16 frontPolygonStart = 0;
	uint16 backPolygonStart = 0;
	uint16 frontPolygonCount = 0;
	uint16 backPolygonCount = 0;
	uint16 reserved = 0;
};

struct BspPolygon {
	uint16 firstIndex = 0;
	uint16 reserved = 0;
	uint16 vertexCount = 0;
	uint16 surface = 0;
};

struct BspNodeInfo {
	Vec3 center;
	float radius = 0.0f;
};

class GScene : public GResource {
public:
	GScene(const char *name, const char *lightMapName);
	GScene(void *unused, const char *name);
	~GScene() override;

	int load() override;
	int unload() override;
	int lock() override;
	int unlock() override;
	void serializeFields(Persist *persist) override;
	const char *getTypeName() override;

	virtual void resetFields();
	virtual void allocateArrays();
	virtual void render(int argument) = 0;
	virtual void rebuildSurfaces();
	virtual void uploadLightmaps();
	virtual void reload();
	virtual void invalidateTexture(GTexture *texture) = 0;
	virtual void onSurfaceChanged(uint32 surfaceIndex) = 0;
	virtual int loadExtraData(int file);
	virtual void drawSkyboxFace(int face, GVertex *vertices, int32 count) = 0;

	int setModelVisible(const char *name, int visible);
	void setAllModelsVisible(int visible);
	void enableSurfFlags(const char *name, int flags, int enable);
	void setModelTexture(const char *name, GTexture *texture, bool unlockOld);
	void setLightMapName(const char *name);
	void setChromeTexture(const char *name);
	void setSkyboxFace(int face, const char *name);
	bool hasModel(const char *name);
	int isModelVisible(const char *name);
	int forEachModel(GSceneModelCallback callback, void *argument);
	BoundingBox *getModelBounds(BoundingBox *out, const char *name);
	int pickScreenPoint(const Point *point, char *outModelName, char *outTextureName, int32 nameSize, Vec3 *outPoint);
	int traceRay(const Vec3 *start, const Vec3 *end, char *outModelName, int32 nameSize, Vec3 *outPoint, const char *modelName, uint32 *outTexel, int32 *outLightColor, char *outTextureName);
	int findModel(const char *name);
	int intersectPolygon(const Vec3 *point, const BspPolygon *polygon, const Plane *plane, uint32 *outTexel, int32 *outLightColor, int32 nameSize, char *outTextureName);
	void drawSkybox();
	int pickSkybox(const Vec3 *direction, char *outName, int32 outNameSize, uint32 *outColor, char *outBitmapName);

	const Common::Array<Common::String> &getModelNames() const { return _modelNames; }

	static bool needsSplitSkybox();
	static GTexture *findResource(const char *name, const char *extension, int flags);

protected:
	static Vec3 halfSum(const Vec3 &first, const Vec3 &second);
	static void setQuad(GVertex *quad, const Vec3 &first, const Vec3 &second, const Vec3 &third, const Vec3 &fourth);

	void syncNameString();
	GTexture *loadLightMapSet(const char *name);
	int readSurfaces(int file);
	void lockResources();
	void unlockResources();
	void applyLockToResources(bool lock);
	void releaseSkybox();

	Common::String _lightMapName;
	Common::Array<byte> _modelVis;
	Common::Array<Common::String> _modelNames;
	GTexture *_lightMapSet = nullptr;
	GTexture *_chromeTexture = nullptr;
	GTexture *_skybox[24] = {};
	int _skyboxMask[6];
	float _azimuth = 0.0f;
	int _skyboxSplit = 0;
	Vec3 *_vertices = nullptr;
	Vec3 *_viewVertices = nullptr;
	Vec2 *_uvs = nullptr;
	uint16 *_polygonVertexIndices = nullptr;
	uint16 *_polygonUvIndices = nullptr;
	GSceneSurface *_surfaces = nullptr;
	Plane *_planes = nullptr;
	BspNode *_nodes = nullptr;
	BspPolygon *_polygons = nullptr;
	BspNodeInfo *_nodeInfo = nullptr;
	int _rootNode = 0;
	int _fileVersion;
	GConfigFile *_sceneConfig = nullptr;
	int32 _modelCount = 0;
	int32 _vertexCount = 0;
	int32 _uvCount = 0;
	int32 _polygonVertexIndexCount = 0;
	int32 _polygonUvIndexCount = 0;
	int32 _surfaceCount = 0;
	int32 _planeCount = 0;
	int32 _nodeCount = 0;
	int32 _polygonCount = 0;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_SCENE_H
