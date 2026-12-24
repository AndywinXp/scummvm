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

#if defined(USE_OPENGL_GAME)

#include "graphics/opengl/system_headers.h"
#include "graphics/opengl/context.h"

#include "common/array.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

namespace Gk3 {

static const int32 kUiBandLimit = 4;
static const int32 kUiBandGap = 8;
static const int32 kUiBlock = 16;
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

	bool supportsComposition() override;
	bool createComposition(int32 logicalWidth, int32 logicalHeight, int32 rasterWidth, int32 rasterHeight) override;
	void clearSceneColor(const Rect *rect, byte red, byte green, byte blue) override;
	void uploadUi(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, const Rect *rect) override;
	void invalidateUiUpload() override { _uiShadowValid = false; }
	void presentComposite() override;
	bool resizeComposition(int32 rasterWidth, int32 rasterHeight) override;
	int32 getMaxCompositionSize() override;
	bool isContextLost() const override { return _contextLost; }
	bool recoverContext() override;
	bool readComposite(byte *destination, int32 pitch, const Rect *rect, bool withCursor) override;
	bool readCompositeRaster(byte *destination, int32 pitch, const Rect *rect, bool withCursor) override;
	void bakeUiIntoScene(const Rect *rect) override;
	void uploadCursor(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, int32 width, int32 height) override;
	void setCursorPosition(float left, float top) override;
	void hideCursor() override;
	bool beginOffscreenScene(int32 width, int32 height) override;
	bool endOffscreenScene(byte *destination, int32 pitch, const Rect *rect) override;
	void getPresentOrigin(int32 *left, int32 *top) const override;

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
	bool ensureCompositeProgram();
	int32 findUiChanges(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, const Rect &area, Rect *bands) const;
	void storeUiShadow(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, const Rect &band);
	bool ensureReadTarget();
	void enterScene();
	void leaveScene();
	void destroyComposition();
	void getSceneScissor(const Rect &area, int32 *x, int32 *y, int32 *width, int32 *height) const;
	void getRasterArea(const Rect &area, Rect *raster) const;
	bool createSceneTarget(int32 width, int32 height, GLuint *framebuffer, GLuint *color, GLuint *depth);
	void destroyReadTarget();
	bool isContextAlive() const;
	bool readCompositeArea(byte *destination, int32 pitch, const Rect *rect, bool withCursor, bool atRasterSize);
	void drawCompositeQuad(bool applyGamma, bool withCursor, float uiScale, bool downscaleScene);
	bool ensureOffscreenTarget(int32 width, int32 height);
	void destroyOffscreenTarget();
	void ensureColorTables();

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

	bool _compositionReady;
	int32 _rasterWidth;
	int32 _rasterHeight;
	GLuint _sceneFramebuffer;
	GLuint _sceneColor;
	GLuint _sceneDepthBuffer;
	GLuint _uiColorTexture;
	GLuint _uiAlphaTexture;
	Common::Array<byte> _uiShadowColor;
	Common::Array<byte> _uiShadowAlpha;
	bool _uiShadowValid;
	Common::Array<byte> _cursorUploaded;
	GLuint _compositeProgram;
	GLint _compositeExponentLocation;
	GLint _compositeGammaLocation;
	GLint _compositeCursorOnLocation;
	GLint _compositeCursorRectLocation;
	GLint _compositeLogicalSizeLocation;
	GLint _compositeUiScaleLocation;
	GLint _compositeSceneStepLocation;
	bool _compositeFailed;
	bool _contextLost;
	uint32 _probeCount;
	GLuint _cursorTexture;
	int32 _cursorWidth;
	int32 _cursorHeight;
	bool _cursorVisible;
	float _cursorLeft;
	float _cursorTop;
	Common::Array<byte> _cursorImage;
	GLuint _offscreenFramebuffer;
	GLuint _offscreenColor;
	GLuint _offscreenDepthBuffer;
	int32 _offscreenWidth;
	int32 _offscreenHeight;
	int32 _offscreenLogicalWidth;
	int32 _offscreenLogicalHeight;
	bool _offscreenActive;
	GLuint _readFramebuffer;
	GLuint _readColor;
	GLint _hostFramebuffer;
	int32 _sceneBindCount;
	bool _sceneBound;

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
	void abandon();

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

	_compositionReady = false;
	_rasterWidth = 0;
	_rasterHeight = 0;
	_sceneFramebuffer = 0;
	_sceneColor = 0;
	_sceneDepthBuffer = 0;
	_uiColorTexture = 0;
	_uiAlphaTexture = 0;
	_uiShadowValid = false;
	_compositeProgram = 0;
	_compositeExponentLocation = -1;
	_compositeGammaLocation = -1;
	_compositeCursorOnLocation = -1;
	_compositeCursorRectLocation = -1;
	_compositeLogicalSizeLocation = -1;
	_compositeUiScaleLocation = -1;
	_compositeSceneStepLocation = -1;
	_compositeFailed = false;
	_contextLost = false;
	_probeCount = 0;
	_cursorTexture = 0;
	_cursorWidth = 0;
	_cursorHeight = 0;
	_cursorVisible = false;
	_cursorLeft = 0.0f;
	_cursorTop = 0.0f;
	_offscreenFramebuffer = 0;
	_offscreenColor = 0;
	_offscreenDepthBuffer = 0;
	_offscreenWidth = 0;
	_offscreenHeight = 0;
	_offscreenLogicalWidth = 0;
	_offscreenLogicalHeight = 0;
	_offscreenActive = false;
	_readFramebuffer = 0;
	_readColor = 0;
	_hostFramebuffer = 0;
	_sceneBindCount = 0;
	_sceneBound = false;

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

	destroyComposition();
}

bool HwDeviceOpenGL::setGamma(float gamma) {
	_gamma = gamma;

	if (_compositionReady)
		return true;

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

	memset((void *)desc, 0, sizeof(HwDeviceDesc));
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
	if (_compositionReady)
		enterScene();

	_frameDirty = true;
	invalidateState();
	return 0;
}

int32 HwDeviceOpenGL::endScene() {
	neutralizeState();

	if (_compositionReady)
		leaveScene();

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

	if (!_compositionReady) {
		_rasterWidth = width;
		_rasterHeight = height;
	}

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
	_originX = width > _rasterWidth ? (width - _rasterWidth) / 2 : 0;
	_originY = height > _rasterHeight ? (height - _rasterHeight) / 2 : 0;
	_frameDirty = true;
}

