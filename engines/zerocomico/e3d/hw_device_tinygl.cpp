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

#include "zerocomico/e3d/hw_device_tinygl.h"

#if defined(USE_TINYGL)

#include "common/array.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "graphics/blit.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"
#include "graphics/tinygl/tinygl.h"

#include "zerocomico/e3d/hw_device.h"

namespace ZeroComico {
namespace E3d {

static const int32 kTextureLimit = 1024;
static const uint32 kDrawCallMemory = 12 * 1024 * 1024;
static const int32 kMaxQueuedCalls = 4000;
static const int32 kMaxQueuedVertices = 20000;
static const int32 kBatchVertices = 15000;
static const float kPixelBias = 0.5f;
static const float kUvLimit = 128.0f;
static const float kDepthEpsilon = 16384.0f / 1073741824.0f;
static const float kConsistency = 1.0f / 4096.0f;
static const float kDefaultNear = 10.0f;

enum TinyGlPass {
	kPassNormal = 0,
	kPassReplace = 1,
	kPassBlendFirst = 2,
	kPassBlendSecond = 3
};

class TinyGlDevice;

class TinyGlTexture : public HwTextureBase {
public:
	TinyGlTexture(TinyGlDevice *owner, int32 textureWidth, int32 textureHeight, const uint32 *descriptor);
	~TinyGlTexture() override;

	void detach() override;

	uint32 acquire(bool bilinear);
	void releaseHandles();

private:
	void upload(int32 variant);

	TinyGlDevice *_glDevice;
	uint32 _handles[2];
	uint32 _uploadedVersion;
};

class TinyGlDevice : public HwDeviceBase {
public:
	TinyGlDevice(int32 colorBits);
	~TinyGlDevice() override;

	bool isReady() override;
	uint8 *lockSurface(bool primary, bool readOnly, int32 *pitch) override;
	void unlockSurface(bool primary) override;
	int32 present(const int32 *destinationRect, bool fullscreen, bool stereo) override;
	int32 beginScene() override;
	int32 endScene() override;
	int32 clear(const int32 *rect, bool color, bool depth, uint32 colorValue) override;
	int32 drawPrimitive(int32 primitiveType, const HwVertex *vertices, int32 vertexCount, uint32 flags) override;

	bool hasContext() const { return _context != nullptr; }
	void activate();
	void flushDraws();

protected:
	bool createBackBuffer(int32 width, int32 height) override;
	HwTextureBase *newTexture(int32 width, int32 height, const uint32 *descriptor) override;
	void projectionChanged() override;

private:
	void destroyContext();
	void queueCounted(int32 calls, int32 vertices);
	void applyProjection();
	void applyRenderState(const HwAlphaTest &test, bool secondPass);
	void applyTextureEnvironment(const HwStagePlan &plan, bool textured, int32 pass);
	void applyCombineEnvironment(const HwStagePlan &plan);
	void bindTexture(bool textured);
	float depthReciprocal(const HwVertex *vertex) const;
	void computeUvShift(const HwVertex *triangle, float *shiftU, float *shiftV) const;
	void emitVertex(const HwVertex *vertex, int32 pass, bool textured, float shiftU, float shiftV);
	void emitTriangles(const HwVertex *triangles, int32 vertexCount, int32 pass, bool textured);
	void drawDiffuseAlpha(int32 vertexCount, const HwStagePlan &plan, const HwAlphaTest &test);

	static bool isDiffuseAlphaBlend(const HwStagePlan &plan);
	static bool isTextureDiffuseAlpha(const HwStagePlan &plan);
	static bool isDefaultModulate(const HwStagePlan &plan);
	static bool isCombineSupported(const HwStagePlan &plan);
	static bool isOpaqueTriangle(const HwVertex *triangle);
	static uint32 passColor(uint32 diffuse, int32 pass);
	static uint32 mapCompare(uint32 value);
	static uint32 mapSourceBlend(uint32 value);
	static uint32 mapDestBlend(uint32 value);
	static uint32 mapAddress(uint32 value);
	static uint32 mapCombine(int32 function);
	static uint32 mapSource(int32 source);
	static uint32 mapOperand(bool alphaChannel, int32 operand);

