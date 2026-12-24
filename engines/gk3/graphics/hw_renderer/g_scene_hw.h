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

#ifndef GK3_GRAPHICS_HW_RENDERER_G_SCENE_HW_H
#define GK3_GRAPHICS_HW_RENDERER_G_SCENE_HW_H

#include "common/scummsys.h"

#include "gk3/base/math_types.h"
#include "gk3/graphics/g_scene.h"

namespace Gk3 {

class HwDeviceInfo;
class HwTexture;

struct GSceneSurfaceMesh {
	GSceneSurfaceMesh();
	~GSceneSurfaceMesh();

	Vec3 center;
	float radius;
	float unused16;
	float unused20;
	uint32 unused24;
	uint32 visitStamp;
	int32 vertexCount;
	int32 triangleCount;
	uint16 *indices;
};

class GSceneHW : public GScene {
public:
	GSceneHW(const char *name, const char *lightMapName);
	GSceneHW(void *unused, const char *name);
	~GSceneHW() override;

	int unload() override;
	void resetFields() override;
	void allocateArrays() override;
	int loadExtraData(int file) override;
	void render(int clear) override;
	void drawSkyboxFace(int face, GVertex *vertices, int32 count) override;
	void invalidateTexture(GTexture *texture) override;
	void onSurfaceChanged(uint32 surfaceIndex) override;
	void rebuildSurfaces() override;
	void uploadLightmaps() override;

	static void allocateBuffers();
	static void shrinkBuffers();
	static void freeBuffers();
	static int32 buildFrontFaceIndices(uint16 *outIndices, const GVertex *vertices, const uint16 *faces, int32 faceCount);

	static void applyRenderState(HwDeviceInfo *info, uint32 state, uint32 value);
	static void applyStageState(HwDeviceInfo *info, int32 stage, int32 type, uint32 value);
	static void loadShaderStates(HwDeviceInfo *info, int32 shader);
	static void bindTexture(HwDeviceInfo *info, int32 stage, HwTexture *texture);
	static void submitPrimitive(HwDeviceInfo *info, int32 primitiveType, const GVertex *vertices, int32 vertexCount, uint32 flags);
	static void submitIndexedPrimitive(HwDeviceInfo *info, int32 primitiveType, const GVertex *vertices, int32 vertexCount, const uint16 *indices, int32 indexCount, uint32 flags);
	static void setOpaqueBlendStates(HwDeviceInfo *info);
	static void setBlendStates(HwDeviceInfo *info, bool doubled);
	static void setVertexColors(GVertex *vertices, int32 count, uint32 color);

private:
	void collectVisibleSurfaces(uint32 node, uint32 clipFlags);
	void renderSurfaces();
	void drawOpaqueSurface(uint32 surfaceIndex);
	void drawWireOverlay(HwDeviceInfo *info, const GSceneSurfaceMesh *mesh, uint32 clipFlags);
	bool clipMeshTriangles(const GSceneSurfaceMesh *mesh, uint32 clipFlags);
	void drawLightmapFallback(HwDeviceInfo *info, GTexture *texture, uint32 surfaceIndex, GVertex *vertices, int32 count, const uint16 *indices, int32 indexCount, const GSceneSurfaceMesh *mesh);
	void drawTranslucentSurface(uint32 surfaceIndex);
	static uint32 crtRandom(uint32 *seed);
	static uint32 lightColor(uint32 pixel);

	GSceneSurfaceMesh **_surfaceMeshes;
	byte *_vertexTransformed;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_HW_RENDERER_G_SCENE_HW_H