void HwDeviceOpenGL::getPresentOrigin(int32 *left, int32 *top) const {
	*left = _originX;
	*top = _windowHeight > 0 ? _windowHeight - _rasterHeight - _originY : 0;
}

void HwDeviceOpenGL::setupFrame() {
	if (_sceneBound && _offscreenActive)
		glViewport(0, _offscreenHeight - _rasterHeight, _rasterWidth, _rasterHeight);
	else if (_sceneBound)
		glViewport(0, 0, _rasterWidth, _rasterHeight);
	else
		glViewport(_originX, _originY, _rasterWidth, _rasterHeight);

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
	glLineWidth(_sceneBound && _rasterHeight > _height ? (float)_rasterHeight / (float)_height : 1.0f);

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

	if (_compositionReady)
		enterScene();

	if (_frameDirty)
		setupFrame();

	int32 scissorX;
	int32 scissorY;
	int32 scissorWidth;
	int32 scissorHeight;

	getSceneScissor(area, &scissorX, &scissorY, &scissorWidth, &scissorHeight);
	glEnable(GL_SCISSOR_TEST);
	glScissor(scissorX, scissorY, scissorWidth, scissorHeight);
	glDepthMask(GL_TRUE);
	glClearDepth(1.0);
	glClear(GL_DEPTH_BUFFER_BIT);
	glDisable(GL_SCISSOR_TEST);

	_appliedRenderState[kHwStateZWriteEnable] = kInvalidState;

	if (_compositionReady)
		leaveScene();

	return 0;
}

void HwDeviceOpenGL::getRasterArea(const Rect &area, Rect *raster) const {
	raster->left = area.left * _rasterWidth / _width;
	raster->right = (area.right * _rasterWidth + _width - 1) / _width;
	raster->top = area.top * _rasterHeight / _height;
	raster->bottom = (area.bottom * _rasterHeight + _height - 1) / _height;
}

void HwDeviceOpenGL::getSceneScissor(const Rect &area, int32 *x, int32 *y, int32 *width, int32 *height) const {
	int32 originX = _sceneBound ? 0 : _originX;
	int32 originY = _sceneBound ? 0 : _originY;
	Rect raster;

	if (_sceneBound && _offscreenActive)
		originY = _offscreenHeight - _rasterHeight;

	getRasterArea(area, &raster);

	*x = originX + raster.left;
	*y = originY + _rasterHeight - raster.bottom;
	*width = raster.right - raster.left;
	*height = raster.bottom - raster.top;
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

	ensureColorTables();

	for (int32 row = 0; row < areaHeight; row++) {
		uint16 *out = (uint16 *)(pixels + (area.top + row) * pitch + area.left * 2);
		const byte *in = &_readback[(uint32)((areaHeight - 1 - row) * areaWidth * 4)];

		for (int32 x = 0; x < areaWidth; x++, in += 4)
			out[x] = _toRed[in[0]] | _toGreen[in[1]] | _toBlue[in[2]];
	}
}