	TinyGL::ContextHandle *_context;
	Graphics::PixelFormat _surfaceFormat;
	int32 _bufferWidth;
	int32 _bufferHeight;
	int32 _queuedCalls;
	int32 _queuedVertices;
	bool _sceneOpen;
	bool _matrixDirty;
	float _near;
	Common::Array<uint8> _presentBuffer;
};

TinyGlTexture::TinyGlTexture(TinyGlDevice *owner, int32 textureWidth, int32 textureHeight, const uint32 *descriptor) : HwTextureBase(owner, textureWidth, textureHeight, descriptor) {
	_glDevice = owner;
	_handles[0] = 0;
	_handles[1] = 0;
	_uploadedVersion = _version;
}

TinyGlTexture::~TinyGlTexture() {
	releaseHandles();
}

void TinyGlTexture::detach() {
	_glDevice = nullptr;
	_handles[0] = 0;
	_handles[1] = 0;
	HwTextureBase::detach();
}

void TinyGlTexture::releaseHandles() {
	bool flushed = false;

	for (int32 variant = 0; variant < 2; variant++) {
		if (_handles[variant] != 0 && _glDevice && _glDevice->hasContext()) {
			if (!flushed) {
				_glDevice->activate();
				_glDevice->flushDraws();
				flushed = true;
			}

			tglDeleteTextures(1, &_handles[variant]);
		}

		_handles[variant] = 0;
	}
}

uint32 TinyGlTexture::acquire(bool bilinear) {
	int32 variant = bilinear ? 1 : 0;

	if (_uploadedVersion != _version) {
		releaseHandles();
		_uploadedVersion = _version;
	}

	if (_handles[variant] == 0) {
		upload(variant);
	}

	return _handles[variant];
}

void TinyGlTexture::upload(int32 variant) {
	if (!_glDevice || !_glDevice->hasContext()) {
		return;
	}

	Common::Array<uint8> pixels((uint32)(width * height * 4));

	convertToRgba(&pixels[0]);
	_glDevice->activate();
	tglGenTextures(1, &_handles[variant]);
	tglBindTexture(TGL_TEXTURE_2D, _handles[variant]);

	TGLint filter = TGL_NEAREST;

	if (variant != 0) {
		filter = TGL_LINEAR;
	}

	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_MIN_FILTER, filter);
	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_MAG_FILTER, filter);
	tglTexImage2D(TGL_TEXTURE_2D, 0, TGL_RGBA, width, height, 0, TGL_RGBA, TGL_UNSIGNED_BYTE, &pixels[0]);
}

TinyGlDevice::TinyGlDevice(int32 colorBits) : HwDeviceBase(colorBits) {
	_context = nullptr;
	_bufferWidth = 0;
	_bufferHeight = 0;
	_queuedCalls = 0;
	_queuedVertices = 0;
	_sceneOpen = false;
	_matrixDirty = true;
	_near = kDefaultNear;
}

TinyGlDevice::~TinyGlDevice() {
	destroyContext();
}

void TinyGlDevice::activate() {
	if (_context) {
		TinyGL::setContext(_context);
	}
}

void TinyGlDevice::destroyContext() {
	if (!_context) {
		return;
	}

	activate();
	flushDraws();

	for (uint32 i = 0; i < _textures.size(); i++) {
		static_cast<TinyGlTexture *>(_textures[i])->releaseHandles();
	}

	TinyGL::destroyContext(_context);
	_context = nullptr;
	_texture = nullptr;
}

void TinyGlDevice::flushDraws() {
	if (!_context || _queuedCalls == 0) {
		return;
	}

	TinyGL::presentBuffer();
	_queuedCalls = 0;
	_queuedVertices = 0;
}

void TinyGlDevice::queueCounted(int32 calls, int32 vertices) {
	_queuedCalls += calls;
	_queuedVertices += vertices;

	if (_queuedCalls >= kMaxQueuedCalls || _queuedVertices >= kMaxQueuedVertices) {
		flushDraws();
	}
}

bool TinyGlDevice::isReady() {
	return _context != nullptr;
}

bool TinyGlDevice::createBackBuffer(int32 width, int32 height) {
	destroyContext();

	Graphics::PixelFormat screenFormat = g_system->getScreenFormat();
	if (screenFormat.bytesPerPixel < 2) {
		warning("TinyGlDevice::createBackBuffer(): the screen format is not a 16 or 32 bit format");
		return false;
	}

	int32 kind = kHwTexelXrgb8888;

	if (_colorBits == 32) {
		_surfaceFormat = Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0);
	} else if (_colorBits == 16) {
		_surfaceFormat = Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		kind = kHwTexelRgb565;
	} else {
		_surfaceFormat = Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
		kind = kHwTexelXrgb1555;
	}

	_bufferWidth = width + 1;
	_bufferHeight = height + 1;
	_context = TinyGL::createContext(_bufferWidth, _bufferHeight, _surfaceFormat, kTextureLimit, false, false, kDrawCallMemory);
	_queuedCalls = 0;
	_queuedVertices = 0;
	_matrixDirty = true;

	tglViewport(0, 0, _bufferWidth, _bufferHeight);
	tglClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	tglClearDepth(0.0);
	tglDisable(TGL_LIGHTING);
	tglFrontFace(TGL_CCW);
	tglShadeModel(TGL_SMOOTH);
	tglMatrixMode(TGL_MODELVIEW);
	tglLoadIdentity();
	applyProjection();
	tglClear(TGL_COLOR_BUFFER_BIT | TGL_DEPTH_BUFFER_BIT);
	queueCounted(1, 0);
	flushDraws();

	Graphics::Surface surface;

	TinyGL::getSurfaceRef(surface);

	uint32 descriptor[8];
	HwPixelLayout layout;

	fillDescriptor(descriptor, kind);
	layout.set(descriptor);
	setBackBuffer(layout, descriptor, (int32)surface.pitch);
	return true;
}

