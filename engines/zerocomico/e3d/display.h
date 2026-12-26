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

#ifndef ZEROCOMICO_E3D_DISPLAY_H
#define ZEROCOMICO_E3D_DISPLAY_H

#include "common/rect.h"
#include "common/scummsys.h"
#include "graphics/pixelformat.h"

#include "zerocomico/e3d/material.h"
#include "zerocomico/e3d/scene.h"

namespace ZeroComico {
namespace E3d {

class E3dApi;
class HwDevice;
class HwDeviceFactory;
class HwTexture;
class RenderInterface;
class RenderInterfaceBase;
class DisplayDevice;
class DisplayDriver;
struct HwVertex;
struct HwDriverDesc;
struct HwRenderDeviceDesc;
struct TexelFormat;

enum DisplayFlags {
	kDisplayFullscreen = 1,
	kDisplayStereo = 2,
	kDisplayDepthBuffer = 4,
	kDisplayWindowed = 8
};

enum WindowMessage {
	kMessageCreate = 1,
	kMessageDestroy = 2,
	kMessageMove = 3,
	kMessageActivate = 6,
	kMessageClose = 0x10,
	kMessageActivateApplication = 0x1C,
	kMessageSetCursor = 0x20,
	kMessageKeyDown = 0x100,
	kMessageChar = 0x102,
	kMessageMouseMove = 0x200,
	kMessageLeftDown = 0x201,
	kMessageLeftUp = 0x202,
	kMessageRightDown = 0x204,
	kMessageRightUp = 0x205
};

enum HwRendererKind {
	kHwRendererSoftware = 0,
	kHwRendererHardware = 1,
	kHwRendererHardwareTnl = 2,
	kHwRendererReference = 3
};

struct DisplayBlock {
	uint32 magic;
	int flags;
	void *drawObject;
	void *primarySurface;
	void *backSurface;

	DisplayBlock();
};

class DisplayBase {
public:
	E3dApi *_api;
	int32 _width;
	int32 _height;
	int32 _pitch;
	PixelFormat _format;
	int _windowed;
	int _closeFlag;
	int _paletteSet;
	void *_lockedSurface;
	int _originOffset;
	void *_window;
	DisplayBlock _block;

	DisplayBase();

	virtual ~DisplayBase() {}

	static Graphics::PixelFormat toGraphicsFormat(const PixelFormat &format);

	virtual DisplayBase *stubReturnThis();
	virtual int setPosition(int x, int y);
	virtual int present(int flag);
	virtual int blitRect(const uint8 *source, int sourcePitch, int x, int y, int rectWidth, int rectHeight);
	virtual int clear();
	virtual void *getFramework(int index);
	virtual uint8 *lock(int flag);
	virtual int unlock(int flag);
	virtual void *getObject(int index);
	virtual int close();
};

class DisplayEx : public DisplayBase {
public:
	int setPosition(int x, int y) override;
	int present(int flag) override;
	void *getFramework(int index) override;
	uint8 *lock(int flag) override;
	int unlock(int flag) override;
	void *getObject(int index) override;
	int close() override;
};

struct VideoMode {
	int32 valid = 0;
	int32 index = 0;
	int32 width = 0;
	int32 height = 0;
	int32 refreshRate = 0;
	PixelFormat format;
};

struct VideoModeTable {
	int32 count = 0;
	VideoMode *modes = nullptr;
};

struct DisplayModeRecord {
	uint32 height = 0;
	uint32 width = 0;
	uint32 refreshRate = 0;
	uint32 bitsPerPixel = 0;
	uint32 caps2 = 0;
	uint32 pixelFormat[8] = {};
};

struct AdapterRecord {
	char name[40] = {};
	int32 rendererKind = 0;
	int32 driverIndex = 0;
	int32 renderDeviceIndex = 0;
	uint32 renderBitDepths = 0;
	int hardwareRaster = 0;
	int hardwareTransform = 0;
	bool primaryDriver = false;
	DisplayModeRecord defaultMode;
	int isDefaultDevice = 0;
	DisplayModeRecord *modes = nullptr;
	uint32 modeCount = 0;
	int defaultModeIndex = 0;
	int windowedPrimary = 0;
	int stereoCapable = 0;
};

struct DeviceRecord {
	char name[256] = {};
	RenderInterfaceBase *renderInterface = nullptr;
	int deviceIndex = 0;
	int32 modeCount = 0;
	char **modeStrings = nullptr;
};

struct DeviceRegistryEntry {
	ListNode node;
	char name[512] = {};
	RenderInterfaceBase *renderInterface = nullptr;
	int32 deviceIndex = 0;
};

struct RenderGlobals {
	HwVertex *vertexBuffer;
	uint8 *vertexBufferS;
	uint8 *triangleBuffer;
	int32 vertexCapacity;
	int32 triangleCapacity;
	int32 vertexWriteIndex;
	uint8 *vertexPointerTable[12];
	uint8 *vertexPointerTableS[12];
	uint8 triangleScratchVertices[384];
	uint8 triangleScratchVerticesS[816];
	RenderInterface *lastRenderInterface;
	RenderInterface *materialDefineInterface;
	int32 renderInterfaceCount;
	DeviceRecord deviceRecords[16];
	int32 deviceCount;
	bool devicesEnumerated;
	float depthScanExtent[2];
	float depthScanReciprocal[2];
	RenderStateCache stateCache;
	int32 textureWidthLimit;
	int32 textureHeightLimit;
	float clipFront;
	float specialClipFront;
	bool viewportInitialized;
	uint16 triangleSortCounts[4096];

