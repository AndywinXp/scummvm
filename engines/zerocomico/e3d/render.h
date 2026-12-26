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

#ifndef ZEROCOMICO_E3D_RENDER_H
#define ZEROCOMICO_E3D_RENDER_H

#include "common/scummsys.h"

#include "zerocomico/e3d/camera_light.h"
#include "zerocomico/e3d/display.h"
#include "zerocomico/e3d/material.h"
#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/mesh.h"
#include "zerocomico/e3d/scene.h"

namespace ZeroComico {
namespace E3d {

class RenderInterface;

enum HwRenderState {
	kHwStateAntialias = 2,
	kHwStateTexturePerspective = 4,
	kHwStateZEnable = 7,
	kHwStateFillMode = 8,
	kHwStateShadeMode = 9,
	kHwStateZWriteEnable = 14,
	kHwStateAlphaTestEnable = 15,
	kHwStateSrcBlend = 19,
	kHwStateDestBlend = 20,
	kHwStateCullMode = 22,
	kHwStateZFunc = 23,
	kHwStateAlphaRef = 24,
	kHwStateAlphaFunc = 25,
	kHwStateAlphaBlendEnable = 27,
	kHwStateFogEnable = 28,
	kHwStateSpecularEnable = 29,
	kHwStateFogColor = 34,
	kHwStateFogTableMode = 35,
	kHwStateFogStart = 36,
	kHwStateFogEnd = 37,
	kHwStateFogDensity = 38,
	kHwStateColorKeyEnable = 41,
	kHwStateClipping = 136,
	kHwStateLighting = 137,
	kHwStateExtents = 138
};

enum HwStageState {
	kHwStageColorOp = 1,
	kHwStageColorArg1 = 2,
	kHwStageColorArg2 = 3,
	kHwStageAlphaOp = 4,
	kHwStageAlphaArg1 = 5,
	kHwStageAlphaArg2 = 6,
	kHwStageAddress = 12,
	kHwStageMagFilter = 16,
	kHwStageMinFilter = 17
};

enum HwTransformState {
	kHwTransformWorld = 1,
	kHwTransformView = 2,
	kHwTransformProjection = 3
};

enum HwPrimitiveType {
	kHwTriangleList = 4
};

struct HwVertex {
	float x;
	float y;
	float z;
	float rhw;
	uint32 diffuse;
	uint32 specular;
	float u;
	float v;
};

struct HwScreenVertex {
	float x;
	float y;
	float z;
	float rhw;
};

struct HwDeviceDesc {
	bool hardwareDesc;
	int32 minTextureWidth;
	int32 minTextureHeight;
	int32 maxTextureWidth;
	int32 maxTextureHeight;
	uint32 maxTextureBlendStages;
	uint32 videoMemoryBytes;
	uint32 rasterCaps;
	uint32 textureCaps;
	uint32 textureAddressCaps;
};

struct HwDriverDesc {
	char name[40];
	char description[256];
	bool primary;
	bool windowedCapable;
};

struct HwRenderDeviceDesc {
	char name[128];
	int32 kind;
	bool hardwareRaster;
	bool hardwareTransform;
	uint32 renderBitDepths;
};

class HwTexture {
public:
	int32 width;
	int32 height;
	int32 pitch;
	uint32 pixelFormat[8];

	virtual ~HwTexture() {}

	virtual uint8 *lock(bool readOnly) = 0;
	virtual void unlock() = 0;
	virtual void setColorKey(uint32 low, uint32 high) = 0;
};

class HwDevice {
public:
	virtual ~HwDevice() {}