HwTextureBase *TinyGlDevice::newTexture(int32 width, int32 height, const uint32 *descriptor) {
	if (!_context) {
		warning("TinyGlDevice::newTexture(): no context");
		return nullptr;
	}

	return new TinyGlTexture(this, width, height, descriptor);
}

void TinyGlDevice::projectionChanged() {
	float candidate = kDefaultNear;

	if (_projectionKnown) {
		float computed = _projectionOffset / _projectionScale;
		if (computed > 0.0f && computed - computed == 0.0f) {
			candidate = computed;
		}
	}

	if (candidate != _near) {
		_near = candidate;
		_matrixDirty = true;
	}
}

void TinyGlDevice::applyProjection() {
	float matrix[16] = {
		1.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f + kDepthEpsilon, 1.0f,
		0.0f, 0.0f, -2.0f * _near, 0.0f
	};

	tglMatrixMode(TGL_PROJECTION);
	tglLoadMatrixf(matrix);
	tglMatrixMode(TGL_MODELVIEW);
	_matrixDirty = false;
}

uint8 *TinyGlDevice::lockSurface(bool primary, bool readOnly, int32 *pitch) {
	if (!_context) {
		return nullptr;
	}

	activate();
	flushDraws();

	Graphics::Surface surface;

	TinyGL::getSurfaceRef(surface);
	*pitch = (int32)surface.pitch;
	return static_cast<uint8 *>(surface.getPixels());
}

void TinyGlDevice::unlockSurface(bool primary) {
}

int32 TinyGlDevice::present(const int32 *destinationRect, bool fullscreen, bool stereo) {
	if (!_context) {
		return kHwFailure;
	}

	activate();
	flushDraws();

	Graphics::Surface surface;

	TinyGL::getSurfaceRef(surface);

	const uint8 *pixels = static_cast<const uint8 *>(surface.getPixels());
	Graphics::PixelFormat screenFormat = g_system->getScreenFormat();
	if (screenFormat == _surfaceFormat) {
		g_system->copyRectToScreen(pixels, surface.pitch, 0, 0, _width, _height);
	} else {
		uint32 screenPitch = (uint32)(_width * screenFormat.bytesPerPixel);

		_presentBuffer.resize(screenPitch * (uint32)_height);
		Graphics::crossBlit(&_presentBuffer[0], pixels, screenPitch, (uint32)surface.pitch, (uint32)_width, (uint32)_height, screenFormat, _surfaceFormat);
		g_system->copyRectToScreen(&_presentBuffer[0], (int)screenPitch, 0, 0, _width, _height);
	}

	g_system->updateScreen();
	return kHwOk;
}

int32 TinyGlDevice::beginScene() {
	if (!_context) {
		return kHwFailure;
	}

	_sceneOpen = true;
	return kHwOk;
}

int32 TinyGlDevice::endScene() {
	if (!_context) {
		return kHwFailure;
	}

	activate();
	flushDraws();
	_sceneOpen = false;
	return kHwOk;
}

int32 TinyGlDevice::clear(const int32 *rect, bool color, bool depth, uint32 colorValue) {
	if (!_context) {
		return kHwFailure;
	}

	int32 left = 0;
	int32 top = 0;
	int32 right = _width;
	int32 bottom = _height;

	if (rect) {
		left = MAX<int32>(left, rect[0]);
		top = MAX<int32>(top, rect[1]);
		right = MIN<int32>(right, rect[2]);
		bottom = MIN<int32>(bottom, rect[3]);
	}

	if (left >= right || top >= bottom) {
		return kHwOk;
	}

	activate();

	TGLbitfield mask = 0;

	tglEnable(TGL_SCISSOR_TEST);
	tglScissor(left, _bufferHeight - bottom, right - left, bottom - top);

	if (color) {
		tglClearColor(((float)((colorValue >> 16) & 0xFF) + 0.5f) / 255.0f, ((float)((colorValue >> 8) & 0xFF) + 0.5f) / 255.0f, ((float)(colorValue & 0xFF) + 0.5f) / 255.0f, 1.0f);
		mask |= TGL_COLOR_BUFFER_BIT;
	}

	if (depth) {
		tglClearDepth(0.0);
		mask |= TGL_DEPTH_BUFFER_BIT;
	}

	if (mask != 0) {
		tglClear(mask);
	}

	tglDisable(TGL_SCISSOR_TEST);
	queueCounted(1, 0);
	return kHwOk;
}