void HwDeviceOpenGL::ensureColorTables() {
	if (_toRed[255] != 0)
		return;

	for (int32 i = 0; i < 256; i++) {
		_toRed[i] = (uint16)(((i * 31 * 2 + 255) / 510) << 11);
		_toGreen[i] = (uint16)(((i * 63 * 2 + 255) / 510) << 5);
		_toBlue[i] = (uint16)((i * 31 * 2 + 255) / 510);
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

bool HwDeviceOpenGL::supportsComposition() {
	queryCapabilities();

	if (!_usable || !_combine || !_multitexture || _compositeFailed)
		return false;

	if (!OpenGLContext.framebufferObjectSupported || !OpenGLContext.enginesShadersSupported)
		return false;

	if (!OpenGLContext.packedPixelsSupported || !OpenGLContext.NPOTSupported || !OpenGLContext.unpackSubImageSupported)
		return false;

	GLint units = 0;

	glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &units);
	return units >= 4;
}

bool HwDeviceOpenGL::ensureCompositeProgram() {
	if (_compositeProgram != 0)
		return true;

	if (_compositeFailed)
		return false;

	static const char *const vertexSource =
		"#version 110\n"
		"void main() {\n"
		"	gl_Position = ftransform();\n"
		"	gl_TexCoord[0] = gl_MultiTexCoord0;\n"
		"}\n";

	static const char *const fragmentSource =
		"#version 110\n"
		"uniform sampler2D scene;\n"
		"uniform sampler2D uiColor;\n"
		"uniform sampler2D uiAlpha;\n"
		"uniform sampler2D cursorImage;\n"
		"uniform float exponent;\n"
		"uniform float gammaOn;\n"
		"uniform float cursorOn;\n"
		"uniform float uiScale;\n"
		"uniform vec4 cursorRect;\n"
		"uniform vec2 logicalSize;\n"
		"uniform vec2 sceneStep;\n"
		"vec4 fetchUi(vec2 uv) {\n"
		"	return vec4(texture2D(uiColor, uv).rgb, texture2D(uiAlpha, uv).r);\n"
		"}\n"
		"vec4 sampleUi(vec2 uiUv) {\n"
		"	if (uiScale <= 1.0)\n"
		"		return fetchUi(uiUv);\n"
		"	vec2 position = uiUv * logicalSize - 0.5;\n"
		"	vec2 base = floor(position);\n"
		"	vec2 weight = clamp((position - base - 0.5) * uiScale + 0.5, 0.0, 1.0);\n"
		"	vec2 inverseSize = 1.0 / logicalSize;\n"
		"	vec2 uv00 = (base + 0.5) * inverseSize;\n"
		"	vec2 uv11 = (base + 1.5) * inverseSize;\n"
		"	vec4 top = mix(fetchUi(uv00), fetchUi(vec2(uv11.x, uv00.y)), weight.x);\n"
		"	vec4 bottom = mix(fetchUi(vec2(uv00.x, uv11.y)), fetchUi(uv11), weight.x);\n"
		"	return mix(top, bottom, weight.y);\n"
		"}\n"
		"vec4 sampleCursor(vec2 texel) {\n"
		"	if (uiScale <= 1.0)\n"
		"		return texture2D(cursorImage, texel / cursorRect.zw);\n"
		"	vec2 position = texel - 0.5;\n"
		"	vec2 base = floor(position);\n"
		"	vec2 weight = clamp((position - base - 0.5) * uiScale + 0.5, 0.0, 1.0);\n"
		"	vec2 inverseSize = 1.0 / cursorRect.zw;\n"
		"	vec2 uv00 = (base + 0.5) * inverseSize;\n"
		"	vec2 uv11 = (base + 1.5) * inverseSize;\n"
		"	vec4 top = mix(texture2D(cursorImage, uv00), texture2D(cursorImage, vec2(uv11.x, uv00.y)), weight.x);\n"
		"	vec4 bottom = mix(texture2D(cursorImage, vec2(uv00.x, uv11.y)), texture2D(cursorImage, uv11), weight.x);\n"
		"	return mix(top, bottom, weight.y);\n"
		"}\n"
		"void main() {\n"
		"	vec2 uv = gl_TexCoord[0].xy;\n"
		"	vec2 uiUv = vec2(uv.x, 1.0 - uv.y);\n"
		"	vec3 sceneColor;\n"
		"	if (sceneStep.x > 0.0) {\n"
		"		sceneColor = vec3(0.0);\n"
		"		for (int row = 0; row < 4; row++) {\n"
		"			for (int column = 0; column < 4; column++) {\n"
		"				vec2 offset = (vec2(float(column), float(row)) + 0.5) / 4.0 - 0.5;\n"
		"				sceneColor += texture2D(scene, uv + offset * sceneStep).rgb;\n"
		"			}\n"
		"		}\n"
		"		sceneColor /= 16.0;\n"
		"	} else {\n"
		"		sceneColor = texture2D(scene, uv).rgb;\n"
		"	}\n"
		"	vec4 ui = sampleUi(uiUv);\n"
		"	vec3 color = clamp(ui.rgb + sceneColor * (1.0 - ui.a), 0.0, 1.0);\n"
		"	vec2 cursorTexel = uiUv * logicalSize - cursorRect.xy;\n"
		"	if (cursorOn > 0.5) {\n"
		"		vec4 cursorColor = sampleCursor(cursorTexel);\n"
		"		if (cursorTexel.x >= 0.0 && cursorTexel.x < cursorRect.z && cursorTexel.y >= 0.0 && cursorTexel.y < cursorRect.w)\n"
		"			color = clamp(cursorColor.rgb + color * (1.0 - cursorColor.a), 0.0, 1.0);\n"
		"	}\n"
		"	if (gammaOn > 0.5)\n"
		"		color = pow(color, vec3(exponent));\n"
		"	gl_FragColor = vec4(color, 1.0);\n"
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

		if (status != GL_TRUE) {
			char log[1024];
			GLsizei length = 0;

			glGetShaderInfoLog(fragment, (GLsizei)sizeof(log) - 1, &length, log);
			log[length] = 0;
			warning("HwDeviceOpenGL::ensureCompositeProgram(): %s", log);
		}
	}

	if (status == GL_TRUE) {
		GLuint program = glCreateProgram();

		glAttachShader(program, vertex);
		glAttachShader(program, fragment);
		glLinkProgram(program);
		glGetProgramiv(program, GL_LINK_STATUS, &status);

		if (status == GL_TRUE) {
			_compositeProgram = program;
			_compositeExponentLocation = glGetUniformLocation(program, "exponent");
			_compositeGammaLocation = glGetUniformLocation(program, "gammaOn");
			_compositeCursorOnLocation = glGetUniformLocation(program, "cursorOn");
			_compositeCursorRectLocation = glGetUniformLocation(program, "cursorRect");
			_compositeLogicalSizeLocation = glGetUniformLocation(program, "logicalSize");
			_compositeUiScaleLocation = glGetUniformLocation(program, "uiScale");
			_compositeSceneStepLocation = glGetUniformLocation(program, "sceneStep");
			glUseProgram(program);
			glUniform1i(glGetUniformLocation(program, "scene"), 0);
			glUniform1i(glGetUniformLocation(program, "uiColor"), 1);
			glUniform1i(glGetUniformLocation(program, "uiAlpha"), 2);
			glUniform1i(glGetUniformLocation(program, "cursorImage"), 3);
			glUseProgram(0);
		} else {
			glDeleteProgram(program);
		}
	}

	glDeleteShader(vertex);
	glDeleteShader(fragment);

	if (_compositeProgram == 0) {
		warning("HwDeviceOpenGL::ensureCompositeProgram(): the composition shader could not be built");
		_compositeFailed = true;
		return false;
	}

	return true;
}

bool HwDeviceOpenGL::createComposition(int32 logicalWidth, int32 logicalHeight, int32 rasterWidth, int32 rasterHeight) {
	if (!supportsComposition())
		return false;

	if (!_viewportReady || logicalWidth != _width || logicalHeight != _height) {
		warning("HwDeviceOpenGL::createComposition(): the logical size %dx%d does not match the viewport", logicalWidth, logicalHeight);
		return false;
	}

	int32 maximum = getMaxCompositionSize();

	if (rasterWidth <= 0 || rasterHeight <= 0 || rasterWidth > maximum || rasterHeight > maximum || logicalWidth > maximum || logicalHeight > maximum) {
		warning("HwDeviceOpenGL::createComposition(): the raster size %dx%d is not supported", rasterWidth, rasterHeight);
		return false;
	}

	destroyComposition();

	for (int32 flush = 0; flush < 16 && glGetError() != GL_NO_ERROR; flush++) {
	}

	glActiveTexture(GL_TEXTURE0);
	glDisable(GL_SCISSOR_TEST);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

	bool complete = createSceneTarget(rasterWidth, rasterHeight, &_sceneFramebuffer, &_sceneColor, &_sceneDepthBuffer);
	Common::Array<byte> zeros((uint32)(logicalWidth * logicalHeight * 2));

	memset(&zeros[0], 0, zeros.size());

	glGenTextures(1, &_uiColorTexture);
	glBindTexture(GL_TEXTURE_2D, _uiColorTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, logicalWidth, logicalHeight, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, &zeros[0]);

	glGenTextures(1, &_uiAlphaTexture);
	glBindTexture(GL_TEXTURE_2D, _uiAlphaTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, logicalWidth, logicalHeight, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, &zeros[0]);

	glGenTextures(1, &_cursorTexture);
	glBindTexture(GL_TEXTURE_2D, _cursorTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &zeros[0]);
	_cursorWidth = 1;
	_cursorHeight = 1;
	_cursorVisible = false;

	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glBindTexture(GL_TEXTURE_2D, _importTexture);

	bool failed = !complete || glGetError() != GL_NO_ERROR || !ensureCompositeProgram();

	if (failed) {
		destroyComposition();
		return false;
	}

	_rasterWidth = rasterWidth;
	_rasterHeight = rasterHeight;
	_depthUnit = 256.0f;
	_uiShadowValid = false;
	_compositionReady = true;
	setWindowSize(_windowWidth, _windowHeight);
	invalidateState();
	return true;
}

