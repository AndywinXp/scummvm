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

#include "zerocomico/e3d/hw_device_opengl.h"

#if defined(USE_OPENGL_GAME)

#include "common/array.h"
#include "common/endian.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "graphics/opengl/system_headers.h"
#include "graphics/opengl/context.h"

#include "zerocomico/e3d/hw_device.h"

namespace ZeroComico {
namespace E3d {

static const float kPixelBias = 0.5f;
static const int32 kInvalidSampler = -1;

static GLint mapWrap(uint32 value) {
	switch (value) {
	case kHwAddressMirror:
		if (OpenGLContext.textureMirrorRepeatSupported) {
			return GL_MIRRORED_REPEAT;
		}

		return GL_REPEAT;

	case kHwAddressClamp:
	case kHwAddressBorder:
		if (OpenGLContext.textureEdgeClampSupported) {
			return GL_CLAMP_TO_EDGE;
		}

		return GL_CLAMP;

	default:
		break;
	}

	return GL_REPEAT;
}

class OpenGlDevice;

class OpenGlTexture : public HwTextureBase {
public:
	OpenGlTexture(OpenGlDevice *owner, int32 textureWidth, int32 textureHeight, const uint32 *descriptor);
	~OpenGlTexture() override;

	void detach() override;

	void bind(uint32 addressU, uint32 addressV, bool bilinear);
	void releaseName();

private:
	void upload();

	OpenGlDevice *_glDevice;
	GLuint _name;
	uint32 _uploadedVersion;
	bool _allocated;
	int32 _appliedWrapS;
	int32 _appliedWrapT;
	int32 _appliedFilter;
};

class OpenGlDevice : public HwDeviceBase {
public:
	OpenGlDevice();
	~OpenGlDevice() override;

	bool isReady() override;
	uint8 *lockSurface(bool primary, bool readOnly, int32 *pitch) override;
	void unlockSurface(bool primary) override;
	void discardBackBuffer() override;
	void setWindowSize(int32 width, int32 height) override;
	void getWindowOrigin(int32 *x, int32 *y) override;
	void getViewSize(int32 *width, int32 *height) override;
	int32 present(const int32 *destinationRect, bool fullscreen, bool stereo) override;
	int32 beginScene() override;
	int32 endScene() override;
	int32 clear(const int32 *rect, bool color, bool depth, uint32 colorValue) override;
	int32 drawPrimitive(int32 primitiveType, const HwVertex *vertices, int32 vertexCount, uint32 flags) override;

	bool hasContext() const { return _surfacesCreated; }

protected:
	bool createBackBuffer(int32 width, int32 height) override;
	HwTextureBase *newTexture(int32 width, int32 height, const uint32 *descriptor) override;
	uint32 getExtraRasterCaps() const override;

private:
	void prepareFrame();
	void setupFrame();
	void updateOrigin();
	void clearBorders();
	void syncToGpu();
	void uploadShadow();
	void readBack();
	void applyRenderStates(const HwAlphaTest &test);
	bool applyFog();
	void applyTexture(const HwStagePlan &plan, bool textured);
	void applyCombine(bool alphaChannel, const HwCombine &combine);
	void emitVertex(const HwVertex *vertex, bool textured, bool fog);

	static GLenum mapCompare(uint32 value);
	static GLenum mapBlend(uint32 value);
	static GLenum mapFunction(int32 function);
	static GLenum mapSource(int32 source);
	static GLenum mapOperand(bool alphaChannel, int32 operand);