	virtual void getDeviceDesc(HwDeviceDesc *description) = 0;
	virtual bool isReady() = 0;
	virtual bool bindWindow(void *window, bool fullscreen, bool fpuSetup) = 0;
	virtual int32 getDisplayBits() = 0;
	virtual bool setDisplayMode(int32 width, int32 height, int32 bits, int32 refreshRate, bool standardMode) = 0;
	virtual bool createSurfaces(int32 width, int32 height, bool fullscreen, bool stereo) = 0;
	virtual void getBackBufferInfo(int32 *width, int32 *height, int32 *pitch, uint32 *descriptor) = 0;
	virtual bool createDepthBuffer(int32 bitsPerPixel, bool videoMemory, bool stereo) = 0;
	virtual uint8 *lockSurface(bool primary, bool readOnly, int32 *pitch) = 0;
	virtual void unlockSurface(bool primary) = 0;
	virtual void discardBackBuffer() {}
	virtual void setWindowSize(int32 width, int32 height) {}
	virtual void getWindowOrigin(int32 *x, int32 *y) {
		*x = 0;
		*y = 0;
	}
	virtual void getViewSize(int32 *width, int32 *height) {
		*width = 0;
		*height = 0;
	}
	virtual int32 present(const int32 *destinationRect, bool fullscreen, bool stereo) = 0;
	virtual void restoreSurfaces() = 0;
	virtual int32 getTextureFormatCount() = 0;
	virtual void getTextureFormat(int32 index, uint32 *descriptor) = 0;
	virtual HwTexture *createTexture(int32 width, int32 height, const uint32 *descriptor, int32 flag) = 0;
	virtual bool queryVideoMemory(int32 *total, int32 *available) = 0;
	virtual int32 beginScene() = 0;
	virtual int32 endScene() = 0;
	virtual int32 setViewport(int32 x, int32 y, int32 width, int32 height) = 0;
	virtual int32 clear(const int32 *rect, bool color, bool depth, uint32 colorValue) = 0;
	virtual int32 setRenderState(uint32 state, uint32 value) = 0;
	virtual int32 setTextureStageState(int32 stage, int32 type, uint32 value) = 0;
	virtual int32 setTexture(int32 stage, HwTexture *texture) = 0;
	virtual int32 setMaterial(const float *material) = 0;
	virtual int32 setTransform(int32 state, const float *matrix) = 0;
	virtual int32 drawPrimitive(int32 primitiveType, const HwVertex *vertices, int32 vertexCount, uint32 flags) = 0;
	virtual int32 blitMemory(const int32 *destinationRect, const uint8 *source, const uint32 *sourceFormat, int32 sourceWidth, int32 sourceHeight, int32 sourcePitch, const int32 *sourceRect, int32 colorKey, bool wait) = 0;
};

class HwDeviceFactory {
public:
	virtual ~HwDeviceFactory() {}

	virtual int32 getDriverCount() = 0;
	virtual void getDriver(int32 index, HwDriverDesc *driver) = 0;
	virtual int32 getDriverModeCount(int32 driver) = 0;
	virtual void getDriverMode(int32 driver, int32 mode, DisplayModeRecord *record) = 0;
	virtual int32 getRenderDeviceCount(int32 driver) = 0;
	virtual void getRenderDevice(int32 driver, int32 index, HwRenderDeviceDesc *device) = 0;
	virtual HwDevice *createDevice(int32 driver, int32 renderDevice) = 0;
};

struct TexelFormat {
	PixelFormat format;
	uint32 rawFormat[8];
	TexelConversion *channelTables;
};

class RenderContext {
public:
	E3dApi *api;
	uint32 flags;
	int32 width;
	int32 height;
	int32 pitch;
	int field10;
	uint32 options;
	int doubleBuffer;
	uint32 clearColor;
	uint32 field20;
	float projScaleX;
	float invProjScaleX;
	float projScaleY;
	float invProjScaleY;
	float invFarDepth;
	float farDepth;
	float centerX;
	float centerY;
	int32 texelFormatCount;
	int field48;
	PixelFormat format;
	TexelFormat *texelFormats;
	int fieldB0;
	int fieldB4;
	uint32 rasterCaps;

	RenderContext(E3dApi *apiPointer);

	int parseOptions(const char *optionText);
	char clearDepth();
	int clearTarget();
	int chooseTexelFormat(char flag, TexelFormat *result);
	int clearViewport();
	static void setCurrent(E3dApi *api, RenderContext *context);
	static RenderContext *getCurrent(E3dApi *api);
	void release();
	void queryTexelFormats();
	int texelFormatCallback(const uint32 *description);
	int queryCaps(HwDevice *device);
	int setViewport(float x0, float y0, float x1, float y1);
};

class RenderTexture : public Texture {
public:
	RenderTexture();