bool HwDeviceOpenGL::createSceneTarget(int32 width, int32 height, GLuint *framebuffer, GLuint *color, GLuint *depth) {
	GLint hostFramebuffer = 0;

	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &hostFramebuffer);
	glGenTextures(1, color);
	glBindTexture(GL_TEXTURE_2D, *color);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

	glGenRenderbuffers(1, depth);
	glBindRenderbuffer(GL_RENDERBUFFER, *depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);

	glGenFramebuffers(1, framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, *framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *color, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, *depth);

	bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

	if (complete) {
		glViewport(0, 0, width, height);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glDepthMask(GL_TRUE);
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClearDepth(1.0);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}

	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)hostFramebuffer);
	return complete;
}

void HwDeviceOpenGL::destroyReadTarget() {
	if (_readFramebuffer != 0)
		glDeleteFramebuffers(1, &_readFramebuffer);

	if (_readColor != 0)
		glDeleteTextures(1, &_readColor);

	_readFramebuffer = 0;
	_readColor = 0;
}

bool HwDeviceOpenGL::resizeComposition(int32 rasterWidth, int32 rasterHeight) {
	if (!_compositionReady || _sceneBindCount > 0 || _offscreenActive)
		return false;

	int32 maximum = getMaxCompositionSize();

	if (rasterWidth < _width || rasterHeight < _height || rasterWidth > maximum || rasterHeight > maximum) {
		warning("HwDeviceOpenGL::resizeComposition(): the raster size %dx%d is not supported", rasterWidth, rasterHeight);
		return false;
	}

	for (int32 flush = 0; flush < 16 && glGetError() != GL_NO_ERROR; flush++) {
	}

	GLuint framebuffer = 0;
	GLuint color = 0;
	GLuint depth = 0;

	glActiveTexture(GL_TEXTURE0);
	glDisable(GL_SCISSOR_TEST);

	bool created = createSceneTarget(rasterWidth, rasterHeight, &framebuffer, &color, &depth) && glGetError() == GL_NO_ERROR;

	glBindTexture(GL_TEXTURE_2D, _importTexture);

	if (!created) {
		glDeleteFramebuffers(1, &framebuffer);
		glDeleteRenderbuffers(1, &depth);
		glDeleteTextures(1, &color);
		return false;
	}

	glDeleteFramebuffers(1, &_sceneFramebuffer);
	glDeleteRenderbuffers(1, &_sceneDepthBuffer);
	glDeleteTextures(1, &_sceneColor);
	_sceneFramebuffer = framebuffer;
	_sceneDepthBuffer = depth;
	_sceneColor = color;
	destroyReadTarget();
	destroyOffscreenTarget();
	_rasterWidth = rasterWidth;
	_rasterHeight = rasterHeight;
	_uiShadowValid = false;
	setWindowSize(_windowWidth, _windowHeight);
	invalidateState();
	return true;
}

int32 HwDeviceOpenGL::getMaxCompositionSize() {
	queryCapabilities();

	GLint renderbuffer = 0;
	GLint viewport[2] = { 0, 0 };

	glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &renderbuffer);
	glGetIntegerv(GL_MAX_VIEWPORT_DIMS, viewport);
	return MIN<int32>(MIN<int32>(_maxTextureSize, renderbuffer), MIN<int32>(viewport[0], viewport[1]));
}

bool HwDeviceOpenGL::isContextAlive() const {
	if (!glIsTexture(_uiAlphaTexture))
		return false;

	GLint width = 0;
	GLint height = 0;

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, _uiAlphaTexture);
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
	glBindTexture(GL_TEXTURE_2D, _importTexture);
	return width == _width && height == _height;
}

bool HwDeviceOpenGL::recoverContext() {
	int32 logicalWidth = _width;
	int32 logicalHeight = _height;
	int32 rasterWidth = _rasterWidth;
	int32 rasterHeight = _rasterHeight;

	for (uint32 index = 0; index < _textures.size(); index++)
		_textures[index]->abandon();

	_contextLost = false;
	_compositionReady = false;
	_queried = false;
	_importTexture = 0;
	_gammaProgram = 0;
	_sceneFramebuffer = 0;
	_sceneColor = 0;
	_sceneDepthBuffer = 0;
	_uiColorTexture = 0;
	_uiAlphaTexture = 0;
	_cursorTexture = 0;
	_compositeProgram = 0;
	_readFramebuffer = 0;
	_readColor = 0;
	_offscreenFramebuffer = 0;
	_offscreenColor = 0;
	_offscreenDepthBuffer = 0;
	_offscreenWidth = 0;
	_offscreenHeight = 0;
	_offscreenActive = false;
	_sceneBindCount = 0;
	_sceneBound = false;
	_cursorVisible = false;
	_uiShadowValid = false;
	queryCapabilities();

	if (!_usable || setViewport(logicalWidth, logicalHeight) < 0)
		return false;

	return createComposition(logicalWidth, logicalHeight, rasterWidth, rasterHeight);
}