uint32 TinyGlDevice::mapCompare(uint32 value) {
	switch (value) {
	case kHwCompareNever:
		return TGL_NEVER;

	case kHwCompareLess:
		return TGL_LESS;

	case kHwCompareEqual:
		return TGL_EQUAL;

	case kHwCompareLessEqual:
		return TGL_LEQUAL;

	case kHwCompareGreater:
		return TGL_GREATER;

	case kHwCompareNotEqual:
		return TGL_NOTEQUAL;

	case kHwCompareGreaterEqual:
		return TGL_GEQUAL;

	default:
		break;
	}

	return TGL_ALWAYS;
}

uint32 TinyGlDevice::mapSourceBlend(uint32 value) {
	switch (value) {
	case kHwBlendZero:
		return TGL_ZERO;

	case kHwBlendOne:
		return TGL_ONE;

	case kHwBlendSrcAlpha:
		return TGL_SRC_ALPHA;

	case kHwBlendInvSrcAlpha:
		return TGL_ONE_MINUS_SRC_ALPHA;

	case kHwBlendDestAlpha:
		return TGL_DST_ALPHA;

	case kHwBlendInvDestAlpha:
		return TGL_ONE_MINUS_DST_ALPHA;

	case kHwBlendDestColor:
		return TGL_DST_COLOR;

	case kHwBlendInvDestColor:
		return TGL_ONE_MINUS_DST_COLOR;

	default:
		break;
	}

	warning("TinyGlDevice::mapSourceBlend(): unsupported source blend factor %u", value);
	return TGL_ONE;
}

uint32 TinyGlDevice::mapDestBlend(uint32 value) {
	switch (value) {
	case kHwBlendZero:
		return TGL_ZERO;

	case kHwBlendOne:
		return TGL_ONE;

	case kHwBlendSrcColor:
		return TGL_DST_COLOR;

	case kHwBlendInvSrcColor:
		return TGL_ONE_MINUS_DST_COLOR;

	case kHwBlendSrcAlpha:
		return TGL_SRC_ALPHA;

	case kHwBlendInvSrcAlpha:
		return TGL_ONE_MINUS_SRC_ALPHA;

	case kHwBlendDestAlpha:
		return TGL_DST_ALPHA;

	case kHwBlendInvDestAlpha:
		return TGL_ONE_MINUS_DST_ALPHA;

	default:
		break;
	}

	warning("TinyGlDevice::mapDestBlend(): unsupported destination blend factor %u", value);
	return TGL_ZERO;
}

uint32 TinyGlDevice::mapAddress(uint32 value) {
	switch (value) {
	case kHwAddressMirror:
		return TGL_MIRRORED_REPEAT;

	case kHwAddressClamp:
	case kHwAddressBorder:
		return TGL_CLAMP_TO_EDGE;

	default:
		break;
	}

	return TGL_REPEAT;
}

uint32 TinyGlDevice::mapCombine(int32 function) {
	switch (function) {
	case kHwCombineReplace:
		return TGL_REPLACE;

	case kHwCombineAdd:
		return TGL_ADD;

	default:
		break;
	}

	return TGL_MODULATE;
}

uint32 TinyGlDevice::mapSource(int32 source) {
	switch (source) {
	case kHwSourceTexture:
		return TGL_TEXTURE;

	case kHwSourceConstant:
		return TGL_CONSTANT;

	default:
		break;
	}

	return TGL_PRIMARY_COLOR;
}

uint32 TinyGlDevice::mapOperand(bool alphaChannel, int32 operand) {
	if (alphaChannel) {
		return operand == kHwOperandOneMinusAlpha ? TGL_ONE_MINUS_SRC_ALPHA : TGL_SRC_ALPHA;
	}

	switch (operand) {
	case kHwOperandOneMinusColor:
		return TGL_ONE_MINUS_SRC_COLOR;

	case kHwOperandAlpha:
		return TGL_SRC_ALPHA;

	default:
		break;
	}

	return TGL_SRC_COLOR;
}

