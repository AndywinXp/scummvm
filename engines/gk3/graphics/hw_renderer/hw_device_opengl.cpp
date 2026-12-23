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
#include "gk3/graphics/hw_renderer/hw_texture.h"

#if defined(USE_OPENGL_GAME)

#include "graphics/opengl/system_headers.h"
#include "graphics/opengl/context.h"

#include "common/array.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

namespace Gk3 {

static const int32 kHwFailure = -1;
static const int32 kStageCount = 2;
static const int32 kStageStateCount = 24;
static const int32 kRenderStateCount = 131;
static const uint32 kInvalidState = 0xFFFFFFFF;
static const GLenum kAnisotropyParameter = 0x84FE;
static const GLenum kAnisotropyMaximum = 0x84FF;

enum HwGlOperation {
	kGlOpDisable = 1,
	kGlOpSelectArg1 = 2,
	kGlOpSelectArg2 = 3,
	kGlOpModulate = 4,
	kGlOpModulate2x = 5,
	kGlOpModulate4x = 6,
	kGlOpAdd = 7
};

enum HwGlTextureKind {
	kGlTexture565 = 0,
	kGlTexture1555 = 1,
	kGlTexture4444 = 2
};

struct HwGlVertex {
	float x;
	float y;
	float z;
	float w;
	byte r;
	byte g;
	byte b;
	byte a;
	float tex[4];
};

class HwTextureOpenGL;

class HwDeviceOpenGL : public HwDevice {
public:
	HwDeviceOpenGL();
	~HwDeviceOpenGL() override;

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
	void setWindowSize(int32 width, int32 height) override;
	bool setGamma(float gamma) override;
	int32 clearDepth(const Rect *rect) override;

	HwTexture *createTexture(const HwTextureImage *levels, int32 levelCount, int32 format, bool filtered) override;
	void evictTextures() override;

	void importViewport(const byte *pixels, int32 pitch, const Rect *rect) override;
	void exportViewport(byte *pixels, int32 pitch, const Rect *rect) override;
	void flushToBackBuffer(byte *pixels, int32 pitch, const Rect *rect) override;
	void present(const byte *pixels, int32 pitch) override;

	void removeTexture(HwTextureOpenGL *texture);
	bool hasAnisotropy() const { return _anisotropy; }
	float getMaxAnisotropy() const { return _maxAnisotropy; }

private:
	void queryCapabilities();
	void setupFrame();
	void invalidateState();
	void neutralizeState();
	void setNeutralEnvironment();
	bool differs(uint32 state) const;
	void applyRenderStates();
	void applyTextureStages();
	void applyStageEnvironment(int32 stage);
	void applyCombine(bool alpha, uint32 operation, uint32 argument1, uint32 argument2);
	void prepareDraw();
	bool isStageValid(int32 stage) const;
	static bool areArgumentsValid(uint32 operation, uint32 argument1, uint32 argument2);
	bool checkDraw(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, GLenum *mode) const;
	void convertVertices(const GVertex *vertices, int32 vertexCount);
	void addExtents(const GVertex *vertex);
	void submit(GLenum mode, int32 vertexCount, const uint16 *indices, int32 indexCount);
	void drawBackBuffer(const byte *pixels, int32 pitch, const Rect *rect, bool applyGamma = false);
	bool ensureGammaProgram();
	bool clampRect(const Rect *rect, Rect *clamped) const;

	static float bitsToFloat(uint32 bits);
	static GLenum mapCompare(uint32 value);
	static GLenum mapBlendFactor(uint32 value);
	static void mapBlendPair(uint32 source, uint32 destination, GLenum *glSource, GLenum *glDestination);
	static GLenum mapSource(uint32 argument);
	static GLenum mapOperand(uint32 argument, bool alpha);

	bool _queried;
	bool _usable;
	bool _multitexture;
	bool _combine;
	bool _lodBias;
	bool _anisotropy;
	float _maxAnisotropy;
	int32 _maxTextureSize;

	bool _viewportReady;
	bool _frameDirty;
	int32 _width;
	int32 _height;
	int32 _windowWidth;
	int32 _windowHeight;
	int32 _originX;
	int32 _originY;
	float _gamma;
	GLuint _gammaProgram;
	GLint _gammaExponentLocation;
	bool _gammaFailed;
	Common::Array<byte> _readback;
	uint16 _toRed[256];
	uint16 _toGreen[256];
	uint16 _toBlue[256];
	int32 _importWidth;
	int32 _importHeight;
	GLuint _importTexture;
	float _depthUnit;

	uint32 _renderState[kRenderStateCount];
	uint32 _appliedRenderState[kRenderStateCount];
	uint32 _stageState[kStageCount][kStageStateCount];
	HwTextureOpenGL *_stageTexture[kStageCount];
	bool _stageDirty[kStageCount];
	bool _unitActive[kStageCount];

	bool _extentsActive;
	HwExtents _extents;

	Common::Array<HwGlVertex> _vertexBuffer;
	Common::Array<HwTextureOpenGL *> _textures;
};

class HwTextureOpenGL : public HwTexture {
public:
	HwTextureOpenGL(HwDeviceOpenGL *device, const HwTextureImage *levels, int32 levelCount, int32 format, bool filtered);
	~HwTextureOpenGL() override;

	void markDirty() override;
	void setFilter(bool filtered) override;

	void bind();
	void applySampler(uint32 address, uint32 magFilter, uint32 minFilter, uint32 mipFilter, uint32 maxMipLevel, uint32 maxAnisotropy);
	void evict();
	void detach();

private:
	void upload();
	void uploadLevel(int32 level);
	static void convertToRgba(const HwTextureImage &image, int32 kind, Common::Array<byte> *out);
	static GLint mapWrap(uint32 address);