void HwDeviceOpenGL::destroyComposition() {
	if (_sceneFramebuffer != 0)
		glDeleteFramebuffers(1, &_sceneFramebuffer);

	if (_sceneDepthBuffer != 0)
		glDeleteRenderbuffers(1, &_sceneDepthBuffer);

	if (_sceneColor != 0)
		glDeleteTextures(1, &_sceneColor);

	if (_uiColorTexture != 0)
		glDeleteTextures(1, &_uiColorTexture);

	if (_uiAlphaTexture != 0)
		glDeleteTextures(1, &_uiAlphaTexture);

	if (_cursorTexture != 0)
		glDeleteTextures(1, &_cursorTexture);

	destroyOffscreenTarget();

	if (_readFramebuffer != 0)
		glDeleteFramebuffers(1, &_readFramebuffer);

	if (_readColor != 0)
		glDeleteTextures(1, &_readColor);

	if (_compositeProgram != 0)
		glDeleteProgram(_compositeProgram);

	_sceneFramebuffer = 0;
	_sceneDepthBuffer = 0;
	_sceneColor = 0;
	_uiColorTexture = 0;
	_uiAlphaTexture = 0;
	_cursorTexture = 0;
	_cursorWidth = 0;
	_cursorHeight = 0;
	_cursorVisible = false;
	_readFramebuffer = 0;
	_readColor = 0;
	_compositeProgram = 0;
	_sceneBindCount = 0;
	_sceneBound = false;
	_uiShadowValid = false;

	if (_compositionReady) {
		_compositionReady = false;
		_rasterWidth = _width;
		_rasterHeight = _height;
	}
}

void HwDeviceOpenGL::enterScene() {
	if (_sceneBindCount++ != 0)
		return;

	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &_hostFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, _offscreenActive ? _offscreenFramebuffer : _sceneFramebuffer);
	_sceneBound = true;
	_frameDirty = true;
}

void HwDeviceOpenGL::leaveScene() {
	if (_sceneBindCount <= 0)
		return;

	if (--_sceneBindCount != 0)
		return;

	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)_hostFramebuffer);
	_sceneBound = false;
	_frameDirty = true;
}

void HwDeviceOpenGL::clearSceneColor(const Rect *rect, byte red, byte green, byte blue) {
	Rect area;

	if (!_compositionReady || !clampRect(rect, &area))
		return;

	enterScene();

	if (_frameDirty)
		setupFrame();

	int32 scissorX;
	int32 scissorY;
	int32 scissorWidth;
	int32 scissorHeight;

	getSceneScissor(area, &scissorX, &scissorY, &scissorWidth, &scissorHeight);
	glEnable(GL_SCISSOR_TEST);
	glScissor(scissorX, scissorY, scissorWidth, scissorHeight);
	glClearColor((float)red / 255.0f, (float)green / 255.0f, (float)blue / 255.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glDisable(GL_SCISSOR_TEST);
	leaveScene();
}

int32 HwDeviceOpenGL::findUiChanges(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, const Rect &area, Rect *bands) const {
	int32 areaWidth = area.right - area.left;
	int32 count = 0;
	int32 gap = 0;
	bool open = false;

	for (int32 y = area.top; y < area.bottom; y++) {
		const byte *colorRow = pixels + y * pitch + area.left * 2;
		const byte *alphaRow = alpha + y * alphaPitch + area.left;
		const byte *shadowColorRow = &_uiShadowColor[(uint32)((y * _width + area.left) * 2)];
		const byte *shadowAlphaRow = &_uiShadowAlpha[(uint32)(y * _width + area.left)];

		if (memcmp(colorRow, shadowColorRow, (size_t)(areaWidth * 2)) == 0 && memcmp(alphaRow, shadowAlphaRow, (size_t)areaWidth) == 0) {
			if (open && ++gap > kUiBandGap)
				open = false;

			continue;
		}

		int32 first = 0;
		int32 last = areaWidth;

		while (first < last) {
			int32 step = MIN<int32>(kUiBlock, last - first);

			if (memcmp(colorRow + first * 2, shadowColorRow + first * 2, (size_t)(step * 2)) != 0 || memcmp(alphaRow + first, shadowAlphaRow + first, (size_t)step) != 0)
				break;

			first += step;
		}

		while (last > first) {
			int32 step = MIN<int32>(kUiBlock, last - first);

			if (memcmp(colorRow + (last - step) * 2, shadowColorRow + (last - step) * 2, (size_t)(step * 2)) != 0 || memcmp(alphaRow + last - step, shadowAlphaRow + last - step, (size_t)step) != 0)
				break;

			last -= step;
		}

		int32 left = area.left + first;
		int32 right = area.left + last;

		if (!open) {
			if (count == kUiBandLimit) {
				for (int32 i = 1; i < count; i++) {
					bands[0].left = MIN<int32>(bands[0].left, bands[i].left);
					bands[0].right = MAX<int32>(bands[0].right, bands[i].right);
					bands[0].bottom = MAX<int32>(bands[0].bottom, bands[i].bottom);
				}

				count = 1;
				open = true;
			} else {
				bands[count] = Rect(left, y, right, y + 1);
				count++;
				open = true;
				gap = 0;
				continue;
			}
		}

		Rect *band = &bands[count - 1];

		band->left = MIN<int32>(band->left, left);
		band->right = MAX<int32>(band->right, right);
		band->bottom = y + 1;
		gap = 0;
	}

	return count;
}

void HwDeviceOpenGL::storeUiShadow(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, const Rect &band) {
	int32 bandWidth = band.right - band.left;

	for (int32 y = band.top; y < band.bottom; y++) {
		memcpy(&_uiShadowColor[(uint32)((y * _width + band.left) * 2)], pixels + y * pitch + band.left * 2, (size_t)(bandWidth * 2));
		memcpy(&_uiShadowAlpha[(uint32)(y * _width + band.left)], alpha + y * alphaPitch + band.left, (size_t)bandWidth);
	}
}

void HwDeviceOpenGL::uploadUi(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, const Rect *rect) {
	Rect area;

	if (!_compositionReady || pixels == nullptr || alpha == nullptr || !clampRect(rect, &area))
		return;

	Rect bands[kUiBandLimit];
	int32 bandCount = 0;

	if (!_uiShadowValid) {
		area = Rect(0, 0, _width, _height);
		_uiShadowColor.resize((uint32)(_width * _height * 2));
		_uiShadowAlpha.resize((uint32)(_width * _height));
		bands[0] = area;
		bandCount = 1;
		_uiShadowValid = true;
	} else {
		bandCount = findUiChanges(pixels, pitch, alpha, alphaPitch, area, bands);
	}

	if (bandCount > 0) {
		glActiveTexture(GL_TEXTURE0);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

		for (int32 i = 0; i < bandCount; i++) {
			const Rect &band = bands[i];
			int32 bandWidth = band.right - band.left;
			int32 bandHeight = band.bottom - band.top;

			glBindTexture(GL_TEXTURE_2D, _uiColorTexture);
			glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch / 2);
			glTexSubImage2D(GL_TEXTURE_2D, 0, band.left, band.top, bandWidth, bandHeight, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, pixels + band.top * pitch + band.left * 2);
			glBindTexture(GL_TEXTURE_2D, _uiAlphaTexture);
			glPixelStorei(GL_UNPACK_ROW_LENGTH, alphaPitch);
			glTexSubImage2D(GL_TEXTURE_2D, 0, band.left, band.top, bandWidth, bandHeight, GL_LUMINANCE, GL_UNSIGNED_BYTE, alpha + band.top * alphaPitch + band.left);
			storeUiShadow(pixels, pitch, alpha, alphaPitch, band);
		}

		glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		glBindTexture(GL_TEXTURE_2D, _importTexture);
	}
}

