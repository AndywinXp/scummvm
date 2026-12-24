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

#include "common/scummsys.h"

#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_types.h"

#ifdef USE_TINYGL

#include "common/array.h"
#include "common/endian.h"
#include "common/textconsole.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"
#include "graphics/tinygl/tinygl.h"

namespace Gk3 {

static const int32 kFailure = -1;
static const int32 kTextureSize = 512;
static const uint32 kDrawCallMemory = 8 * 1024 * 1024;
static const int32 kMaxQueuedCalls = 4000;
static const int32 kMaxQueuedVertices = 20000;

static const float kDepthScale = 1.0e9f;
static const float kDepthHalfRange = 536870912.0f;
static const float kDepthOffset = 536879104.0f;
static const float kBandMinDepth = 4096.0f;
static const float kZBiasUnit = 1280.0f;
static const float kLineDepthBias = 1.0f / 1024.0f;
static const float kPixelBias = 0.501f;
static const float kUvShiftLimit = 128.0f;

class HwDeviceTinyGL;

class HwTextureTinyGL : public HwTexture {
public:
	HwTextureTinyGL(HwDeviceTinyGL *device, const HwTextureImage *image, int32 format, bool filtered);
	~HwTextureTinyGL() override;

	void markDirty() override;
	void setFilter(bool filtered) override;

	bool isFiltered() const { return _filtered; }
	uint32 acquire(bool filtered);
	void releaseHandles();
	void detach();

private:
	void upload(int32 variant);

	HwDeviceTinyGL *_device;
	HwTextureImage _image;
	int32 _format;
	bool _filtered;
	bool _dirty;
	uint32 _handles[2];
};

class HwDeviceTinyGL : public HwDevice {
public:
	HwDeviceTinyGL();
	~HwDeviceTinyGL() override;

	void getDeviceDesc(HwDeviceDesc *desc) override;
	void getTextureFormats(HwPixelFormat *opaque, HwPixelFormat *maxAlpha, HwPixelFormat *minAlpha) override;

	int32 beginScene() override;
	int32 endScene() override;

	int32 setRenderState(uint32 state, uint32 value) override;
	int32 setTextureStageState(int32 stage, int32 type, uint32 value) override;
	int32 setTexture(int32 stage, HwTexture *texture) override;
	int32 validateDevice() override;

	int32 drawPrimitive(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, uint32 flags) override;
	int32 drawIndexedPrimitive(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, const uint16 *indices, int32 indexCount, uint32 flags) override;

	int32 setClipExtents(const HwExtents *extents) override;
	int32 getClipExtents(HwExtents *extents) override;

	int32 setViewport(int32 width, int32 height) override;
	int32 clearDepth(const Rect *rect) override;

	HwTexture *createTexture(const HwTextureImage *levels, int32 levelCount, int32 format, bool filtered) override;
	void evictTextures() override;

	void importViewport(const byte *pixels, int32 pitch, const Rect *rect) override;
	void exportViewport(byte *pixels, int32 pitch, const Rect *rect) override;
	void flushToBackBuffer(byte *pixels, int32 pitch, const Rect *rect) override;

	bool hasContext() const { return _context != nullptr; }
	void unregisterTexture(HwTextureTinyGL *texture);

private:
	enum {
		kStateCount = 256,
		kStageCount = 2,
		kStageStateCount = 24
	};

	enum StageOp {
		kOpDisable = 1,
		kOpSelectArg1 = 2,
		kOpSelectArg2 = 3,
		kOpModulate = 4,
		kOpModulate2x = 5
	};

	enum StageArg {
		kArgDiffuse = 0,
		kArgCurrent = 1,
		kArgTexture = 2,
		kArgMask = 0xF
	};

	enum CompareFunc {
		kCompareNever = 1,
		kCompareLess = 2,
		kCompareEqual = 3,
		kCompareLessEqual = 4,
		kCompareGreater = 5,
		kCompareNotEqual = 6,
		kCompareGreaterEqual = 7,
		kCompareAlways = 8
	};

	enum BlendFactor {
		kBlendZero = 1,
		kBlendOne = 2,
		kBlendSrcColor = 3,
		kBlendInvSrcColor = 4,
		kBlendSrcAlpha = 5,
		kBlendInvSrcAlpha = 6,
		kBlendDestAlpha = 7,
		kBlendInvDestAlpha = 8,
		kBlendDestColor = 9,
		kBlendInvDestColor = 10
	};

	enum CullMode {
		kCullNone = 1,
		kCullClockwise = 2,
		kCullCounterClockwise = 3
	};

	enum AddressMode {
		kAddressWrap = 1,
		kAddressMirror = 2,
		kAddressClamp = 3,
		kAddressBorder = 4
	};

	enum FilterMode {
		kFilterPoint = 1,
		kFilterLinear = 2
	};

	enum ColorSource {
		kUseDiffuse = 1,
		kUseTexture = 2,
		kUseBoth = 3
	};

	enum ShadeMode {
		kShadeFlat = 1,
		kShadeGouraud = 2
	};

	struct DrawSetup {
		DrawSetup() : textured(false), uvSet(0), flatFar(false), line(false), allOpaque(true), doubleBlend(false), modulate2x(false), whiteColor(false), bandScale(1.0f), depthBias(0.0f) {}