	HwDeviceOpenGL *_device;
	Common::Array<HwTextureImage> _levels;
	int32 _kind;
	bool _filtered;
	bool _dirty;
	GLuint _glName;
	int32 _uploadedLevels;
	GLint _appliedWrap;
	GLint _appliedMagFilter;
	GLint _appliedMinFilter;
	GLint _appliedBaseLevel;
	float _appliedAnisotropy;
};

HwDeviceOpenGL::HwDeviceOpenGL() {
	_queried = false;
	_usable = false;
	_multitexture = false;
	_combine = false;
	_lodBias = false;
	_anisotropy = false;
	_maxAnisotropy = 1.0f;
	_maxTextureSize = 0;

	_viewportReady = false;
	_frameDirty = true;
	_width = 0;
	_height = 0;
	_windowWidth = 0;
	_windowHeight = 0;
	_originX = 0;
	_originY = 0;
	_gamma = 1.0f;
	_gammaProgram = 0;
	_gammaExponentLocation = -1;
	_gammaFailed = false;
	memset(_toRed, 0, sizeof(_toRed));
	memset(_toGreen, 0, sizeof(_toGreen));
	memset(_toBlue, 0, sizeof(_toBlue));
	_importWidth = 0;
	_importHeight = 0;
	_importTexture = 0;
	_depthUnit = 1.0f;

	for (int32 state = 0; state < kRenderStateCount; state++) {
		_renderState[state] = 0;
		_appliedRenderState[state] = kInvalidState;
	}

	_renderState[kHwStateTexturePerspective] = 1;
	_renderState[kHwStateZEnable] = 1;
	_renderState[kHwStateShadeMode] = 2;
	_renderState[kHwStateZWriteEnable] = 1;
	_renderState[kHwStateSrcBlend] = 2;
	_renderState[kHwStateDestBlend] = 1;
	_renderState[kHwStateTextureMapBlend] = 2;
	_renderState[kHwStateCullMode] = 3;
	_renderState[kHwStateZFunc] = 4;
	_renderState[kHwStateAlphaFunc] = 8;

	for (int32 stage = 0; stage < kStageCount; stage++) {
		for (int32 type = 0; type < kStageStateCount; type++)
			_stageState[stage][type] = 0;

		_stageState[stage][kHwStageColorOp] = kGlOpDisable;
		_stageState[stage][kHwStageColorArg1] = 2;
		_stageState[stage][kHwStageColorArg2] = 1;
		_stageState[stage][kHwStageAlphaOp] = kGlOpDisable;
		_stageState[stage][kHwStageAlphaArg1] = 2;
		_stageState[stage][kHwStageAlphaArg2] = 1;
		_stageState[stage][kHwStageAddress] = 1;
		_stageState[stage][kHwStageMagFilter] = 1;
		_stageState[stage][kHwStageMinFilter] = 1;
		_stageState[stage][kHwStageMipFilter] = 1;
		_stageState[stage][kHwStageMaxAnisotropy] = 1;

		_stageTexture[stage] = nullptr;
		_stageDirty[stage] = true;
		_unitActive[stage] = false;
	}

	_stageState[0][kHwStageColorOp] = kGlOpModulate;
	_stageState[0][kHwStageAlphaOp] = kGlOpSelectArg1;

	_extentsActive = false;
	_extents.minX = 0.0f;
	_extents.maxX = 0.0f;
	_extents.minY = 0.0f;
	_extents.maxY = 0.0f;
	_extents.minZ = 0.0f;
	_extents.maxZ = 0.0f;
}

HwDeviceOpenGL::~HwDeviceOpenGL() {
	for (uint32 index = 0; index < _textures.size(); index++)
		_textures[index]->detach();

	_textures.clear();

	if (_importTexture != 0)
		glDeleteTextures(1, &_importTexture);

	if (_gammaProgram != 0)
		glDeleteProgram(_gammaProgram);
}

bool HwDeviceOpenGL::setGamma(float gamma) {
	_gamma = gamma;
	return OpenGLContext.enginesShadersSupported && !_gammaFailed;
}

bool HwDeviceOpenGL::ensureGammaProgram() {
	if (_gammaProgram != 0)
		return true;

	if (_gammaFailed || !OpenGLContext.enginesShadersSupported)
		return false;

	static const char *const vertexSource =
		"#version 110\n"
		"void main() {\n"
		"	gl_Position = ftransform();\n"
		"	gl_TexCoord[0] = gl_MultiTexCoord0;\n"
		"}\n";

	static const char *const fragmentSource =
		"#version 110\n"
		"uniform sampler2D image;\n"
		"uniform float exponent;\n"
		"void main() {\n"
		"	vec4 color = texture2D(image, gl_TexCoord[0].xy);\n"
		"	gl_FragColor = vec4(pow(color.rgb, vec3(exponent)), 1.0);\n"
		"}\n";

	GLuint vertex = glCreateShader(GL_VERTEX_SHADER);
	GLuint fragment = glCreateShader(GL_FRAGMENT_SHADER);
	GLint status = 0;

	glShaderSource(vertex, 1, &vertexSource, nullptr);
	glCompileShader(vertex);
	glGetShaderiv(vertex, GL_COMPILE_STATUS, &status);

	if (status == GL_TRUE) {
		glShaderSource(fragment, 1, &fragmentSource, nullptr);
		glCompileShader(fragment);
		glGetShaderiv(fragment, GL_COMPILE_STATUS, &status);
	}

	if (status == GL_TRUE) {
		GLuint program = glCreateProgram();

		glAttachShader(program, vertex);
		glAttachShader(program, fragment);
		glLinkProgram(program);
		glGetProgramiv(program, GL_LINK_STATUS, &status);

		if (status == GL_TRUE) {
			_gammaProgram = program;
			_gammaExponentLocation = glGetUniformLocation(program, "exponent");
			glUseProgram(program);
			glUniform1i(glGetUniformLocation(program, "image"), 0);
			glUseProgram(0);
		} else {
			glDeleteProgram(program);
		}
	}

	glDeleteShader(vertex);
	glDeleteShader(fragment);

	if (_gammaProgram == 0) {
		warning("HwDeviceOpenGL::ensureGammaProgram(): the gamma shader could not be built");
		_gammaFailed = true;
		return false;
	}

	return true;
}

float HwDeviceOpenGL::bitsToFloat(uint32 bits) {
	float value;

	memcpy(&value, &bits, sizeof(float));
	return value;
}

GLenum HwDeviceOpenGL::mapCompare(uint32 value) {
	switch (value) {
	case 1:
		return GL_NEVER;
	case 2:
		return GL_LESS;
	case 3:
		return GL_EQUAL;
	case 4:
		return GL_LEQUAL;
	case 5:
		return GL_GREATER;
	case 6:
		return GL_NOTEQUAL;
	case 7:
		return GL_GEQUAL;
	case 8:
		return GL_ALWAYS;
	default:
		break;
	}

	warning("HwDeviceOpenGL::mapCompare(): unsupported comparison function %u", value);
	return GL_ALWAYS;
}

GLenum HwDeviceOpenGL::mapBlendFactor(uint32 value) {
	switch (value) {
	case 1:
		return GL_ZERO;
	case 2:
		return GL_ONE;
	case 3:
		return GL_SRC_COLOR;
	case 4:
		return GL_ONE_MINUS_SRC_COLOR;
	case 5:
		return GL_SRC_ALPHA;
	case 6:
		return GL_ONE_MINUS_SRC_ALPHA;
	case 7:
		return GL_DST_ALPHA;
	case 8:
		return GL_ONE_MINUS_DST_ALPHA;
	case 9:
		return GL_DST_COLOR;
	case 10:
		return GL_ONE_MINUS_DST_COLOR;
	case 11:
		return GL_SRC_ALPHA_SATURATE;
	default:
		break;
	}

	warning("HwDeviceOpenGL::mapBlendFactor(): unsupported blend factor %u", value);
	return GL_ONE;
}

void HwDeviceOpenGL::mapBlendPair(uint32 source, uint32 destination, GLenum *glSource, GLenum *glDestination) {
	if (source == 12) {
		*glSource = GL_SRC_ALPHA;
		*glDestination = GL_ONE_MINUS_SRC_ALPHA;
		return;
	}

	if (source == 13) {
		*glSource = GL_ONE_MINUS_SRC_ALPHA;
		*glDestination = GL_SRC_ALPHA;
		return;
	}

	*glSource = mapBlendFactor(source);
	*glDestination = mapBlendFactor(destination);
}

GLenum HwDeviceOpenGL::mapSource(uint32 argument) {
	switch (argument & 0xF) {
	case 0:
		return GL_PRIMARY_COLOR;
	case 1:
		return GL_PREVIOUS;
	case 2:
		return GL_TEXTURE;
	default:
		break;
	}

	return GL_CONSTANT;
}

GLenum HwDeviceOpenGL::mapOperand(uint32 argument, bool alpha) {
	bool complement = (argument & 0x10) != 0;

	if (alpha || (argument & 0x20) != 0)
		return complement ? GL_ONE_MINUS_SRC_ALPHA : GL_SRC_ALPHA;

	return complement ? GL_ONE_MINUS_SRC_COLOR : GL_SRC_COLOR;
}

void HwDeviceOpenGL::queryCapabilities() {
	if (_queried)
		return;

	_queried = true;

	if (OpenGLContext.type != OpenGL::kContextGL) {
		warning("HwDeviceOpenGL::queryCapabilities(): the active context is not a classic OpenGL context");
		return;
	}

	_usable = true;
	_multitexture = OpenGLContext.multitextureSupported;
	_combine = OpenGLContext.isGLVersionOrHigher(1, 3);
	_lodBias = OpenGLContext.isGLVersionOrHigher(1, 4);
	_maxTextureSize = OpenGLContext.maxTextureSize;

	if (!_combine)
		_multitexture = false;

	const GLubyte *extensions = glGetString(GL_EXTENSIONS);

	if (extensions != nullptr) {
		Common::String list(reinterpret_cast<const char *>(extensions));

		if (list.contains("GL_EXT_texture_filter_anisotropic") || list.contains("GL_ARB_texture_filter_anisotropic")) {
			GLfloat maximum = 1.0f;

			glGetFloatv(kAnisotropyMaximum, &maximum);

			if (maximum > 1.0f) {
				_anisotropy = true;
				_maxAnisotropy = maximum;
			}
		}
	}
}

void HwDeviceOpenGL::getDeviceDesc(HwDeviceDesc *desc) {
	queryCapabilities();

	memset(desc, 0, sizeof(HwDeviceDesc));
	desc->hardwareDesc = true;
	desc->srcBlendCaps = 0x1FFF;
	desc->destBlendCaps = 0x1FFF;
	desc->textureCaps = 0;
	desc->textureFilterCaps = 0x8 | 0x20;
	desc->rasterCaps = _anisotropy ? 0x20000 : 0;
	desc->fvfCaps = 2;
	desc->maxVertexCount = 65535;
	desc->maxTextureRepeat = 8192;
	desc->maxTextureAspectRatio = 0;
	desc->maxAnisotropy = _anisotropy ? (uint32)_maxAnisotropy : 0;
	desc->minTextureWidth = 1;
	desc->minTextureHeight = 1;
	desc->maxTextureWidth = _maxTextureSize;
	desc->maxTextureHeight = _maxTextureSize;
	desc->extentsAdjust = 0.0f;
	desc->maxTextureBlendStages = _multitexture ? 2 : 1;
	desc->maxSimultaneousTextures = _multitexture ? 2 : 1;
	desc->videoMemoryBytes = 32 * 1024 * 1024;
	desc->canLockDepth = false;
	desc->canBlitDepth = false;
}

void HwDeviceOpenGL::getTextureFormats(HwPixelFormat *opaque, HwPixelFormat *maxAlpha, HwPixelFormat *minAlpha) {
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

int32 HwDeviceOpenGL::beginScene() {
	_frameDirty = true;
	invalidateState();
	return 0;
}

int32 HwDeviceOpenGL::endScene() {
	neutralizeState();
	return 0;
}

int32 HwDeviceOpenGL::setRenderState(uint32 state, uint32 value) {
	if (state >= (uint32)kRenderStateCount) {
		warning("HwDeviceOpenGL::setRenderState(): unknown render state %u", state);
		return kHwFailure;
	}

	if (state == kHwStateColorKeyEnable && value != 0)
		warning("HwDeviceOpenGL::setRenderState(): the colour key render state is not supported");

	_renderState[state] = value;
	return 0;
}

int32 HwDeviceOpenGL::setTextureStageState(int32 stage, int32 type, uint32 value) {
	if (stage < 0 || stage >= kStageCount || type < 0 || type >= kStageStateCount) {
		warning("HwDeviceOpenGL::setTextureStageState(): stage %d type %d is not supported", stage, type);
		return kHwFailure;
	}

	if (_stageState[stage][type] != value) {
		_stageState[stage][type] = value;
		_stageDirty[stage] = true;
	}

	return 0;
}

int32 HwDeviceOpenGL::setTexture(int32 stage, HwTexture *texture) {
	if (stage < 0 || stage >= kStageCount) {
		warning("HwDeviceOpenGL::setTexture(): stage %d is not supported", stage);
		return kHwFailure;
	}

	HwTextureOpenGL *glTexture = static_cast<HwTextureOpenGL *>(texture);

	if (_stageTexture[stage] != glTexture) {
		_stageTexture[stage] = glTexture;
		_stageDirty[stage] = true;
	}

	return 0;
}

bool HwDeviceOpenGL::areArgumentsValid(uint32 operation, uint32 argument1, uint32 argument2) {
	if (operation != kGlOpSelectArg2 && (argument1 & 0xF) > 2)
		return false;

	if (operation != kGlOpSelectArg1 && operation != kGlOpDisable && (argument2 & 0xF) > 2)
		return false;

	return true;
}

bool HwDeviceOpenGL::isStageValid(int32 stage) const {
	const uint32 *state = _stageState[stage];
	uint32 colorOperation = state[kHwStageColorOp];
	uint32 alphaOperation = state[kHwStageAlphaOp];

	if (colorOperation == kGlOpDisable)
		return true;

	if (colorOperation < kGlOpSelectArg1 || colorOperation > kGlOpAdd)
		return false;

	if (alphaOperation < kGlOpDisable || alphaOperation > kGlOpAdd)
		return false;

	if (!areArgumentsValid(colorOperation, state[kHwStageColorArg1], state[kHwStageColorArg2]))
		return false;

	return areArgumentsValid(alphaOperation, state[kHwStageAlphaArg1], state[kHwStageAlphaArg2]);
}

int32 HwDeviceOpenGL::validateDevice() {
	queryCapabilities();

	if (!_usable || !_combine)
		return kHwFailure;

	if (!isStageValid(0))
		return kHwFailure;

	if (_stageState[0][kHwStageColorOp] == kGlOpDisable)
		return 0;

	if (_stageState[1][kHwStageColorOp] != kGlOpDisable) {
		if (!_multitexture || !isStageValid(1))
			return kHwFailure;
	}

	return 0;
}

int32 HwDeviceOpenGL::setClipExtents(const HwExtents *extents) {
	if (extents == nullptr)
		return kHwFailure;

	_extents = *extents;
	_extentsActive = true;
	return 0;
}

int32 HwDeviceOpenGL::getClipExtents(HwExtents *extents) {
	if (extents == nullptr)
		return kHwFailure;

	*extents = _extents;
	return 0;
}

void HwDeviceOpenGL::addExtents(const GVertex *vertex) {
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

int32 HwDeviceOpenGL::setViewport(int32 width, int32 height) {
	queryCapabilities();

	if (!_usable)
		return kHwFailure;

	if (!_combine || !OpenGLContext.packedPixelsSupported) {
		warning("HwDeviceOpenGL::setViewport(): the OpenGL context lacks texture combiners or packed pixels");
		return kHwFailure;
	}

	if (width <= 0 || height <= 0) {
		warning("HwDeviceOpenGL::setViewport(): invalid viewport size %dx%d", width, height);
		return kHwFailure;
	}

	_width = width;
	_height = height;
	setWindowSize(_windowWidth, _windowHeight);

	if (_multitexture)
		glActiveTexture(GL_TEXTURE0);

	_importWidth = width;
	_importHeight = height;

	if (!OpenGLContext.NPOTSupported) {
		_importWidth = 1;

		while (_importWidth < width)
			_importWidth <<= 1;

		_importHeight = 1;

		while (_importHeight < height)
			_importHeight <<= 1;
	}

	if (_importTexture == 0)
		glGenTextures(1, &_importTexture);

	glBindTexture(GL_TEXTURE_2D, _importTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, OpenGLContext.textureEdgeClampSupported ? GL_CLAMP_TO_EDGE : GL_CLAMP);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, OpenGLContext.textureEdgeClampSupported ? GL_CLAMP_TO_EDGE : GL_CLAMP);

	if (OpenGLContext.textureMaxLevelSupported)
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);

	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, _importWidth, _importHeight, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, nullptr);

