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

#ifndef GK3_GRAPHICS_HW_DEVICE_H
#define GK3_GRAPHICS_HW_DEVICE_H

#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"
#include "gk3/graphics/geometry_support.h"

namespace Gk3 {

class HwTexture;
struct HwTextureImage;

enum HwRenderStateType {
	kHwStateTexturePerspective = 4,
	kHwStateZEnable = 7,
	kHwStateShadeMode = 9,
	kHwStateZWriteEnable = 14,
	kHwStateAlphaTestEnable = 15,
	kHwStateSrcBlend = 19,
	kHwStateDestBlend = 20,
	kHwStateTextureMapBlend = 21,
	kHwStateCullMode = 22,
	kHwStateZFunc = 23,
	kHwStateAlphaRef = 24,
	kHwStateAlphaFunc = 25,
	kHwStateDitherEnable = 26,
	kHwStateAlphaBlendEnable = 27,
	kHwStateSpecularEnable = 29,
	kHwStateColorKeyEnable = 41,
	kHwStateZBias = 47,
	kHwStateWrap0 = 128,
	kHwStateWrap1 = 129,
	kHwStateWrap2 = 130
};

enum HwStageStateType {
	kHwStageColorOp = 1,
	kHwStageColorArg1 = 2,
	kHwStageColorArg2 = 3,
	kHwStageAlphaOp = 4,
	kHwStageAlphaArg1 = 5,
	kHwStageAlphaArg2 = 6,
	kHwStageTexCoordIndex = 11,
	kHwStageAddress = 12,
	kHwStageMagFilter = 16,
	kHwStageMinFilter = 17,
	kHwStageMipFilter = 18,
	kHwStageMipMapLodBias = 19,
	kHwStageMaxMipLevel = 20,
	kHwStageMaxAnisotropy = 21
};

enum HwPrimitiveType {
	kHwLineStrip = 3,
	kHwTriangleList = 4,
	kHwTriangleFan = 6
};

enum HwDrawFlags {
	kHwDoNotClip = 4,
	kHwDoNotUpdateExtents = 8
};

static const uint32 kHwVertexFormat = 0x244;

struct HwPixelFormat {
	uint32 flags = 0;
	uint32 bitCount = 0;
	uint32 redMask = 0;
	uint32 greenMask = 0;
	uint32 blueMask = 0;
	uint32 alphaMask = 0;
};

struct HwDeviceDesc {
	bool hardwareDesc = false;
	uint32 devCaps = 0;
	uint32 srcBlendCaps = 0;
	uint32 destBlendCaps = 0;
	uint32 textureCaps = 0;
	uint32 textureFilterCaps = 0;
	uint32 rasterCaps = 0;
	uint32 fvfCaps = 0;
	uint32 maxVertexCount = 0;
	uint32 maxTextureRepeat = 0;
	uint32 maxTextureAspectRatio = 0;
	uint32 maxAnisotropy = 0;
	int32 minTextureWidth = 0;
	int32 minTextureHeight = 0;
	int32 maxTextureWidth = 0;
	int32 maxTextureHeight = 0;
	float extentsAdjust = 0.0f;
	uint32 maxTextureBlendStages = 0;
	uint32 maxSimultaneousTextures = 0;
	uint32 videoMemoryBytes = 0;
	bool canLockDepth = false;
	bool canBlitDepth = false;
};

struct HwExtents {
	float minX = 0.0f;
	float maxX = 0.0f;
	float minY = 0.0f;
	float maxY = 0.0f;
	float minZ = 0.0f;
	float maxZ = 0.0f;
};

class HwDevice {
public:
	virtual ~HwDevice() {}

	virtual void getDeviceDesc(HwDeviceDesc *desc) = 0;
	virtual void getTextureFormats(HwPixelFormat *opaque, HwPixelFormat *maxAlpha, HwPixelFormat *minAlpha) = 0;

	virtual int32 beginScene() = 0;
	virtual int32 endScene() = 0;

	virtual int32 setRenderState(uint32 state, uint32 value) = 0;
	virtual int32 setTextureStageState(int32 stage, int32 type, uint32 value) = 0;
	virtual int32 setTexture(int32 stage, HwTexture *texture) = 0;
	virtual int32 validateDevice() = 0;

	virtual int32 drawPrimitive(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, uint32 flags) = 0;
	virtual int32 drawIndexedPrimitive(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, const uint16 *indices, int32 indexCount, uint32 flags) = 0;

	virtual int32 setClipExtents(const HwExtents *extents) = 0;
	virtual int32 getClipExtents(HwExtents *extents) = 0;

	virtual int32 setViewport(int32 width, int32 height) = 0;
	virtual void setWindowSize(int32 width, int32 height) {}
	virtual bool setGamma(float gamma) { return false; }
	virtual int32 clearDepth(const Rect *rect) = 0;

	virtual HwTexture *createTexture(const HwTextureImage *levels, int32 levelCount, int32 format, bool filtered) = 0;
	virtual void evictTextures() = 0;

	virtual void importViewport(const byte *pixels, int32 pitch, const Rect *rect) = 0;
	virtual void exportViewport(byte *pixels, int32 pitch, const Rect *rect) = 0;
	virtual void flushToBackBuffer(byte *pixels, int32 pitch, const Rect *rect) {}
	virtual void present(const byte *pixels, int32 pitch) {}

	virtual bool supportsComposition() { return false; }
	virtual bool createComposition(int32 logicalWidth, int32 logicalHeight, int32 rasterWidth, int32 rasterHeight) { return false; }
	virtual void clearSceneColor(const Rect *rect, byte red, byte green, byte blue) {}
	virtual void uploadUi(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, const Rect *rect) {}
	virtual void invalidateUiUpload() {}
	virtual void presentComposite() {}
	virtual bool resizeComposition(int32 rasterWidth, int32 rasterHeight) { return false; }
	virtual int32 getMaxCompositionSize() { return 0; }
	virtual bool isContextLost() const { return false; }
	virtual bool recoverContext() { return false; }
	virtual bool readComposite(byte *destination, int32 pitch, const Rect *rect, bool withCursor) { return false; }
	virtual bool readCompositeRaster(byte *destination, int32 pitch, const Rect *rect, bool withCursor) { return false; }
	virtual void bakeUiIntoScene(const Rect *rect) {}
	virtual void uploadCursor(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, int32 width, int32 height) {}
	virtual void setCursorPosition(float left, float top) {}
	virtual void hideCursor() {}
	virtual bool beginOffscreenScene(int32 width, int32 height) { return false; }
	virtual bool endOffscreenScene(byte *destination, int32 pitch, const Rect *rect) { return false; }
	virtual void getPresentOrigin(int32 *left, int32 *top) const {
		*left = 0;
		*top = 0;
	}
};

HwDevice *createHwDevice(int32 kind);

} // End of namespace Gk3

#endif // GK3_GRAPHICS_HW_DEVICE_H