bool TinyGlDevice::isDiffuseAlphaBlend(const HwStagePlan &plan) {
	const HwCombine &color = plan.color;

	return color.function == kHwCombineInterpolate && color.scale == 1 &&
		color.source[0] == kHwSourceTexture && color.operand[0] == kHwOperandColor &&
		color.source[1] == kHwSourcePrimary && color.operand[1] == kHwOperandColor &&
		color.source[2] == kHwSourcePrimary && color.operand[2] == kHwOperandAlpha;
}

bool TinyGlDevice::isTextureDiffuseAlpha(const HwStagePlan &plan) {
	const HwCombine &alpha = plan.alpha;
	if (alpha.function != kHwCombineModulate || alpha.scale != 1) {
		return false;
	}

	bool textureFirst = alpha.source[0] == kHwSourceTexture && alpha.source[1] == kHwSourcePrimary;
	bool primaryFirst = alpha.source[0] == kHwSourcePrimary && alpha.source[1] == kHwSourceTexture;

	return (textureFirst || primaryFirst) && alpha.operand[0] == kHwOperandAlpha && alpha.operand[1] == kHwOperandAlpha;
}

bool TinyGlDevice::isDefaultModulate(const HwStagePlan &plan) {
	const HwCombine &color = plan.color;
	if (color.function != kHwCombineModulate || color.scale != 1 || color.operand[0] != kHwOperandColor || color.operand[1] != kHwOperandColor) {
		return false;
	}

	bool textureFirst = color.source[0] == kHwSourceTexture && color.source[1] == kHwSourcePrimary;
	bool primaryFirst = color.source[0] == kHwSourcePrimary && color.source[1] == kHwSourceTexture;

	return (textureFirst || primaryFirst) && isTextureDiffuseAlpha(plan);
}

bool TinyGlDevice::isCombineSupported(const HwStagePlan &plan) {
	const HwCombine *combines[2] = { &plan.color, &plan.alpha };

	for (int32 i = 0; i < 2; i++) {
		const HwCombine *combine = combines[i];
		if (!combine->supported || combine->scale != 1) {
			return false;
		}

		if (combine->function != kHwCombineReplace && combine->function != kHwCombineModulate && combine->function != kHwCombineAdd) {
			return false;
		}

		for (int32 j = 0; j < 2; j++) {
			if (i == 0 && combine->operand[j] == kHwOperandOneMinusAlpha) {
				return false;
			}
		}
	}

	return true;
}

bool TinyGlDevice::isOpaqueTriangle(const HwVertex *triangle) {
	return (triangle[0].diffuse >> 24) == 0xFF && (triangle[1].diffuse >> 24) == 0xFF && (triangle[2].diffuse >> 24) == 0xFF;
}

uint32 TinyGlDevice::passColor(uint32 diffuse, int32 pass) {
	uint32 alphaValue = diffuse >> 24;

	if (pass == kPassBlendFirst) {
		uint32 red = (((diffuse >> 16) & 0xFF) * (255 - alphaValue) + 127) / 255;
		uint32 green = (((diffuse >> 8) & 0xFF) * (255 - alphaValue) + 127) / 255;
		uint32 blue = ((diffuse & 0xFF) * (255 - alphaValue) + 127) / 255;

		return (alphaValue << 24) | (red << 16) | (green << 8) | blue;
	}

	if (pass == kPassBlendSecond) {
		return (alphaValue << 24) | (alphaValue << 16) | (alphaValue << 8) | alphaValue;
	}

	return diffuse;
}

float TinyGlDevice::depthReciprocal(const HwVertex *vertex) const {
	if (!_projectionKnown) {
		return vertex->rhw;
	}

	float expected = (_projectionScale - vertex->z) / _projectionOffset;
	float difference = vertex->rhw - expected;
	if (difference < 0.0f) {
		difference = -difference;
	}

	if (expected <= 0.0f || difference <= expected * kConsistency) {
		return vertex->rhw;
	}

	return expected;
}

void TinyGlDevice::computeUvShift(const HwVertex *triangle, float *shiftU, float *shiftV) const {
	float minU = triangle[0].u;
	float maxU = minU;
	float minV = triangle[0].v;
	float maxV = minV;

	*shiftU = 0.0f;
	*shiftV = 0.0f;

	for (int32 corner = 1; corner < 3; corner++) {
		if (triangle[corner].u < minU) {
			minU = triangle[corner].u;
		}

		if (triangle[corner].u > maxU) {
			maxU = triangle[corner].u;
		}

		if (triangle[corner].v < minV) {
			minV = triangle[corner].v;
		}

		if (triangle[corner].v > maxV) {
			maxV = triangle[corner].v;
		}
	}

	if (minU < -kUvLimit || maxU > kUvLimit) {
		*shiftU = 2.0f * (float)floor(minU * 0.5f);
	}

	if (minV < -kUvLimit || maxV > kUvLimit) {
		*shiftV = 2.0f * (float)floor(minV * 0.5f);
	}

	if (maxU - *shiftU > 250.0f || maxV - *shiftV > 250.0f) {
		warning("TinyGlDevice::computeUvShift(): texture coordinates out of range");
	}
}