	GLint depthBits = 0;

	glGetIntegerv(GL_DEPTH_BITS, &depthBits);

	if (depthBits <= 0)
		depthBits = 24;

	_depthUnit = depthBits > 16 ? (float)(1 << (depthBits - 16)) : 1.0f;
	_viewportReady = true;
	_frameDirty = true;
	invalidateState();
	return 0;
}

void HwDeviceOpenGL::setWindowSize(int32 width, int32 height) {
	_windowWidth = width;
	_windowHeight = height;
	_originX = width > _width ? (width - _width) / 2 : 0;
	_originY = height > _height ? (height - _height) / 2 : 0;
	_frameDirty = true;
}

void HwDeviceOpenGL::setupFrame() {
	glViewport(_originX, _originY, _width, _height);

	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glDisable(GL_COLOR_MATERIAL);
	glDisable(GL_LINE_SMOOTH);
	glDisable(GL_COLOR_LOGIC_OP);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glLineWidth(1.0f);

	int32 unitCount = _multitexture ? kStageCount : 1;

	for (int32 unit = 0; unit < unitCount; unit++) {
		if (_multitexture)
			glActiveTexture((GLenum)(GL_TEXTURE0 + unit));

		glMatrixMode(GL_TEXTURE);
		glLoadIdentity();
	}

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	if (OpenGLContext.isGLVersionOrHigher(1, 5)) {
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	}

	_frameDirty = false;
}

