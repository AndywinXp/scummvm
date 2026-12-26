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

#ifndef ZEROCOMICO_E3D_HW_DEVICE_H
#define ZEROCOMICO_E3D_HW_DEVICE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "zerocomico/e3d/render.h"

namespace ZeroComico {
namespace E3d {

class HwDeviceBase;

enum HwBackEnd {
	kHwBackEndNone = 0,
	kHwBackEndTinyGl = 1,
	kHwBackEndOpenGl = 2
};

enum HwTexelKind {
	kHwTexelXrgb8888 = 0,
	kHwTexelArgb8888 = 1,
	kHwTexelRgb565 = 2,
	kHwTexelXrgb1555 = 3,
	kHwTexelArgb1555 = 4,
	kHwTexelArgb4444 = 5
};

enum HwFormatFlags {
	kHwFormatAlpha = 0x1,
	kHwFormatRgb = 0x40
};

enum HwResult {
	kHwOk = 0,
	kHwFailure = -1
};

enum HwExtraState {
	kHwStateWrapU = 5,
	kHwStateWrapV = 6,
	kHwStateTextureFactor = 60,
	kHwStateCount = 256
};

enum HwExtraStageState {
	kHwStageAddressU = 13,
	kHwStageAddressV = 14,
	kHwStageStateCount = 32,
	kHwStageCount = 2
};

enum HwLimits {
	kHwMaxTextureSize = 1024,
	kHwVideoMemory = 64 * 1024 * 1024
};

enum HwWarning {
	kHwWarnDropped = 1,
	kHwWarnWrap = 2,
	kHwWarnStageOp = 4,
	kHwWarnAlphaTest = 8,
	kHwWarnFog = 16,
	kHwWarnViewport = 32,
	kHwWarnBlend = 64,
	kHwWarnFill = 128,
	kHwWarnDivide = 256,
	kHwWarnClip = 512
};

enum HwCompare {
	kHwCompareNever = 1,
	kHwCompareLess = 2,
	kHwCompareEqual = 3,
	kHwCompareLessEqual = 4,
	kHwCompareGreater = 5,
	kHwCompareNotEqual = 6,
	kHwCompareGreaterEqual = 7,
	kHwCompareAlways = 8
};

enum HwBlend {
	kHwBlendZero = 1,
	kHwBlendOne = 2,
	kHwBlendSrcColor = 3,
	kHwBlendInvSrcColor = 4,
	kHwBlendSrcAlpha = 5,
	kHwBlendInvSrcAlpha = 6,
	kHwBlendDestAlpha = 7,
	kHwBlendInvDestAlpha = 8,
	kHwBlendDestColor = 9,
	kHwBlendInvDestColor = 10,
	kHwBlendSrcAlphaSaturate = 11
};

enum HwCull {
	kHwCullNone = 1,
	kHwCullClockwise = 2,
	kHwCullCounterClockwise = 3
};

enum HwFill {
	kHwFillPoint = 1,
	kHwFillWire = 2,
	kHwFillSolid = 3
};

enum HwAddress {
	kHwAddressWrap = 1,
	kHwAddressMirror = 2,
	kHwAddressClamp = 3,
	kHwAddressBorder = 4
};

enum HwFilter {
	kHwFilterPoint = 1,
	kHwFilterLinear = 2
};

enum HwStageOp {
	kHwOpDisable = 1,
	kHwOpSelectArg1 = 2,
	kHwOpSelectArg2 = 3,
	kHwOpModulate = 4,
	kHwOpModulate2x = 5,
	kHwOpModulate4x = 6,
	kHwOpAdd = 7,
	kHwOpAddSigned = 8,
	kHwOpAddSigned2x = 9,
	kHwOpSubtract = 10,
	kHwOpBlendDiffuseAlpha = 12,
	kHwOpBlendTextureAlpha = 13,
	kHwOpBlendFactorAlpha = 14,
	kHwOpBlendCurrentAlpha = 16
};

enum HwStageArgument {
	kHwArgDiffuse = 0,
	kHwArgCurrent = 1,
	kHwArgTexture = 2,
	kHwArgFactor = 3,
	kHwArgSpecular = 4,
	kHwArgMask = 0xF,
	kHwArgComplement = 0x10,
	kHwArgAlphaReplicate = 0x20
};

enum HwCombineFunction {
	kHwCombineReplace = 0,
	kHwCombineModulate = 1,
	kHwCombineAdd = 2,
	kHwCombineAddSigned = 3,
	kHwCombineSubtract = 4,
	kHwCombineInterpolate = 5
};

enum HwCombineSource {
	kHwSourceTexture = 0,
	kHwSourcePrimary = 1,
	kHwSourceConstant = 2
};

enum HwCombineOperand {
	kHwOperandColor = 0,
	kHwOperandOneMinusColor = 1,
	kHwOperandAlpha = 2,
	kHwOperandOneMinusAlpha = 3
};

struct HwPixelLayout {
	bool valid;
	int32 bits;
	int32 bytes;
	bool alpha;
	uint32 mask[4];
	int32 shift[4];
	int32 count[4];
	uint8 expand[4][256];

	HwPixelLayout();