	bool _frameDirty;
	bool _cpuAhead;
	bool _gpuAhead;
	bool _lockReadOnly;
	int32 _windowWidth;
	int32 _windowHeight;
	int32 _originX;
	int32 _originY;
	int32 _viewWidth;
	int32 _viewHeight;
	int32 _shadowTextureWidth;
	int32 _shadowTextureHeight;
	GLuint _shadowTexture;
	Common::Array<uint8> _shadow;
	Common::Array<uint8> _transfer;
};

OpenGlTexture::OpenGlTexture(OpenGlDevice *owner, int32 textureWidth, int32 textureHeight, const uint32 *descriptor) : HwTextureBase(owner, textureWidth, textureHeight, descriptor) {
	_glDevice = owner;
	_name = 0;
	_uploadedVersion = 0;
	_allocated = false;
	_appliedWrapS = kInvalidSampler;
	_appliedWrapT = kInvalidSampler;
	_appliedFilter = kInvalidSampler;
}

OpenGlTexture::~OpenGlTexture() {
	releaseName();
}

void OpenGlTexture::detach() {
	_glDevice = nullptr;
	_name = 0;
	HwTextureBase::detach();
}

void OpenGlTexture::releaseName() {
	if (_name != 0 && _glDevice && _glDevice->hasContext()) {
		glDeleteTextures(1, &_name);
	}

	_name = 0;
	_allocated = false;
}

void OpenGlTexture::upload() {
	Common::Array<uint8> pixels((uint32)(_width * _height * 4));

	convertToRgba(&pixels[0]);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

	if (!_allocated) {
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, _width, _height, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
		_allocated = true;
	} else {
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, _width, _height, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
	}

	_uploadedVersion = _version;
}

void OpenGlTexture::bind(uint32 addressU, uint32 addressV, bool bilinear) {
	if (_name == 0) {
		glGenTextures(1, &_name);
		_appliedWrapS = kInvalidSampler;
		_appliedWrapT = kInvalidSampler;
		_appliedFilter = kInvalidSampler;
		_allocated = false;
	}

	glBindTexture(GL_TEXTURE_2D, _name);

	if (!_allocated || _uploadedVersion != _version) {
		upload();
	}

	int32 filter = bilinear ? 1 : 0;
	if (_appliedFilter != filter) {
		GLint mode = GL_NEAREST;

		if (bilinear) {
			mode = GL_LINEAR;
		}

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mode);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mode);
		_appliedFilter = filter;
	}

	GLint wrapS = mapWrap(addressU);
	GLint wrapT = mapWrap(addressV);

	if (_appliedWrapS != wrapS) {
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapS);
		_appliedWrapS = wrapS;
	}

	if (_appliedWrapT != wrapT) {
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapT);
		_appliedWrapT = wrapT;
	}
}

OpenGlDevice::OpenGlDevice() {
	_frameDirty = true;
	_cpuAhead = false;
	_gpuAhead = false;
	_lockReadOnly = true;
	_windowWidth = 0;
	_windowHeight = 0;
	_originX = 0;
	_originY = 0;
	_viewWidth = 0;
	_viewHeight = 0;
	_shadowTextureWidth = 0;
	_shadowTextureHeight = 0;
	_shadowTexture = 0;
}

OpenGlDevice::~OpenGlDevice() {
	if (_surfacesCreated) {
		for (uint32 i = 0; i < _textures.size(); i++) {
			static_cast<OpenGlTexture *>(_textures[i])->releaseName();
		}

		if (_shadowTexture != 0) {
			glDeleteTextures(1, &_shadowTexture);
		}
	}

	_shadowTexture = 0;
}

bool OpenGlDevice::isReady() {
	return _surfacesCreated;
}

uint32 OpenGlDevice::getExtraRasterCaps() const {
	if (OpenGLContext.type == OpenGL::kContextGL && OpenGLContext.isGLVersionOrHigher(1, 4)) {
		return 0x100;
	}

	return 0;
}

bool OpenGlDevice::createBackBuffer(int32 width, int32 height) {
	if (OpenGLContext.type != OpenGL::kContextGL || !OpenGLContext.isGLVersionOrHigher(1, 3)) {
		warning("OpenGlDevice::createBackBuffer(): a classic OpenGL 1.3 context is required");
		return false;
	}

	uint32 descriptor[8];
	HwPixelLayout layout;

	fillDescriptor(descriptor, kHwTexelArgb8888);
	layout.set(descriptor);

	uint32 shadowSize = (uint32)(width * height * layout.bytes);

	_shadow.resize(shadowSize);
	memset(&_shadow[0], 0, shadowSize);
	setBackBuffer(layout, descriptor, width * layout.bytes);

	_shadowTextureWidth = width;
	_shadowTextureHeight = height;
	updateOrigin();

	if (!OpenGLContext.NPOTSupported) {
		_shadowTextureWidth = 1;
		_shadowTextureHeight = 1;

		while (_shadowTextureWidth < width) {
			_shadowTextureWidth <<= 1;
		}

		while (_shadowTextureHeight < height) {
			_shadowTextureHeight <<= 1;
		}
	}

	_frameDirty = true;
	prepareFrame();

	if (_shadowTexture != 0) {
		glDeleteTextures(1, &_shadowTexture);
	}

	glGenTextures(1, &_shadowTexture);
	glBindTexture(GL_TEXTURE_2D, _shadowTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, mapWrap(kHwAddressClamp));
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, mapWrap(kHwAddressClamp));
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, _shadowTextureWidth, _shadowTextureHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDepthMask(GL_TRUE);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClearDepth(1.0);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);

	_cpuAhead = false;
	_gpuAhead = false;
	return true;
}