void HwDeviceOpenGL::invalidateState() {
	for (int32 state = 0; state < kRenderStateCount; state++)
		_appliedRenderState[state] = kInvalidState;

	for (int32 stage = 0; stage < kStageCount; stage++)
		_stageDirty[stage] = true;
}

void HwDeviceOpenGL::setNeutralEnvironment() {
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	if (_combine) {
		glTexEnvf(GL_TEXTURE_ENV, GL_RGB_SCALE, 1.0f);
		glTexEnvf(GL_TEXTURE_ENV, GL_ALPHA_SCALE, 1.0f);
	}

	if (_lodBias)
		glTexEnvf(GL_TEXTURE_FILTER_CONTROL, GL_TEXTURE_LOD_BIAS, 0.0f);
}

void HwDeviceOpenGL::neutralizeState() {
	if (!_viewportReady)
		return;

	if (_multitexture) {
		glActiveTexture(GL_TEXTURE1);
		glDisable(GL_TEXTURE_2D);
		setNeutralEnvironment();
		glActiveTexture(GL_TEXTURE0);
	}

	glDisable(GL_TEXTURE_2D);
	setNeutralEnvironment();

	glDisable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ZERO);
	glDisable(GL_ALPHA_TEST);
	glAlphaFunc(GL_ALWAYS, 0.0f);
	glDepthMask(GL_TRUE);
	glDisable(GL_DEPTH_TEST);
	glDepthFunc(GL_LESS);
	glDisable(GL_CULL_FACE);
	glFrontFace(GL_CCW);
	glCullFace(GL_BACK);
	glDisable(GL_POLYGON_OFFSET_FILL);
	glDisable(GL_POLYGON_OFFSET_LINE);
	glPolygonOffset(0.0f, 0.0f);
	glShadeModel(GL_SMOOTH);
	glEnable(GL_DITHER);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	invalidateState();
}

bool HwDeviceOpenGL::differs(uint32 state) const {
	return _renderState[state] != _appliedRenderState[state];
}

void HwDeviceOpenGL::applyRenderStates() {
	if (differs(kHwStateZEnable)) {
		if (_renderState[kHwStateZEnable] != 0)
			glEnable(GL_DEPTH_TEST);
		else
			glDisable(GL_DEPTH_TEST);
	}

	if (differs(kHwStateZWriteEnable))
		glDepthMask(_renderState[kHwStateZWriteEnable] != 0 ? GL_TRUE : GL_FALSE);

	if (differs(kHwStateZFunc))
		glDepthFunc(mapCompare(_renderState[kHwStateZFunc]));

	if (differs(kHwStateShadeMode))
		glShadeModel(_renderState[kHwStateShadeMode] == 1 ? GL_FLAT : GL_SMOOTH);

	if (differs(kHwStateDitherEnable)) {
		if (_renderState[kHwStateDitherEnable] != 0)
			glEnable(GL_DITHER);
		else
			glDisable(GL_DITHER);
	}

	if (differs(kHwStateAlphaTestEnable) || differs(kHwStateAlphaRef) || differs(kHwStateAlphaFunc)) {
		glAlphaFunc(mapCompare(_renderState[kHwStateAlphaFunc]), (float)(_renderState[kHwStateAlphaRef] & 0xFF) / 255.0f);

		if (_renderState[kHwStateAlphaTestEnable] != 0)
			glEnable(GL_ALPHA_TEST);
		else
			glDisable(GL_ALPHA_TEST);
	}

	if (differs(kHwStateSrcBlend) || differs(kHwStateDestBlend)) {
		GLenum glSource;
		GLenum glDestination;

		mapBlendPair(_renderState[kHwStateSrcBlend], _renderState[kHwStateDestBlend], &glSource, &glDestination);
		glBlendFunc(glSource, glDestination);
	}

	if (differs(kHwStateAlphaBlendEnable)) {
		if (_renderState[kHwStateAlphaBlendEnable] != 0)
			glEnable(GL_BLEND);
		else
			glDisable(GL_BLEND);
	}

	if (differs(kHwStateCullMode)) {
		uint32 cullMode = _renderState[kHwStateCullMode];

		if (cullMode == 2) {
			glEnable(GL_CULL_FACE);
			glCullFace(GL_BACK);
			glFrontFace(GL_CCW);
		} else if (cullMode == 3) {
			glEnable(GL_CULL_FACE);
			glCullFace(GL_BACK);
			glFrontFace(GL_CW);
		} else {
			glDisable(GL_CULL_FACE);
		}
	}

	if (differs(kHwStateZBias)) {
		uint32 bias = _renderState[kHwStateZBias];

		if (bias == 0) {
			glDisable(GL_POLYGON_OFFSET_FILL);
			glDisable(GL_POLYGON_OFFSET_LINE);
		} else {
			glPolygonOffset(0.0f, -(float)bias * _depthUnit);
			glEnable(GL_POLYGON_OFFSET_FILL);
			glEnable(GL_POLYGON_OFFSET_LINE);
		}
	}

	for (int32 state = 0; state < kRenderStateCount; state++)
		_appliedRenderState[state] = _renderState[state];
}