		bool textured;
		int32 uvSet;
		bool flatFar;
		bool line;
		bool allOpaque;
		bool doubleBlend;
		bool modulate2x;
		bool whiteColor;
		float bandScale;
		float depthBias;
	};

	void destroyContext();
	void flushDraws();
	void queueCounted(int32 calls, int32 vertices);
	bool clipCopyRect(const Rect *rect, int32 *left, int32 *top, int32 *right, int32 *bottom) const;

	int32 submit(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, const uint16 *indices, int32 count, uint32 flags);
	const GVertex *vertexAt(const GVertex *vertices, const uint16 *indices, int32 index) const;
	void scanVertices(const GVertex *vertices, const uint16 *indices, int32 count, uint32 flags, DrawSetup *setup);
	void prepareState(DrawSetup *setup);
	void prepareTexture(DrawSetup *setup);
	void prepareTextureEnv(uint32 colorClass, uint32 alphaClass, bool useDefault);
	void computeUvShift(const GVertex *vertices, const uint16 *indices, int32 first, int32 count, int32 uvSet, float *shiftU, float *shiftV) const;
	void emitVertex(const GVertex *vertex, const DrawSetup *setup, float shiftU, float shiftV);

	uint32 stageClass(uint32 operation, uint32 arg1, uint32 arg2) const;

	static uint32 mapCompare(uint32 value);
	static uint32 mapSourceBlend(uint32 value);
	static uint32 mapDestBlend(uint32 value);
	static uint32 mapAddress(uint32 value);

	TinyGL::ContextHandle *_context;
	int32 _width;
	int32 _height;
	int32 _bufferWidth;
	int32 _bufferHeight;
	bool _sceneOpen;
	int32 _queuedCalls;
	int32 _queuedVertices;
	uint32 _renderState[kStateCount];
	uint32 _stageState[kStageCount][kStageStateCount];
	HwTextureTinyGL *_boundTexture;
	HwExtents _extents;
	Common::Array<HwTextureTinyGL *> _textures;
};

HwTextureTinyGL::HwTextureTinyGL(HwDeviceTinyGL *device, const HwTextureImage *image, int32 format, bool filtered) :
		_device(device), _image(*image), _format(format), _filtered(filtered), _dirty(false) {
	_handles[0] = 0;
	_handles[1] = 0;
}

HwTextureTinyGL::~HwTextureTinyGL() {
	if (!_device)
		return;

	releaseHandles();
	_device->unregisterTexture(this);
}

void HwTextureTinyGL::markDirty() {
	_dirty = true;
}

void HwTextureTinyGL::setFilter(bool filtered) {
	_filtered = filtered;
}

void HwTextureTinyGL::detach() {
	_device = nullptr;
	_handles[0] = 0;
	_handles[1] = 0;
}

void HwTextureTinyGL::releaseHandles() {
	for (int32 variant = 0; variant < 2; variant++) {
		if (_handles[variant] != 0 && _device && _device->hasContext())
			tglDeleteTextures(1, &_handles[variant]);

		_handles[variant] = 0;
	}
}

uint32 HwTextureTinyGL::acquire(bool filtered) {
	int32 variant = filtered ? 1 : 0;

	if (_dirty) {
		releaseHandles();
		_dirty = false;
	}

	if (_handles[variant] == 0)
		upload(variant);

	return _handles[variant];
}

void HwTextureTinyGL::upload(int32 variant) {
	int32 width = _image.width;
	int32 height = _image.height;

	if (!_image.pixels || width <= 0 || height <= 0) {
		warning("HwTextureTinyGL::upload(): texture without pixels");
		return;
	}

	bool hasAlpha = _format == 4 || _format == 5;
	int32 bytesPerTexel = hasAlpha ? 4 : 3;
	byte *converted = new byte[width * height * bytesPerTexel];
	TGLenum internalFormat = hasAlpha ? TGL_RGBA : TGL_RGB;
	TGLenum format = hasAlpha ? TGL_RGBA : TGL_RGB;

	for (int32 y = 0; y < height; y++) {
		const byte *row = _image.pixels + y * _image.pitch;

		for (int32 x = 0; x < width; x++) {
			uint32 word = READ_LE_UINT16(row + x * 2);
			byte *out = converted + bytesPerTexel * (y * width + x);
			uint32 red;
			uint32 green;
			uint32 blue;

			if (_format == 4) {
				red = (word >> 10) & 0x1F;
				green = (word >> 5) & 0x1F;
				blue = word & 0x1F;
				red = (red << 3) | (red >> 2);
				green = (green << 3) | (green >> 2);
				blue = (blue << 3) | (blue >> 2);
				out[3] = (word & 0x8000) ? 0xFF : 0x00;
			} else if (_format == 5) {
				red = (word >> 8) & 0xF;
				green = (word >> 4) & 0xF;
				blue = word & 0xF;
				red = (red << 4) | red;
				green = (green << 4) | green;
				blue = (blue << 4) | blue;
				out[3] = (byte)(((word >> 12) << 4) | (word >> 12));
			} else {
				red = (word >> 11) & 0x1F;
				green = (word >> 5) & 0x3F;
				blue = word & 0x1F;
				red = (red << 3) | (red >> 2);
				green = (green << 2) | (green >> 4);
				blue = (blue << 3) | (blue >> 2);
			}

			out[0] = (byte)red;
			out[1] = (byte)green;
			out[2] = (byte)blue;
		}
	}

	tglGenTextures(1, &_handles[variant]);
	tglBindTexture(TGL_TEXTURE_2D, _handles[variant]);

	TGLint filter = TGL_NEAREST;

	if (variant)
		filter = TGL_LINEAR;

	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_MIN_FILTER, filter);
	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_MAG_FILTER, filter);
	tglTexImage2D(TGL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, TGL_UNSIGNED_BYTE, converted);

	delete[] converted;
}