HwTextureBase *OpenGlDevice::newTexture(int32 width, int32 height, const uint32 *descriptor) {
	if (!_surfacesCreated) {
		warning("OpenGlDevice::newTexture(): no context");
		return nullptr;
	}

	return new OpenGlTexture(this, width, height, descriptor);
}

void OpenGlDevice::prepareFrame() {
	if (_frameDirty) {
		setupFrame();
	}
}

void OpenGlDevice::updateOrigin() {
	_originX = 0;
	_originY = 0;
	_viewWidth = _width;
	_viewHeight = _height;

	if (_windowWidth > 0 && _windowHeight > 0 && _width > 0 && _height > 0 && (_windowWidth < _width || _windowHeight < _height)) {
		float scaleX = (float)_windowWidth / (float)_width;
		float scaleY = (float)_windowHeight / (float)_height;
		float scale = MIN(scaleX, scaleY);

		_viewWidth = MAX<int32>(1, (int32)((float)_width * scale));
		_viewHeight = MAX<int32>(1, (int32)((float)_height * scale));
	}

	if (_windowWidth > _viewWidth) {
		_originX = (_windowWidth - _viewWidth) / 2;
	}

	if (_windowHeight > _viewHeight) {
		_originY = (_windowHeight - _viewHeight) / 2;
	}
}

void OpenGlDevice::getViewSize(int32 *width, int32 *height) {
	*width = _viewWidth;
	*height = _viewHeight;
}

void OpenGlDevice::setWindowSize(int32 width, int32 height) {
	_windowWidth = width;
	_windowHeight = height;
	updateOrigin();
	_frameDirty = true;
}

void OpenGlDevice::getWindowOrigin(int32 *x, int32 *y) {
	*x = _originX;
	*y = _originY;
}