void HwDeviceOpenGL::applyCombine(bool alpha, uint32 operation, uint32 argument1, uint32 argument2) {
	GLenum combineName = alpha ? GL_COMBINE_ALPHA : GL_COMBINE_RGB;
	GLenum source0 = alpha ? GL_SOURCE0_ALPHA : GL_SOURCE0_RGB;
	GLenum source1 = alpha ? GL_SOURCE1_ALPHA : GL_SOURCE1_RGB;
	GLenum operand0 = alpha ? GL_OPERAND0_ALPHA : GL_OPERAND0_RGB;
	GLenum operand1 = alpha ? GL_OPERAND1_ALPHA : GL_OPERAND1_RGB;
	GLenum scaleName = alpha ? GL_ALPHA_SCALE : GL_RGB_SCALE;
	GLenum function = GL_MODULATE;
	GLenum firstSource = mapSource(argument1);
	GLenum firstOperand = mapOperand(argument1, alpha);
	GLenum secondSource = mapSource(argument2);
	GLenum secondOperand = mapOperand(argument2, alpha);
	float scale = 1.0f;

	switch (operation) {
	case kGlOpSelectArg1:
		function = GL_REPLACE;
		break;
	case kGlOpSelectArg2:
		function = GL_REPLACE;
		firstSource = secondSource;
		firstOperand = secondOperand;
		break;
	case kGlOpModulate2x:
		scale = 2.0f;
		break;
	case kGlOpModulate4x:
		scale = 4.0f;
		break;
	case kGlOpAdd:
		function = GL_ADD;
		break;
	case kGlOpDisable:
		function = GL_REPLACE;
		firstSource = GL_PREVIOUS;
		firstOperand = alpha ? GL_SRC_ALPHA : GL_SRC_COLOR;
		break;
	default:
		break;
	}

	glTexEnvi(GL_TEXTURE_ENV, combineName, (GLint)function);
	glTexEnvi(GL_TEXTURE_ENV, source0, (GLint)firstSource);
	glTexEnvi(GL_TEXTURE_ENV, operand0, (GLint)firstOperand);
	glTexEnvi(GL_TEXTURE_ENV, source1, (GLint)secondSource);
	glTexEnvi(GL_TEXTURE_ENV, operand1, (GLint)secondOperand);
	glTexEnvf(GL_TEXTURE_ENV, scaleName, scale);
}

void HwDeviceOpenGL::applyStageEnvironment(int32 stage) {
	const uint32 *state = _stageState[stage];

	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
	applyCombine(false, state[kHwStageColorOp], state[kHwStageColorArg1], state[kHwStageColorArg2]);
	applyCombine(true, state[kHwStageAlphaOp], state[kHwStageAlphaArg1], state[kHwStageAlphaArg2]);

	if (_lodBias)
		glTexEnvf(GL_TEXTURE_FILTER_CONTROL, GL_TEXTURE_LOD_BIAS, bitsToFloat(state[kHwStageMipMapLodBias]));
}

void HwDeviceOpenGL::applyTextureStages() {
	bool stageOn[kStageCount];

	stageOn[0] = _stageState[0][kHwStageColorOp] != kGlOpDisable;
	stageOn[1] = stageOn[0] && _multitexture && _stageState[1][kHwStageColorOp] != kGlOpDisable;

	int32 unitCount = _multitexture ? kStageCount : 1;

	for (int32 stage = 0; stage < unitCount; stage++) {
		HwTextureOpenGL *texture = _stageTexture[stage];
		const uint32 *state = _stageState[stage];

		if (_multitexture)
			glActiveTexture((GLenum)(GL_TEXTURE0 + stage));

		_unitActive[stage] = stageOn[stage] && texture != nullptr;

		if (!_unitActive[stage]) {
			glDisable(GL_TEXTURE_2D);
			continue;
		}

		glEnable(GL_TEXTURE_2D);
		texture->bind();
		texture->applySampler(state[kHwStageAddress], state[kHwStageMagFilter], state[kHwStageMinFilter], state[kHwStageMipFilter], state[kHwStageMaxMipLevel], state[kHwStageMaxAnisotropy]);

		if (_stageDirty[stage]) {
			applyStageEnvironment(stage);
			_stageDirty[stage] = false;
		}
	}
}

void HwDeviceOpenGL::prepareDraw() {
	if (_frameDirty)
		setupFrame();

	applyRenderStates();
	applyTextureStages();
}

bool HwDeviceOpenGL::checkDraw(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, GLenum *mode) const {
	if (!_viewportReady || vertices == nullptr || vertexCount <= 0)
		return false;

	if (vertexFormat != kHwVertexFormat) {
		warning("HwDeviceOpenGL::checkDraw(): unsupported vertex format 0x%X", vertexFormat);
		return false;
	}

	switch (primitiveType) {
	case kHwLineStrip:
		*mode = GL_LINE_STRIP;
		return true;
	case kHwTriangleList:
		*mode = GL_TRIANGLES;
		return true;
	case kHwTriangleFan:
		*mode = GL_TRIANGLE_FAN;
		return true;
	default:
		break;
	}

	warning("HwDeviceOpenGL::checkDraw(): unsupported primitive type %d", primitiveType);
	return false;
}