	virtual void *lock(int flag);
	virtual void unlock(int flag);
	virtual void release();
	virtual Texture *clone(int flag);
	virtual void *copyHeader(void *destination);
	virtual int writePixels(uint8 *source, int a, int b, uint8 *palette, int c);
	virtual int readPixels(char *destination, int a, int b, uint8 *palette, int c);

	int applyColorKey();
	int createSurface(const uint32 *descriptor, int flag);
};

class RenderMaterial : public Material {
public:
	int fieldDC;
	int shadeMode;
	int blendEnable;
	int blendSrc;
	int blendDst;
	int zWrite;
	int zFunc;
	float surfaceMaterial[17];
	float colorTable[768];

	RenderMaterial();

	virtual int refresh();
	virtual int buildColorTable();
	virtual RenderTexture *createTexture(const char *textureName, const char *texturePath);
	virtual int release();
	virtual int copyTo(RenderMaterial *destination);

	void makeColorTable();
};

class RenderMesh : public Mesh {
public:
	HwScreenVertex *vertexBuffer;

	RenderMesh();
	virtual ~RenderMesh();

	virtual uint32 transformVertices(Scene *scene, Camera *camera);
	virtual int allocate(int newVertexCount, int newFaceCount, int newGroupCount);
};

class RenderCamera : public Camera {
public:
	virtual int applyDepthCue(Mesh *mesh);
};

class RenderInterfaceBase : public ObjectNode {
public:
	uint32 kind;
	uint32 flags;
	float field38;
	Camera *currentCamera;
	ObjectList list40;
	ObjectList materials;
	ObjectList pixmaps;
	float animationTime;
	NodeList *animatedTextures;
	List list;
	DisplayBase *openedDisplay;
	DisplayBase *display;
	int fieldA8;
	int fieldAC;

	RenderInterfaceBase();

	virtual Material *findMaterial(const char *materialName);
	virtual int emptySlot1(int a, int b, int c, int d);
	virtual int prepareCamera(Scene *scene, Camera *camera);
	virtual int transformMeshes(Scene *scene, Camera *camera);
	virtual int lightMeshes(Scene *scene, Camera *camera);
	virtual int renderingPipeline(Scene *scene);
	virtual void updateAnimation(int a, float time);
	virtual void copyState(const RenderInterfaceBase *state);
	virtual int endDefineMaterials(Scene *scene);
	virtual int prepare(Scene *scene);
	virtual int testFlag(int flag);
	virtual int setState(int a, int b, int c, int d, int e);
	virtual int emptySlot12(int a, int b, int c, int d);
	virtual void slot13();
	virtual int emptySlot14(int a);
	virtual void present(int flag);
	virtual uint8 *lockBackBuffer(int flag);
	virtual int unlockBackBuffer(int flag);
	virtual int beginFrame();
	virtual void slot19();
	virtual int destroy();
	virtual DeviceRecord **queryDevices(int *count);
	virtual List *getDeviceName();
	virtual int selectDeviceByIndex(int index);
	virtual RenderInterfaceBase *returnThis(int a);
	virtual int selectDevice(const char *deviceName, int flag);
	virtual int queryVideoMemory(int *total, int *available, int flag);
	virtual Pixmap *createPixmap(int type);
	virtual Material *createMaterial();
	virtual Mesh *createMesh();
	virtual Camera *createCamera();
	virtual int attachDisplay(DisplayBase *newDisplay);
	virtual int emptySlot32(int a);
	virtual int emptySlot33(Texture *texture);
	virtual int emptySlot34(int a, int b, int c);
	virtual int emptySlot35(int a, int b, int c, int d);
	virtual int setupTexture(Scene *scene, RenderMaterial *material, RenderTexture *texture);
	virtual int initTexture(Scene *scene, RenderMaterial *material, RenderTexture *texture);
	virtual RenderTexture *findTexture(const char *textureName);
	virtual int stepScene(Scene *scene, float time, StepCallback callback0, int argument0, StepCallback callback1, int argument1, StepCallback callback2, int argument2, StepCallback callback3, int argument3);
	virtual int prepareView(Scene *scene, Camera *camera, int viewFlags);
	virtual int renderPass(Scene *scene, int pass);
	virtual int drawBackPixmaps(Scene *scene);
	virtual int drawFrontPixmaps(Scene *scene);
	virtual DisplayBase *openWindow(void *windowHandle, int x, int y, int width, int height, DisplayDriver *driver);
	virtual DisplayBase *openFullscreen(void *windowHandle, int width, int height, int bits, DisplayDriver *driver);