HwDeviceTinyGL::HwDeviceTinyGL() :
		_context(nullptr), _width(0), _height(0), _bufferWidth(0), _bufferHeight(0), _sceneOpen(false),
		_queuedCalls(0), _queuedVertices(0), _boundTexture(nullptr) {
	memset(_renderState, 0, sizeof(_renderState));
	memset(_stageState, 0, sizeof(_stageState));

	_renderState[kHwStateZEnable] = 1;
	_renderState[kHwStateZWriteEnable] = 1;
	_renderState[kHwStateZFunc] = kCompareLessEqual;
	_renderState[kHwStateTextureMapBlend] = 2;
	_renderState[kHwStateTexturePerspective] = 1;
	_renderState[kHwStateCullMode] = kCullNone;
	_renderState[kHwStateSrcBlend] = kBlendOne;
	_renderState[kHwStateDestBlend] = kBlendZero;
	_renderState[kHwStateShadeMode] = kShadeGouraud;
	_renderState[kHwStateDitherEnable] = 1;
	_renderState[kHwStateAlphaRef] = 0x80;
	_renderState[kHwStateAlphaFunc] = kCompareGreater;

	for (int32 stage = 0; stage < kStageCount; stage++) {
		_stageState[stage][kHwStageColorOp] = kOpDisable;
		_stageState[stage][kHwStageColorArg1] = kArgTexture;
		_stageState[stage][kHwStageColorArg2] = kArgCurrent;
		_stageState[stage][kHwStageAlphaOp] = kOpDisable;
		_stageState[stage][kHwStageAlphaArg1] = kArgTexture;
		_stageState[stage][kHwStageAlphaArg2] = kArgCurrent;
		_stageState[stage][kHwStageAddress] = kAddressWrap;
		_stageState[stage][kHwStageMagFilter] = kFilterPoint;
		_stageState[stage][kHwStageMinFilter] = kFilterPoint;
		_stageState[stage][kHwStageMaxAnisotropy] = 1;
	}

	_stageState[0][kHwStageColorOp] = kOpModulate;
	_stageState[0][kHwStageAlphaOp] = kOpSelectArg1;

	_extents.minX = 1000.0f;
	_extents.maxX = -1000.0f;
	_extents.minY = 1000.0f;
	_extents.maxY = -1000.0f;
	_extents.minZ = 1000.0f;
	_extents.maxZ = -1000.0f;
}

HwDeviceTinyGL::~HwDeviceTinyGL() {
	destroyContext();

	for (uint32 i = 0; i < _textures.size(); i++)
		_textures[i]->detach();

	_textures.clear();
}

void HwDeviceTinyGL::destroyContext() {
	if (!_context)
		return;

	flushDraws();

	for (uint32 i = 0; i < _textures.size(); i++)
		_textures[i]->releaseHandles();

	TinyGL::destroyContext(_context);
	_context = nullptr;
	_boundTexture = nullptr;
}

void HwDeviceTinyGL::unregisterTexture(HwTextureTinyGL *texture) {
	for (uint32 i = 0; i < _textures.size(); i++) {
		if (_textures[i] == texture) {
			_textures.remove_at(i);
			break;
		}
	}

	if (_boundTexture == texture)
		_boundTexture = nullptr;
}

void HwDeviceTinyGL::getDeviceDesc(HwDeviceDesc *desc) {
	memset((void *)desc, 0, sizeof(HwDeviceDesc));

	desc->hardwareDesc = true;
	desc->srcBlendCaps = 0x0001 | 0x0002 | 0x0010 | 0x0020 | 0x0040 | 0x0080 | 0x0100 | 0x0200;
	desc->destBlendCaps = 0x0001 | 0x0002 | 0x0004 | 0x0010 | 0x0020 | 0x0040 | 0x0080;
	desc->textureCaps = 0x0001 | 0x0004;
	desc->textureFilterCaps = 0x0003 | 0x0100 | 0x0200 | 0x10000 | 0x20000;
	desc->fvfCaps = 2;
	desc->maxVertexCount = 65535;
	desc->maxTextureRepeat = 32768;
	desc->minTextureWidth = 1;
	desc->minTextureHeight = 1;
	desc->maxTextureWidth = kTextureSize;
	desc->maxTextureHeight = kTextureSize;
	desc->extentsAdjust = 0.0f;
	desc->maxTextureBlendStages = 1;
	desc->maxSimultaneousTextures = 1;
	desc->videoMemoryBytes = 32 * 1024 * 1024;
	desc->canLockDepth = false;
	desc->canBlitDepth = false;
}