void HwDeviceOpenGL::convertVertices(const GVertex *vertices, int32 vertexCount) {
	float scaleX = 2.0f / (float)_width;
	float scaleY = 2.0f / (float)_height;
	bool warned = false;

	_vertexBuffer.resize((uint32)vertexCount);

	for (int32 index = 0; index < vertexCount; index++) {
		const GVertex &source = vertices[index];
		HwGlVertex &target = _vertexBuffer[(uint32)index];
		float w = 1.0f;

		if (source.rhw != 0.0f) {
			w = 1.0f / source.rhw;
		} else if (!warned) {
			warning("HwDeviceOpenGL::convertVertices(): vertex with a zero reciprocal depth");
			warned = true;
		}

		target.x = (source.x * scaleX - 1.0f) * w;
		target.y = (1.0f - source.y * scaleY) * w;
		target.z = (source.z * 2.0f - 1.0f) * w;
		target.w = w;
		target.r = (byte)(source.color >> 16);
		target.g = (byte)(source.color >> 8);
		target.b = (byte)source.color;
		target.a = (byte)(source.color >> 24);
		target.tex[0] = source.u;
		target.tex[1] = source.v;
		target.tex[2] = source.u2;
		target.tex[3] = source.v2;
	}
}

void HwDeviceOpenGL::submit(GLenum mode, int32 vertexCount, const uint16 *indices, int32 indexCount) {
	prepareDraw();

	const HwGlVertex *base = &_vertexBuffer[0];
	GLsizei stride = (GLsizei)sizeof(HwGlVertex);
	int32 unitCount = _multitexture ? kStageCount : 1;

	glEnableClientState(GL_VERTEX_ARRAY);
	glVertexPointer(4, GL_FLOAT, stride, &base->x);
	glEnableClientState(GL_COLOR_ARRAY);
	glColorPointer(4, GL_UNSIGNED_BYTE, stride, &base->r);

	for (int32 stage = 0; stage < unitCount; stage++) {
		if (_multitexture)
			glClientActiveTexture((GLenum)(GL_TEXTURE0 + stage));

		if (!_unitActive[stage]) {
			glDisableClientState(GL_TEXTURE_COORD_ARRAY);
			continue;
		}

		uint32 coordinateIndex = _stageState[stage][kHwStageTexCoordIndex] & 0xFFFF;

		if (coordinateIndex > 1) {
			warning("HwDeviceOpenGL::submit(): texture coordinate set %u is not available", coordinateIndex);
			coordinateIndex = 0;
		}

		glEnableClientState(GL_TEXTURE_COORD_ARRAY);
		glTexCoordPointer(2, GL_FLOAT, stride, &base->tex[coordinateIndex * 2]);
	}

	if (indices != nullptr)
		glDrawElements(mode, indexCount, GL_UNSIGNED_SHORT, indices);
	else
		glDrawArrays(mode, 0, vertexCount);

	for (int32 stage = 0; stage < unitCount; stage++) {
		if (_multitexture)
			glClientActiveTexture((GLenum)(GL_TEXTURE0 + stage));

		glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	}

	if (_multitexture)
		glClientActiveTexture(GL_TEXTURE0);

	glDisableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_VERTEX_ARRAY);
}

int32 HwDeviceOpenGL::drawPrimitive(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, uint32 flags) {
	GLenum mode = GL_TRIANGLES;

	if (!checkDraw(primitiveType, vertexFormat, vertices, vertexCount, &mode))
		return kHwFailure;

	if (_extentsActive && (flags & kHwDoNotUpdateExtents) == 0) {
		for (int32 index = 0; index < vertexCount; index++)
			addExtents(&vertices[index]);
	}

	convertVertices(vertices, vertexCount);
	submit(mode, vertexCount, nullptr, 0);
	return 0;
}

int32 HwDeviceOpenGL::drawIndexedPrimitive(int32 primitiveType, uint32 vertexFormat, const GVertex *vertices, int32 vertexCount, const uint16 *indices, int32 indexCount, uint32 flags) {
	GLenum mode = GL_TRIANGLES;

	if (!checkDraw(primitiveType, vertexFormat, vertices, vertexCount, &mode))
		return kHwFailure;

	if (indices == nullptr || indexCount <= 0)
		return kHwFailure;

	for (int32 index = 0; index < indexCount; index++) {
		if (indices[index] >= vertexCount) {
			warning("HwDeviceOpenGL::drawIndexedPrimitive(): index %u is outside the %d vertices", (uint32)indices[index], vertexCount);
			return kHwFailure;
		}
	}

	if (_extentsActive && (flags & kHwDoNotUpdateExtents) == 0) {
		for (int32 index = 0; index < indexCount; index++)
			addExtents(&vertices[indices[index]]);
	}

	convertVertices(vertices, vertexCount);
	submit(mode, vertexCount, indices, indexCount);
	return 0;
}

bool HwDeviceOpenGL::clampRect(const Rect *rect, Rect *clamped) const {
	if (!_viewportReady || rect == nullptr)
		return false;

	clamped->left = MAX<int32>(rect->left, 0);
	clamped->top = MAX<int32>(rect->top, 0);
	clamped->right = MIN<int32>(rect->right, _width);
	clamped->bottom = MIN<int32>(rect->bottom, _height);
	return clamped->left < clamped->right && clamped->top < clamped->bottom;
}

int32 HwDeviceOpenGL::clearDepth(const Rect *rect) {
	Rect area;

	if (!clampRect(rect, &area))
		return kHwFailure;

	if (_frameDirty)
		setupFrame();

	glEnable(GL_SCISSOR_TEST);
	glScissor(_originX + area.left, _originY + _height - area.bottom, area.right - area.left, area.bottom - area.top);
	glDepthMask(GL_TRUE);
	glClearDepth(1.0);
	glClear(GL_DEPTH_BUFFER_BIT);
	glDisable(GL_SCISSOR_TEST);

	_appliedRenderState[kHwStateZWriteEnable] = kInvalidState;
	return 0;
}

HwTexture *HwDeviceOpenGL::createTexture(const HwTextureImage *levels, int32 levelCount, int32 format, bool filtered) {
	queryCapabilities();

	if (!_usable || levels == nullptr || levelCount <= 0) {
		warning("HwDeviceOpenGL::createTexture(): no usable device or no image levels");
		return nullptr;
	}

	for (int32 level = 0; level < levelCount; level++) {
		if (levels[level].pixels == nullptr || levels[level].width <= 0 || levels[level].height <= 0) {
			warning("HwDeviceOpenGL::createTexture(): invalid image level %d", level);
			return nullptr;
		}
	}

	HwTextureOpenGL *texture = new HwTextureOpenGL(this, levels, levelCount, format, filtered);

	_textures.push_back(texture);
	texture->bind();
	return texture;
}

void HwDeviceOpenGL::removeTexture(HwTextureOpenGL *texture) {
	for (int32 stage = 0; stage < kStageCount; stage++) {
		if (_stageTexture[stage] == texture) {
			_stageTexture[stage] = nullptr;
			_stageDirty[stage] = true;
		}
	}

	for (uint32 index = 0; index < _textures.size(); index++) {
		if (_textures[index] == texture) {
			_textures.remove_at(index);
			return;
		}
	}
}