	RenderGlobals();
};

typedef int32 (*DeviceFilterFn)();

class DisplayDevice {
public:
	E3dApi *_api;
	void *_window;
	int _fullscreen;
	int _stereo;
	int32 _width;
	int32 _height;
	Common::Rect _viewRect;
	void *_drawObject;
	void *_renderObject;
	HwDevice *_renderDevice;
	void *_primarySurface;
	void *_backSurface;
	void *_rightSurface;
	void *_depthSurface;
	uint8 _primaryToken;
	int _depthMemoryFlag;
	int _depthKind;
	uint32 _textureCapsFlags;
	int32 _minTextureWidth;
	int32 _minTextureHeight;
	int32 _maxTextureWidth;
	int32 _maxTextureHeight;
	uint16 _maxTextureBlendStages;
	float _worldMatrix[16];
	float _viewMatrix[16];
	float _projectionMatrix[16];
	int32 _viewportX;
	int32 _viewportY;
	int32 _viewportWidth;
	int32 _viewportHeight;

	DisplayDevice(E3dApi *apiPointer);

	int release();
	int init(void *windowHandle, const AdapterRecord *adapter, DisplayModeRecord *mode, int flag);
	int create(const AdapterRecord *adapter, DisplayModeRecord *mode, int flag);
	int createDevice(const AdapterRecord *adapter, char flag);
	int createFullscreenSurfaces(DisplayModeRecord *mode);
	int createWindowedSurfaces();
	int createRenderDevice(const AdapterRecord *adapter);
	int createDepthBuffer(const AdapterRecord *adapter);
	int restoreAllSurfaces();
	int setViewRect(int x, int y);
	int resize(int newWidth, int newHeight);
	int present();
	void setTransform(int state, const float *matrix);
};

class DeviceList {
public:
	E3dApi *_api;
	List _registry;
	List _records;
	int32 _renderDeviceCount;
	int32 _deviceModeCount;
	AdapterRecord *_deviceModeTable;
	int _selectedDeviceIndex;
	RenderInterfaceBase *_selectedRenderInterface;
	int32 _renderDevicesSeen;
	DeviceFilterFn _enumerateCallback;
	AdapterRecord _adapters[20];
	DeviceRecord _deviceRecordTable[64];
	char *_deviceNames[65];

	DeviceList();

	int registerDevices(RenderInterfaceBase *renderInterface);
	DeviceRecord *getRecords(int *count);
	char **getNames(int *count);
	RenderInterfaceBase *selectByName(char *name, int flag);
	int enumerate();
	char selectByName(char *name);
	DisplayModeRecord *findMode(int width, int height, int bits);
	static int compareModes(const void *left, const void *right);
	int32 enumerateDevices(DeviceFilterFn callback);
	int deviceCallback(int driverIndex);
	int modeCallback(const DisplayModeRecord *description, DisplayModeRecord **modes, uint32 *modeCount);
	int renderDeviceCallback(int driverIndex, int renderDeviceIndex, const HwDriverDesc *driver, const HwRenderDeviceDesc *device, const DisplayModeRecord *modeArray, uint32 modeArrayCount);
	int freeModeArrays();
	AdapterRecord *getDevices(AdapterRecord **devices, int *count);
	int chooseDefaultDevice(AdapterRecord **chosen, char flag);
	static int32 stubReturnZero();
};

class DisplayDriver {
public:
	E3dApi *_api;
	int _kind;

	DisplayDriver(E3dApi *apiPointer, const char *driverString);

	int parseDriverString(const char *driverString);
	VideoModeTable *queryModes(int width, int height, const PixelFormat *format);
	DisplayBase *openFullscreenFromRecord(const VideoMode *record);
	DisplayBase *openFullscreen(int width, int height, int bits);
	DisplayBase *openWindowFromRecord(int x, int y, const PixelFormat *format);
	DisplayBase *openWindow(int x, int y, int width, int height);
};

class DisplayFramework {
public:
	E3dApi *_api;
	RenderGlobals _renderGlobals;
	HwDeviceFactory *_hwDeviceFactory;
	uint32 _frameworkFlags;
	void *_predefinedWindow;
	void *_displayWindow;
	Common::Rect _windowRect;
	int32 (DisplayFramework::*displayReleaseFunction)();
	int _legacyDisplayFlags;
	int _backBufferCount;
	int _activeDisplayObject;
	int _applicationActive;
	DisplayBase *_lastOpenedDisplay;
	void (*_windowMessageHook)(void *window, uint32 message, int parameter, uint32 extra);

	DisplayFramework();

	int convertPixelFormat(const uint32 *source, PixelFormat *destination);
	HwTexture *createTextureSurface(int width, int height, const uint32 *descriptor, int flag);
	uint8 *lockSurface(HwTexture *surface, int flag);
	void unlockSurface(HwTexture *surface);
	int getSurfaceDesc(HwTexture *surface, TexelFormat *texelFormat, int *width, int *height, int *pitch, uint32 *descriptor);
	int32 shutdownEx();
	VideoModeTable *getVideoModesEx(int width, int height, const PixelFormat *format);
	int getSurfaceInfoEx(void *surface, PixelFormat *format, int *width, int *height, int *pitch);
	int32 windowProc(void *window, uint32 message, int parameter, uint32 extra);
	int openDeviceWindow(int x, int y, int width, int height, int flag);
	DisplayBase *createDisplayEx(int x, int y, int width, int height, int bits);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