void HwDeviceOpenGL::drawCompositeQuad(bool applyGamma, bool withCursor, float uiScale, bool downscaleScene) {
	bool useGamma = applyGamma && _gamma > 0.0f && _gamma != 1.0f;
	bool useCursor = withCursor && _cursorVisible && _cursorWidth > 0 && _cursorHeight > 0;

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, _sceneColor);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, _uiColorTexture);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, _uiAlphaTexture);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, _cursorTexture);
	glActiveTexture(GL_TEXTURE0);

	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_POLYGON_OFFSET_FILL);
	glDisable(GL_DITHER);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	glUseProgram(_compositeProgram);
	glUniform1f(_compositeGammaLocation, useGamma ? 1.0f : 0.0f);
	glUniform1f(_compositeExponentLocation, useGamma ? 1.0f / _gamma : 1.0f);
	glUniform1f(_compositeCursorOnLocation, useCursor ? 1.0f : 0.0f);
	glUniform2f(_compositeLogicalSizeLocation, (float)_width, (float)_height);
	glUniform1f(_compositeUiScaleLocation, uiScale);
	glUniform2f(_compositeSceneStepLocation, downscaleScene ? 1.0f / (float)_width : 0.0f, downscaleScene ? 1.0f / (float)_height : 0.0f);

	if (useCursor)
		glUniform4f(_compositeCursorRectLocation, _cursorLeft - 1.0f, _cursorTop - 1.0f, (float)_cursorWidth, (float)_cursorHeight);
	else
		glUniform4f(_compositeCursorRectLocation, 0.0f, 0.0f, 1.0f, 1.0f);

	glBegin(GL_TRIANGLE_STRIP);
	glTexCoord2f(0.0f, 1.0f);
	glVertex2f(-1.0f, 1.0f);
	glTexCoord2f(0.0f, 0.0f);
	glVertex2f(-1.0f, -1.0f);
	glTexCoord2f(1.0f, 1.0f);
	glVertex2f(1.0f, 1.0f);
	glTexCoord2f(1.0f, 0.0f);
	glVertex2f(1.0f, -1.0f);
	glEnd();

	glUseProgram(0);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, _importTexture);
}

void HwDeviceOpenGL::presentComposite() {
	if (!_compositionReady)
		return;

	if ((++_probeCount & 7) == 0 && !isContextAlive()) {
		_contextLost = true;
		return;
	}

	glDisable(GL_SCISSOR_TEST);

	if (_windowWidth > 0 && _windowHeight > 0 && (_windowWidth != _rasterWidth || _windowHeight != _rasterHeight)) {
		glViewport(0, 0, _windowWidth, _windowHeight);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
	}

	_frameDirty = true;
	setupFrame();
	drawCompositeQuad(true, true, (float)_rasterHeight / (float)_height, false);
	neutralizeState();
}

bool HwDeviceOpenGL::ensureReadTarget() {
	if (_readFramebuffer != 0)
		return true;

	GLint hostFramebuffer = 0;

	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &hostFramebuffer);
	glActiveTexture(GL_TEXTURE0);
	glGenTextures(1, &_readColor);
	glBindTexture(GL_TEXTURE_2D, _readColor);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, _rasterWidth, _rasterHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	glGenFramebuffers(1, &_readFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, _readFramebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, _readColor, 0);

	bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)hostFramebuffer);
	glBindTexture(GL_TEXTURE_2D, _importTexture);

	if (!complete) {
		warning("HwDeviceOpenGL::ensureReadTarget(): the read-back target could not be created");
		glDeleteFramebuffers(1, &_readFramebuffer);
		glDeleteTextures(1, &_readColor);
		_readFramebuffer = 0;
		_readColor = 0;
		return false;
	}

	return true;
}

bool HwDeviceOpenGL::readComposite(byte *destination, int32 pitch, const Rect *rect, bool withCursor) {
	return readCompositeArea(destination, pitch, rect, withCursor, false);
}

bool HwDeviceOpenGL::readCompositeRaster(byte *destination, int32 pitch, const Rect *rect, bool withCursor) {
	return readCompositeArea(destination, pitch, rect, withCursor, true);
}