void HwDeviceTinyGL::getTextureFormats(HwPixelFormat *opaque, HwPixelFormat *maxAlpha, HwPixelFormat *minAlpha) {
	opaque->flags = 0x40;
	opaque->bitCount = 16;
	opaque->redMask = 0xF800;
	opaque->greenMask = 0x07E0;
	opaque->blueMask = 0x001F;
	opaque->alphaMask = 0;

	maxAlpha->flags = 0x41;
	maxAlpha->bitCount = 16;
	maxAlpha->redMask = 0x0F00;
	maxAlpha->greenMask = 0x00F0;
	maxAlpha->blueMask = 0x000F;
	maxAlpha->alphaMask = 0xF000;

	minAlpha->flags = 0x41;
	minAlpha->bitCount = 16;
	minAlpha->redMask = 0x7C00;
	minAlpha->greenMask = 0x03E0;
	minAlpha->blueMask = 0x001F;
	minAlpha->alphaMask = 0x8000;
}

int32 HwDeviceTinyGL::beginScene() {
	if (!_context)
		return kFailure;

	_sceneOpen = true;

	return 0;
}

int32 HwDeviceTinyGL::endScene() {
	if (!_context)
		return kFailure;

	flushDraws();
	_sceneOpen = false;

	return 0;
}

int32 HwDeviceTinyGL::setRenderState(uint32 state, uint32 value) {
	if (state >= kStateCount)
		return kFailure;

	_renderState[state] = value;

	return 0;
}

int32 HwDeviceTinyGL::setTextureStageState(int32 stage, int32 type, uint32 value) {
	if (stage < 0 || stage >= kStageCount || type < 0 || type >= kStageStateCount)
		return kFailure;

	_stageState[stage][type] = value;

	return 0;
}

int32 HwDeviceTinyGL::setTexture(int32 stage, HwTexture *texture) {
	if (stage < 0 || stage >= kStageCount)
		return kFailure;

	if (stage == 0)
		_boundTexture = static_cast<HwTextureTinyGL *>(texture);

	return 0;
}

uint32 HwDeviceTinyGL::stageClass(uint32 operation, uint32 arg1, uint32 arg2) const {
	uint32 use1 = (arg1 & kArgMask) == kArgTexture ? kUseTexture : kUseDiffuse;
	uint32 use2 = (arg2 & kArgMask) == kArgTexture ? kUseTexture : kUseDiffuse;

	switch (operation) {
	case kOpSelectArg1:
		return use1;
	case kOpSelectArg2:
		return use2;
	case kOpModulate:
	case kOpModulate2x:
		return use1 | use2;
	default:
		break;
	}

	return kUseDiffuse;
}

int32 HwDeviceTinyGL::validateDevice() {
	uint32 colorOp = _stageState[0][kHwStageColorOp];
	uint32 alphaOp = _stageState[0][kHwStageAlphaOp];

	if (_stageState[1][kHwStageColorOp] != kOpDisable)
		return kFailure;

	if (colorOp < kOpDisable || colorOp > kOpModulate2x)
		return kFailure;

	if (alphaOp < kOpDisable || alphaOp > kOpModulate)
		return kFailure;

	static const int32 argTypes[4] = { kHwStageColorArg1, kHwStageColorArg2, kHwStageAlphaArg1, kHwStageAlphaArg2 };

	for (int32 i = 0; i < 4; i++) {
		uint32 arg = _stageState[0][argTypes[i]];

		if ((arg & ~(uint32)kArgMask) != 0 || (arg & kArgMask) > kArgTexture)
			return kFailure;
	}

	return 0;
}

uint32 HwDeviceTinyGL::mapCompare(uint32 value) {
	switch (value) {
	case kCompareNever:
		return TGL_NEVER;
	case kCompareLess:
		return TGL_LESS;
	case kCompareEqual:
		return TGL_EQUAL;
	case kCompareLessEqual:
		return TGL_LEQUAL;
	case kCompareGreater:
		return TGL_GREATER;
	case kCompareNotEqual:
		return TGL_NOTEQUAL;
	case kCompareGreaterEqual:
		return TGL_GEQUAL;
	default:
		break;
	}

	return TGL_ALWAYS;
}

uint32 HwDeviceTinyGL::mapSourceBlend(uint32 value) {
	switch (value) {
	case kBlendZero:
		return TGL_ZERO;
	case kBlendOne:
		return TGL_ONE;
	case kBlendSrcAlpha:
		return TGL_SRC_ALPHA;
	case kBlendInvSrcAlpha:
		return TGL_ONE_MINUS_SRC_ALPHA;
	case kBlendDestAlpha:
		return TGL_DST_ALPHA;
	case kBlendInvDestAlpha:
		return TGL_ONE_MINUS_DST_ALPHA;
	case kBlendDestColor:
		return TGL_DST_COLOR;
	case kBlendInvDestColor:
		return TGL_ONE_MINUS_DST_COLOR;
	default:
		break;
	}

	warning("HwDeviceTinyGL::mapSourceBlend(): unsupported source blend factor %u", value);

	return TGL_ONE;
}