	void set(const uint32 *descriptor);
	uint32 readPixel(const uint8 *pixel) const;
	void writePixel(uint8 *pixel, uint32 value) const;
	uint8 channel(uint32 value, int32 index) const;
	uint32 compose(uint8 red, uint8 green, uint8 blue, uint8 alphaValue) const;
	uint32 colorMask() const;
};

struct HwCombine {
	int32 function = 0;
	int32 source[3] = {};
	int32 operand[3] = {};
	int32 scale = 0;
	bool supported = false;
	bool usesTexture = false;
};

struct HwStagePlan {
	bool enabled = false;
	HwCombine color;
	HwCombine alpha;
	uint32 constant = 0;
};

struct HwAlphaTest {
	bool enabled = false;
	uint32 function = 0;
	uint32 reference = 0;
};

class HwTextureBase : public HwTexture {
public:
	HwTextureBase(HwDeviceBase *owner, int32 textureWidth, int32 textureHeight, const uint32 *descriptor);
	~HwTextureBase() override;

	uint8 *lock(bool readOnly) override;
	void unlock() override;
	void setColorKey(uint32 low, uint32 high) override;

	virtual void detach();

	uint32 getVersion() const { return _version; }
	bool hasColorKey() const { return _keyed; }
	const HwPixelLayout &getLayout() const { return _layout; }
	int32 getByteSize() const { return _width * _height * _layout.bytes; }
	void convertToRgba(uint8 *destination) const;

protected:
	HwDeviceBase *_device;
	HwPixelLayout _layout;
	Common::Array<uint8> _data;
	bool _keyed;
	uint32 _keyLow;
	uint32 _keyHigh;
	uint32 _version;
	bool _lockedForWrite;
};

class HwDeviceBase : public HwDevice {
public:
	HwDeviceBase();
	~HwDeviceBase() override;

	void getDeviceDesc(HwDeviceDesc *description) override;
	bool bindWindow(void *window, bool fullscreen, bool fpuSetup) override;
	int32 getDisplayBits() override;
	bool setDisplayMode(int32 width, int32 height, int32 bits, int32 refreshRate, bool standardMode) override;
	bool createSurfaces(int32 width, int32 height, bool fullscreen, bool stereo) override;
	void getBackBufferInfo(int32 *width, int32 *height, int32 *pitch, uint32 *descriptor) override;
	bool createDepthBuffer(int32 bitsPerPixel, bool videoMemory, bool stereo) override;
	void restoreSurfaces() override;
	int32 getTextureFormatCount() override;
	void getTextureFormat(int32 index, uint32 *descriptor) override;
	HwTexture *createTexture(int32 width, int32 height, const uint32 *descriptor, int32 flag) override;
	bool queryVideoMemory(int32 *total, int32 *available) override;
	int32 setViewport(int32 x, int32 y, int32 width, int32 height) override;
	int32 setRenderState(uint32 state, uint32 value) override;
	int32 setTextureStageState(int32 stage, int32 type, uint32 value) override;
	int32 setTexture(int32 stage, HwTexture *texture) override;
	int32 setMaterial(const float *material) override;
	int32 setTransform(int32 state, const float *matrix) override;
	int32 blitMemory(const int32 *destinationRect, const uint8 *source, const uint32 *sourceFormat, int32 sourceWidth, int32 sourceHeight, int32 sourcePitch, const int32 *sourceRect, int32 colorKey, bool wait) override;

	void unregisterTexture(HwTextureBase *texture);

	static void fillDescriptor(uint32 *descriptor, int32 kind);
	static float bitsToFloat(uint32 bits);

protected:
	virtual bool createBackBuffer(int32 width, int32 height) = 0;
	virtual HwTextureBase *newTexture(int32 width, int32 height, const uint32 *descriptor) = 0;
	virtual void projectionChanged();
	virtual uint32 getExtraRasterCaps() const;

	void setBackBuffer(const HwPixelLayout &layout, const uint32 *descriptor, int32 pitch);
	int32 buildTriangles(const HwVertex *vertices, int32 count);
	void describeStage(HwStagePlan *plan);
	void resolveAlphaTest(HwAlphaTest *test);
	bool isDepthTestActive() const;
	bool isDepthWriteActive() const;
	void describeCombine(bool alphaChannel, uint32 operation, uint32 argument1, uint32 argument2, HwCombine *combine);

	int32 _width;
	int32 _height;
	int32 _backPitch;
	bool _surfacesCreated;
	bool _depthBuffer;
	HwPixelLayout _backLayout;
	uint32 _backDescriptor[8];
	uint32 _renderState[kHwStateCount];
	uint32 _stageState[kHwStageCount][kHwStageStateCount];
	HwTextureBase *_texture;
	float _transforms[3][16];
	float _projectionScale;
	float _projectionOffset;
	bool _projectionKnown;
	Common::Array<HwTextureBase *> _textures;
	Common::Array<HwVertex> _triangles;
	bool _translucent;
	uint32 _warnings;
	int32 _textureBytes;
};

bool selectHwBackEnd(HwBackEnd *backEnd);
bool initHwGraphics(HwBackEnd backEnd, int32 width, int32 height);
HwDeviceFactory *createHwDeviceFactory(HwBackEnd backEnd);

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