bool HwDeviceOpenGL::readCompositeArea(byte *destination, int32 pitch, const Rect *rect, bool withCursor, bool atRasterSize) {
	Rect area;
	int32 targetWidth = atRasterSize ? _rasterWidth : _width;
	int32 targetHeight = atRasterSize ? _rasterHeight : _height;

	if (!_compositionReady || _sceneBindCount > 0 || destination == nullptr || rect == nullptr || !_viewportReady || !ensureReadTarget())
		return false;

	area.left = MAX<int32>(rect->left, 0);
	area.top = MAX<int32>(rect->top, 0);
	area.right = MIN<int32>(rect->right, targetWidth);
	area.bottom = MIN<int32>(rect->bottom, targetHeight);
	if (area.left >= area.right || area.top >= area.bottom)
		return false;

	int32 areaWidth = area.right - area.left;
	int32 areaHeight = area.bottom - area.top;
	uint32 needed = (uint32)(areaWidth * areaHeight * 4);
	GLint hostFramebuffer = 0;

	if (_readback.size() < needed)
		_readback.resize(needed);

	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &hostFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, _readFramebuffer);
	glDisable(GL_SCISSOR_TEST);
	_frameDirty = true;
	_sceneBound = false;
	setupFrame();
	glViewport(0, 0, targetWidth, targetHeight);

	bool downscale = !atRasterSize && (_rasterWidth != _width || _rasterHeight != _height);
	float uiScale = atRasterSize ? (float)_rasterHeight / (float)_height : 1.0f;

	if (downscale) {
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, _sceneColor);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	}

	drawCompositeQuad(false, withCursor, uiScale, downscale);

	if (downscale) {
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, _sceneColor);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glBindTexture(GL_TEXTURE_2D, _importTexture);
	}

	glPixelStorei(GL_PACK_ALIGNMENT, 4);
	glReadPixels(area.left, targetHeight - area.bottom, areaWidth, areaHeight, GL_RGBA, GL_UNSIGNED_BYTE, &_readback[0]);
	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)hostFramebuffer);
	neutralizeState();
	_frameDirty = true;
	ensureColorTables();

	for (int32 row = 0; row < areaHeight; row++) {
		uint16 *out = (uint16 *)(destination + (area.top - rect->top + row) * pitch + (area.left - rect->left) * 2);
		const byte *in = &_readback[(uint32)((areaHeight - 1 - row) * areaWidth * 4)];

		for (int32 x = 0; x < areaWidth; x++, in += 4)
			out[x] = _toRed[in[0]] | _toGreen[in[1]] | _toBlue[in[2]];
	}

	return true;
}

void HwDeviceOpenGL::bakeUiIntoScene(const Rect *rect) {
	Rect area;

	if (!_compositionReady || _offscreenActive || !clampRect(rect, &area) || !ensureReadTarget())
		return;

	GLint hostFramebuffer = 0;
	Rect raster;

	getRasterArea(area, &raster);

	int32 areaWidth = raster.right - raster.left;
	int32 areaHeight = raster.bottom - raster.top;
	int32 bottomUp = _rasterHeight - raster.bottom;

	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &hostFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, _readFramebuffer);
	setupFrame();
	glViewport(0, 0, _rasterWidth, _rasterHeight);
	glEnable(GL_SCISSOR_TEST);
	glScissor(raster.left, bottomUp, areaWidth, areaHeight);
	drawCompositeQuad(false, false, (float)_rasterHeight / (float)_height, false);
	glDisable(GL_SCISSOR_TEST);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, _sceneColor);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, raster.left, bottomUp, raster.left, bottomUp, areaWidth, areaHeight);
	glBindTexture(GL_TEXTURE_2D, _importTexture);
	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)hostFramebuffer);
	neutralizeState();
	_frameDirty = true;
}

void HwDeviceOpenGL::uploadCursor(const byte *pixels, int32 pitch, const byte *alpha, int32 alphaPitch, int32 width, int32 height) {
	if (!_compositionReady || pixels == nullptr || alpha == nullptr || width <= 0 || height <= 0 || width + 2 > _maxTextureSize || height + 2 > _maxTextureSize) {
		_cursorVisible = false;
		return;
	}

	int32 paddedWidth = width + 2;
	int32 paddedHeight = height + 2;
	uint32 needed = (uint32)(paddedWidth * paddedHeight * 4);

	if (_cursorImage.size() < needed)
		_cursorImage.resize(needed);

	memset(&_cursorImage[0], 0, needed);

	for (int32 y = 0; y < height; y++) {
		const uint16 *in = (const uint16 *)(pixels + y * pitch);
		const byte *alphaIn = alpha + y * alphaPitch;
		byte *out = &_cursorImage[(uint32)(((y + 1) * paddedWidth + 1) * 4)];

		for (int32 x = 0; x < width; x++, out += 4) {
			uint32 pixel = in[x];
			uint32 red = (pixel >> 11) & 0x1F;
			uint32 green = (pixel >> 5) & 0x3F;
			uint32 blue = pixel & 0x1F;

			out[0] = (byte)((red << 3) | (red >> 2));
			out[1] = (byte)((green << 2) | (green >> 4));
			out[2] = (byte)((blue << 3) | (blue >> 2));
			out[3] = alphaIn[x];
		}
	}

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, _cursorTexture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

	if (paddedWidth != _cursorWidth || paddedHeight != _cursorHeight) {
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, paddedWidth, paddedHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, &_cursorImage[0]);
		_cursorWidth = paddedWidth;
		_cursorHeight = paddedHeight;
		_cursorUploaded.resize(needed);
		memcpy(&_cursorUploaded[0], &_cursorImage[0], needed);
	} else if (memcmp(&_cursorUploaded[0], &_cursorImage[0], needed) != 0) {
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, paddedWidth, paddedHeight, GL_RGBA, GL_UNSIGNED_BYTE, &_cursorImage[0]);
		memcpy(&_cursorUploaded[0], &_cursorImage[0], needed);
	}

	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glBindTexture(GL_TEXTURE_2D, _importTexture);
	_cursorVisible = true;
}

void HwDeviceOpenGL::setCursorPosition(float left, float top) {
	_cursorLeft = left;
	_cursorTop = top;
}

void HwDeviceOpenGL::hideCursor() {
	_cursorVisible = false;
}

bool HwDeviceOpenGL::ensureOffscreenTarget(int32 width, int32 height) {
	if (_offscreenFramebuffer != 0 && _offscreenWidth == width && _offscreenHeight == height)
		return true;

	destroyOffscreenTarget();

	GLint hostFramebuffer = 0;

	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &hostFramebuffer);
	glActiveTexture(GL_TEXTURE0);
	glDisable(GL_SCISSOR_TEST);

	for (int32 flush = 0; flush < 16 && glGetError() != GL_NO_ERROR; flush++) {
	}

	glGenTextures(1, &_offscreenColor);
	glBindTexture(GL_TEXTURE_2D, _offscreenColor);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

	glGenRenderbuffers(1, &_offscreenDepthBuffer);
	glBindRenderbuffer(GL_RENDERBUFFER, _offscreenDepthBuffer);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);

	glGenFramebuffers(1, &_offscreenFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, _offscreenFramebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, _offscreenColor, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, _offscreenDepthBuffer);

	bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)hostFramebuffer);
	glBindTexture(GL_TEXTURE_2D, _importTexture);

	if (!complete || glGetError() != GL_NO_ERROR) {
		warning("HwDeviceOpenGL::ensureOffscreenTarget(): the %dx%d off-screen scene target could not be created", width, height);
		destroyOffscreenTarget();
		return false;
	}

	_offscreenWidth = width;
	_offscreenHeight = height;
	return true;
}