uint32 HwDeviceTinyGL::mapDestBlend(uint32 value) {
	switch (value) {
	case kBlendZero:
		return TGL_ZERO;
	case kBlendOne:
		return TGL_ONE;
	case kBlendSrcColor:
		return TGL_DST_COLOR;
	case kBlendInvSrcColor:
		return TGL_ONE_MINUS_DST_COLOR;
	case kBlendSrcAlpha:
		return TGL_SRC_ALPHA;
	case kBlendInvSrcAlpha:
		return TGL_ONE_MINUS_SRC_ALPHA;
	case kBlendDestAlpha:
		return TGL_DST_ALPHA;
	case kBlendInvDestAlpha:
		return TGL_ONE_MINUS_DST_ALPHA;
	default:
		break;
	}

	warning("HwDeviceTinyGL::mapDestBlend(): unsupported destination blend factor %u", value);

	return TGL_ZERO;
}

uint32 HwDeviceTinyGL::mapAddress(uint32 value) {
	switch (value) {
	case kAddressMirror:
		return TGL_MIRRORED_REPEAT;
	case kAddressClamp:
	case kAddressBorder:
		return TGL_CLAMP_TO_EDGE;
	default:
		break;
	}

	return TGL_REPEAT;
}

int32 HwDeviceTinyGL::setViewport(int32 width, int32 height) {
	if (width <= 0 || height <= 0) {
		warning("HwDeviceTinyGL::setViewport(): invalid size %d x %d", width, height);
		return kFailure;
	}

	if (_context) {
		if (width == _width && height == _height)
			return 0;

		destroyContext();
	}

	_width = width;
	_height = height;
	_bufferWidth = width + 1;
	_bufferHeight = height + 1;

	Graphics::PixelFormat format(4, 8, 8, 8, 8, 16, 8, 0, 24);

	_context = TinyGL::createContext(_bufferWidth, _bufferHeight, format, kTextureSize, false, false, kDrawCallMemory);
	tglViewport(0, 0, _bufferWidth, _bufferHeight);
	tglClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	tglClearDepth(0.0);
	_queuedCalls = 0;
	_queuedVertices = 0;

	return 0;
}

void HwDeviceTinyGL::queueCounted(int32 calls, int32 vertices) {
	_queuedCalls += calls;
	_queuedVertices += vertices;

	if (_queuedCalls >= kMaxQueuedCalls || _queuedVertices >= kMaxQueuedVertices)
		flushDraws();
}

void HwDeviceTinyGL::flushDraws() {
	if (!_context || _queuedCalls == 0)
		return;

	TinyGL::presentBuffer();
	_queuedCalls = 0;
	_queuedVertices = 0;
}

int32 HwDeviceTinyGL::clearDepth(const Rect *rect) {
	if (!_context)
		return kFailure;

	if (rect) {
		int32 left;
		int32 top;
		int32 right;
		int32 bottom;

		if (!clipCopyRect(rect, &left, &top, &right, &bottom))
			return 0;

		tglEnable(TGL_SCISSOR_TEST);
		tglScissor(left, _bufferHeight - bottom, right - left, bottom - top);
	}

	tglClearDepth(0.0);
	tglClear(TGL_DEPTH_BUFFER_BIT);

	if (rect)
		tglDisable(TGL_SCISSOR_TEST);

	queueCounted(1, 0);

	return 0;
}

int32 HwDeviceTinyGL::setClipExtents(const HwExtents *extents) {
	_extents = *extents;

	return 0;
}

int32 HwDeviceTinyGL::getClipExtents(HwExtents *extents) {
	*extents = _extents;

	return 0;
}

HwTexture *HwDeviceTinyGL::createTexture(const HwTextureImage *levels, int32 levelCount, int32 format, bool filtered) {
	if (!levels || levelCount < 1)
		return nullptr;

	HwTextureTinyGL *texture = new HwTextureTinyGL(this, &levels[0], format, filtered);

	_textures.push_back(texture);

	return texture;
}

void HwDeviceTinyGL::evictTextures() {
	flushDraws();

	for (uint32 i = 0; i < _textures.size(); i++)
		_textures[i]->releaseHandles();
}

bool HwDeviceTinyGL::clipCopyRect(const Rect *rect, int32 *left, int32 *top, int32 *right, int32 *bottom) const {
	*left = 0;
	*top = 0;
	*right = _width;
	*bottom = _height;

	if (rect) {
		if (rect->left > *left)
			*left = rect->left;

		if (rect->top > *top)
			*top = rect->top;

		if (rect->right < *right)
			*right = rect->right;

		if (rect->bottom < *bottom)
			*bottom = rect->bottom;
	}

	return *left < *right && *top < *bottom;
}

void HwDeviceTinyGL::importViewport(const byte *pixels, int32 pitch, const Rect *rect) {
	int32 left;
	int32 top;
	int32 right;
	int32 bottom;

	if (!_context)
		return;

	flushDraws();

	if (!clipCopyRect(rect, &left, &top, &right, &bottom))
		return;

	Graphics::Surface surface;

	TinyGL::getSurfaceRef(surface);

	for (int32 y = top; y < bottom; y++) {
		const byte *source = pixels + y * pitch + left * 2;
		uint32 *target = (uint32 *)surface.getBasePtr(left, y);

		for (int32 x = left; x < right; x++) {
			uint32 pixel = READ_LE_UINT16(source);
			uint32 red = (pixel >> 11) & 0x1F;
			uint32 green = (pixel >> 5) & 0x3F;
			uint32 blue = pixel & 0x1F;

			*target = 0xFF000000 | (((red << 3) | (red >> 2)) << 16) | (((green << 2) | (green >> 4)) << 8) | ((blue << 3) | (blue >> 2));
			source += 2;
			target++;
		}
	}
}