void HwDeviceOpenGL::evictTextures() {
	for (uint32 index = 0; index < _textures.size(); index++)
		_textures[index]->evict();
}

void HwDeviceOpenGL::drawBackBuffer(const byte *pixels, int32 pitch, const Rect *rect, bool applyGamma) {
	Rect area;

	if (pixels == nullptr || !clampRect(rect, &area))
		return;

	if (_frameDirty)
		setupFrame();

	int32 areaWidth = area.right - area.left;
	int32 areaHeight = area.bottom - area.top;
	const byte *source = pixels + area.top * pitch + area.left * 2;

	if (_multitexture)
		glActiveTexture(GL_TEXTURE0);

	glBindTexture(GL_TEXTURE_2D, _importTexture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	if (OpenGLContext.unpackSubImageSupported) {
		glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch / 2);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, areaWidth, areaHeight, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, source);
		glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	} else {
		Common::Array<byte> rows((uint32)(areaWidth * areaHeight * 2));

		for (int32 row = 0; row < areaHeight; row++)
			memcpy(&rows[(uint32)(row * areaWidth * 2)], source + row * pitch, (size_t)(areaWidth * 2));

		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, areaWidth, areaHeight, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, &rows[0]);
	}

	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

	if (_multitexture) {
		glActiveTexture(GL_TEXTURE1);
		glDisable(GL_TEXTURE_2D);
		glActiveTexture(GL_TEXTURE0);
	}

	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_POLYGON_OFFSET_FILL);
	glDisable(GL_DITHER);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	float left = (float)area.left * 2.0f / (float)_width - 1.0f;
	float right = (float)area.right * 2.0f / (float)_width - 1.0f;
	float top = 1.0f - (float)area.top * 2.0f / (float)_height;
	float bottom = 1.0f - (float)area.bottom * 2.0f / (float)_height;
	float maxS = (float)areaWidth / (float)_importWidth;
	float maxT = (float)areaHeight / (float)_importHeight;
	bool useGamma = applyGamma && _gamma > 0.0f && _gamma != 1.0f && ensureGammaProgram();

	if (useGamma) {
		glUseProgram(_gammaProgram);
		glUniform1f(_gammaExponentLocation, 1.0f / _gamma);
	}

	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(0.0f, 0.0f);
	glVertex2f(left, top);
	glTexCoord2f(0.0f, maxT);
	glVertex2f(left, bottom);
	glTexCoord2f(maxS, 0.0f);
	glVertex2f(right, top);
	glTexCoord2f(maxS, maxT);
	glVertex2f(right, bottom);
	glEnd();

	if (useGamma)
		glUseProgram(0);

	neutralizeState();
}

void HwDeviceOpenGL::importViewport(const byte *pixels, int32 pitch, const Rect *rect) {
	drawBackBuffer(pixels, pitch, rect);
}

void HwDeviceOpenGL::exportViewport(byte *pixels, int32 pitch, const Rect *rect) {
	Rect area;

	if (pixels == nullptr || !clampRect(rect, &area))
		return;

	int32 areaWidth = area.right - area.left;
	int32 areaHeight = area.bottom - area.top;
	uint32 needed = (uint32)(areaWidth * areaHeight * 4);

	if (_readback.size() < needed)
		_readback.resize(needed);

	g_system->presentBuffer();

	glPixelStorei(GL_PACK_ALIGNMENT, 4);
	glReadPixels(_originX + area.left, _originY + _height - area.bottom, areaWidth, areaHeight, GL_RGBA, GL_UNSIGNED_BYTE, &_readback[0]);

	if (_toRed[255] == 0) {
		for (int32 i = 0; i < 256; i++) {
			_toRed[i] = (uint16)(((i * 31 * 2 + 255) / 510) << 11);
			_toGreen[i] = (uint16)(((i * 63 * 2 + 255) / 510) << 5);
			_toBlue[i] = (uint16)((i * 31 * 2 + 255) / 510);
		}
	}

	for (int32 row = 0; row < areaHeight; row++) {
		uint16 *out = (uint16 *)(pixels + (area.top + row) * pitch + area.left * 2);
		const byte *in = &_readback[(uint32)((areaHeight - 1 - row) * areaWidth * 4)];

		for (int32 x = 0; x < areaWidth; x++, in += 4)
			out[x] = _toRed[in[0]] | _toGreen[in[1]] | _toBlue[in[2]];
	}
}

void HwDeviceOpenGL::flushToBackBuffer(byte *pixels, int32 pitch, const Rect *rect) {
	exportViewport(pixels, pitch, rect);
}

void HwDeviceOpenGL::present(const byte *pixels, int32 pitch) {
	Rect full(0, 0, _width, _height);

	if (_originX != 0 || _originY != 0) {
		glDisable(GL_SCISSOR_TEST);
		glViewport(0, 0, _windowWidth, _windowHeight);
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		_frameDirty = true;
	}

	drawBackBuffer(pixels, pitch, &full, true);
}

HwTextureOpenGL::HwTextureOpenGL(HwDeviceOpenGL *device, const HwTextureImage *levels, int32 levelCount, int32 format, bool filtered) {
	_device = device;
	_filtered = filtered;
	_dirty = true;
	_glName = 0;
	_uploadedLevels = 0;
	_appliedWrap = -1;
	_appliedMagFilter = -1;
	_appliedMinFilter = -1;
	_appliedBaseLevel = -1;
	_appliedAnisotropy = 0.0f;

	if (format == 4)
		_kind = kGlTexture1555;
	else if (format == 5)
		_kind = kGlTexture4444;
	else
		_kind = kGlTexture565;

	for (int32 level = 0; level < levelCount; level++)
		_levels.push_back(levels[level]);
}

HwTextureOpenGL::~HwTextureOpenGL() {
	if (_device == nullptr)
		return;

	if (_glName != 0)
		glDeleteTextures(1, &_glName);

	_device->removeTexture(this);
}

void HwTextureOpenGL::markDirty() {
	_dirty = true;
}

void HwTextureOpenGL::setFilter(bool filtered) {
	_filtered = filtered;
}

void HwTextureOpenGL::detach() {
	if (_glName != 0)
		glDeleteTextures(1, &_glName);

	_glName = 0;
	_device = nullptr;
}

void HwTextureOpenGL::evict() {
	if (_glName != 0)
		glDeleteTextures(1, &_glName);

	_glName = 0;
	_dirty = true;
}

void HwTextureOpenGL::bind() {
	if (_dirty || _glName == 0)
		upload();
	else
		glBindTexture(GL_TEXTURE_2D, _glName);
}

GLint HwTextureOpenGL::mapWrap(uint32 address) {
	switch (address) {
	case 1:
		return GL_REPEAT;
	case 2:
		return OpenGLContext.textureMirrorRepeatSupported ? GL_MIRRORED_REPEAT : GL_REPEAT;
	case 3:
		return OpenGLContext.textureEdgeClampSupported ? GL_CLAMP_TO_EDGE : GL_CLAMP;
	case 4:
		return OpenGLContext.textureBorderClampSupported ? GL_CLAMP_TO_BORDER : GL_CLAMP;
	default:
		break;
	}

	warning("HwTextureOpenGL::mapWrap(): unsupported address mode %u", address);
	return GL_REPEAT;
}