void TinyGlDevice::emitVertex(const HwVertex *vertex, int32 pass, bool textured, float shiftU, float shiftV) {
	float reciprocal = depthReciprocal(vertex);
	float depth = 1.0f / reciprocal;
	float normalizedX = 2.0f * (vertex->x + kPixelBias) / ((float)_bufferWidth - 0.5f) - 1.0f;
	float normalizedY = 1.0f - 2.0f * (vertex->y + kPixelBias) / ((float)_bufferHeight - 0.5f);
	uint32 color = passColor(vertex->diffuse, pass);

	tglColor4ub((TGLubyte)((color >> 16) & 0xFF), (TGLubyte)((color >> 8) & 0xFF), (TGLubyte)(color & 0xFF), (TGLubyte)(color >> 24));

	if (textured) {
		tglTexCoord2f(vertex->u - shiftU, vertex->v - shiftV);
	}

	tglVertex3f(normalizedX * depth, normalizedY * depth, depth);
}

void TinyGlDevice::emitTriangles(const HwVertex *triangles, int32 vertexCount, int32 pass, bool textured) {
	uint32 addressU = _stageState[0][kHwStageAddressU];
	uint32 addressV = _stageState[0][kHwStageAddressV];
	bool shiftU = textured && (addressU == kHwAddressWrap || addressU == kHwAddressMirror);
	bool shiftV = textured && (addressV == kHwAddressWrap || addressV == kHwAddressMirror);
	int32 done = 0;
	while (done < vertexCount) {
		int32 batch = MIN<int32>(kBatchVertices, vertexCount - done);
		if (_queuedVertices + batch > kMaxQueuedVertices) {
			flushDraws();
		}

		tglBegin(TGL_TRIANGLES);

		for (int32 i = done; i < done + batch; i += 3) {
			float offsetU = 0.0f;
			float offsetV = 0.0f;

			if (shiftU || shiftV) {
				float candidateU;
				float candidateV;

				computeUvShift(&triangles[i], &candidateU, &candidateV);

				if (shiftU) {
					offsetU = candidateU;
				}

				if (shiftV) {
					offsetV = candidateV;
				}
			}

			for (int32 corner = 0; corner < 3; corner++) {
				emitVertex(&triangles[i + corner], pass, textured, offsetU, offsetV);
			}
		}

		tglEnd();
		queueCounted(1, batch);
		done += batch;
	}
}

void TinyGlDevice::applyRenderState(const HwAlphaTest &test, bool secondPass) {
	if (isDepthTestActive()) {
		tglEnable(TGL_DEPTH_TEST);
	} else {
		tglDisable(TGL_DEPTH_TEST);
	}

	uint32 depthFunction = _renderState[kHwStateZFunc];
	if (secondPass && depthFunction != kHwCompareAlways) {
		depthFunction = kHwCompareLessEqual;
	}

	tglDepthFunc(mapCompare(depthFunction));
	tglDepthMask((TGLboolean)((!secondPass && isDepthWriteActive()) ? 1 : 0));

	if (secondPass) {
		tglEnable(TGL_BLEND);
		tglBlendFunc(TGL_SRC_ALPHA, TGL_ONE);
	} else if (_renderState[kHwStateAlphaBlendEnable] != 0) {
		tglEnable(TGL_BLEND);
		tglBlendFunc(mapSourceBlend(_renderState[kHwStateSrcBlend]), mapDestBlend(_renderState[kHwStateDestBlend]));
	} else {
		tglDisable(TGL_BLEND);
	}

	if (test.enabled) {
		tglEnable(TGL_ALPHA_TEST);
		tglAlphaFunc(mapCompare(test.function), ((float)test.reference + 0.5f) / 255.0f);
	} else {
		tglDisable(TGL_ALPHA_TEST);
	}

	switch (_renderState[kHwStateCullMode]) {
	case kHwCullClockwise:
		tglEnable(TGL_CULL_FACE);
		tglCullFace(TGL_BACK);
		break;

	case kHwCullCounterClockwise:
		tglEnable(TGL_CULL_FACE);
		tglCullFace(TGL_FRONT);
		break;

	default:
		tglDisable(TGL_CULL_FACE);
		break;
	}

	switch (_renderState[kHwStateFillMode]) {
	case kHwFillPoint:
		tglPolygonMode(TGL_FRONT_AND_BACK, TGL_POINT);
		break;

	case kHwFillWire:
		tglPolygonMode(TGL_FRONT_AND_BACK, TGL_LINE);
		break;

	default:
		tglPolygonMode(TGL_FRONT_AND_BACK, TGL_FILL);
		break;
	}

	if (_renderState[kHwStateFogEnable] != 0 && (_warnings & kHwWarnFog) == 0) {
		_warnings |= kHwWarnFog;
		warning("TinyGlDevice::applyRenderState(): table fog is not supported by the TinyGL back end");
	}
}