void HwDeviceTinyGL::exportViewport(byte *pixels, int32 pitch, const Rect *rect) {
	int32 left;
	int32 top;
	int32 right;
	int32 bottom;

	if (!_context)
		return;

	flushDraws();

	if (!clipCopyRect(rect, &left, &top, &right, &bottom))
		return;

	Graphics::Surface surface;

	TinyGL::getSurfaceRef(surface);

	for (int32 y = top; y < bottom; y++) {
		const uint32 *source = (const uint32 *)surface.getBasePtr(left, y);
		byte *target = pixels + y * pitch + left * 2;

		for (int32 x = left; x < right; x++) {
			uint32 pixel = *source;
			uint32 red = (((pixel >> 16) & 0xFF) + 4) >> 3;
			uint32 green = (((pixel >> 8) & 0xFF) + 2) >> 2;
			uint32 blue = ((pixel & 0xFF) + 4) >> 3;

			if (red > 0x1F)
				red = 0x1F;

			if (green > 0x3F)
				green = 0x3F;

			if (blue > 0x1F)
				blue = 0x1F;

			WRITE_LE_UINT16(target, (uint16)((red << 11) | (green << 5) | blue));
			source++;
			target += 2;
		}
	}
}

void HwDeviceTinyGL::flushToBackBuffer(byte *pixels, int32 pitch, const Rect *rect) {
	exportViewport(pixels, pitch, rect);
}

const GVertex *HwDeviceTinyGL::vertexAt(const GVertex *vertices, const uint16 *indices, int32 index) const {
	return indices ? &vertices[indices[index]] : &vertices[index];
}

void HwDeviceTinyGL::scanVertices(const GVertex *vertices, const uint16 *indices, int32 count, uint32 flags, DrawSetup *setup) {
	bool updateExtents = (flags & kHwDoNotUpdateExtents) == 0;
	const GVertex *first = vertexAt(vertices, indices, 0);
	bool sameDepth = true;
	float minRhw = first->rhw;

	for (int32 i = 0; i < count; i++) {
		const GVertex *vertex = vertexAt(vertices, indices, i);

		if (updateExtents) {
			if (vertex->x < _extents.minX)
				_extents.minX = vertex->x;

			if (vertex->x > _extents.maxX)
				_extents.maxX = vertex->x;

			if (vertex->y < _extents.minY)
				_extents.minY = vertex->y;

			if (vertex->y > _extents.maxY)
				_extents.maxY = vertex->y;

			if (vertex->z < _extents.minZ)
				_extents.minZ = vertex->z;

			if (vertex->z > _extents.maxZ)
				_extents.maxZ = vertex->z;
		}

		if (vertex->z != first->z)
			sameDepth = false;

		if (vertex->rhw < minRhw)
			minRhw = vertex->rhw;

		if ((vertex->color >> 24) != 0xFF)
			setup->allOpaque = false;
	}

	if (sameDepth && first->z >= 0.9999f) {
		setup->flatFar = true;
		setup->bandScale = minRhw > 0.0f ? kBandMinDepth / minRhw : 1.0f;
	}

	setup->depthBias = (float)_renderState[kHwStateZBias] * kZBiasUnit;
}

void HwDeviceTinyGL::prepareTextureEnv(uint32 colorClass, uint32 alphaClass, bool useDefault) {
	if (useDefault) {
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_TEXTURE_ENV_MODE, TGL_MODULATE);
		return;
	}

	tglTexEnvi(TGL_TEXTURE_ENV, TGL_TEXTURE_ENV_MODE, TGL_COMBINE);

	TGLint combine = TGL_REPLACE;
	TGLint source = TGL_TEXTURE;

	if (colorClass == kUseBoth)
		combine = TGL_MODULATE;

	if (colorClass == kUseDiffuse)
		source = TGL_PRIMARY_COLOR;

	tglTexEnvi(TGL_TEXTURE_ENV, TGL_COMBINE_RGB, combine);
	tglTexEnvi(TGL_TEXTURE_ENV, TGL_SOURCE0_RGB, source);
	tglTexEnvi(TGL_TEXTURE_ENV, TGL_SOURCE1_RGB, TGL_PRIMARY_COLOR);

	combine = TGL_REPLACE;
	source = TGL_TEXTURE;

	if (alphaClass == kUseBoth)
		combine = TGL_MODULATE;

	if (alphaClass == kUseDiffuse)
		source = TGL_PRIMARY_COLOR;

	tglTexEnvi(TGL_TEXTURE_ENV, TGL_COMBINE_ALPHA, combine);
	tglTexEnvi(TGL_TEXTURE_ENV, TGL_SOURCE0_ALPHA, source);
	tglTexEnvi(TGL_TEXTURE_ENV, TGL_SOURCE1_ALPHA, TGL_PRIMARY_COLOR);
}