void OpenGlDevice::clearBorders() {
	if (_originX == 0 && _originY == 0) {
		return;
	}

	int32 rightStart = _originX + _viewWidth;
	int32 topStart = _originY + _viewHeight;

	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glEnable(GL_SCISSOR_TEST);

	if (_originX > 0) {
		glScissor(0, 0, _originX, _windowHeight);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	if (_windowWidth > rightStart) {
		glScissor(rightStart, 0, _windowWidth - rightStart, _windowHeight);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	if (_originY > 0) {
		glScissor(_originX, 0, _viewWidth, _originY);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	if (_windowHeight > topStart) {
		glScissor(_originX, topStart, _viewWidth, _windowHeight - topStart);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	glDisable(GL_SCISSOR_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
}

void OpenGlDevice::setupFrame() {
	glViewport(_originX, _originY, _viewWidth, _viewHeight);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_COLOR_MATERIAL);
	glDisable(GL_DITHER);
	glDisable(GL_LINE_SMOOTH);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
	glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);
	glShadeModel(GL_SMOOTH);
	glFrontFace(GL_CCW);
	glPointSize(1.0f);
	glLineWidth(1.0f);
	glActiveTexture(GL_TEXTURE0);
	glMatrixMode(GL_TEXTURE);
	glLoadIdentity();
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	_frameDirty = false;
}

void OpenGlDevice::syncToGpu() {
	if (_cpuAhead) {
		uploadShadow();
		_cpuAhead = false;
	}
}

void OpenGlDevice::uploadShadow() {
	prepareFrame();

	bool direct = OpenGLContext.bgraSupported;
	GLenum format = GL_RGBA;
	const uint8 *data = &_shadow[0];

	if (direct) {
		format = GL_BGRA;
	} else {
		int32 total = _width * _height;
		const uint8 *source = &_shadow[0];

		_transfer.resize((uint32)(total * 4));

		uint8 *target = &_transfer[0];

		for (int32 i = 0; i < total; i++) {
			uint32 raw = _backLayout.readPixel(source);

			target[0] = _backLayout.channel(raw, 0);
			target[1] = _backLayout.channel(raw, 1);
			target[2] = _backLayout.channel(raw, 2);
			target[3] = 255;
			source += _backLayout.bytes;
			target += 4;
		}

		data = &_transfer[0];
	}

	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_FOG);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, _shadowTexture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, _width, _height, format, GL_UNSIGNED_BYTE, data);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	float maxS = (float)_width / (float)_shadowTextureWidth;
	float maxT = (float)_height / (float)_shadowTextureHeight;

	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(0.0f, 0.0f);
	glVertex2f(-1.0f, 1.0f);
	glTexCoord2f(0.0f, maxT);
	glVertex2f(-1.0f, -1.0f);
	glTexCoord2f(maxS, 0.0f);
	glVertex2f(1.0f, 1.0f);
	glTexCoord2f(maxS, maxT);
	glVertex2f(1.0f, -1.0f);
	glEnd();
	glDisable(GL_TEXTURE_2D);
}

void OpenGlDevice::readBack() {
	prepareFrame();
	g_system->presentBuffer();

	bool direct = OpenGLContext.bgraSupported;
	GLenum format = GL_RGBA;

	if (direct) {
		format = GL_BGRA;
	}

	_transfer.resize((uint32)(_viewWidth * _viewHeight * 4));
	glPixelStorei(GL_PACK_ALIGNMENT, 4);
	glReadPixels(_originX, _originY, _viewWidth, _viewHeight, format, GL_UNSIGNED_BYTE, &_transfer[0]);

	if (_viewWidth != _width || _viewHeight != _height) {
		Common::Array<uint8> scaled;

		scaled.resize((uint32)(_width * _height * 4));

		for (int32 row = 0; row < _height; row++) {
			int32 sourceRow = row * _viewHeight / _height;

			for (int32 column = 0; column < _width; column++) {
				int32 sourceColumn = column * _viewWidth / _width;

				memcpy(&scaled[(uint32)((row * _width + column) * 4)], &_transfer[(uint32)((sourceRow * _viewWidth + sourceColumn) * 4)], 4);
			}
		}

		_transfer = scaled;
	}

	for (int32 row = 0; row < _height; row++) {
		const uint8 *in = &_transfer[(uint32)((_height - 1 - row) * _width * 4)];
		uint8 *out = &_shadow[(uint32)(row * _backPitch)];

		if (direct) {
			memcpy(out, in, (size_t)(_width * 4));
			continue;
		}

		for (int32 column = 0; column < _width; column++) {
			_backLayout.writePixel(out, _backLayout.compose(in[0], in[1], in[2], 255));
			in += 4;
			out += _backLayout.bytes;
		}
	}
}

uint8 *OpenGlDevice::lockSurface(bool primary, bool readOnly, int32 *pitch) {
	if (!_surfacesCreated) {
		return nullptr;
	}

	if (_gpuAhead) {
		readBack();
		_gpuAhead = false;
	}

	_lockReadOnly = readOnly;
	*pitch = _backPitch;
	return &_shadow[0];
}

void OpenGlDevice::unlockSurface(bool primary) {
	_cpuAhead = true;
}

void OpenGlDevice::discardBackBuffer() {
	_gpuAhead = false;
}

int32 OpenGlDevice::present(const int32 *destinationRect, bool fullscreen, bool stereo) {
	if (!_surfacesCreated) {
		return kHwFailure;
	}

	prepareFrame();

	syncToGpu();
	clearBorders();
	g_system->updateScreen();
	_frameDirty = true;
	return kHwOk;
}

int32 OpenGlDevice::beginScene() {
	if (!_surfacesCreated) {
		return kHwFailure;
	}

	prepareFrame();
	return kHwOk;
}

int32 OpenGlDevice::endScene() {
	return _surfacesCreated ? kHwOk : kHwFailure;
}

int32 OpenGlDevice::clear(const int32 *rect, bool color, bool depth, uint32 colorValue) {
	if (!_surfacesCreated) {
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

	prepareFrame();

	bool coversAll = left == 0 && top == 0 && right == _width && bottom == _height;

	if (color) {
		if (coversAll) {
			_cpuAhead = false;
		} else {
			syncToGpu();
		}
	}

	GLbitfield mask = 0;

	glEnable(GL_SCISSOR_TEST);
	if (_viewWidth != _width || _viewHeight != _height) {
		int32 scissorLeft = left * _viewWidth / _width;
		int32 scissorRight = (right * _viewWidth + _width - 1) / _width;
		int32 scissorTop = top * _viewHeight / _height;
		int32 scissorBottom = (bottom * _viewHeight + _height - 1) / _height;

		glScissor(_originX + scissorLeft, _originY + _viewHeight - scissorBottom, scissorRight - scissorLeft, scissorBottom - scissorTop);
	} else {
		glScissor(_originX + left, _originY + _height - bottom, right - left, bottom - top);
	}

	if (color) {
		glClearColor((float)((colorValue >> 16) & 0xFF) / 255.0f, (float)((colorValue >> 8) & 0xFF) / 255.0f, (float)(colorValue & 0xFF) / 255.0f, 1.0f);
		mask |= GL_COLOR_BUFFER_BIT;
	}

	if (depth) {
		glDepthMask(GL_TRUE);
		glClearDepth(1.0);
		mask |= GL_DEPTH_BUFFER_BIT;
	}

	if (mask != 0) {
		glClear(mask);
	}

	glDisable(GL_SCISSOR_TEST);

	if (color) {
		_gpuAhead = true;
	}

	return kHwOk;
}

GLenum OpenGlDevice::mapCompare(uint32 value) {
	switch (value) {
	case kHwCompareNever:
		return GL_NEVER;

	case kHwCompareLess:
		return GL_LESS;

	case kHwCompareEqual:
		return GL_EQUAL;

	case kHwCompareLessEqual:
		return GL_LEQUAL;

	case kHwCompareGreater:
		return GL_GREATER;

	case kHwCompareNotEqual:
		return GL_NOTEQUAL;

	case kHwCompareGreaterEqual:
		return GL_GEQUAL;

	default:
		break;
	}

	return GL_ALWAYS;
}

GLenum OpenGlDevice::mapBlend(uint32 value) {
	switch (value) {
	case kHwBlendZero:
		return GL_ZERO;

	case kHwBlendOne:
		return GL_ONE;

	case kHwBlendSrcColor:
		return GL_SRC_COLOR;

	case kHwBlendInvSrcColor:
		return GL_ONE_MINUS_SRC_COLOR;

	case kHwBlendSrcAlpha:
		return GL_SRC_ALPHA;

	case kHwBlendInvSrcAlpha:
		return GL_ONE_MINUS_SRC_ALPHA;

	case kHwBlendDestAlpha:
		return GL_DST_ALPHA;

	case kHwBlendInvDestAlpha:
		return GL_ONE_MINUS_DST_ALPHA;

	case kHwBlendDestColor:
		return GL_DST_COLOR;

	case kHwBlendInvDestColor:
		return GL_ONE_MINUS_DST_COLOR;

	case kHwBlendSrcAlphaSaturate:
		return GL_SRC_ALPHA_SATURATE;

	default:
		break;
	}

	warning("OpenGlDevice::mapBlend(): unsupported blend factor %u", value);
	return GL_ONE;
}

GLenum OpenGlDevice::mapFunction(int32 function) {
	switch (function) {
	case kHwCombineReplace:
		return GL_REPLACE;

	case kHwCombineAdd:
		return GL_ADD;

	case kHwCombineAddSigned:
		return GL_ADD_SIGNED;

	case kHwCombineSubtract:
		return GL_SUBTRACT;

	case kHwCombineInterpolate:
		return GL_INTERPOLATE;

	default:
		break;
	}

	return GL_MODULATE;
}

GLenum OpenGlDevice::mapSource(int32 source) {
	switch (source) {
	case kHwSourceTexture:
		return GL_TEXTURE;

	case kHwSourceConstant:
		return GL_CONSTANT;

	default:
		break;
	}

	return GL_PRIMARY_COLOR;
}

GLenum OpenGlDevice::mapOperand(bool alphaChannel, int32 operand) {
	if (alphaChannel) {
		return operand == kHwOperandOneMinusAlpha ? GL_ONE_MINUS_SRC_ALPHA : GL_SRC_ALPHA;
	}

	switch (operand) {
	case kHwOperandOneMinusColor:
		return GL_ONE_MINUS_SRC_COLOR;

	case kHwOperandAlpha:
		return GL_SRC_ALPHA;

	case kHwOperandOneMinusAlpha:
		return GL_ONE_MINUS_SRC_ALPHA;

	default:
		break;
	}

	return GL_SRC_COLOR;
}

void OpenGlDevice::applyRenderStates(const HwAlphaTest &test) {
	if (isDepthTestActive()) {
		glEnable(GL_DEPTH_TEST);
	} else {
		glDisable(GL_DEPTH_TEST);
	}

	glDepthFunc(mapCompare(_renderState[kHwStateZFunc]));
	glDepthMask(isDepthWriteActive() ? GL_TRUE : GL_FALSE);

	if (_renderState[kHwStateAlphaBlendEnable] != 0) {
		uint32 source = _renderState[kHwStateSrcBlend];
		uint32 destination = _renderState[kHwStateDestBlend];

		if (source == 12) {
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		} else if (source == 13) {
			glBlendFunc(GL_ONE_MINUS_SRC_ALPHA, GL_SRC_ALPHA);
		} else {
			glBlendFunc(mapBlend(source), mapBlend(destination));
		}

		glEnable(GL_BLEND);
	} else {
		glDisable(GL_BLEND);
	}

	if (test.enabled) {
		glAlphaFunc(mapCompare(test.function), (float)test.reference / 255.0f);
		glEnable(GL_ALPHA_TEST);
	} else {
		glDisable(GL_ALPHA_TEST);
	}

	switch (_renderState[kHwStateCullMode]) {
	case kHwCullClockwise:
		glEnable(GL_CULL_FACE);
		glCullFace(GL_BACK);
		break;

	case kHwCullCounterClockwise:
		glEnable(GL_CULL_FACE);
		glCullFace(GL_FRONT);
		break;

	default:
		glDisable(GL_CULL_FACE);
		break;
	}

	switch (_renderState[kHwStateFillMode]) {
	case kHwFillPoint:
		glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
		break;

	case kHwFillWire:
		glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
		break;

	default:
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		break;
	}
}

bool OpenGlDevice::applyFog() {
	if (_renderState[kHwStateFogEnable] == 0) {
		glDisable(GL_FOG);
		return false;
	}

	if (!OpenGLContext.isGLVersionOrHigher(1, 4)) {
		if ((_warnings & kHwWarnFog) == 0) {
			_warnings |= kHwWarnFog;
			warning("OpenGlDevice::applyFog(): the fog coordinate needs OpenGL 1.4");
		}

		glDisable(GL_FOG);
		return false;
	}

	GLfloat color[4];
	uint32 fogColor = _renderState[kHwStateFogColor];

	color[0] = (float)((fogColor >> 16) & 0xFF) / 255.0f;
	color[1] = (float)((fogColor >> 8) & 0xFF) / 255.0f;
	color[2] = (float)(fogColor & 0xFF) / 255.0f;
	color[3] = 1.0f;

	switch (_renderState[kHwStateFogTableMode]) {
	case 1:
		glFogi(GL_FOG_MODE, GL_EXP);
		break;

	case 2:
		glFogi(GL_FOG_MODE, GL_EXP2);
		break;

	default:
		glFogi(GL_FOG_MODE, GL_LINEAR);
		break;
	}

	glFogf(GL_FOG_START, bitsToFloat(_renderState[kHwStateFogStart]));
	glFogf(GL_FOG_END, bitsToFloat(_renderState[kHwStateFogEnd]));
	glFogf(GL_FOG_DENSITY, bitsToFloat(_renderState[kHwStateFogDensity]));
	glFogfv(GL_FOG_COLOR, color);
	glFogi(GL_FOG_COORD_SRC, GL_FOG_COORDINATE);
	glHint(GL_FOG_HINT, GL_NICEST);
	glEnable(GL_FOG);
	return true;
}

void OpenGlDevice::applyCombine(bool alphaChannel, const HwCombine &combine) {
	GLenum combineName = GL_COMBINE_RGB;
	GLenum sourceBase = GL_SOURCE0_RGB;
	GLenum operandBase = GL_OPERAND0_RGB;
	GLenum scaleName = GL_RGB_SCALE;

	if (alphaChannel) {
		combineName = GL_COMBINE_ALPHA;
		sourceBase = GL_SOURCE0_ALPHA;
		operandBase = GL_OPERAND0_ALPHA;
		scaleName = GL_ALPHA_SCALE;
	}

	glTexEnvi(GL_TEXTURE_ENV, combineName, (GLint)mapFunction(combine.function));

	for (int32 i = 0; i < 3; i++) {
		glTexEnvi(GL_TEXTURE_ENV, sourceBase + (GLenum)i, (GLint)mapSource(combine.source[i]));
		glTexEnvi(GL_TEXTURE_ENV, operandBase + (GLenum)i, (GLint)mapOperand(alphaChannel, combine.operand[i]));
	}

	glTexEnvf(GL_TEXTURE_ENV, scaleName, (float)combine.scale);
}

void OpenGlDevice::applyTexture(const HwStagePlan &plan, bool textured) {
	if (!textured) {
		glDisable(GL_TEXTURE_2D);
		return;
	}

	const uint32 *stage = _stageState[0];
	bool bilinear = stage[kHwStageMagFilter] == kHwFilterLinear || stage[kHwStageMinFilter] == kHwFilterLinear;

	glEnable(GL_TEXTURE_2D);
	static_cast<OpenGlTexture *>(_texture)->bind(stage[kHwStageAddressU], stage[kHwStageAddressV], bilinear);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
	applyCombine(false, plan.color);
	applyCombine(true, plan.alpha);

	GLfloat constant[4];

	constant[0] = (float)((plan.constant >> 16) & 0xFF) / 255.0f;
	constant[1] = (float)((plan.constant >> 8) & 0xFF) / 255.0f;
	constant[2] = (float)(plan.constant & 0xFF) / 255.0f;
	constant[3] = (float)(plan.constant >> 24) / 255.0f;
	glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, constant);
}

void OpenGlDevice::emitVertex(const HwVertex *vertex, bool textured, bool fog) {
	float depth = 1.0f / vertex->rhw;
	float normalizedX = 2.0f * (vertex->x + kPixelBias) / (float)_width - 1.0f;
	float normalizedY = 1.0f - 2.0f * (vertex->y + kPixelBias) / (float)_height;
	float normalizedZ = 2.0f * vertex->z - 1.0f;
	uint32 color = vertex->diffuse;

	glColor4ub((GLubyte)((color >> 16) & 0xFF), (GLubyte)((color >> 8) & 0xFF), (GLubyte)(color & 0xFF), (GLubyte)(color >> 24));

	if (textured) {
		glTexCoord2f(vertex->u, vertex->v);
	}

	if (fog) {
		glFogCoordf(depth);
	}

	glVertex4f(normalizedX * depth, normalizedY * depth, normalizedZ * depth, depth);
}

int32 OpenGlDevice::drawPrimitive(int32 primitiveType, const HwVertex *vertices, int32 vertexCount, uint32 flags) {
	if (!_surfacesCreated) {
		return kHwFailure;
	}

	if (primitiveType != kHwTriangleList) {
		warning("OpenGlDevice::drawPrimitive(): unsupported primitive type %d", primitiveType);
		return kHwFailure;
	}

	int32 count = buildTriangles(vertices, vertexCount);
	if (count == 0) {
		return kHwOk;
	}

	prepareFrame();
	syncToGpu();

	HwStagePlan plan;
	HwAlphaTest test;

	describeStage(&plan);
	resolveAlphaTest(&test);

	bool textured = plan.enabled && _texture && (plan.color.usesTexture || plan.alpha.usesTexture);

	applyRenderStates(test);

	bool fog = applyFog();

	applyTexture(plan, textured);
	glBegin(GL_TRIANGLES);

	for (int32 i = 0; i < count; i++) {
		emitVertex(&_triangles[(uint32)i], textured, fog);
	}

	glEnd();
	_gpuAhead = true;
	return kHwOk;
}

HwDevice *createOpenGlDevice() {
	return new OpenGlDevice();
}

} // End of namespace E3d
} // End of namespace ZeroComico

#else

namespace ZeroComico {
namespace E3d {

HwDevice *createOpenGlDevice() {
	return nullptr;
}

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