void TinyGlDevice::applyCombineEnvironment(const HwStagePlan &plan) {
	const HwCombine *combines[2] = { &plan.color, &plan.alpha };
	bool constant = false;

	tglTexEnvi(TGL_TEXTURE_ENV, TGL_TEXTURE_ENV_MODE, TGL_COMBINE);

	for (int32 i = 0; i < 2; i++) {
		const HwCombine *combine = combines[i];
		bool alphaChannel = i == 1;
		int32 second = combine->function == kHwCombineReplace ? 0 : 1;
		TGLenum combineName = TGL_COMBINE_RGB;
		TGLenum sourceName0 = TGL_SOURCE0_RGB;
		TGLenum operandName0 = TGL_OPERAND0_RGB;
		TGLenum sourceName1 = TGL_SOURCE1_RGB;
		TGLenum operandName1 = TGL_OPERAND1_RGB;

		if (alphaChannel) {
			combineName = TGL_COMBINE_ALPHA;
			sourceName0 = TGL_SOURCE0_ALPHA;
			operandName0 = TGL_OPERAND0_ALPHA;
			sourceName1 = TGL_SOURCE1_ALPHA;
			operandName1 = TGL_OPERAND1_ALPHA;
		}

		tglTexEnvi(TGL_TEXTURE_ENV, combineName, (TGLint)mapCombine(combine->function));
		tglTexEnvi(TGL_TEXTURE_ENV, sourceName0, (TGLint)mapSource(combine->source[0]));
		tglTexEnvi(TGL_TEXTURE_ENV, operandName0, (TGLint)mapOperand(alphaChannel, combine->operand[0]));
		tglTexEnvi(TGL_TEXTURE_ENV, sourceName1, (TGLint)mapSource(combine->source[second]));
		tglTexEnvi(TGL_TEXTURE_ENV, operandName1, (TGLint)mapOperand(alphaChannel, combine->operand[second]));

		if (combine->source[0] == kHwSourceConstant || (second == 1 && combine->source[1] == kHwSourceConstant)) {
			constant = true;
		}
	}

	if (constant) {
		TGLfloat color[4];

		color[0] = (float)((plan.constant >> 16) & 0xFF) / 255.0f;
		color[1] = (float)((plan.constant >> 8) & 0xFF) / 255.0f;
		color[2] = (float)(plan.constant & 0xFF) / 255.0f;
		color[3] = (float)(plan.constant >> 24) / 255.0f;
		tglTexEnvfv(TGL_TEXTURE_ENV, TGL_TEXTURE_ENV_COLOR, color);
	}
}

void TinyGlDevice::applyTextureEnvironment(const HwStagePlan &plan, bool textured, int32 pass) {
	if (!textured) {
		return;
	}

	if (pass == kPassBlendSecond) {
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_TEXTURE_ENV_MODE, TGL_MODULATE);
		return;
	}

	if (pass == kPassReplace || pass == kPassBlendFirst) {
		TGLint source = TGL_PRIMARY_COLOR;

		if (pass == kPassReplace) {
			source = TGL_TEXTURE;
		}

		tglTexEnvi(TGL_TEXTURE_ENV, TGL_TEXTURE_ENV_MODE, TGL_COMBINE);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_COMBINE_RGB, TGL_REPLACE);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_SOURCE0_RGB, source);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_OPERAND0_RGB, TGL_SRC_COLOR);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_SOURCE1_RGB, TGL_PRIMARY_COLOR);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_OPERAND1_RGB, TGL_SRC_COLOR);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_COMBINE_ALPHA, TGL_MODULATE);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_SOURCE0_ALPHA, TGL_TEXTURE);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_OPERAND0_ALPHA, TGL_SRC_ALPHA);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_SOURCE1_ALPHA, TGL_PRIMARY_COLOR);
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_OPERAND1_ALPHA, TGL_SRC_ALPHA);
		return;
	}

	if (isDefaultModulate(plan) || !isCombineSupported(plan)) {
		tglTexEnvi(TGL_TEXTURE_ENV, TGL_TEXTURE_ENV_MODE, TGL_MODULATE);
		return;
	}

	applyCombineEnvironment(plan);
}