void HwDeviceTinyGL::prepareTexture(DrawSetup *setup) {
	uint32 *stage = _stageState[0];
	uint32 colorClass = stageClass(stage[kHwStageColorOp], stage[kHwStageColorArg1], stage[kHwStageColorArg2]);
	uint32 alphaClass = stageClass(stage[kHwStageAlphaOp], stage[kHwStageAlphaArg1], stage[kHwStageAlphaArg2]);
	bool wantsTexture = ((colorClass | alphaClass) & kUseTexture) != 0;
	uint32 handle = 0;

	if (wantsTexture && _boundTexture)
		handle = _boundTexture->acquire(stage[kHwStageMagFilter] != kFilterPoint || _boundTexture->isFiltered());

	if (handle == 0) {
		tglDisable(TGL_TEXTURE_2D);
		return;
	}

	bool useDefault = colorClass == kUseBoth && (alphaClass == kUseBoth || (alphaClass == kUseTexture && setup->allOpaque));

	setup->textured = true;
	setup->uvSet = (stage[kHwStageTexCoordIndex] & 0xFFFF) == 1 ? 1 : 0;

	TGLint wrap = (TGLint)mapAddress(stage[kHwStageAddress]);

	tglEnable(TGL_TEXTURE_2D);
	tglBindTexture(TGL_TEXTURE_2D, handle);
	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_WRAP_S, wrap);
	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_WRAP_T, wrap);
	prepareTextureEnv(colorClass, alphaClass, useDefault);
}

void HwDeviceTinyGL::prepareState(DrawSetup *setup) {
	if (_renderState[kHwStateZEnable])
		tglEnable(TGL_DEPTH_TEST);
	else
		tglDisable(TGL_DEPTH_TEST);

	tglDepthFunc(mapCompare(_renderState[kHwStateZFunc]));
	tglDepthMask((TGLboolean)(_renderState[kHwStateZWriteEnable] ? 1 : 0));

	if (_renderState[kHwStateAlphaBlendEnable]) {
		tglEnable(TGL_BLEND);

		if (_renderState[kHwStateSrcBlend] == kBlendDestColor && _renderState[kHwStateDestBlend] == kBlendSrcColor) {
			setup->doubleBlend = true;
			tglBlendFunc(TGL_DST_COLOR, TGL_ZERO);
		} else if (_renderState[kHwStateSrcBlend] == kBlendZero && _renderState[kHwStateDestBlend] == kBlendSrcColor) {
			tglBlendFunc(TGL_DST_COLOR, TGL_ZERO);
		} else {
			tglBlendFunc(mapSourceBlend(_renderState[kHwStateSrcBlend]), mapDestBlend(_renderState[kHwStateDestBlend]));
		}
	} else {
		tglDisable(TGL_BLEND);
	}

	if (_renderState[kHwStateAlphaTestEnable]) {
		tglEnable(TGL_ALPHA_TEST);
		tglAlphaFunc(mapCompare(_renderState[kHwStateAlphaFunc]), ((float)(_renderState[kHwStateAlphaRef] & 0xFF) + 0.5f) / 255.0f);
	} else {
		tglDisable(TGL_ALPHA_TEST);
	}

	switch (_renderState[kHwStateCullMode]) {
	case kCullClockwise:
		tglEnable(TGL_CULL_FACE);
		tglCullFace(TGL_BACK);
		break;
	case kCullCounterClockwise:
		tglEnable(TGL_CULL_FACE);
		tglCullFace(TGL_FRONT);
		break;
	default:
		tglDisable(TGL_CULL_FACE);
		break;
	}

	tglShadeModel(_renderState[kHwStateShadeMode] == kShadeFlat ? TGL_FLAT : TGL_SMOOTH);

	prepareTexture(setup);

	if (_stageState[0][kHwStageColorOp] == kOpModulate2x && !_renderState[kHwStateAlphaBlendEnable] && _renderState[kHwStateZEnable])
		setup->modulate2x = true;
}

void HwDeviceTinyGL::computeUvShift(const GVertex *vertices, const uint16 *indices, int32 first, int32 count, int32 uvSet, float *shiftU, float *shiftV) const {
	const GVertex *start = vertexAt(vertices, indices, first);
	float minU = uvSet ? start->u2 : start->u;
	float maxU = minU;
	float minV = uvSet ? start->v2 : start->v;
	float maxV = minV;

	*shiftU = 0.0f;
	*shiftV = 0.0f;

	for (int32 i = 1; i < count; i++) {
		const GVertex *vertex = vertexAt(vertices, indices, first + i);
		float u = uvSet ? vertex->u2 : vertex->u;
		float v = uvSet ? vertex->v2 : vertex->v;

		if (u < minU)
			minU = u;

		if (u > maxU)
			maxU = u;

		if (v < minV)
			minV = v;

		if (v > maxV)
			maxV = v;
	}

	if (minU < -kUvShiftLimit || maxU > kUvShiftLimit)
		*shiftU = 2.0f * (float)floor(minU * 0.5f);

	if (minV < -kUvShiftLimit || maxV > kUvShiftLimit)
		*shiftV = 2.0f * (float)floor(minV * 0.5f);

	if (maxU - *shiftU > 250.0f || maxV - *shiftV > 250.0f)
		warning("HwDeviceTinyGL::computeUvShift(): texture coordinates out of range");
}