void HwTextureOpenGL::applySampler(uint32 address, uint32 magFilter, uint32 minFilter, uint32 mipFilter, uint32 maxMipLevel, uint32 maxAnisotropy) {
	GLint wrap = mapWrap(address);

	if (wrap != _appliedWrap) {
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
		_appliedWrap = wrap;
	}

	GLint glMag = magFilter == 1 ? GL_NEAREST : GL_LINEAR;
	bool nearest = minFilter == 1;
	GLint glMin = nearest ? GL_NEAREST : GL_LINEAR;

	if (_uploadedLevels > 1 && mipFilter >= 2) {
		if (mipFilter == 2)
			glMin = nearest ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_NEAREST;
		else
			glMin = nearest ? GL_NEAREST_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_LINEAR;
	}

	if (glMag != _appliedMagFilter) {
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, glMag);
		_appliedMagFilter = glMag;
	}

	if (glMin != _appliedMinFilter) {
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, glMin);
		_appliedMinFilter = glMin;
	}

	if (OpenGLContext.textureMaxLevelSupported) {
		GLint baseLevel = MIN<GLint>((GLint)maxMipLevel, _uploadedLevels - 1);

		if (baseLevel != _appliedBaseLevel) {
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, baseLevel);
			_appliedBaseLevel = baseLevel;
		}
	}

	if (_device->hasAnisotropy()) {
		float anisotropy = 1.0f;

		if (magFilter == 5 || minFilter == 3)
			anisotropy = MIN<float>(MAX<float>((float)maxAnisotropy, 1.0f), _device->getMaxAnisotropy());

		if (anisotropy != _appliedAnisotropy) {
			glTexParameterf(GL_TEXTURE_2D, kAnisotropyParameter, anisotropy);
			_appliedAnisotropy = anisotropy;
		}
	}
}

void HwTextureOpenGL::convertToRgba(const HwTextureImage &image, int32 kind, Common::Array<byte> *out) {
	out->resize((uint32)(image.width * image.height * 4));

	for (int32 y = 0; y < image.height; y++) {
		const byte *row = image.pixels + y * image.pitch;

		for (int32 x = 0; x < image.width; x++) {
			uint32 pixel = (uint32)row[x * 2] | ((uint32)row[x * 2 + 1] << 8);
			uint32 red;
			uint32 green;
			uint32 blue;
			uint32 alpha = 255;

			if (kind == kGlTexture1555) {
				red = (pixel >> 10) & 0x1F;
				green = (pixel >> 5) & 0x1F;
				blue = pixel & 0x1F;
				red = (red << 3) | (red >> 2);
				green = (green << 3) | (green >> 2);
				blue = (blue << 3) | (blue >> 2);
				alpha = (pixel & 0x8000) != 0 ? 255 : 0;
			} else if (kind == kGlTexture4444) {
				alpha = ((pixel >> 12) & 0xF) * 17;
				red = ((pixel >> 8) & 0xF) * 17;
				green = ((pixel >> 4) & 0xF) * 17;
				blue = (pixel & 0xF) * 17;
			} else {
				red = (pixel >> 11) & 0x1F;
				green = (pixel >> 5) & 0x3F;
				blue = pixel & 0x1F;
				red = (red << 3) | (red >> 2);
				green = (green << 2) | (green >> 4);
				blue = (blue << 3) | (blue >> 2);
			}

			byte *target = &(*out)[(uint32)((y * image.width + x) * 4)];

			target[0] = (byte)red;
			target[1] = (byte)green;
			target[2] = (byte)blue;
			target[3] = (byte)alpha;
		}
	}
}

void HwTextureOpenGL::uploadLevel(int32 level) {
	const HwTextureImage &image = _levels[(uint32)level];
	bool needsBgra = _kind != kGlTexture565;
	bool native = OpenGLContext.packedPixelsSupported && (!needsBgra || OpenGLContext.bgraSupported);

	if (!native) {
		Common::Array<byte> converted;

		convertToRgba(image, _kind, &converted);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, &converted[0]);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		return;
	}

	GLint internalFormat = GL_RGB;
	GLenum glFormat = GL_RGB;
	GLenum glType = GL_UNSIGNED_SHORT_5_6_5;

	if (_kind == kGlTexture1555) {
		internalFormat = GL_RGB5_A1;
		glFormat = GL_BGRA;
		glType = GL_UNSIGNED_SHORT_1_5_5_5_REV;
	} else if (_kind == kGlTexture4444) {
		internalFormat = GL_RGBA4;
		glFormat = GL_BGRA;
		glType = GL_UNSIGNED_SHORT_4_4_4_4_REV;
	}

	int32 rowPixels = image.pitch / 2;

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	if (rowPixels == image.width) {
		glTexImage2D(GL_TEXTURE_2D, level, internalFormat, image.width, image.height, 0, glFormat, glType, image.pixels);
	} else if (OpenGLContext.unpackSubImageSupported) {
		glPixelStorei(GL_UNPACK_ROW_LENGTH, rowPixels);
		glTexImage2D(GL_TEXTURE_2D, level, internalFormat, image.width, image.height, 0, glFormat, glType, image.pixels);
		glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	} else {
		Common::Array<byte> rows((uint32)(image.width * image.height * 2));

		for (int32 row = 0; row < image.height; row++)
			memcpy(&rows[(uint32)(row * image.width * 2)], image.pixels + row * image.pitch, (size_t)(image.width * 2));

		glTexImage2D(GL_TEXTURE_2D, level, internalFormat, image.width, image.height, 0, glFormat, glType, &rows[0]);
	}

	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

void HwTextureOpenGL::upload() {
	if (_glName == 0) {
		glGenTextures(1, &_glName);
		_appliedWrap = -1;
		_appliedMagFilter = -1;
		_appliedMinFilter = -1;
		_appliedBaseLevel = -1;
		_appliedAnisotropy = 0.0f;
	}

	glBindTexture(GL_TEXTURE_2D, _glName);

	_uploadedLevels = (int32)_levels.size();

	if (_uploadedLevels > 1 && !OpenGLContext.textureMaxLevelSupported) {
		warning("HwTextureOpenGL::upload(): the OpenGL context cannot limit mip levels, using the base level only");
		_uploadedLevels = 1;
	}

	if (OpenGLContext.textureMaxLevelSupported)
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, _uploadedLevels - 1);

	for (int32 level = 0; level < _uploadedLevels; level++)
		uploadLevel(level);

	_dirty = false;
}

HwDevice *createHwDeviceOpenGL() {
	return new HwDeviceOpenGL();
}

} // End of namespace Gk3

#else

namespace Gk3 {

HwDevice *createHwDeviceOpenGL() {
	return nullptr;
}

} // End of namespace Gk3

#endif