	static int compareMeshDepth(const void *a, const void *b);
};

class RenderInterface : public RenderInterfaceBase {
public:
	int fieldB0;
	int fieldB4;
	RenderContext context;
	int deviceIndex;
	float worldMatrix[16];

	RenderInterface(E3dApi *apiPointer, const char *optionText);
	~RenderInterface();

	virtual int prepareCamera(Scene *scene, Camera *camera);
	virtual int transformMeshes(Scene *scene, Camera *camera);
	virtual int renderingPipeline(Scene *scene);
	virtual int endDefineMaterials(Scene *scene);
	virtual int prepare(Scene *scene);
	virtual int setState(int a, int b, int c, int d, int e);
	virtual void present(int flag);
	virtual uint8 *lockBackBuffer(int flag);
	virtual int unlockBackBuffer(int flag);
	virtual int beginFrame();
	virtual int destroy();
	virtual DeviceRecord **queryDevices(int *count);
	virtual List *getDeviceName();
	virtual int selectDevice(const char *deviceName, int flag);
	virtual int queryVideoMemory(int *total, int *available, int flag);
	virtual Pixmap *createPixmap(int type);
	virtual Material *createMaterial();
	virtual Mesh *createMesh();
	virtual Camera *createCamera();
	virtual int attachDisplay(DisplayBase *newDisplay);
	virtual int initTexture(Scene *scene, RenderMaterial *material, RenderTexture *texture);
	virtual RenderTexture *findTexture(const char *textureName);
	virtual DisplayBase *openWindow(void *windowHandle, int x, int y, int width, int height, DisplayDriver *driver);
	virtual DisplayBase *openFullscreen(void *windowHandle, int width, int height, int bits, DisplayDriver *driver);

	static int setFog(HwDevice *device, uint32 fogStart, uint32 fogEnd, uint32 fogDensity, uint32 fogColor, int mode);
	static int defineMaterial(RenderInterface *renderInterface, Scene *scene, RenderMaterial *material);
	static uint32 buildModeStrings(DeviceRecord *record, const AdapterRecord *adapter);
	static int makeProjectionMatrix(float *out, int width, int height, float fieldOfView, float nearPlane, float farPlane, float aspect);
	static void fillSequence(uint8 **destination, uint8 *base, int count, int step);
	static void sortTrianglesByKey(E3dApi *api, int count, TriangleSortRecord **input, TriangleSortRecord **output);
	static bool processVertices(E3dApi *api, HwScreenVertex **buffer, const float *viewMatrix, const float *vertices, int32 vertexCount);
	static HwScreenVertex *lockVertexBuffer(HwScreenVertex *buffer);
	static int unlockVertexBuffer(HwScreenVertex *buffer);
	static int drawMeshFaces(Mesh *mesh, Material *material, int first, int count);
	static int drawParticleQuads(Mesh *mesh, Material *material, int first, int count);
};

class LegacyScreenMap : public Pixmap {
public:
	DisplayBase *display;

	LegacyScreenMap(E3dApi *apiPointer) : Pixmap(apiPointer), display(nullptr) {}

	virtual void *getBuffer(int frame, int flag);
	virtual bool unlock(int frame, int flag);
};

class ScreenMap : public Pixmap {
public:
	void *backBufferSurface;
	uint32 surfaceFormat[8];
	DisplayBase *display;

	ScreenMap(E3dApi *apiPointer) : Pixmap(apiPointer), backBufferSurface(nullptr), display(nullptr) {
		memset(surfaceFormat, 0, sizeof(surfaceFormat));
	}

	virtual bool resizeToDisplay(int displayWidth, int displayHeight, int displayPitch);
	virtual void *getBuffer(int frame, int flag);
	virtual bool unlock(int frame, int flag);

	static int blitSurface(void *destination, const uint32 *sourceFormat, int x0, int y0, int x1, int y1, const uint8 *source, int sourceWidth, int sourceHeight, int sourceX0, int sourceY0, int sourceX1, int sourceY1, int sourcePitch, int colorKey, char flag, int *result);
	static bool blitCopy(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitColorKey(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