void TinyGlDevice::bindTexture(bool textured) {
	if (!textured) {
		tglDisable(TGL_TEXTURE_2D);
		return;
	}

	const uint32 *stage = _stageState[0];
	bool bilinear = stage[kHwStageMagFilter] == kHwFilterLinear || stage[kHwStageMinFilter] == kHwFilterLinear;
	uint32 handle = static_cast<TinyGlTexture *>(_texture)->acquire(bilinear);
	if (handle == 0) {
		tglDisable(TGL_TEXTURE_2D);
		return;
	}

	tglEnable(TGL_TEXTURE_2D);
	tglBindTexture(TGL_TEXTURE_2D, handle);
	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_WRAP_S, (TGLint)mapAddress(stage[kHwStageAddressU]));
	tglTexParameteri(TGL_TEXTURE_2D, TGL_TEXTURE_WRAP_T, (TGLint)mapAddress(stage[kHwStageAddressV]));
}

void TinyGlDevice::drawDiffuseAlpha(int32 vertexCount, const HwStagePlan &plan, const HwAlphaTest &test) {
	int32 index = 0;
	while (index < vertexCount) {
		if (isOpaqueTriangle(&_triangles[(uint32)index])) {
			int32 end = index + 3;
			while (end < vertexCount && end - index < kBatchVertices && isOpaqueTriangle(&_triangles[(uint32)end])) {
				end += 3;
			}

			applyRenderState(test, false);
			applyTextureEnvironment(plan, true, kPassReplace);
			emitTriangles(&_triangles[(uint32)index], end - index, kPassNormal, true);
			index = end;
			continue;
		}

		applyRenderState(test, false);
		applyTextureEnvironment(plan, true, kPassBlendFirst);
		emitTriangles(&_triangles[(uint32)index], 3, kPassBlendFirst, true);
		applyRenderState(test, true);
		applyTextureEnvironment(plan, true, kPassBlendSecond);
		emitTriangles(&_triangles[(uint32)index], 3, kPassBlendSecond, true);
		index += 3;
	}
}

int32 TinyGlDevice::drawPrimitive(int32 primitiveType, const HwVertex *vertices, int32 vertexCount, uint32 flags) {
	if (!_context) {
		return kHwFailure;
	}

	if (primitiveType != kHwTriangleList) {
		warning("TinyGlDevice::drawPrimitive(): unsupported primitive type %d", primitiveType);
		return kHwFailure;
	}

	int32 count = buildTriangles(vertices, vertexCount);
	if (count == 0) {
		return kHwOk;
	}

	activate();

	if (_matrixDirty) {
		applyProjection();
	}

	HwStagePlan plan;
	HwAlphaTest test;

	describeStage(&plan);
	resolveAlphaTest(&test);

	bool textured = plan.enabled && _texture && (plan.color.usesTexture || plan.alpha.usesTexture);
	bool diffuseAlpha = false;

	if (textured && isDiffuseAlphaBlend(plan)) {
		bool blendReady = _renderState[kHwStateAlphaBlendEnable] != 0 && _renderState[kHwStateSrcBlend] == kHwBlendSrcAlpha && _renderState[kHwStateDestBlend] == kHwBlendInvSrcAlpha;
		if (blendReady && isTextureDiffuseAlpha(plan)) {
			diffuseAlpha = true;
		} else if ((_warnings & kHwWarnBlend) == 0) {
			_warnings |= kHwWarnBlend;
			warning("TinyGlDevice::drawPrimitive(): the diffuse alpha blend needs the source alpha blend, modulate is used");
		}
	}

	bindTexture(textured);

	if (diffuseAlpha) {
		if (!_translucent) {
			applyRenderState(test, false);
			applyTextureEnvironment(plan, true, kPassReplace);
			emitTriangles(&_triangles[0], count, kPassNormal, true);
		} else {
			drawDiffuseAlpha(count, plan, test);
		}

		return kHwOk;
	}

	applyRenderState(test, false);
	applyTextureEnvironment(plan, textured, kPassNormal);
	emitTriangles(&_triangles[0], count, kPassNormal, textured);
	return kHwOk;
}

HwDevice *createTinyGlDevice(int32 colorBits) {
	return new TinyGlDevice(colorBits);
}

} // End of namespace E3d
} // End of namespace ZeroComico

#else

namespace ZeroComico {
namespace E3d {

HwDevice *createTinyGlDevice(int32 colorBits) {
	return nullptr;
}

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
