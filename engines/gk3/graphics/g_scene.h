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

#include "gk3/base/point.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/plane.h"

namespace Gk3 {

class GConfigFile;
class GTexture;
struct BspPolygon;

typedef int (*GSceneModelCallback)(const Common::String *name, int visible, void *argument);

struct GSceneSurface {
	GTexture *texture;
	float lightMapU0;
	float lightMapV0;
	float lightMapUScale;
	float lightMapVScale;
	uint32 detailDistance;
	uint16 modelIndex;
	uint16 flags;
	uint16 lightMapWidth;
	uint16 lightMapHeight;
};

struct BspNode {
	uint16 frontChild;
	uint16 backChild;
	uint16 plane;
	uint16 frontPolygonStart;
	uint16 backPolygonStart;
	uint16 frontPolygonCount;
	uint16 backPolygonCount;
	uint16 reserved;
};

struct BspPolygon {
	uint16 firstIndex;
	uint16 reserved;
	uint16 vertexCount;
	uint16 surface;
};

struct BspNodeInfo {
	Vec3 center;
	float radius;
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
	GTexture *_lightMapSet;
	GTexture *_chromeTexture;
	GTexture *_skybox[24];
	int _skyboxMask[6];
	float _azimuth;
	int _skyboxSplit;
	Vec3 *_vertices;
	Vec3 *_viewVertices;
	Vec2 *_uvs;
	uint16 *_polygonVertexIndices;
	uint16 *_polygonUvIndices;
	GSceneSurface *_surfaces;
	Plane *_planes;
	BspNode *_nodes;
	BspPolygon *_polygons;
	BspNodeInfo *_nodeInfo;
	int _rootNode;
	int _fileVersion;
	GConfigFile *_sceneConfig;
	int32 _modelCount;
	int32 _vertexCount;
	int32 _uvCount;
	int32 _polygonVertexIndexCount;
	int32 _polygonUvIndexCount;
	int32 _surfaceCount;
	int32 _planeCount;
	int32 _nodeCount;
	int32 _polygonCount;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_SCENE_H