void HwDeviceOpenGL::destroyOffscreenTarget() {
	if (_offscreenFramebuffer != 0)
		glDeleteFramebuffers(1, &_offscreenFramebuffer);

	if (_offscreenDepthBuffer != 0)
		glDeleteRenderbuffers(1, &_offscreenDepthBuffer);

	if (_offscreenColor != 0)
		glDeleteTextures(1, &_offscreenColor);

	_offscreenFramebuffer = 0;
	_offscreenDepthBuffer = 0;
	_offscreenColor = 0;
	_offscreenWidth = 0;
	_offscreenHeight = 0;
	_offscreenActive = false;
}

bool HwDeviceOpenGL::beginOffscreenScene(int32 width, int32 height) {
	if (!_compositionReady || _offscreenActive || _sceneBindCount > 0)
		return false;

	if (width <= 0 || height <= 0 || width > _width || height > _height) {
		warning("HwDeviceOpenGL::beginOffscreenScene(): the size %dx%d is outside the %dx%d logical area", width, height, _width, _height);
		return false;
	}

	Rect raster;

	getRasterArea(Rect(0, 0, width, height), &raster);

	if (!ensureOffscreenTarget(raster.right, raster.bottom))
		return false;

	_offscreenLogicalWidth = width;
	_offscreenLogicalHeight = height;
	_offscreenActive = true;
	enterScene();
	return true;
}

bool HwDeviceOpenGL::endOffscreenScene(byte *destination, int32 pitch, const Rect *rect) {
	if (!_offscreenActive)
		return false;

	Rect area;
	bool done = false;

	if (_sceneBindCount == 1 && destination != nullptr && clampRect(rect, &area)) {
		area.right = MIN<int32>(area.right, _offscreenLogicalWidth);
		area.bottom = MIN<int32>(area.bottom, _offscreenLogicalHeight);

		if (area.left < area.right && area.top < area.bottom) {
			int32 areaWidth = area.right - area.left;
			int32 areaHeight = area.bottom - area.top;
			Rect raster;

			getRasterArea(area, &raster);

			int32 sourceWidth = raster.right - raster.left;
			int32 sourceHeight = raster.bottom - raster.top;
			uint32 needed = (uint32)(sourceWidth * sourceHeight * 4);

			if (_readback.size() < needed)
				_readback.resize(needed);

			glPixelStorei(GL_PACK_ALIGNMENT, 4);
			glReadPixels(raster.left, _offscreenHeight - raster.bottom, sourceWidth, sourceHeight, GL_RGBA, GL_UNSIGNED_BYTE, &_readback[0]);
			ensureColorTables();

			if (_rasterWidth == _width && _rasterHeight == _height) {
				for (int32 row = 0; row < areaHeight; row++) {
					uint16 *out = (uint16 *)(destination + (area.top - rect->top + row) * pitch + (area.left - rect->left) * 2);
					const byte *in = &_readback[(uint32)((areaHeight - 1 - row) * areaWidth * 4)];

					for (int32 x = 0; x < areaWidth; x++, in += 4)
						out[x] = _toRed[in[0]] | _toGreen[in[1]] | _toBlue[in[2]];
				}
			} else {
				double stepX = (double)_rasterWidth / (double)_width;
				double stepY = (double)_rasterHeight / (double)_height;

				for (int32 row = 0; row < areaHeight; row++) {
					uint16 *out = (uint16 *)(destination + (area.top - rect->top + row) * pitch + (area.left - rect->left) * 2);
					double sourceTop = (double)(area.top + row) * stepY;
					double sourceBottom = sourceTop + stepY;
					int32 firstRow = (int32)sourceTop;
					int32 lastRow = MIN<int32>((int32)ceil(sourceBottom), raster.bottom);

					for (int32 x = 0; x < areaWidth; x++) {
						double sourceLeft = (double)(area.left + x) * stepX;
						double sourceRight = sourceLeft + stepX;
						int32 firstColumn = (int32)sourceLeft;
						int32 lastColumn = MIN<int32>((int32)ceil(sourceRight), raster.right);
						double red = 0.0;
						double green = 0.0;
						double blue = 0.0;
						double total = 0.0;

						for (int32 sourceY = firstRow; sourceY < lastRow; sourceY++) {
							double weightY = MIN<double>((double)(sourceY + 1), sourceBottom) - MAX<double>((double)sourceY, sourceTop);
							const byte *line = &_readback[(uint32)((raster.bottom - 1 - sourceY) * sourceWidth * 4)];

							for (int32 sourceX = firstColumn; sourceX < lastColumn; sourceX++) {
								double weight = weightY * (MIN<double>((double)(sourceX + 1), sourceRight) - MAX<double>((double)sourceX, sourceLeft));
								const byte *in = line + (sourceX - raster.left) * 4;

								red += weight * in[0];
								green += weight * in[1];
								blue += weight * in[2];
								total += weight;
							}
						}

						uint32 r8 = (uint32)(red / total + 0.5);
						uint32 g8 = (uint32)(green / total + 0.5);
						uint32 b8 = (uint32)(blue / total + 0.5);

						out[x] = _toRed[MIN<uint32>(r8, 255)] | _toGreen[MIN<uint32>(g8, 255)] | _toBlue[MIN<uint32>(b8, 255)];
					}
				}
			}

			done = true;
		}
	} else {
		warning("HwDeviceOpenGL::endOffscreenScene(): the off-screen scene cannot be read (bind count %d)", _sceneBindCount);
	}

	while (_sceneBindCount > 0)
		leaveScene();

	_offscreenActive = false;
	return done;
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

void HwTextureOpenGL::abandon() {
	_glName = 0;
	_dirty = true;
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