void HwDeviceTinyGL::emitVertex(const GVertex *vertex, const DrawSetup *setup, float shiftU, float shiftV) {
	uint32 color = setup->whiteColor ? 0xFFFFFFFF : vertex->color;
	float depth;

	if (setup->flatFar) {
		depth = setup->bandScale * vertex->rhw;
	} else {
		depth = kDepthScale * vertex->rhw + setup->depthBias;

		if (setup->line)
			depth += depth * kLineDepthBias;
	}

	float ndcX = 2.0f * (vertex->x + kPixelBias) / ((float)_bufferWidth - 0.5f) - 1.0f;
	float ndcY = 1.0f - 2.0f * (vertex->y + kPixelBias) / ((float)_bufferHeight - 0.5f);
	float ndcZ = (kDepthOffset - depth) / kDepthHalfRange;

	tglColor4ub((TGLubyte)((color >> 16) & 0xFF), (TGLubyte)((color >> 8) & 0xFF), (TGLubyte)(color & 0xFF), (TGLubyte)(color >> 24));

	if (setup->textured) {
		if (setup->uvSet)
			tglTexCoord2f(vertex->u2 - shiftU, vertex->v2 - shiftV);
		else
			tglTexCoord2f(vertex->u - shiftU, vertex->v - shiftV);
	}

	tglVertex4f(ndcX, ndcY, ndcZ, 1.0f);
}

int32 HwDeviceTinyGL::submit(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, const uint16 *indices, int32 count, uint32 flags) {
	if (!_context) {
		warning("HwDeviceTinyGL::submit(): no viewport");
		return kFailure;
	}

	if (vertexFormat != kHwVertexFormat) {
		warning("HwDeviceTinyGL::submit(): unsupported vertex format 0x%X", vertexFormat);
		return kFailure;
	}

	TGLenum mode;
	int32 minimum;

	switch (primitiveType) {
	case kHwTriangleList:
		mode = TGL_TRIANGLES;
		minimum = 3;
		count -= count % 3;
		break;
	case kHwTriangleFan:
		mode = TGL_TRIANGLE_FAN;
		minimum = 3;
		break;
	case kHwLineStrip:
		mode = TGL_LINE_STRIP;
		minimum = 2;
		break;
	default:
		warning("HwDeviceTinyGL::submit(): unsupported primitive type %d", primitiveType);
		return kFailure;
	}

	if (count < minimum)
		return 0;

	if (indices) {
		for (int32 i = 0; i < count; i++) {
			if ((int32)indices[i] >= vertexCount) {
				warning("HwDeviceTinyGL::submit(): index %u beyond vertex count %d", (uint32)indices[i], vertexCount);
				return kFailure;
			}
		}
	}

	DrawSetup setup;

	setup.line = primitiveType == kHwLineStrip;
	scanVertices(vertices, indices, count, flags, &setup);
	prepareState(&setup);

	int32 passes = (setup.doubleBlend || setup.modulate2x) ? 2 : 1;

	for (int32 pass = 0; pass < passes; pass++) {
		float shiftU = 0.0f;
		float shiftV = 0.0f;

		if (pass == 1 && setup.doubleBlend) {
			tglDisable(TGL_TEXTURE_2D);
			tglBlendFunc(TGL_DST_COLOR, TGL_ONE);
			setup.textured = false;
			setup.whiteColor = true;
		} else if (pass == 1) {
			tglEnable(TGL_BLEND);
			tglBlendFunc(TGL_ONE, TGL_ONE);
			tglDepthFunc(TGL_EQUAL);
			tglDepthMask(0);
		}

		tglBegin(mode);

		if (primitiveType == kHwTriangleList) {
			for (int32 i = 0; i < count; i += 3) {
				if (setup.textured)
					computeUvShift(vertices, indices, i, 3, setup.uvSet, &shiftU, &shiftV);

				for (int32 corner = 0; corner < 3; corner++)
					emitVertex(vertexAt(vertices, indices, i + corner), &setup, shiftU, shiftV);
			}
		} else {
			if (setup.textured)
				computeUvShift(vertices, indices, 0, count, setup.uvSet, &shiftU, &shiftV);

			for (int32 i = 0; i < count; i++)
				emitVertex(vertexAt(vertices, indices, i), &setup, shiftU, shiftV);
		}

		tglEnd();
		queueCounted(1, count);
	}

	return 0;
}

int32 HwDeviceTinyGL::drawPrimitive(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, uint32 flags) {
	return submit(primitiveType, vertexFormat, vertices, vertexCount, nullptr, vertexCount, flags);
}

int32 HwDeviceTinyGL::drawIndexedPrimitive(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, const uint16 *indices, int32 indexCount, uint32 flags) {
	return submit(primitiveType, vertexFormat, vertices, vertexCount, indices, indexCount, flags);
}

HwDevice *createHwDeviceTinyGL() {
	return new HwDeviceTinyGL();
}

} // End of namespace Gk3

#else

namespace Gk3 {

HwDevice *createHwDeviceTinyGL() {
	return nullptr;
}

} // End of namespace Gk3

#endif // USE_TINYGL
