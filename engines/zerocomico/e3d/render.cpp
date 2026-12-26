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

#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/render.h"

namespace ZeroComico {
namespace E3d {

static const uint32 kRenderInterfaceKind = 1629705848;
static const int32 kInvalidArgument = -2147024809;

static uint32 floatBits(float value) {
	uint32 bits;

	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

static TextureEffect *findTextureEffect(E3dApi *api, int index) {
	int32 count = api->_textureEffects.count;

	if (!count) {
		return nullptr;
	}

	int32 position = index % count;

	if (position < 0) {
		warning("findTextureEffect(): negative effect index");
		return nullptr;
	}

	if (api->_textureEffects.indexTable) {
		return static_cast<TextureEffect *>(api->_textureEffects.indexTable[position]);
	}

	TextureEffect *effect = static_cast<TextureEffect *>(api->_textureEffects.head);

	for (int32 i = 0; effect && i != position; i++) {
		effect = static_cast<TextureEffect *>(effect->_nextLink);
	}

	return effect;
}

static void callTextureEffect(E3dApi *api, Texture *texture, int argument) {
	TextureEffect *effect = findTextureEffect(api, texture->_userEffectIndex);

	if (!effect) {
		warning("callTextureEffect(): texture %s has no effect", texture->_name);
		return;
	}

	effect->_callback(texture, argument);
}

static void freeObjectList(ObjectList *list) {
	if (list->indexTable) {
		free(list->indexTable);
		list->indexTable = nullptr;
	}

	list->head = nullptr;
	list->tail = nullptr;
	list->count = 0;
	list->indexCapacity = 0;
}

RenderInterface::~RenderInterface() {
	_context.release();

	if ((_context._format._flags & 1) != 0 && _context._format._palette) {
		free(_context._format._palette);
		_context._format._palette = nullptr;
	}
}

Texture *RenderTexture::clone(int flag) {
	RenderTexture *result = new RenderTexture();

	result->_api = _api;
	memcpy(result->_name, _name, sizeof(_name));
	result->_tag = _tag;
	result->_prevLink = _prevLink;
	result->_nextLink = _nextLink;
	result->_flags = _flags;
	result->_path = _path;
	result->_width = _width;
	result->_height = _height;
	result->_pitch = _pitch;
	result->_color = _color;
	result->_offsetU = _offsetU;
	result->_offsetIncU = _offsetIncU;
	result->_offsetV = _offsetV;
	result->_offsetIncV = _offsetIncV;
	result->_rotationAngle = _rotationAngle;
	result->_pivotU = _pivotU;
	result->_pivotV = _pivotV;
	result->_rotationInc = _rotationInc;
	result->_colorKeyLow = _colorKeyLow;
	result->_colorKeyHigh = _colorKeyHigh;
	result->_pixelFormat = _pixelFormat;
	result->_pixmap = _pixmap;
	result->_alphaCompare = _alphaCompare;
	result->_userEffectState = _userEffectState;
	result->_userEffectIndex = _userEffectIndex;
	memcpy(result->_userEffectArgs, _userEffectArgs, sizeof(_userEffectArgs));
	result->_subTextures = _subTextures;
	result->_sharedTexture = _sharedTexture;
	result->_userData = _userData;
	result->_minFilter = _minFilter;
	result->_magFilter = _magFilter;
	result->_addressMode = _addressMode;

	for (int i = 0; i < 6; i++) {
		result->_stageOps[i] = _stageOps[i];
	}

	result->_uScale = _uScale;
	result->_vScale = _vScale;
	result->_pixmap = nullptr;
	result->_subTextures = nullptr;
	result->_userData = nullptr;
	result->_surface = nullptr;
	result->_pitch = 0;
	return result;
}

void *RenderTexture::lock(int flag) {
	return _api->_displayFramework.lockSurface(static_cast<HwTexture *>(_surface), flag);
}

void RenderTexture::unlock(int flag) {
	_api->_displayFramework.unlockSurface(static_cast<HwTexture *>(_surface));
}

void RenderTexture::release() {
	Texture::release();

	if ((_flags & 0x2000) != 0) {
		if (_api->_verboseLogging) {
			_api->_debugLog.error("dx_i: TextureClone Destroy %s", _name);
		}

		_surface = nullptr;
		return;
	}

	if (_surface) {
		delete static_cast<HwTexture *>(_surface);
	}

	ObjectList *list = &_api->_textures;

	if (_nextLink) {
		if (_prevLink) {
			_prevLink->_nextLink = _nextLink;
			_nextLink->_prevLink = _prevLink;
		} else {
			list->head = _nextLink;
			_nextLink->_prevLink = nullptr;
		}

		list->count--;
	} else if (!_prevLink) {
		list->tail = nullptr;
		list->head = nullptr;
		list->count = 0;
	} else {
		_prevLink->_nextLink = nullptr;
		list->tail = _prevLink;
		list->count--;
	}

	_api->_textureMemoryUsed -= _width * _height * _pixelFormat._bytesPerPixel;

	if (_api->_verboseLogging) {
		_api->_debugLog.error("Detroy Texture %s(%d), %d", _name, _width * _height * _pixelFormat._bytesPerPixel, _api->_textureMemoryUsed);
	}

	_surface = nullptr;
}

int RenderTexture::applyColorKey() {
	uint32 low = (uint32)(((int64)_colorKeyLow._b) | ((((int64)_colorKeyLow._g) | ((uint32)(int64)_colorKeyLow._r << 8)) << 8));
	uint32 high = (uint32)(((int64)_colorKeyHigh._b) | ((((int64)_colorKeyHigh._g) | ((uint32)(int64)_colorKeyHigh._r << 8)) << 8));

	static_cast<HwTexture *>(_surface)->setColorKey(low, high);
	return 0;
}

int RenderTexture::createSurface(const uint32 *descriptor, int flag) {
	_surface = _api->_displayFramework.createTextureSurface(_width, _height, descriptor, flag);

	if (_surface) {
		return 1;
	}

	return _api->_debugLog.error("DX:Error Creating Texture Surface");
}

RenderTexture::RenderTexture() {
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_colorKeyLow._b = 0.0f;
	_colorKeyLow._g = 0.0f;
	_colorKeyLow._r = 0.0f;
	_colorKeyHigh._b = 0.0f;
	_colorKeyHigh._g = 0.0f;
	_colorKeyHigh._r = 0.0f;
	_pixelFormat._flags = 0;
	_pixelFormat._palette = nullptr;
	_width = 0;
	_height = 0;
	_pitch = 0;
	_color._r = 1.0f;
	_flags = 0;
	_color._b = 1.0f;
	_color._g = 1.0f;
	_color._a = 1.0f;
	_vScale = 1.0f;
	_uScale = 1.0f;
	_userEffectIndex = 0;
	_userData = nullptr;
	_userEffectState = 1;
	_userEffectArgs[0] = 0;
	_path = nullptr;
	_offsetU = 0.0f;
	_offsetIncU = 0.0f;
	_offsetV = 0.0f;
	_offsetIncV = 0.0f;
	_rotationAngle = 0.0f;
	_pivotU = 0.0f;
	_pivotV = 0.0f;
	_rotationInc = 0.0f;
	_pixmap = nullptr;
	_subTextures = nullptr;
	_sharedTexture = nullptr;
	_alphaCompare = -1.0f;
	_surface = nullptr;
	_magFilter = 0;
	_minFilter = 0;
	_addressMode = 0;
	_stageOps[0] = 4;
	_stageOps[1] = 2;
	_stageOps[2] = 0;
	_stageOps[3] = 4;
	_stageOps[4] = 2;
	_stageOps[5] = 1;
}

RenderMaterial::RenderMaterial() {
	for (int i = 0; i < 768; i++) {
		_colorTable[i] = 0.0f;
	}

	for (int i = 0; i < 17; i++) {
		_surfaceMaterial[i] = 0.0f;
	}

	_shadeMode = 0;
	_blendEnable = 0;
	_filterChoice = 1;
	_zWrite = 1;
	_zFunc = 1;
	_blendDst = 1;
	_blendSrc = 2;
}

int RenderMaterial::release() {
	if (_texture) {
		Texture *oldTexture = _texture;

		oldTexture->release();

		if ((oldTexture->_pixelFormat._flags & 1) != 0 && oldTexture->_pixelFormat._palette) {
			free(oldTexture->_pixelFormat._palette);
			oldTexture->_pixelFormat._palette = nullptr;
		}

		delete oldTexture;
		_texture = nullptr;
	}

	return Material::release();
}

int RenderMaterial::buildColorTable() {
	makeColorTable();
	return 1;
}

RenderInterface::RenderInterface(E3dApi *apiPointer, const char *optionText)
	: _context(apiPointer) {
	_api = apiPointer;
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_currentCamera = nullptr;
	_flags = 0;
	_display = nullptr;
	_animatedTextures = nullptr;
	_kind = kRenderInterfaceKind;

	int32 number = _api->_displayFramework._renderGlobals.renderInterfaceCount++;

	Common::sprintf_s(_name, "RI:DirectX7,%d", number);
	_deviceIndex = 0;

	for (int i = 0; i < 16; i++) {
		_worldMatrix[i] = 0.0f;
	}

	_worldMatrix[15] = 1.0f;
	_worldMatrix[10] = 1.0f;
	_worldMatrix[5] = 1.0f;
	_worldMatrix[0] = 1.0f;

	if (optionText) {
		_context.parseOptions(optionText);
	} else {
		_context.parseOptions("zbuffer doublebuffer");
	}
}

int RenderInterface::queryVideoMemory(int *total, int *available, int flag) {
	HwDevice *device = _api->_displayDevice->_renderDevice;

	if (device->queryVideoMemory(total, available)) {
		return 1;
	}

	if (total) {
		*total = 0;
	}

	if (available) {
		*available = 0;
	}

	return 0;
}

int RenderInterface::prepare(Scene *scene) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;

	if (_api->_verboseLogging) {
		_api->_debugLog.error("dx_: Preparing!");
	}

	if ((scene->_flags & 0x200) != 0) {
		setState(8, 0, 1, 0, 0);
	}

	int32 maxVertices = 0;
	int32 maxFaces = 0;

	globals->vertexCapacity = 0;
	globals->triangleCapacity = 0;

	for (ObjectNode *node = scene->_meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if (maxVertices < mesh->_vertexCount) {
			maxVertices = mesh->_vertexCount;
			globals->vertexCapacity = maxVertices;
		}

		if (maxFaces < mesh->_faceCount) {
			maxFaces = mesh->_faceCount;
			globals->triangleCapacity = maxFaces;
		}
	}

	globals->vertexCapacity = 6 * maxFaces;

	if (globals->vertexBuffer) {
		free(globals->vertexBuffer);
	}

	globals->vertexBuffer = static_cast<HwVertex *>(malloc(sizeof(HwVertex) * (size_t)globals->vertexCapacity));

	if (!globals->vertexBuffer) {
		return _api->_debugLog.error("Error Allocating VertexBuffer DATA");
	}

	memset((void *)globals->vertexBuffer, 0, sizeof(HwVertex) * (size_t)globals->vertexCapacity);

	if (globals->vertexBufferS) {
		free(globals->vertexBufferS);
	}

	globals->vertexBufferS = static_cast<uint8 *>(malloc(36 * (size_t)globals->vertexCapacity));

	if (!globals->vertexBufferS) {
		return _api->_debugLog.error("Error Allocating VertexBuffer_S DATA");
	}

	memset(globals->vertexBufferS, 0, 36 * (size_t)globals->vertexCapacity);

	if (globals->triangleBuffer) {
		free(globals->triangleBuffer);
	}

	globals->triangleBuffer = static_cast<uint8 *>(malloc(6 * (size_t)globals->triangleCapacity));

	if (!globals->triangleBuffer) {
		return _api->_debugLog.error("Error Allocating TriangleBuffer DATA");
	}

	memset(globals->triangleBuffer, 0, 6 * (size_t)globals->triangleCapacity);

	if (_api->_verboseLogging) {
		_api->_debugLog.error("dx_: Prepared!");
	}

	if (_api->_displayDevice) {
		_context.queryCaps(_api->_displayDevice->_renderDevice);
	}

	return 1;
}

int RenderInterface::setFog(HwDevice *device, uint32 fogStart, uint32 fogEnd, uint32 fogDensity, uint32 fogColor, int mode) {
	device->setRenderState(kHwStateFogColor, fogColor);

	if (mode == 3) {
		device->setRenderState(kHwStateFogTableMode, 3);
		device->setRenderState(kHwStateFogStart, fogStart);
		device->setRenderState(kHwStateFogEnd, fogEnd);
	} else {
		device->setRenderState(kHwStateFogTableMode, mode);
		device->setRenderState(kHwStateFogDensity, fogDensity);
	}

	return device->setRenderState(kHwStateFogEnable, 1);
}

int RenderInterface::renderingPipeline(Scene *scene) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;

	fillSequence(globals->vertexPointerTable, globals->triangleScratchVertices, 3, 32);
	fillSequence(globals->vertexPointerTableS, globals->triangleScratchVerticesS, 3, 36);
	globals->lastRenderInterface = this;

	if (_currentCamera) {
		_context._invFarDepth = _currentCamera->_invFarDepth;
		_context._projScaleX = _currentCamera->_invFarDepth * _currentCamera->_focal;
		_context._projScaleY = _currentCamera->_focalAspect * _context._invFarDepth;
		_context._invProjScaleX = 1.0f / _context._projScaleX;
		_context._invProjScaleY = 1.0f / _context._projScaleY;
		_context._farDepth = _currentCamera->_farDepth;
	}

	_context._centerX = _api->_viewport.centerX;
	_context._centerY = _api->_viewport.centerY;

	HwDevice *device = _api->_displayDevice->_renderDevice;

	if (!device->isReady()) {
		return 1;
	}

	_context.setViewport(_api->_viewport.x0, _api->_viewport.y0, _api->_viewport.x1, _api->_viewport.y1);

	if ((_flags & 4) == 0) {
		beginFrame();
	}

	RenderContext *savedContext = RenderContext::getCurrent(_api);

	RenderContext::setCurrent(_api, &_context);

	if ((scene->_flags & 0x1000) != 0) {
		device->setRenderState(kHwStateAntialias, 2);
	} else {
		device->setRenderState(kHwStateAntialias, 0);
	}

	device->beginScene();

	Camera *camera = _currentCamera;

	if (camera && (camera->_flags & 0x200) != 0 && (_context._rasterCaps & 0x100) != 0) {
		uint32 color = ((uint32)(int64)(camera->_fogColor._b * 255.0f)) | ((((uint32)(int64)(camera->_fogColor._g * 255.0f)) | ((uint32)(int64)(camera->_fogColor._r * 255.0f) << 8)) << 8);

		setFog(device, floatBits(camera->_fogStart), floatBits(camera->_fogEnd), 0x3F28F5C3, color, 3);
	}

	device->setRenderState(kHwStateClipping, 1);
	device->setRenderState(kHwStateLighting, 0);
	device->setRenderState(kHwStateExtents, 0);
	device->setRenderState(kHwStateCullMode, 2);
	device->setRenderState(kHwStateSpecularEnable, 0);
	_api->_displayDevice->_depthKind = 1;
	device->setRenderState(kHwStateZEnable, 1);
	device->setRenderState(kHwStateZWriteEnable, 1);
	device->setRenderState(kHwStateZFunc, 4);
	device->setRenderState(kHwStateZEnable, _api->_displayDevice->_depthKind);
	RenderInterfaceBase::renderingPipeline(scene);
	device->endScene();

	if ((_flags & 4) == 0) {
		present(0);
	}

	RenderContext::setCurrent(_api, savedContext);
	return 1;
}

void RenderMaterial::makeColorTable() {
	if (_api->_verboseLogging) {
		_api->_debugLog.error("sono nella Makecolortable di dx_");
	}

	double level = (double)(float)((double)_specularLevel * 0.01);
	float power = _specularPower;
	float angle = 90.0f;
	float levelLimit = (float)level;

	if (power == 0.0f) {
		power = 1.0f;
	}

	if (level > 1.0) {
		levelLimit = 1.0f;
	}

	for (int i = 0; i < 256; i++) {
		float scaledAngle = (float)((double)angle * 3.141592653589793);
		double cosine = cos((double)(float)((double)scaledAngle * 0.005555555555555556));
		float lambert = (float)cosine;
		float specularTerm = (float)(pow(cosine, (double)power) * (double)levelLimit);
		float red = specularTerm * _specular._r + lambert * _diffuse._r + _ambient._r;
		float green = specularTerm * _specular._g + lambert * _diffuse._g + _ambient._g;
		float blue = specularTerm * _specular._b + lambert * _diffuse._b + _ambient._b;

		if (red > 1.0) {
			red = 1.0;
		}

		if (green > 1.0) {
			green = 1.0;
		}

		if (blue > 1.0) {
			blue = 1.0;
		}

		if (red < 0.0) {
			red = 0.0;
		}

		if (green < 0.0) {
			green = 0.0;
		}

		if (blue < 0.0) {
			blue = 0.0;
		}

		_colorTable[3 * i] = red * 255.0f;
		_colorTable[3 * i + 1] = green * 255.0f;
		_colorTable[3 * i + 2] = blue * 255.0f;
		angle = angle - 0.3515625f;
	}
}

RenderTexture *RenderMaterial::createTexture(const char *textureName, const char *texturePath) {
	RenderTexture *result = new RenderTexture();

	result->_api = _api;
	Common::strlcpy(result->_name, textureName, sizeof(result->_name));
	result->_path = texturePath;
	return result;
}

Material *RenderInterface::createMaterial() {
	RenderMaterial *result = new RenderMaterial();

	result->_api = _api;
	return result;
}

Mesh *RenderInterface::createMesh() {
	RenderMesh *result = new RenderMesh();

	result->_api = _api;
	return result;
}

Camera *RenderInterface::createCamera() {
	RenderCamera *result = new RenderCamera();

	result->_api = _api;
	return result;
}

int RenderInterface::endDefineMaterials(Scene *scene) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;

	_api->advanceProgress();

	globals->materialDefineInterface = this;
	RenderContext::setCurrent(_api, &_context);

	RenderContext *current = RenderContext::getCurrent(_api);
	int extraStages = _api->_displayDevice->_maxTextureBlendStages - 1;

	current->_extraTextureStages = extraStages;

	if (extraStages < 0) {
		_api->_debugLog.fatalError("This Device does not have texture capabilities!!!!");
	}

	if (current->_extraTextureStages > 0) {
		_api->_debugLog.error("This Device has MultiTexture Capabilities! %d", current->_extraTextureStages);
	}

	if (!_context._texelFormats) {
		_context.queryTexelFormats();
	}

	for (ObjectNode *node = _materials.head; node; node = node->_nextLink) {
		RenderMaterial *material = static_cast<RenderMaterial *>(node);

		if (_api->_verboseLogging) {
			_api->_debugLog.error("dx_Working on: %s .%d %d...............", material->_name, material->_flagsD, material->_flagsC);
		}

		if (!defineMaterial(this, scene, material)) {
			return 0;
		}

		if (_api->_verboseLogging) {
			_api->_debugLog.error("ok fine loop... %s", material->_name);
		}
	}

	RenderContext::setCurrent(_api, current);
	_api->_debugLog.error("dx_: %s EndDefineMaterials(), Textures: %d bytes", scene->_name, _api->_textureMemoryUsed);
	return 1;
}

RenderTexture *RenderInterface::findTexture(const char *textureName) {
	for (ObjectNode *node = _api->_textures.head; node; node = node->_nextLink) {
		if (!scumm_stricmp(textureName, node->_name)) {
			return static_cast<RenderTexture *>(node);
		}
	}

	return nullptr;
}

int RenderInterface::initTexture(Scene *scene, RenderMaterial *material, RenderTexture *texture) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;
	DisplayDevice *device = _api->_displayDevice;
	TexelFormat texel;
	int32 width = 0;
	int32 height = 0;
	int32 requestedWidth;
	int32 requestedHeight;
	bool notFound = false;

	_api->advanceProgress();

	memset((void *)&texel, 0, sizeof(texel));
	texel.format._flags = 0;
	texel.format._palette = nullptr;

	RenderContext *current = RenderContext::getCurrent(_api);

	if (_api->_verboseLogging) {
		_api->_debugLog.error("DX:Initialize Single Texture named %s", texture->_name);
	}

	int textureFlags = (uint8)texture->_flags;
	char formatFlags = 2;

	texture->_magFilter = 1;
	texture->_minFilter = 1;
	texture->_stageOps[0] = 4;
	texture->_addressMode = 0;

	switch (textureFlags) {
	case 1:
		texture->_stageOps[0] = 4;
		texture->_stageOps[1] = 2;
		texture->_stageOps[2] = 0;
		break;

	case 2:
		texture->_color._a = 0.5f;
		material->_opacity = 0.5f;
		texture->_stageOps[0] = 12;
		texture->_stageOps[1] = 2;
		texture->_stageOps[2] = 0;
		break;

	case 8:
		texture->_stageOps[0] = 7;
		texture->_stageOps[1] = 2;
		texture->_stageOps[2] = 0;
		break;

	case 64:
		texture->_color._a = 1.0f;
		material->_opacity = 1.0f;
		material->_opacity = texture->_color._a;
		texture->_stageOps[0] = 12;
		texture->_stageOps[1] = 2;
		texture->_stageOps[2] = 0;

		if (_api->_verboseLogging) {
			_api->_debugLog.error("DX:texture has alpha blending effect");
		}

		break;

	case 32:
		material->_opacity = texture->_color._a;
		texture->_stageOps[0] = 12;
		texture->_stageOps[1] = 2;
		texture->_stageOps[2] = 0;

		if (_api->_verboseLogging) {
			_api->_debugLog.error("DX:texture has alpha blending effect");
		}

		break;

	default:
		break;
	}

	texture->_stageOps[3] = 4;
	texture->_stageOps[4] = 2;
	texture->_stageOps[5] = 0;

	if ((texture->_flags & 0x18000) != 0 && _api->_verboseLogging) {
		_api->_debugLog.error("DX:texture has alpha channel");
	}

	if ((texture->_flags & 0x8000) != 0) {
		formatFlags = 6;
	}

	if ((texture->_flags & 0x10000) != 0) {
		formatFlags |= 8;
	}

	if ((texture->_flags & 0x800) != 0) {
		formatFlags = (char)((uint8)formatFlags | 0x80);
	}

	current->chooseTexelFormat(formatFlags, &texel);

	if (_api->_verboseLogging) {
		_api->_debugLog.error("DX:texture has %dbit pf", texel.format._bitsPerPixel);
	}

	_api->_pixelFormats.setConvertFlag(texel.channelTables);
	_api->_paths.changeDirectory(texture->_path);

	RenderTexture *existing = nullptr;

	for (ObjectNode *node = _api->_textures.head; node; node = node->_nextLink) {
		if (!scumm_stricmp(texture->_name, node->_name)) {
			existing = static_cast<RenderTexture *>(node);
			break;
		}
	}

	if (_api->_verboseLogging) {
		const char *texturePath = texture->_path;

		if (!texturePath) {
			texturePath = "???";
		}

		_api->_debugLog.error("DX:texture loading %s on path %s cd: %s", texture->_name, texturePath, _api->_paths.getCurrentDirectory());
	}

	if (texture->_name[0] == 42) {
		if (!texture->_width || !texture->_height) {
			int result = _api->_debugLog.error("DX6:Error: Image %s needs a size!", texture->_name);

			if ((texel.format._flags & 1) != 0 && texel.format._palette) {
				free(texel.format._palette);
			}

			return result;
		}

		width = texture->_width;
		height = texture->_height;
	} else if (!existing && !ImageLoader::probe(_api, texture->_name, &width, &height, nullptr)) {
		notFound = true;
	}

	if (texture->_width) {
		requestedWidth = texture->_width;
		width = requestedWidth;
	} else {
		requestedWidth = width;
	}

	if (texture->_height) {
		requestedHeight = texture->_height;
		height = requestedHeight;
	} else {
		requestedHeight = height;
	}

	texture->_width = 1;

	if (requestedWidth > 1) {
		int32 doubled;

		do {
			doubled = 2 * texture->_width;
			texture->_width = doubled;
		} while (requestedWidth > doubled);
	}

	texture->_height = 1;

	if (requestedHeight > 1) {
		int32 doubled;

		do {
			doubled = 2 * texture->_height;
			texture->_height = doubled;
		} while (requestedHeight > doubled);
	}

	if ((current->_textureCaps & 0x20) != 0) {
		int32 squareWidth = texture->_width;
		int32 squareHeight = texture->_height;

		if (squareWidth <= squareHeight) {
			texture->_width = squareHeight;
		} else {
			texture->_height = squareWidth;
		}
	}

	int32 widthLimit = globals->textureWidthLimit;
	int32 maxWidth = device->_maxTextureWidth;
	int32 maxHeight = device->_maxTextureHeight;
	int32 minWidth = device->_minTextureWidth;
	int32 minHeight = device->_minTextureHeight;

	if (globals->textureWidthLimit > 0) {
		if (globals->textureWidthLimit > maxWidth) {
			widthLimit = device->_maxTextureWidth;
			globals->textureWidthLimit = widthLimit;
		}

		if (widthLimit < minWidth) {
			widthLimit = minWidth;
			globals->textureWidthLimit = minWidth;
		}

		if (texture->_width > widthLimit) {
			texture->_width = widthLimit;
		}
	} else if (texture->_width > maxWidth) {
		texture->_width = maxWidth;
	}

	int32 heightLimit = globals->textureHeightLimit;

	if (globals->textureHeightLimit > 0) {
		if (globals->textureHeightLimit > maxHeight) {
			heightLimit = maxHeight;
			globals->textureHeightLimit = maxHeight;
		}

		if (heightLimit < minHeight) {
			heightLimit = minHeight;
			globals->textureHeightLimit = minHeight;
		}

		if (texture->_height > heightLimit) {
			texture->_height = heightLimit;
		}
	} else if (texture->_height > maxHeight) {
		texture->_height = maxHeight;
	}

	if (texture->_width < minWidth) {
		texture->_width = minWidth;
	}

	if (texture->_height < minHeight) {
		texture->_height = minHeight;
	}

	if (_api->_verboseLogging) {
		_api->_debugLog.error("DX:Texture size %d %d / min: %d %d max: %d %d", texture->_width, texture->_height, minWidth, minHeight, maxWidth, maxHeight);
	}

	if (!existing || existing == texture || (texture->_surface && (texture->_flags & 0x2000) != 0)) {
		HwTexture *surface = static_cast<HwTexture *>(texture->_surface);
		bool created = false;

		if (!surface || (texture->_flags & 0x2000) != 0) {
			created = true;

			if (!texture->createSurface(texel.rawFormat, 0)) {
				_api->_debugLog.fatalError("DX:Error Creating Texture Surface");
			}

			texture->_pixelFormat = texel.format;
			texture->_flags &= ~0x2000u;

			if (_api->_verboseLogging) {
				_api->_debugLog.error("DX:Texture Surface Created");
			}
		} else {
			int surfaceWidth = 0;
			int surfaceHeight = 0;

			if (!_api->_displayFramework.getSurfaceDesc(surface, nullptr, &surfaceWidth, &surfaceHeight, &texture->_pitch, nullptr)) {
				if ((texel.format._flags & 1) != 0 && texel.format._palette) {
					free(texel.format._palette);
				}

				return 0;
			}

			PixelFormat &wanted = texel.format;
			PixelFormat &present = texture->_pixelFormat;
			bool sameFormat = wanted._flags == present._flags && wanted._bitsPerPixel == present._bitsPerPixel && wanted._bytesPerPixel == present._bytesPerPixel;

			for (int i = 0; i < 4; i++) {
				if (wanted._bitCount[i] != present._bitCount[i] || wanted._mask[i] != present._mask[i] || wanted._shift[i] != present._shift[i]) {
					sameFormat = false;
				}
			}

			if (surfaceWidth != texture->_width || surfaceHeight != texture->_height || !sameFormat) {
				_api->_textureMemoryUsed -= surfaceHeight * surfaceWidth * texture->_pixelFormat._bytesPerPixel;
				texture->release();
				texture->createSurface(texel.rawFormat, 0);
			}

			texture->_pixelFormat = texel.format;

			if (_api->_verboseLogging) {
				_api->_debugLog.error("DX:Texture Surface RiCreated");
			}
		}

		if (!_api->_displayFramework.getSurfaceDesc(static_cast<HwTexture *>(texture->_surface), nullptr, nullptr, nullptr, &texture->_pitch, nullptr)) {
			if ((texel.format._flags & 1) != 0 && texel.format._palette) {
				free(texel.format._palette);
			}

			return 0;
		}

		const char *textureName = texture->_name;

		if (texture->_name[0] == 42) {
			uint8 *pixels = _api->_displayFramework.lockSurface(static_cast<HwTexture *>(texture->_surface), 0);

			if (pixels) {
				for (int i = 0; i < texture->_height; i++) {
					memset(pixels, 0x7F, texture->_width * texture->_pixelFormat._bytesPerPixel);
					pixels += texture->_pitch;
				}
			}

			_api->_displayFramework.unlockSurface(static_cast<HwTexture *>(texture->_surface));

			if (_api->_verboseLogging) {
				_api->_debugLog.error("DX:Texture New,image cleaned");
			}
		} else {
			uint8 *pixels = _api->_displayFramework.lockSurface(static_cast<HwTexture *>(texture->_surface), 0);

			if (!pixels) {
				int result = _api->_debugLog.error("Cant Lock the texture");

				if ((texel.format._flags & 1) != 0 && texel.format._palette) {
					free(texel.format._palette);
				}

				return result;
			}

			if (notFound) {
				uint8 *row = pixels;

				for (int i = 0; i < texture->_height; i++) {
					memset(row, 0x7F, texture->_width * texture->_pixelFormat._bytesPerPixel);
					row += texture->_pitch;
				}

				if ((scene->_flags & 0x400000) != 0) {
					_api->_debugLog.showMessage("DX: Texture %s not found!", texture->_name);
				}

				textureName = texture->_name;
				_api->_debugLog.warning("DX: Warning!! Texture %s not found!", texture->_name);

				if (_api->_verboseLogging) {
					_api->_debugLog.error("DX:Texture not found!,image cleaned");
				}
			} else {
				if (!ImageLoader::loadConverted(_api, texture->_name, texture->_width, texture->_height, &texture->_pixelFormat, pixels, texture->_pitch)) {
					if ((texel.format._flags & 1) != 0 && texel.format._palette) {
						free(texel.format._palette);
					}

					return 0;
				}

				if (_api->_verboseLogging) {
					_api->_debugLog.error("DX:Texture image loaded");
				}
			}

			if ((material->_flagsB & 0x10) != 0) {
				_api->_debugLog.warning("copy %s final", textureName);
			} else {
				_api->_debugLog.warning("rem not used! copy %s final", textureName);
			}

			_api->_displayFramework.unlockSurface(static_cast<HwTexture *>(texture->_surface));
		}

		if (created) {
			_api->_textureMemoryUsed += texture->_width * texture->_height * texel.format._bytesPerPixel;

			if (_api->_textures.head) {
				_api->_textures.tail->_nextLink = texture;
				texture->_prevLink = _api->_textures.tail;
				texture->_nextLink = nullptr;
				_api->_textures.tail = texture;
				_api->_textures.count++;
			} else {
				_api->_textures.head = texture;
				_api->_textures.tail = texture;
				_api->_textures.head->_prevLink = nullptr;
				texture->_prevLink = nullptr;
				_api->_textures.count = 1;
			}

			if (_api->_verboseLogging) {
				_api->_debugLog.error("DX:Texture Pool.Add,%d (%d)", _api->_textureMemoryUsed, texture->_width * texture->_height * texel.format._bytesPerPixel);
			}
		}
	} else {
		texture->_flags |= 0x2000u;
		texture->_pitch = existing->_pitch;
		texture->_pixelFormat = existing->_pixelFormat;
		texture->_width = existing->_width;
		texture->_height = existing->_height;
		texture->_surface = existing->_surface;
		texture->_sharedTexture = existing;

		if (existing->_subTextures) {
			texture->_subTextures = existing->_subTextures;
		}

		if (_api->_verboseLogging) {
			_api->_debugLog.error("DX:Texture Surface Cloned, %d", _api->_textureMemoryUsed);
		}
	}

	texture->_uScale = texture->_color._g;
	texture->_vScale = texture->_color._b;

	if ((texture->_flags & 0x200) != 0) {
		texture->applyColorKey();
	}

	if ((scene->_flags & 0x80) != 0 && (material->_flagsB & 0x200) == 0) {
		texture->_flags |= 0x500u;
	}

	if ((scene->_flags & 0x1000000) != 0) {
		texture->_flags = texture->_flags & 0xFFFFFBFF;
	} else if ((texture->_flags & 0x100) != 0) {
		texture->_magFilter = 2;
		texture->_minFilter = 2;
	}

	if ((material->_flagsB & 0x200) != 0) {
		texture->_addressMode = 3;
		texture->_stageOps[0] = 2;
	}

	_api->_pixelFormats.setConvertFlag(nullptr);

	if (_api->_verboseLogging) {
		_api->_debugLog.error("DX:Texture setup ok");
	}

	if ((texel.format._flags & 1) != 0 && texel.format._palette) {
		free(texel.format._palette);
	}

	return 1;
}

int RenderInterface::defineMaterial(RenderInterface *renderInterface, Scene *scene, RenderMaterial *material) {
	E3dApi *api = renderInterface->_api;

	RenderContext::getCurrent(api);

	if (api->_verboseLogging) {
		api->_debugLog.error("..........\nDX:Begin Define Single Material on %s, scene %s", material->_name, scene->_name);
	}

	int textureType = material->_flagsD & 0x1F;

	material->_blendEnable = 0;

	int result = 1;

	if (textureType == 2) {
		result = renderInterface->setupTexture(scene, material, static_cast<RenderTexture *>(material->_texture));
	}

	if (textureType != 2 || result != 0) {
		if ((scene->_flags & 0x400) != 0) {
			material->_flagsC = 0;
		}

		switch (material->_flagsC) {
		case 0:
		case 1:
			material->_shadeMode = 1;
			break;

		case 2:
		case 3:
		case 4:
			material->_shadeMode = 2;
			break;

		default:
			break;
		}

		switch (material->_transparencyMode) {
		case 1:
			material->_blendSrc = 9;
			material->_blendDst = 1;
			material->_zWrite = 0;
			material->_blendEnable = 1;
			break;

		case 2:
			material->_opacity = 0.5f;
			material->_blendSrc = 5;
			material->_blendDst = 6;
			material->_zWrite = 0;
			material->_blendEnable = 1;
			break;

		case 8:
			material->_blendSrc = 2;
			material->_blendDst = 2;
			material->_zWrite = 0;
			material->_blendEnable = 1;
			break;

		case 0x20:
			material->_blendSrc = 5;
			material->_blendDst = 6;
			material->_zWrite = 0;
			material->_blendEnable = 1;
			break;

		case 0x40:
			material->_blendSrc = 5;
			material->_blendDst = 6;
			material->_zWrite = 0;
			material->_blendEnable = 1;
			material->_opacity = 1.0f;
			break;

		default:
			break;
		}

		for (int i = 0; i < 12; i++) {
			material->_surfaceMaterial[i] = 1.0f;
		}

		material->_surfaceMaterial[16] = 50.0f;

		if (api->_verboseLogging) {
			api->_debugLog.error("DX:Filter choice", material->_name);
		}

		int filterChoice = material->_filterChoice;

		if (filterChoice == 2 || filterChoice == 4) {
			scene->_flags |= 4u;
		}

		MaterialDrawFn function = drawParticleQuads;

		if ((material->_flagsB & 0x800) == 0) {
			function = drawMeshFaces;
		}

		material->_drawFunction = function;
		material->_drawFunctionAlt = function;
		material->_zFunc = (material->_flagsB & 0x2000) != 0;
		material->_zWrite = (material->_flagsB & 0x1000) != 0;

		if (api->_verboseLogging) {
			api->_debugLog.error("DX:End Define Single Material on %s, scene %s \n ,,,,,,,,,,,,,", material->_name, scene->_name);
		}

		return 1;
	}

	return result;
}

int RenderMaterial::refresh() {
	Material::prepareFlags();
	return RenderInterface::defineMaterial(_api->_displayFramework._renderGlobals.materialDefineInterface, _api->_currentScene, this);
}

int RenderInterface::destroy() {
	RenderInterfaceBase::destroy();
	_api->_debugLog.error("*****************************************************");
	_api->_debugLog.error("Texture space allocated after destroy:");
	_api->_debugLog.error(" mem: %d , tpool %d", _api->_textureMemoryUsed, _api->_textures.count);
	return _api->_debugLog.error("*****************************************************");
}

int RenderInterface::attachDisplay(DisplayBase *newDisplay) {
	if (!newDisplay) {
		return 0;
	}

	_display = newDisplay;
	_context._width = newDisplay->_width;
	_context._height = newDisplay->_height;
	_context._pitch = newDisplay->_pitch;
	_api->_windowWidth = (float)newDisplay->_width;
	_api->_windowHeight = (float)newDisplay->_height;
	_api->updateUiScale(newDisplay->_height);

	if (_api->_displayDevice) {
		_context.queryCaps(_api->_displayDevice->_renderDevice);
		return 1;
	}

	return _api->_debugLog.error(":dx_-RENDER is imcompatible with the given giWindow Gfx Interface");
}

int RenderInterface::setState(int state, int value, int red, int green, int blue) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;
	int result = state;

	if (state >= 3 || value) {
		HwDevice *device = _api->_displayDevice->_renderDevice;

		result = state - 1;

		switch (state) {
		case 6:
			_flags |= 4u;
			break;

		case 7:
			result = blue;
			_context._clearColor = blue | ((green | (red << 8)) << 8);
			break;

		case 9:
			result = blue | ((green | (red << 8)) << 8);
			break;

		case 10:
			device->setRenderState(kHwStateZEnable, 0);
			result = device->setRenderState(kHwStateZWriteEnable, 0);
			globals->stateCache.zModeEnabled = 0;
			globals->stateCache.lastZWriteState = 0;
			break;

		case 11:
			device->setRenderState(kHwStateZEnable, 1);
			device->setRenderState(kHwStateZWriteEnable, 1);
			device->setRenderState(kHwStateZFunc, 4);
			result = device->setRenderState(kHwStateZEnable, _api->_displayDevice->_depthKind);
			globals->stateCache.zModeEnabled = 1;
			globals->stateCache.lastZWriteState = 1;
			break;

		default:
			return result;
		}
	}

	return result;
}

void RenderInterface::present(int flag) {
	if (_display) {
		_display->present(flag);
	}
}

uint8 *RenderInterface::lockBackBuffer(int flag) {
	if (flag == 1 && _display) {
		return _display->lock(0);
	}

	return nullptr;
}

int RenderInterface::unlockBackBuffer(int flag) {
	int result = flag - 1;

	if (flag == 1) {
		if (_display) {
			return _display->unlock(0);
		}
	}

	return result;
}

int RenderInterface::beginFrame() {
	return _context.clearViewport();
}

int RenderInterface::selectDevice(const char *deviceName, int flag) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;
	int32 count = globals->deviceCount;

	if (!count) {
		DeviceRecord **records = queryDevices(&globals->deviceCount);

		if (!records) {
			return 0;
		}

		free(records);
		count = globals->deviceCount;
	}

	if (deviceName) {
		for (int i = 0; i < count; i++) {
			if (!scumm_stricmp(deviceName, globals->deviceRecords[i].name)) {
				_api->_deviceList._selectedDeviceIndex = globals->deviceRecords[i].deviceIndex;
				_deviceIndex = _api->_deviceList._selectedDeviceIndex;

				if ((_context._options & 2) != 0) {
					_api->_displayFramework._frameworkFlags |= kDisplayDepthBuffer;
					_context._flags |= 0x10u;
					return 1;
				}

				return 1;
			}
		}
	}

	if (flag >= 0 && flag < count) {
		_deviceIndex = globals->deviceRecords[flag].deviceIndex;

		if ((_context._options & 2) != 0) {
			_api->_displayFramework._frameworkFlags |= kDisplayDepthBuffer;
			_context._flags |= 0x10u;
		}

		return 1;
	}

	return 0;
}

uint32 RenderInterface::buildModeStrings(DeviceRecord *record, const AdapterRecord *adapter) {
	uint32 total = 0;

	record->modeCount = 0;

	for (uint32 i = 0; i < adapter->modeCount; i++) {
		if (adapter->modes[i].bitsPerPixel > 8) {
			record->modeCount++;
		}
	}

	size_t entrySize = sizeof(char *) + 64;
	uint8 *block = static_cast<uint8 *>(malloc(entrySize * (size_t)record->modeCount));

	record->modeStrings = reinterpret_cast<char **>(block);

	char *text = reinterpret_cast<char *>(block + sizeof(char *) * (size_t)record->modeCount);
	int32 written = 0;

	for (uint32 i = 0; i < adapter->modeCount; i++) {
		const DisplayModeRecord *mode = &adapter->modes[i];

		if (mode->bitsPerPixel > 8) {
			record->modeStrings[written] = text;
			written++;
			Common::sprintf_s(text, 64, "%d %d %d", mode->width, mode->height, mode->bitsPerPixel);
			text += 64;
		}

		total = i + 1;
	}

	return total;
}

DeviceRecord **RenderInterface::queryDevices(int *count) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;
	int32 found = 0;

	globals->deviceCount = 0;

	if (!_api->_deviceList.enumerate()) {
		_api->_debugLog.error("EnumDX7 Fault!");
		return nullptr;
	}

	AdapterRecord *adapters = nullptr;
	int adapterCount = 0;

	_api->_deviceList.getDevices(&adapters, &adapterCount);

	DeviceRecord **result = static_cast<DeviceRecord **>(malloc(16 * sizeof(DeviceRecord *)));

	if (_api->_displayDevice) {
		_context.queryCaps(_api->_displayDevice->_renderDevice);
	}

	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; i < adapterCount; i++) {
			bool wanted;

			if (pass == 0) {
				wanted = adapters[i].hardwareRaster && !adapters[i].hardwareTransform;
			} else {
				wanted = !adapters[i].hardwareRaster && !adapters[i].hardwareTransform;
			}

			if (!wanted) {
				continue;
			}

			if (found >= 16) {
				warning("RenderInterface::queryDevices(): too many devices");
				continue;
			}

			DeviceRecord *record = &globals->deviceRecords[found];

			Common::sprintf_s(record->name, "dx: %s", adapters[i].name);
			result[found] = record;

			if (!globals->devicesEnumerated) {
				buildModeStrings(record, &adapters[i]);
				record->deviceIndex = i;
				record->renderInterface = this;

				void *node = _list.newNode(record, record);

				_list.append(node, 0);
			}

			found++;
		}
	}

	globals->devicesEnumerated = true;
	*count = found;
	return result;
}

List *RenderInterface::getDeviceName() {
	int count = 0;
	DeviceRecord **records = queryDevices(&count);

	free(records);
	return &_list;
}

DisplayBase *RenderInterface::openWindow(void *windowHandle, int x, int y, int width, int height, DisplayDriver *driver) {
	DisplayFramework *framework = &_api->_displayFramework;

	if (windowHandle) {
		framework->_predefinedWindow = windowHandle;
	}

	DisplayDriver defaultDriver(_api, "directx7");
	DisplayDriver *used = driver;

	if (!used) {
		used = &defaultDriver;
	}

	DisplayBase *opened = used->openWindow(x, y, width, height);

	if (attachDisplay(opened)) {
		_openedDisplay = opened;
		return opened;
	}

	if (opened) {
		if ((opened->_format._flags & 1) != 0) {
			if (opened->_format._palette) {
				free(opened->_format._palette);
				opened->_format._palette = nullptr;
			}
		}

		delete opened;
	}

	return nullptr;
}

DisplayBase *RenderInterface::openFullscreen(void *windowHandle, int width, int height, int bits, DisplayDriver *driver) {
	DisplayFramework *framework = &_api->_displayFramework;

	if (windowHandle) {
		framework->_predefinedWindow = windowHandle;
	}

	if (!bits) {
		bits = 16;
	}

	DisplayDriver defaultDriver(_api, "directx7 backbuffer");
	DisplayDriver *used = driver;

	if (!used) {
		used = &defaultDriver;
	}

	DisplayBase *opened = used->openFullscreen(width, height, bits);

	if (!opened && bits == 32) {
		opened = used->openFullscreen(width, height, 16);
	}

	if (attachDisplay(opened)) {
		_openedDisplay = opened;
		return opened;
	}

	if (opened) {
		if ((opened->_format._flags & 1) != 0) {
			if (opened->_format._palette) {
				free(opened->_format._palette);
				opened->_format._palette = nullptr;
			}
		}

		delete opened;
	}

	return nullptr;
}

int RenderInterface::makeProjectionMatrix(float *out, int width, int height, float fieldOfView, float nearPlane, float farPlane, float aspect) {
	float depthRange = farPlane - nearPlane;

	if (fabs((double)depthRange) < 0.009999999776482582) {
		return kInvalidArgument;
	}

	if (fabs(sin((double)fieldOfView * 0.5)) < 0.009999999776482582) {
		return kInvalidArgument;
	}

	memset(out, 0, 16 * sizeof(float));
	out[11] = 1.0f;

	float cotangent = (float)(1.0 / tan((double)fieldOfView * 0.5));
	float scale = farPlane / depthRange;

	out[0] = cotangent;
	out[10] = scale;
	out[5] = cotangent * aspect;
	out[14] = -(scale * nearPlane);
	return 0;
}

int RenderInterface::prepareCamera(Scene *scene, Camera *camera) {
	camera->updateView();

	int result = RenderInterfaceBase::prepareCamera(scene, camera);

	if (!scene->_currentPass) {
		DisplayDevice *device = _api->_displayDevice;
		float aspect = (float)device->_viewportWidth / (float)device->_viewportHeight * camera->_aspect;
		float projection[16];

		device->setTransform(kHwTransformWorld, _worldMatrix);

		float farPlane = camera->_farDepth + 1.0f;
		float scaledFieldOfView = (float)((double)camera->_fov * 3.141592653589793);
		float fieldOfView = (float)((double)scaledFieldOfView * 0.005555555555555556);

		makeProjectionMatrix(projection, device->_viewportWidth, device->_viewportHeight, fieldOfView, _api->_displayFramework._renderGlobals.specialClipFront, farPlane, aspect);
		device->setTransform(kHwTransformProjection, projection);
	}

	return result;
}

int RenderInterface::transformMeshes(Scene *scene, Camera *camera) {
	return RenderInterfaceBase::transformMeshes(scene, camera);
}

int RenderMesh::allocate(int newVertexCount, int newFaceCount, int newGroupCount) {
	int result = Mesh::allocate(newVertexCount, newFaceCount, newGroupCount);

	if (_vertexBuffer) {
		return result;
	}

	if (!_vertexCount) {
		return result;
	}

	_vertexBuffer = static_cast<HwScreenVertex *>(calloc((size_t)_vertexCount + 8, sizeof(HwScreenVertex)));

	if (_vertexBuffer) {
		return result;
	}

	_api->_debugLog.showMessage("Error in vertex buffers!");
	return 0;
}

RenderMesh::RenderMesh() {
	_vertexBuffer = nullptr;
}

RenderMesh::~RenderMesh() {
	if (_vertexBuffer) {
		free(_vertexBuffer);
	}

	_vertexBuffer = nullptr;
}

uint32 RenderMesh::transformVertices(Scene *scene, Camera *camera) {
	if (_currentPass == 1 || scene->_selectedRenderInterface->_kind != kRenderInterfaceKind) {
		return Mesh::transformVertices(scene, camera);
	}

	if ((_flags & 0x10000) != 0) {
		static_cast<Skin *>(_attachment)->updateNormals(scene, camera);
	}

	if ((_flags & 0x100000) != 0) {
		computeNormals();
		_flags &= ~0x100000u;
	}

	float factor = 1.0f;

	if (camera) {
		factor = camera->_invFarDepth;
	}

	if (_currentPass == 2) {
		factor = 1.0f;
	}

	float *objectVertices = _vertices;
	void *destinationVertices = _currentProjectedVertices;

	if (!objectVertices) {
		return _api->_debugLog.error("Error! Mesh %s without objvertex", _name);
	}

	if (!destinationVertices) {
		return _api->_debugLog.error("Error! Mesh %s without destvertex", _name);
	}

	Vec3 scaled;
	Vec3 *rows = reinterpret_cast<Vec3 *>(_workMatrix._m);

	rows[0] = *rows[0].scale(&scaled, factor);
	rows[1] = *rows[1].scale(&scaled, factor);
	rows[2] = *rows[2].scale(&scaled, factor);
	_workTranslation._x = factor * _workTranslation._x;
	_workTranslation._y = factor * _workTranslation._y;
	_workTranslation._z = factor * _workTranslation._z;
	_rotation.normalizeRows(_normalizedRotation._m);

	if (_currentPass == 2 || !camera) {
		_api->_vertexTransform._transformVerticesFn(_api, _workMatrix._m, &_workTranslation._x, _vertexCount, _vertices, destinationVertices);

		Vec3 zero;

		memset((void *)&zero, 0, sizeof(zero));

		if (_viewNormals) {
			_api->_vertexTransform._transformVerticesFn(_api, _normalizedRotation._m, &zero._x, _normalCount, _normals, _viewNormals);
		}
	} else {
		Vec3 offset;
		Vec3 direction;
		Vec3 temporary;
		Vec3 sum;
		Vec3 translation;
		Matrix3 combined;
		float viewMatrix[16];

		Vec3 *eye = &camera->_source;

		translation = *_position.sub(&offset, eye);

		if ((_flags & 0x40000) != 0 && _attachment && static_cast<MeshSprite *>(_attachment)->_useUvRect) {
			direction = *camera->_target.sub(&temporary, eye);

			float lengthSquaredValue = direction._y * direction._y + direction._z * direction._z + direction._x * direction._x;
			float inverse;

			if (lengthSquaredValue == 0.0f) {
				inverse = 0.0f;
			} else {
				inverse = (float)sqrt((double)lengthSquaredValue);

				if (inverse != 0.0f) {
					inverse = 1.0f / inverse;
				}
			}

			float depth = _position._z;

			direction._x = direction._x * inverse;
			direction._y = direction._y * inverse;
			direction._z = direction._z * inverse;
			translation = *eye->add(&sum, direction.scale(&temporary, depth));
			translation.subAssign(eye);
			translation._x = _position._x;
			translation._y = _position._y;
			translation._z = _position._z;
		} else {
			translation.mulMat3(&camera->_viewMatrix);
		}

		if ((_flags & 0x40000) != 0) {
			combined = _rotation;
		} else {
			combined.multiply(camera->_viewMatrix._m, _rotation._m);
		}

		makeMatrix4x4(combined._m, &translation._x, viewMatrix);
		RenderInterface::processVertices(_api, &_vertexBuffer, viewMatrix, _vertices, _vertexCount);
	}

	_flags = _flags & 0xFFEFFFFF;
	return _flags;
}

int RenderCamera::applyDepthCue(Mesh *mesh) {
	float *accumulators = mesh->_lightAccumulators;

	if (mesh->_currentPass == 2) {
		return 0;
	}

	if (!accumulators) {
		return 1;
	}

	uint8 *runLengths = mesh->_vertexRunLengths;
	float *meshVertices = mesh->_vertices;
	int runStep = 1;
	uint8 singleRun[4] = { 1, 0, 0, 0 };

	if (!runLengths) {
		runLengths = singleRun;
		runStep = 0;
	}

	int remaining = 0;
	float nearLimit = _fogStart * _invFarDepth;
	float farLimit = _fogEnd * _invFarDepth;
	float inverseRange = 1.0f / (farLimit - nearLimit);

	for (int i = 0; i < mesh->_normalCount; i++) {
		float depth = meshVertices[2] * mesh->_workMatrix._m[8] + meshVertices[1] * mesh->_workMatrix._m[7] + meshVertices[0] * mesh->_workMatrix._m[6] + mesh->_workTranslation._z;

		if (depth > 0.0) {
			if (depth < (double)farLimit) {
				if (depth > (double)nearLimit) {
					float factor = 1.0f - (depth - nearLimit) * inverseRange;

					accumulators[0] = factor * accumulators[0];
					accumulators[1] = factor * accumulators[1];
					accumulators[2] = factor * accumulators[2];
				}
			} else {
				accumulators[0] = 0.0f;
				accumulators[1] = 0.0f;
				accumulators[2] = 0.0f;
			}
		}

		if (!remaining) {
			remaining = *runLengths;
			runLengths += runStep;
			meshVertices += 3;
		}

		--remaining;
		accumulators += 4;
	}

	return 1;
}

RenderInterfaceBase::RenderInterfaceBase() {
	_api = nullptr;
	_name[0] = 0;
	_tag = 0;
	_prevLink = nullptr;
	_nextLink = nullptr;
	_kind = 0;
	_flags = 0;
	_currentCamera = nullptr;
	_textures.init();
	_materials.init();
	_pixmaps.init();
	_animationTime = 0.0f;
	_animatedTextures = nullptr;
	_openedDisplay = nullptr;
	_display = nullptr;
}

Material *RenderInterfaceBase::findMaterial(const char *materialName) {
	if (!materialName) {
		return nullptr;
	}

	for (ObjectNode *node = _materials.head; node; node = node->_nextLink) {
		if (!scumm_stricmp(materialName, node->_name)) {
			return static_cast<Material *>(node);
		}
	}

	return nullptr;
}

void RenderInterfaceBase::copyState(const RenderInterfaceBase *state) {
	_flags |= 0x10000u;
	_textures = state->_textures;
	_materials = state->_materials;
}

int RenderInterfaceBase::endDefineMaterials(Scene *scene) {
	return 0;
}

int RenderInterfaceBase::prepare(Scene *scene) {
	return 1;
}

int RenderInterfaceBase::testFlag(int flag) {
	return (flag & _flags) != 0;
}

int RenderInterfaceBase::setState(int state, int value, int red, int green, int blue) {
	return 0;
}

void RenderInterfaceBase::present(int flag) {
}

uint8 *RenderInterfaceBase::lockBackBuffer(int flag) {
	return nullptr;
}

int RenderInterfaceBase::unlockBackBuffer(int flag) {
	return 0;
}

int RenderInterfaceBase::beginFrame() {
	return 0;
}

DeviceRecord **RenderInterfaceBase::queryDevices(int *count) {
	return nullptr;
}

List *RenderInterfaceBase::getDeviceName() {
	return nullptr;
}

int RenderInterfaceBase::selectDeviceByIndex(int index) {
	return selectDevice(nullptr, index);
}

int RenderInterfaceBase::selectDevice(const char *deviceName, int flag) {
	return 0;
}

int RenderInterfaceBase::queryVideoMemory(int *total, int *available, int flag) {
	if (total) {
		*total = -1;
	}

	if (available) {
		*available = -1;
	}

	return -1;
}

int RenderInterfaceBase::attachDisplay(DisplayBase *newDisplay) {
	return 0;
}

int RenderInterfaceBase::initTexture(Scene *scene, RenderMaterial *material, RenderTexture *texture) {
	return 0;
}

RenderTexture *RenderInterfaceBase::findTexture(const char *textureName) {
	return nullptr;
}

DisplayBase *RenderInterfaceBase::openWindow(void *windowHandle, int x, int y, int width, int height, DisplayDriver *driver) {
	return nullptr;
}

DisplayBase *RenderInterfaceBase::openFullscreen(void *windowHandle, int width, int height, int bits, DisplayDriver *driver) {
	return nullptr;
}

void *RenderTexture::copyHeader(void *destination) {
	RenderTexture *target = static_cast<RenderTexture *>(destination);

	target->_flags = _flags;
	target->_path = _path;
	target->_width = _width;
	target->_height = _height;
	target->_pitch = _pitch;
	target->_color = _color;
	target->_offsetU = _offsetU;
	target->_offsetIncU = _offsetIncU;
	target->_offsetV = _offsetV;
	target->_offsetIncV = _offsetIncV;
	target->_rotationAngle = _rotationAngle;
	target->_pivotU = _pivotU;
	target->_pivotV = _pivotV;
	target->_rotationInc = _rotationInc;
	target->_colorKeyLow = _colorKeyLow;
	target->_colorKeyHigh = _colorKeyHigh;
	target->_pixelFormat = _pixelFormat;
	target->_alphaCompare = _alphaCompare;
	target->_userEffectState = _userEffectState;
	target->_userEffectIndex = _userEffectIndex;
	memcpy(target->_userEffectArgs, _userEffectArgs, sizeof(_userEffectArgs));
	target->_sharedTexture = _sharedTexture;
	target->_pixmap = nullptr;
	target->_subTextures = nullptr;
	target->_userData = nullptr;
	return destination;
}

int RenderMaterial::copyTo(RenderMaterial *destination) {
	int result = 0;

	destination->_flagsA = _flagsA;
	destination->_flagsB = _flagsB;
	destination->_flagsC = _flagsC;
	destination->_flagsD = _flagsD;
	destination->_fillModeIndex = _fillModeIndex;
	destination->_drawFunctionAlt = _drawFunctionAlt;
	destination->_drawFunction = _drawFunction;
	destination->_ambient = _ambient;
	destination->_diffuse = _diffuse;
	destination->_specular = _specular;
	destination->_specularPower = _specularPower;
	destination->_specularLevel = _specularLevel;
	destination->_transparencyMode = _transparencyMode;
	destination->_opacity = _opacity;
	destination->_distanceNear = _distanceNear;
	destination->_distanceFar = _distanceFar;
	destination->_particleParamA = _particleParamA;
	destination->_particleParamB = _particleParamB;

	if (_texture) {
		RenderTexture *copy = destination->createTexture(_texture->_name, _texture->_path);

		_texture->copyHeader(copy);
		destination->_texture = copy;
	}

	const char *texturePath = nullptr;

	if (_texture) {
		texturePath = _texture->_path;
	} else if (_lightMap || _bumpMap) {
		warning("RenderMaterial::copyTo(): material %s has no base texture", _name);
	}

	if (_lightMap) {
		RenderTexture *copy = destination->createTexture(_lightMap->_name, texturePath);

		_lightMap->copyHeader(copy);
		destination->_lightMap = copy;
	}

	if (_bumpMap) {
		RenderTexture *copy = destination->createTexture(_bumpMap->_name, texturePath);

		result = _bumpMap->copyHeader(copy) != nullptr;
		destination->_bumpMap = copy;
	}

	for (SubMaterial *source = _subMaterialHead; source; source = source->next) {
		SubMaterial *entry = new SubMaterial();

		entry->name[0] = 0;
		entry->index = 0;
		entry->next = nullptr;
		entry->prev = nullptr;
		entry->index = source->index;
		memcpy(entry->name, source->name, sizeof(entry->name));

		if (destination->_subMaterialHead) {
			destination->_subMaterialTail->next = entry;
			entry->prev = destination->_subMaterialTail;
			entry->next = nullptr;
			destination->_subMaterialTail = entry;
			destination->_subMaterialCount++;
		} else {
			destination->_subMaterialHead = entry;
			destination->_subMaterialTail = entry;
			entry->next = nullptr;
			entry->prev = nullptr;
			destination->_subMaterialCount = 1;
		}
	}

	destination->_flagsB |= 0x8000;
	destination->_userData = _userData;
	return result;
}

void RenderInterface::fillSequence(uint8 **destination, uint8 *base, int count, int step) {
	for (int i = 0; i < count; i++) {
		destination[i] = base;
		base += step;
	}
}

int RenderContext::parseOptions(const char *optionText) {
	Tokenizer tokenizer;
	char token[1024];

	tokenizer.openText(optionText, -1);

	while (tokenizer.getToken(0, token) >= 0) {
		if (scumm_stricmp(token, "doublebuffer")) {
			if (scumm_stricmp(token, "tripplebuffer")) {
				if (scumm_stricmp(token, "software")) {
					if (scumm_stricmp(token, "zbuffer")) {
						if (!scumm_stricmp(token, "colorkey")) {
							_options |= 4u;
						}
					} else {
						_options |= 2u;
					}
				} else {
					_options |= 1u;
				}
			} else {
				_doubleBuffer = 1;
			}
		} else {
			_doubleBuffer = 1;
		}
	}

	return (int)tokenizer.close();
}

char RenderContext::clearDepth() {
	char result = (char)_flags;

	if ((_flags & 0x10) != 0) {
		int32 rect[4];

		rect[0] = 0;
		rect[1] = 0;
		rect[2] = _width;
		rect[3] = _height;
		return (char)_api->_displayDevice->_renderDevice->clear(rect, false, true, _clearColor);
	}

	return result;
}

int RenderContext::clearTarget() {
	int32 rect[4];

	rect[0] = 0;
	rect[1] = 0;
	rect[2] = _width;
	rect[3] = _height;
	return _api->_displayDevice->_renderDevice->clear(rect, true, false, _clearColor);
}

int RenderContext::chooseTexelFormat(char flag, TexelFormat *result) {
	int preferenceA[3] = { 15, 16, 32 };
	int preferenceB[3] = { 32, 16, 15 };
	int *preference = preferenceA;

	if (flag < 0) {
		preference = preferenceB;
	}

	TexelFormat *found = nullptr;
	int32 count = _texelFormatCount;

	if ((flag & 0xC) != 0) {
		for (int32 pass = 0; pass < count && !found; pass++) {
			for (int i = 0; i < 3 && !found; i++) {
				for (int32 j = 0; j < count; j++) {
					TexelFormat *candidate = &_texelFormats[j];

					if ((candidate->format._flags & 2) != 0 && (flag & 8) != 0 && candidate->format._bitCount[3] == 1) {
						if (candidate->format._bitsPerPixel == preference[i]) {
							found = candidate;
							break;
						}
					} else if ((candidate->format._flags & 2) != 0 && candidate->format._bitCount[3] != 1 && candidate->format._bitsPerPixel == preference[i]) {
						found = candidate;
						break;
					}
				}
			}
		}
	}

	if (!found) {
		for (int32 pass = 0; pass < count && !found; pass++) {
			for (int i = 0; i < 3 && !found; i++) {
				for (int32 j = 0; j < count; j++) {
					if (_texelFormats[j].format._bitsPerPixel == preference[i]) {
						found = &_texelFormats[j];
						break;
					}
				}
			}
		}

		if (!found) {
			for (int32 j = 0; j < count; j++) {
				if ((_texelFormats[j].format._flags & 1) != 0) {
					found = &_texelFormats[j];
					break;
				}
			}

			if (!found) {
				return 0;
			}
		}
	}

	*result = *found;
	return 1;
}

int RenderContext::clearViewport() {
	int32 rect[4];

	rect[0] = (int32)(int64)_api->_viewport.x0;
	rect[1] = (int32)(int64)_api->_viewport.y0;
	rect[2] = (int32)(int64)_api->_viewport.x1;
	rect[3] = (int32)(int64)_api->_viewport.y1;

	HwDevice *device = _api->_displayDevice->_renderDevice;

	if ((_flags & 0x10) == 0) {
		return device->clear(rect, true, false, _clearColor);
	}

	return device->clear(rect, true, true, _clearColor);
}

void RenderContext::setCurrent(E3dApi *api, RenderContext *context) {
	api->_currentRenderContext = context;
}

RenderContext *RenderContext::getCurrent(E3dApi *api) {
	return api->_currentRenderContext;
}

RenderContext::RenderContext(E3dApi *apiPointer) {
	_api = apiPointer;
	_format._flags = 0;
	_format._palette = nullptr;
	_flags = 0;
	_width = 0;
	_pitch = 0;
	_height = 0;
	_options = 0;
	_doubleBuffer = 0;
	_texelFormatCount = 0;
	_rasterCaps = 0;
	_texelFormats = nullptr;
	_api->_displayDevice = nullptr;
	_clearColor = 0;
	_extraTextureStages = 0;
	_textureCaps = 0;
	_projScaleX = 0.0f;
	_invProjScaleX = 0.0f;
	_projScaleY = 0.0f;
	_invProjScaleY = 0.0f;
	_invFarDepth = 0.0f;
	_farDepth = 0.0f;
	_centerX = 0.0f;
	_centerY = 0.0f;
}

void RenderContext::release() {
	_api->_debugLog.debug("dx_: Release Context");

	if (_texelFormats) {
		free(_texelFormats);
	}

	_texelFormats = nullptr;
}

void RenderContext::queryTexelFormats() {
	_api->_debugLog.debug("dx_: Query Texture Formats:");

	if (_api->_displayDevice) {
		HwDevice *device = _api->_displayDevice->_renderDevice;
		int32 formatCount = device->getTextureFormatCount();
		uint32 descriptor[8];

		if (_texelFormats) {
			free(_texelFormats);
			_texelFormats = nullptr;
		}

		_api->_debugLog.debug("dx_: TexelFormats:");
		_texelFormatCount = 0;

		for (int32 i = 0; i < formatCount; i++) {
			device->getTextureFormat(i, descriptor);
			texelFormatCallback(descriptor);
		}

		_texelFormats = static_cast<TexelFormat *>(malloc(sizeof(TexelFormat) * (size_t)_texelFormatCount));

		if (!_texelFormats) {
			_api->_debugLog.fatalError("Cant alloc tftable");
		}

		_texelFormatCount = 0;

		for (int32 i = 0; i < formatCount; i++) {
			device->getTextureFormat(i, descriptor);
			texelFormatCallback(descriptor);
		}
	}
}

int RenderContext::texelFormatCallback(const uint32 *description) {
	if (!_texelFormats) {
		++_texelFormatCount;
		return 1;
	}

	uint32 desc[8];

	memcpy(desc, description, sizeof(desc));

	if ((desc[1] & 8) == 0 && (description[1] & 0xE0000) == 0) {
		TexelFormat *entry = &_texelFormats[_texelFormatCount];

		_api->_displayFramework.convertPixelFormat(desc, &entry->format);
		memcpy(entry->rawFormat, desc, sizeof(entry->rawFormat));

		const char *paletteText = "PAL ";

		if ((desc[1] & 0x28) == 0) {
			paletteText = "";
		}

		const char *rgbText = "RGB ";

		if ((desc[1] & 0x40) == 0) {
			rgbText = "";
		}

		const char *alphaText = "ALPHA ";

		if ((desc[1] & 3) == 0) {
			alphaText = "";
		}

		_api->_debugLog.debug("dx_: ->Texel(bpp %d,type: %s%s%s,mask: %08X %08X %08X %08X", desc[3], alphaText, rgbText, paletteText, desc[4], desc[5], desc[6], desc[7]);

		if (desc[3] < 0x10u) {
			entry->channelTables = nullptr;
		} else {
			entry->channelTables = createChannelTables(&entry->format);
		}

		++_texelFormatCount;
	}

	return 1;
}

int RenderContext::queryCaps(HwDevice *device) {
	HwDeviceDesc description;

	device->getDeviceDesc(&description);
	_textureCaps = description.textureCaps;
	_rasterCaps = description.rasterCaps;
	return 0;
}

int RenderContext::setViewport(float x0, float y0, float x1, float y1) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;

	_api->_viewport.x0 = x0;
	_api->_viewport.y0 = y0;
	_api->_viewport.x1 = x1;
	_api->_viewport.y1 = y1;

	int result = globals->viewportInitialized;

	if (!globals->viewportInitialized) {
		globals->viewportInitialized = true;

		HwDevice *device = _api->_displayDevice->_renderDevice;

		if ((_flags & 0x10) != 0) {
			device->setRenderState(kHwStateZEnable, 1);
			device->setRenderState(kHwStateZWriteEnable, 1);
			device->setRenderState(kHwStateZFunc, 4);
			device->setRenderState(kHwStateZEnable, _api->_displayDevice->_depthKind);

			if (_api->_displayDevice->_depthKind == 2) {
				_api->_debugLog.error("Using W-Buffering!!!");
			}
		}

		device->setRenderState(kHwStateCullMode, 1);
		return device->setRenderState(kHwStateSpecularEnable, 0);
	}

	return result;
}

void RenderInterface::sortTrianglesByKey(E3dApi *api, int count, TriangleSortRecord **input, TriangleSortRecord **output) {
	uint16 *counts = api->_displayFramework._renderGlobals.triangleSortCounts;

	if (count > 0) {
		memset(counts, 0, sizeof(api->_displayFramework._renderGlobals.triangleSortCounts));

		for (int i = count - 1; i >= 0; i--) {
			counts[input[i]->depthKey & 0xFFF]++;
		}

		uint32 running = counts[0];

		for (int i = 1; i < 4096; i++) {
			running += counts[i];
			counts[i] = (uint16)running;
		}

		for (int i = count - 1; i >= 0; i--) {
			int key = input[i]->depthKey & 0xFFF;
			int position = (int16)counts[key];

			if (position < 1 || position > count) {
				warning("RenderInterface::sortTrianglesByKey(): bucket position out of range");
			} else {
				output[position - 1] = input[i];
			}

			counts[key]--;
		}
	}
}

int RenderInterfaceBase::destroy() {
	if ((_flags & 0x10000) != 0) {
		return 0;
	}

	if (_animatedTextures) {
		for (NodeListEntry *entry = _animatedTextures->_head; entry; entry = entry->next) {
			Texture *texture = static_cast<Texture *>(entry->item);

			if (!texture) {
				break;
			}

			if ((texture->_flags & 0x4000) != 0) {
				callTextureEffect(_api, texture, 4);
			}
		}

		delete _animatedTextures;
	}

	_animatedTextures = nullptr;

	ObjectNode *node = _materials.head;

	while (node) {
		ObjectNode *following = node->_nextLink;
		Material *material = static_cast<Material *>(node);

		material->release();
		delete material;
		node = following;
	}

	freeObjectList(&_materials);

	node = _textures.head;

	while (node) {
		ObjectNode *following = node->_nextLink;
		Texture *texture = static_cast<Texture *>(node);

		texture->release();

		if ((texture->_pixelFormat._flags & 1) != 0 && texture->_pixelFormat._palette) {
			free(texture->_pixelFormat._palette);
			texture->_pixelFormat._palette = nullptr;
		}

		delete texture;
		node = following;
	}

	freeObjectList(&_textures);

	node = _pixmaps.head;

	while (node) {
		ObjectNode *following = node->_nextLink;

		delete static_cast<Pixmap *>(node);
		node = following;
	}

	freeObjectList(&_pixmaps);
	return 0;
}

Pixmap *RenderInterfaceBase::createPixmap(int type) {
	if (type == 1) {
		LegacyScreenMap *map = new LegacyScreenMap(_api);

		map->reset(1);
		map->_display = _openedDisplay;
		map->_renderInterface = this;
		map->_format = nullptr;
		map->create(&_openedDisplay->_format, _openedDisplay->_width, _openedDisplay->_height, _openedDisplay->_pitch, nullptr, reinterpret_cast<uint8 *>(this), 1, 1, 0);
		map->_renderInterface = this;
		return map;
	}

	Pixmap *pixmap = new Pixmap(_api, (char)type, nullptr, 0, 0);

	pixmap->_renderInterface = this;
	return pixmap;
}

Material *RenderInterfaceBase::createMaterial() {
	Material *material = new Material();

	material->_api = _api;
	return material;
}

Mesh *RenderInterfaceBase::createMesh() {
	Mesh *mesh = new Mesh();

	mesh->_api = _api;
	return mesh;
}

Camera *RenderInterfaceBase::createCamera() {
	Camera *camera = new Camera();

	camera->_api = _api;
	return camera;
}

int RenderInterfaceBase::setupTexture(Scene *scene, RenderMaterial *material, RenderTexture *texture) {
	SubTextures *subTextureList = texture->_subTextures;

	if (subTextureList) {
		RenderInterface *self = static_cast<RenderInterface *>(this);

		if (subTextureList->createSubTextures(self, scene, material, texture) < 0) {
			subTextureList->freeSubTextures();
			delete subTextureList;
			return 1;
		}
	} else {
		initTexture(scene, material, texture);
	}

	return 1;
}

int RenderInterfaceBase::stepScene(Scene *scene, float time, StepCallback callback0, int argument0, StepCallback callback1, int argument1, StepCallback callback2, int argument2, StepCallback callback3, int argument3) {
	RenderInterfaceBase *saved = scene->getRenderInterface(-2);

	scene->setRenderInterface(0xFFFFFFFE, this);

	int result = scene->step(time, callback0, argument0, callback1, argument1, callback2, argument2, callback3, argument3);

	scene->setRenderInterface(0xFFFFFFFE, saved);
	return result;
}

int RenderInterfaceBase::prepareView(Scene *scene, Camera *camera, int viewFlags) {
	RenderInterfaceBase *saved = scene->getRenderInterface(-2);

	scene->setRenderInterface(0xFFFFFFFE, this);

	int result = scene->prepareView(camera, viewFlags);

	scene->setRenderInterface(0xFFFFFFFE, saved);
	return result;
}

int RenderInterfaceBase::renderPass(Scene *scene, int pass) {
	RenderInterfaceBase *saved = scene->getRenderInterface(-2);

	scene->setRenderInterface(0xFFFFFFFE, this);

	int result = scene->renderPass(this, pass);

	scene->setRenderInterface(0xFFFFFFFE, saved);
	return result;
}

int RenderInterfaceBase::drawBackPixmaps(Scene *scene) {
	RenderInterfaceBase *saved = scene->getRenderInterface(-2);

	scene->setRenderInterface(0xFFFFFFFE, this);
	scene->drawBackPixmaps();
	scene->setRenderInterface(0xFFFFFFFE, saved);
	return 0;
}

int RenderInterfaceBase::drawFrontPixmaps(Scene *scene) {
	RenderInterfaceBase *saved = scene->getRenderInterface(-2);

	scene->setRenderInterface(0xFFFFFFFE, this);
	scene->drawFrontPixmaps();
	scene->setRenderInterface(0xFFFFFFFE, saved);
	return 0;
}

int RenderInterfaceBase::renderingPipeline(Scene *scene) {
	RenderInterfaceBase *selected = scene->_selectedRenderInterface;
	uint32 sceneFlags = scene->_flags;
	int effectInstalled = 0;
	ObjectNode **materialTable = selected->_materials.indexTable;
	uint32 allPasses = sceneFlags & 0x100000;

	scene->_sortedTriangleCount = 0;
	scene->_deferredGroupCount = 0;
	setState(11, 0, 0, 0, 0);

	bool shadowPass = scene->_shadowRenderInterface == scene->_selectedRenderInterface;

	if (!materialTable && scene->_activeMeshList->_count) {
		_api->_debugLog.fatalError("ERROR {RI->RenderingPipeline(), mtable == NULL }");
	}

	scene->_activeMeshList->sort(-268195141, RenderInterfaceBase::compareMeshDepth);

	for (NodeListEntry *entry = scene->_activeMeshList->_head; entry; entry = entry->next) {
		Mesh *item = static_cast<Mesh *>(entry->item);

		if (!item) {
			break;
		}

		item->_status = 2;

		if (!allPasses && (item->_flags2 & 0x80000000) != 0) {
			continue;
		}

		uint32 itemFlags = item->_flags;

		if ((itemFlags & 0x20000) != 0) {
			continue;
		}

		if ((itemFlags & 0x200000) != 0) {
			if (effectInstalled != 1) {
				setState(10, 0, 0, 0, 0);
			}

			effectInstalled = 1;
		} else if (effectInstalled == 1) {
			setState(11, 0, 0, 0, 0);
			effectInstalled = 0;
		}

		itemFlags = item->_flags;

		if (((itemFlags & 0x10020001) == 0 || (shadowPass && (itemFlags & 0x20000000) != 0)) && (item->_passFlags[item->_currentPass] & 0x400) == 0) {
			int pass = scene->_currentPass;

			item->_currentPass = pass;
			item->_currentProjectedVertices = item->_projectedVertices[pass];

			if ((itemFlags & 0x800) != 0) {
				item->collectSortedTriangles(&scene->_sortedTriangleCount, scene->_triangleBuffer);
			} else {
				MeshGroup *group = static_cast<MeshGroup *>(item->_groups);

				for (int j = 0; j < item->_groupCount; j++, group++) {
					Material *material = static_cast<Material *>(materialTable[group->materialIndex]);

					if (!material) {
						warning("RenderInterfaceBase::renderingPipeline(): mesh %s uses an undefined material", item->_name);
						continue;
					}

					if ((material->_flagsB & 0x4000) != 0) {
						void **deferred = static_cast<void **>(scene->_deferredGroupBuffer);

						deferred[2 * scene->_deferredGroupCount + 1] = item;
						deferred[2 * scene->_deferredGroupCount] = group;
						scene->_deferredGroupCount++;
					} else {
						material->_drawFunction(item, material, group->firstIndexOffset, group->faceCount);
					}
				}
			}
		}
	}

	int32 deferredCount = scene->_deferredGroupCount;

	if (deferredCount) {
		void **deferred = static_cast<void **>(scene->_deferredGroupBuffer);

		for (int32 k = deferredCount - 1; k >= 0; k--) {
			MeshGroup *group = static_cast<MeshGroup *>(deferred[2 * k]);
			Mesh *item = static_cast<Mesh *>(deferred[2 * k + 1]);
			Material *material = static_cast<Material *>(materialTable[group->materialIndex]);

			if (!material) {
				warning("RenderInterfaceBase::renderingPipeline(): deferred group uses an undefined material");
				continue;
			}

			material->_drawFunction(item, material, group->firstIndexOffset, group->faceCount);
		}
	}

	if (scene->_sortedTriangleCount) {
		TriangleSortRecord **sortedList = static_cast<TriangleSortRecord **>(scene->_sortedTriangleBuffer);

		RenderInterface::sortTrianglesByKey(_api, scene->_sortedTriangleCount, static_cast<TriangleSortRecord **>(scene->_triangleBuffer), sortedList);

		for (int32 sortedIndex = 0; sortedIndex < scene->_sortedTriangleCount; sortedIndex++) {
			TriangleSortRecord *record = sortedList[sortedIndex];
			Material *material = static_cast<Material *>(materialTable[record->materialIndex]);

			if (!material) {
				warning("RenderInterfaceBase::renderingPipeline(): sorted triangle uses an undefined material");
				continue;
			}

			material->_drawFunctionAlt(record->mesh, material, record->indexOffset, 1);
		}
	}

	if (scene->_selectedRenderInterface != scene->_shadowRenderInterface) {
		scene->_currentPass = 0;
	}

	if (_animatedTextures) {
		if (scene->_currentPass != 1) {
			for (NodeListEntry *entry = _animatedTextures->_head; entry; entry = entry->next) {
				Texture *texture = static_cast<Texture *>(entry->item);

				if (!texture) {
					return 1;
				}

				if ((texture->_flags & 0x4000) != 0 && texture->_userEffectState) {
					callTextureEffect(_api, texture, 1);
				}
			}
		}
	}

	return 1;
}

int RenderInterfaceBase::compareMeshDepth(const void *left, const void *right) {
	NodeListEntry *entryA = *static_cast<NodeListEntry *const *>(left);
	NodeListEntry *entryB = *static_cast<NodeListEntry *const *>(right);
	Mesh *meshA = static_cast<Mesh *>(entryA->item);
	Mesh *meshB = static_cast<Mesh *>(entryB->item);
	const float *depthA = &meshA->_maxZ._x;
	const float *depthB = &meshB->_maxZ._x;
	float difference = depthA[meshA->_currentPass] - depthB[meshB->_currentPass];

	if (difference > 0.0f) {
		return 1;
	}

	if (difference >= 0.0f) {
		return 0;
	}

	return -1;
}

void RenderInterfaceBase::updateAnimation(int forceRebuild, float time) {
	bool wrapped = false;

	if (time < 1.0f) {
		float sum = time + _animationTime;

		_animationTime = sum;

		if (!(sum < 1.0f)) {
			wrapped = true;
			_animationTime = sum - 1.0f;
		}
	} else {
		wrapped = true;
	}

	if (!_animatedTextures || forceRebuild) {
		_animationTime = 0.0f;

		if (!_animatedTextures) {
			_animatedTextures = new NodeList();
			_animatedTextures->reserve(3 * _materials.count);
		}

		_animatedTextures->reset();

		for (ObjectNode *node = _materials.head; node; node = node->_nextLink) {
			Material *material = static_cast<Material *>(node);
			Texture *maps[3] = { material->_texture, material->_lightMap, material->_bumpMap };

			for (int i = 0; i < 3; i++) {
				if (maps[i]) {
					uint32 mapFlags = maps[i]->_flags;

					if ((mapFlags & 0xC4000) != 0 && (mapFlags & 0x2000) == 0) {
						_animatedTextures->addUnique(maps[i]);
					}
				}
			}
		}
	}

	if ((_animatedTextures && wrapped) || forceRebuild) {
		int argument = forceRebuild != 0 ? 2 : 0;

		for (NodeListEntry *entry = _animatedTextures->_head; entry; entry = entry->next) {
			Texture *texture = static_cast<Texture *>(entry->item);

			if (!texture) {
				break;
			}

			if ((texture->_flags & 0x4000) != 0) {
				if (texture->_userEffectState) {
					callTextureEffect(_api, texture, argument);
				}
			}
		}
	}

	if (_animatedTextures) {
		for (NodeListEntry *entry = _animatedTextures->_head; entry; entry = entry->next) {
			Texture *texture = static_cast<Texture *>(entry->item);

			if (!texture) {
				break;
			}

			if ((texture->_flags & 0x40000) != 0) {
				float offset = time * texture->_offsetIncU + texture->_offsetU;
				float fraction = offset - (float)ceil((double)offset);

				texture->_offsetU = fraction;

				if (fraction < 0.0f) {
					texture->_offsetU = fraction + 1.0f;
				}

				offset = time * texture->_offsetIncV + texture->_offsetV;
				fraction = offset - (float)ceil((double)offset);
				texture->_offsetV = fraction;

				if (fraction < 0.0f) {
					texture->_offsetV = fraction + 1.0f;
				}
			}

			if ((texture->_flags & 0x80000) != 0) {
				float angle = time * texture->_rotationInc + texture->_rotationAngle;
				float scaled = (float)((double)angle * 0.002777777777777778);
				float fraction = scaled - (float)ceil((double)scaled);

				if (fraction < 0.0f) {
					fraction = fraction + 1.0f;
				}

				texture->_rotationAngle = fraction * 360.0f;
			}
		}
	}
}

int RenderInterfaceBase::prepareCamera(Scene *scene, Camera *camera) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;
	bool grouped = false;
	uint32 allPasses = scene->_flags & 0x100000;

	_currentCamera = camera;
	globals->depthScanExtent[0] = -9.9999999e36f;
	globals->depthScanExtent[1] = -9.9999999e36f;
	globals->depthScanReciprocal[0] = -9.9999999e36f;
	globals->depthScanReciprocal[1] = -9.9999999e36f;
	camera->_farDepth = -9.9999999e36f;

	for (NodeListEntry *entry = scene->_activeMeshList->_head; entry; entry = entry->next) {
		Mesh *mesh = static_cast<Mesh *>(entry->item);

		if (!mesh) {
			break;
		}

		bool plain = (mesh->_flags & 0x200000) == 0;

		mesh->_litMask = 0;

		if (plain) {
			if (grouped) {
				globals->depthScanExtent[1] = camera->_farDepth;
				camera->_farDepth = -9.9999999e36f;
				grouped = false;
			}
		} else {
			grouped = true;
		}

		int pass = scene->_currentPass;

		mesh->_currentPass = pass;
		mesh->_currentProjectedVertices = mesh->_projectedVertices[pass];

		if (allPasses || (mesh->_flags2 & 0x80000000) == 0) {
			uint32 meshFlags = mesh->_flags;

			if ((meshFlags & 0x10000001) == 0 || (meshFlags & 0x20000000) != 0) {
				mesh->applyBlend();
				mesh->updateTransform(scene, camera);
			}
		}
	}

	if (camera->_rangesFar > 0.0f) {
		camera->_farDepth = camera->_rangesFar;
	}

	if ((camera->_flags & 0x400) != 0 && camera->_farDepth < (double)camera->_fogEnd) {
		camera->_farDepth = camera->_fogEnd;
	}

	globals->depthScanExtent[0] = camera->_farDepth;

	for (int i = 0; i < 2; i++) {
		if (globals->depthScanExtent[i] <= 0.0f) {
			globals->depthScanExtent[i] = 4096.0f;
		}

		globals->depthScanReciprocal[i] = 1.0f / globals->depthScanExtent[i];
	}

	return 1;
}

int RenderInterfaceBase::transformMeshes(Scene *scene, Camera *camera) {
	RenderGlobals *globals = &_api->_displayFramework._renderGlobals;

	_currentCamera = camera;
	prepareCamera(scene, camera);
	_api->_currentClipFront = globals->clipFront;

	uint32 start = _api->_timing.readTimeStamp();
	uint32 allPasses = scene->_flags & 0x100000;

	for (NodeListEntry *entry = scene->_activeMeshList->_head; entry; entry = entry->next) {
		Mesh *item = static_cast<Mesh *>(entry->item);

		if (!item) {
			break;
		}

		int depthIndex = (item->_flags >> 21) & 1;

		camera->_farDepth = globals->depthScanExtent[depthIndex];
		camera->_invFarDepth = globals->depthScanReciprocal[depthIndex];

		if ((allPasses || (int32)item->_flags2 >= 0) && ((!((item->_flags & 0x10000001) | ((item->_passFlags[item->_currentPass] >> 10) & 1))) || (item->_flags & 0x20000000) != 0)) {
			item->transformVertices(scene, camera);
		}
	}

	_api->_debugLog._debugCounterG += (int32)(_api->_timing.readTimeStamp() - start);
	return 1;
}

int RenderInterfaceBase::lightMeshes(Scene *scene, Camera *camera) {
	Camera *view = camera;

	if (!view) {
		view = static_cast<Camera *>(scene->_cameras.head);
	}

	_api->_sceneMasterColor = &scene->_masterColor;

	uint32 hasLitmap = scene->_flags & 0x200;
	uint32 allPasses = scene->_flags & 0x100000;

	if ((scene->_flags & 0x400) != 0) {
		return 1;
	}

	for (Light *light = static_cast<Light *>(scene->_lights.head); light; light = static_cast<Light *>(light->_nextLink)) {
		if ((light->_flags & 0x1022) != 0) {
			continue;
		}

		for (NodeListEntry *entry = light->_excludedMeshes._head; entry; entry = entry->next) {
			if (!entry->item) {
				break;
			}

			static_cast<Mesh *>(entry->item)->setFlags(0x8000);
		}

		for (NodeListEntry *entry = scene->_activeMeshList->_head; entry; entry = entry->next) {
			Mesh *item = static_cast<Mesh *>(entry->item);

			if (!item) {
				break;
			}

			int32 excludedCount = light->_excludedCount;
			uint32 excluded = item->_flags & 0x8000;

			if (excludedCount) {
				int found = 0;

				for (int32 i = 0; i < excludedCount; i++) {
					if (item->_meshId == light->_excludedIds[i]) {
						found = 1;
						break;
					}
				}

				excluded |= found;
			}

			item->clearFlags(0x8000);

			if ((!hasLitmap || (item->_flags & 0x400000) == 0) && (allPasses || (item->_flags2 & 0x80000000) == 0) && (item->_flags & 0x10020001) == 0 && (item->_passFlags[item->_currentPass] & 0x400) == 0 && !excluded && item->_lightingFlags && item->_normalInfo) {
				int pass = scene->_currentPass;

				item->_currentPass = pass;
				item->_currentProjectedVertices = item->_projectedVertices[pass];

				Matrix3 product;

				product.multiply(view->_viewMatrix._m, item->_normalizedRotation._m);

				int lit;

				if ((item->_flags2 & 0x40) == 0) {
					lit = 1;
				} else if ((light->_flags & 1) == 0) {
					if ((light->_flags & 0x10) == 0) {
						lit = light->illuminateMeshOmni(item, item->_litMask, &product);
					} else {
						lit = light->illuminateMeshOmniAttenuated(item, item->_litMask, &product);
					}
				} else if ((light->_flags & 0x10) == 0) {
					lit = light->illuminateMeshSpot(item, item->_litMask, &product);
				} else {
					lit = light->illuminateMeshSpotAttenuated(item, item->_litMask, &product);
				}

				if (lit) {
					item->_litMask = -1;
				}
			}
		}
	}

	uint32 skipFlags = 0x10000000;

	if (hasLitmap) {
		skipFlags = 272629760;
	}

	for (NodeListEntry *entry = scene->_activeMeshList->_head; entry; entry = entry->next) {
		Mesh *item = static_cast<Mesh *>(entry->item);

		if (!item) {
			break;
		}

		if (!item->_litMask && item->_lightingFlags && (skipFlags & item->_flags) == 0) {
			item->resetLightAccumulators();
		}
	}

	if (view) {
		if ((view->_flags & 0x400) != 0) {
			for (NodeListEntry *entry = scene->_activeMeshList->_head; entry; entry = entry->next) {
				Mesh *item = static_cast<Mesh *>(entry->item);

				if (!item) {
					break;
				}

				if (!((item->_flags & 0x10020001) | ((item->_passFlags[item->_currentPass] >> 10) & 1))) {
					if (item->_lightingFlags) {
						view->applyDepthCue(item);
					}
				}
			}
		}
	}

	return 1;
}

int ScreenMap::blitSurface(void *destination, const uint32 *sourceFormat, int x0, int y0, int x1, int y1, const uint8 *source, int sourceWidth, int sourceHeight, int sourceX0, int sourceY0, int sourceX1, int sourceY1, int sourcePitch, int colorKey, char flag) {
	int32 destinationRect[4];
	int32 sourceRect[4];

	if (colorKey < 0) {
		colorKey = -1;
	}

	sourceRect[0] = sourceX0;
	sourceRect[1] = sourceY0;
	sourceRect[2] = sourceX1;
	sourceRect[3] = sourceY1;
	destinationRect[0] = x0;
	destinationRect[1] = y0;
	destinationRect[2] = x1;
	destinationRect[3] = y1;

	return static_cast<HwDevice *>(destination)->blitMemory(destinationRect, source, sourceFormat, sourceWidth, sourceHeight, sourcePitch, sourceRect, colorKey, flag != 0);
}

bool ScreenMap::blitCopy(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	ScreenMap *map = static_cast<ScreenMap *>(destination);
	uint8 *buffer = static_cast<uint8 *>(source->getBuffer(1, -1));

	blitSurface(map->_backBufferSurface, map->_surfaceFormat, x0, y0, x1, y1, buffer, source->_width, source->_height, sourceX0, sourceY0, sourceX1, sourceY1, source->_pitch, -1, 1);
	source->unlock(0, -1);
	return true;
}

bool ScreenMap::blitColorKey(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	ScreenMap *map = static_cast<ScreenMap *>(destination);
	uint8 keyRed = (uint8)(int64)(source->_colorKey._r * 255.0f);
	uint8 keyGreen = (uint8)(int64)(source->_colorKey._g * 255.0f);
	uint8 keyBlue = (uint8)(int64)(source->_colorKey._b * 255.0f);
	int colorKey = (int)(((uint32)keyRed << 16) | ((uint32)keyGreen << 8) | keyBlue);
	uint8 *buffer = static_cast<uint8 *>(source->getBuffer(1, -1));

	blitSurface(map->_backBufferSurface, map->_surfaceFormat, x0, y0, x1, y1, buffer, source->_width, source->_height, sourceX0, sourceY0, sourceX1, sourceY1, source->_pitch, colorKey, 1);
	source->unlock(0, -1);
	return true;
}

Pixmap *RenderInterface::createPixmap(int type) {
	static const PixmapBlitFn screenMapBlitTable[4] = { ScreenMap::blitCopy, ScreenMap::blitColorKey, ScreenMap::blitCopy, ScreenMap::blitColorKey };

	if (type == 1) {
		ScreenMap *map = new ScreenMap(_api);

		map->reset(1);
		map->_backBufferSurface = nullptr;
		map->_display = _openedDisplay;
		map->_renderInterface = this;
		map->_blitTable = screenMapBlitTable;
		map->create(&_openedDisplay->_format, _openedDisplay->_width, _openedDisplay->_height, _openedDisplay->_pitch, nullptr, reinterpret_cast<uint8 *>(this), 1, 1, 0);

		void *surface = _openedDisplay->getObject(3);

		map->_backBufferSurface = surface;

		int32 surfaceWidth;
		int32 surfaceHeight;
		int32 surfacePitch;

		static_cast<HwDevice *>(surface)->getBackBufferInfo(&surfaceWidth, &surfaceHeight, &surfacePitch, map->_surfaceFormat);
		map->_renderInterface = this;
		map->_displayRelative = true;
		return map;
	}

	Pixmap *pixmap = new Pixmap(_api, (char)type, nullptr, 0, 0);

	pixmap->_renderInterface = this;
	return pixmap;
}

bool ScreenMap::resizeToDisplay(int displayWidth, int displayHeight, int displayPitch) {
	_width = displayWidth;
	_height = displayHeight;
	_pitch = displayPitch;
	return true;
}

void *ScreenMap::getBuffer(int frame, int flag) {
	return _display->lock(1);
}

bool ScreenMap::unlock(int frame, int flag) {
	_display->unlock(0);
	return true;
}

void *LegacyScreenMap::getBuffer(int frame, int flag) {
	return _display->lock(1);
}

bool LegacyScreenMap::unlock(int frame, int flag) {
	_display->unlock(0);
	return true;
}

bool RenderInterface::processVertices(E3dApi *api, HwScreenVertex **buffer, const float *viewMatrix, const float *vertices, int32 vertexCount) {
	if (!vertexCount) {
		return false;
	}

	DisplayDevice *device = api->_displayDevice;

	if (!*buffer) {
		*buffer = static_cast<HwScreenVertex *>(calloc((size_t)vertexCount + 8, sizeof(HwScreenVertex)));

		if (!*buffer) {
			api->_debugLog.showMessage("Error in vertex buffers!");
			return false;
		}
	}

	device->setTransform(kHwTransformView, viewMatrix);

	float combined[16];
	float intermediate[16];
	const float *world = device->_worldMatrix;
	const float *view = device->_viewMatrix;
	const float *projection = device->_projectionMatrix;

	for (int row = 0; row < 4; row++) {
		for (int column = 0; column < 4; column++) {
			float value = 0.0f;

			for (int k = 0; k < 4; k++) {
				value += world[row * 4 + k] * view[k * 4 + column];
			}

			intermediate[row * 4 + column] = value;
		}
	}

	for (int row = 0; row < 4; row++) {
		for (int column = 0; column < 4; column++) {
			float value = 0.0f;

			for (int k = 0; k < 4; k++) {
				value += intermediate[row * 4 + k] * projection[k * 4 + column];
			}

			combined[row * 4 + column] = value;
		}
	}

	HwScreenVertex *output = *buffer;

	for (int32 i = 0; i < vertexCount; i++) {
		float x = vertices[3 * i];
		float y = vertices[3 * i + 1];
		float z = vertices[3 * i + 2];
		float clipX = x * combined[0] + y * combined[4] + z * combined[8] + combined[12];
		float clipY = x * combined[1] + y * combined[5] + z * combined[9] + combined[13];
		float clipZ = x * combined[2] + y * combined[6] + z * combined[10] + combined[14];
		float clipW = x * combined[3] + y * combined[7] + z * combined[11] + combined[15];

		if (clipW == 0.0f) {
			warning("RenderInterface::processVertices(): vertex %d has a zero w", i);
			output[i].x = 0.0f;
			output[i].y = 0.0f;
			output[i].z = 0.0f;
			output[i].rhw = 0.0f;
			continue;
		}

		float inverse = 1.0f / clipW;

		output[i].x = (float)device->_viewportX + (clipX * inverse + 1.0f) * 0.5f * (float)device->_viewportWidth;
		output[i].y = (float)device->_viewportY + (1.0f - clipY * inverse) * 0.5f * (float)device->_viewportHeight;
		output[i].z = clipZ * inverse;
		output[i].rhw = inverse;
	}

	return true;
}

HwScreenVertex *RenderInterface::lockVertexBuffer(HwScreenVertex *buffer) {
	return buffer;
}

int RenderInterface::unlockVertexBuffer(HwScreenVertex *buffer) {
	return 0;
}

int RenderInterface::drawMeshFaces(Mesh *mesh, Material *material, int first, int count) {
	E3dApi *api = mesh->_api;
	RenderGlobals *globals = &api->_displayFramework._renderGlobals;
	RenderMesh *renderMesh = static_cast<RenderMesh *>(mesh);
	uint16 *faceVertexIndices = mesh->_faceVertexIndices;
	uint16 *faceNormalIndices = mesh->_faceNormalIndices;
	float *faceUvs = mesh->_faceUvs;
	uint32 lighting = (~api->_currentScene->_flags >> 10) & 1;

	if ((material->_flagsD & 2) != 0 && !faceUvs) {
		int result = api->_debugLog.showMessage("DEL TUO SIGNORE! la mesh %s non ha mappatura e usa il materiale %s", mesh->_name, material->_name);

		material->_flagsD &= ~2u;
		return result;
	}

	Texture *texture = material->_texture;
	const uint8 *normalIndexBytes = reinterpret_cast<const uint8 *>(faceNormalIndices) + first;
	float *uvPointer = faceUvs ? &faceUvs[first] : nullptr;
	bool textured = (material->_flagsD & 2) != 0 && texture;

	if (texture && texture->_subTextures) {
		material->applyRenderStates(2);
	} else {
		material->applyRenderStates(-1);
	}

	HwVertex *vertexBuffer = globals->vertexBuffer;

	globals->vertexWriteIndex = 0;

	float red = material->_diffuse._r * api->_sceneMasterColor->_r * 255.0f;
	float green = api->_sceneMasterColor->_g * material->_diffuse._g * 255.0f;
	float blue = api->_sceneMasterColor->_b * material->_diffuse._b * 255.0f;
	float alphaValue = api->_sceneMasterColor->_a * material->_opacity * 255.0f;

	if (alphaValue < 0.0f) {
		alphaValue = 0.0f;
	}

	if (alphaValue > 255.0f) {
		alphaValue = 255.0f;
	}

	if (red < 0.0f) {
		red = 0.0f;
	}

	if (red > 255.0f) {
		red = 255.0f;
	}

	if (green < 0.0f) {
		green = 0.0f;
	}

	if (green > 255.0f) {
		green = 255.0f;
	}

	if (blue < 0.0f) {
		blue = 0.0f;
	}

	if (blue > 255.0f) {
		blue = 255.0f;
	}

	int64 alpha = (int64)alphaValue;
	float sine = 0.0f;
	float cosine = 0.0f;

	if (texture && (texture->_flags & 0x80000) != 0) {
		float scaledRotation = (float)((double)texture->_rotationAngle * 3.141592653589793);
		double radians = (double)(float)((double)scaledRotation * 0.005555555555555556);

		sine = (float)sin(radians);
		cosine = (float)cos(radians);
	}

	if ((material->_flagsB & 0x400) != 0) {
		float fade = 0.0f;
		float depth = (&mesh->_maxZ._x)[mesh->_currentPass];
		float nearDistance = material->_distanceNear;
		float farDistance = material->_distanceFar;

		if (depth > nearDistance) {
			if (depth < farDistance) {
				fade = (farDistance - depth) / (farDistance - nearDistance);
			}
		} else {
			fade = 1.0f;
		}

		alpha = (int64)(fade * material->_opacity * 255.0f);
	}

	uint32 alphaShifted = (uint32)alpha << 8;
	uint32 constantColor = (uint32)(int64)blue | ((((uint32)(int64)green) | (((alphaShifted | (uint32)(int64)red) << 8))) << 8);
	bool spriteQuad = (mesh->_flags & 0x40000) != 0 && mesh->_attachment && static_cast<MeshSprite *>(mesh->_attachment)->_useUvRect;
	HwScreenVertex spriteVertices[5];
	HwScreenVertex *projected;

	if (!spriteQuad) {
		projected = RenderInterface::lockVertexBuffer(renderMesh->_vertexBuffer);
	} else {
		const float *meshVertices = mesh->_vertices;

		for (int i = 0; i < 5; i++) {
			if (i < mesh->_vertexCount) {
				spriteVertices[i].x = api->_windowWidth * meshVertices[3 * i];
				spriteVertices[i].y = api->_windowHeight * meshVertices[3 * i + 1];
			} else {
				warning("RenderInterface::drawMeshFaces(): sprite quad reads past the vertices");
				spriteVertices[i].x = 0.0f;
				spriteVertices[i].y = 0.0f;
			}

			spriteVertices[i].z = 0.97735202f;
			spriteVertices[i].rhw = 0.0028827901f;
		}

		projected = spriteVertices;
	}

	if (count > 0) {
		const uint8 *indexBytes = normalIndexBytes;
		ptrdiff_t vertexDelta = reinterpret_cast<const uint8 *>(faceVertexIndices) - reinterpret_cast<const uint8 *>(faceNormalIndices);

		for (int triangle = 0; triangle < count; triangle++) {
			int32 slot = 3 * (triangle + 1);

			globals->vertexWriteIndex = slot;

			if (slot + 3 > globals->vertexCapacity) {
				warning("RenderInterface::drawMeshFaces(): vertex buffer too small");
				break;
			}

			HwVertex *target = &vertexBuffer[slot];
			const uint8 *normalPointer = indexBytes;
			float *uv = uvPointer;

			for (int corner = 0; corner < 3; corner++) {
				uint16 vertexIndex = *reinterpret_cast<const uint16 *>(normalPointer + vertexDelta);
				uint16 normalIndex = *reinterpret_cast<const uint16 *>(normalPointer);
				const HwScreenVertex *screen = &projected[vertexIndex];
				float *accumulators = mesh->_lightAccumulators;

				target->x = screen->x;
				target->y = screen->y;
				target->z = screen->z;
				target->rhw = screen->rhw;

				if (lighting && material->_flagsC && accumulators) {
					int64 lightRed = (int64)(red * accumulators[4 * normalIndex]);
					int64 lightGreen = (int64)(green * accumulators[4 * normalIndex + 1]);
					int64 lightBlue = (int64)(blue * accumulators[4 * normalIndex + 2]);

					target->diffuse = (uint32)lightBlue | ((((uint32)lightGreen) | ((alphaShifted | (uint32)lightRed) << 8)) << 8);
				} else {
					target->diffuse = constantColor;
				}

				if (textured) {
					if ((texture->_flags & 0x20000) != 0) {
						const float *normals = &mesh->_viewNormals[4 * normalIndex];

						target->u = (normals[1] * texture->_uScale + 1.0f) * 0.5f;
						target->v = (1.0f - normals[2] * texture->_vScale) * 0.5f;
					} else {
						target->u = texture->_uScale * uv[0];
						target->v = uv[1] * texture->_vScale;
					}

					uint32 textureFlags = texture->_flags;

					if ((textureFlags & 0xC0000) != 0) {
						if ((textureFlags & 0x80000) != 0) {
							float offsetU = target->u - texture->_pivotU;
							float offsetV = target->v - texture->_pivotV;

							target->u = offsetU * cosine - offsetV * sine + texture->_pivotU;
							target->v = offsetV * cosine + offsetU * sine + texture->_pivotV;
						}

						if ((texture->_flags & 0x40000) != 0) {
							target->u = texture->_offsetU + target->u;
							target->v = texture->_offsetV + target->v;
						}
					}

					if (texture->_subTextures) {
						float frameU;
						float frameV;

						texture->_subTextures->getFrameInfo(&frameU, &frameV);
						target->u = texture->_subTextures->_uStep * target->u + frameU;
						target->v = texture->_subTextures->_vStep * target->v + frameV;
					}
				}

				if (uv) {
					uv += 2;
				}

				normalPointer += 2;
				target++;
			}

			uvPointer = uv;
			indexBytes += 6;
		}
	}

	if (!spriteQuad) {
		RenderInterface::unlockVertexBuffer(renderMesh->_vertexBuffer);
	}

	int result = api->_displayDevice->_renderDevice->drawPrimitive(kHwTriangleList, vertexBuffer, globals->vertexWriteIndex + 3, 1);

	if ((material->_flagsB & 0x20) != 0) {
		return invokeMaterialCallbacks(mesh, material, first, count);
	}

	return result;
}

int RenderInterface::drawParticleQuads(Mesh *mesh, Material *material, int first, int count) {
	E3dApi *api = mesh->_api;
	RenderGlobals *globals = &api->_displayFramework._renderGlobals;
	RenderMesh *renderMesh = static_cast<RenderMesh *>(mesh);
	RenderContext *current = RenderContext::getCurrent(api);
	Texture *texture = material->_texture;

	material->applyRenderStates(-1);

	HwVertex *vertexBuffer = globals->vertexBuffer;

	globals->vertexWriteIndex = 0;

	float red = material->_diffuse._r * api->_sceneMasterColor->_r * 255.0f;
	float green = api->_sceneMasterColor->_g * material->_diffuse._g * 255.0f;
	float blue = api->_sceneMasterColor->_b * material->_diffuse._b * 255.0f;
	float alphaValue = api->_sceneMasterColor->_a * material->_opacity * 255.0f;

	if (alphaValue < 0.0f) {
		alphaValue = 0.0f;
	}

	if (alphaValue > 255.0f) {
		alphaValue = 255.0f;
	}

	if (red < 0.0f) {
		red = 0.0f;
	}

	if (red > 255.0f) {
		red = 255.0f;
	}

	if (green < 0.0f) {
		green = 0.0f;
	}

	if (green > 255.0f) {
		green = 255.0f;
	}

	if (blue < 0.0f) {
		blue = 0.0f;
	}

	if (blue > 255.0f) {
		blue = 255.0f;
	}

	int32 alpha = (int32)(int64)alphaValue;

	if ((material->_flagsB & 0x400) != 0) {
		float fade = 0.0f;
		float depth = (&mesh->_maxZ._x)[mesh->_currentPass];
		float nearDistance = material->_distanceNear;
		float farDistance = material->_distanceFar;

		if (depth > nearDistance) {
			if (depth < farDistance) {
				fade = (farDistance - depth) / (farDistance - nearDistance);
			}
		} else {
			fade = 1.0f;
		}

		alpha = (int32)(int64)(fade * material->_opacity * 255.0f);
	}

	const int firstIndices[3] = { 0, 1, 2 };
	const int secondIndices[3] = { 0, 2, 3 };
	float halfWidth = material->_particleParamA * current->_projScaleX * current->_farDepth;
	float negativeHeight = -(material->_particleParamB * current->_projScaleY * current->_farDepth);
	float uvFirst[6] = { 9.999999747378752e-05f, 9.999999747378752e-05f, 9.999999747378752e-05f, 0.9998999834060669f, 0.9998999834060669f, 0.9998999834060669f };
	float uvSecond[6] = { 9.999999747378752e-05f, 9.999999747378752e-05f, 0.9998999834060669f, 0.9998999834060669f, 0.9998999834060669f, 9.999999747378752e-05f };

	if (texture) {
		uint32 textureFlags = texture->_flags;

		if ((textureFlags & 0xC0000) != 0) {
			float scaledRotation = (float)((double)texture->_rotationAngle * 3.141592653589793);
			double radians = (double)(float)((double)scaledRotation * 0.005555555555555556);
			float sine = (float)sin(radians);
			double cosine = cos(radians);

			for (int i = 0; i < 6; i++) {
				float *pair = i < 3 ? &uvFirst[2 * i] : &uvSecond[2 * (i - 3)];

				if ((textureFlags & 0x80000) != 0) {
					float offsetU = pair[0] - texture->_pivotU;
					float offsetV = pair[1] - texture->_pivotV;
					float cosineU = (float)((double)offsetU * cosine);
					float cosineV = (float)((double)offsetV * cosine);

					pair[0] = cosineU - offsetV * sine + texture->_pivotU;
					pair[1] = cosineV + offsetU * sine + texture->_pivotV;
				}

				if ((textureFlags & 0x40000) != 0) {
					pair[0] = texture->_offsetU + pair[0];
					pair[1] = texture->_offsetV + pair[1];
				}
			}
		}
	}

	HwScreenVertex *projected = RenderInterface::lockVertexBuffer(renderMesh->_vertexBuffer);
	int32 slot = 0;

	for (int32 i = 0; i < mesh->_vertexCount; i++) {
		float *accumulators = &mesh->_lightAccumulators[4 * i];
		int64 lightRed = (int64)(red * accumulators[0]);
		int64 lightGreen = (int64)(green * accumulators[1]);
		int64 lightBlue = (int64)(blue * accumulators[2]);
		uint32 color = (uint32)lightBlue | ((((uint32)lightGreen) | ((((uint32)alpha << 8) | (uint32)lightRed) << 8)) << 8);
		float size = accumulators[3] * projected[i].rhw;
		float deltaX = size * halfWidth;
		float deltaY = size * negativeHeight;
		float corners[4][4];

		corners[0][0] = projected[i].x - deltaX;
		corners[0][1] = projected[i].y - deltaY;
		corners[1][0] = corners[0][0];
		corners[1][1] = deltaY + projected[i].y;
		corners[2][0] = deltaX + projected[i].x;
		corners[2][1] = corners[1][1];
		corners[3][0] = corners[2][0];
		corners[3][1] = corners[0][1];

		for (int corner = 0; corner < 4; corner++) {
			corners[corner][2] = projected[i].z;
			corners[corner][3] = projected[i].rhw;
		}

		if (slot + 9 > globals->vertexCapacity) {
			warning("RenderInterface::drawParticleQuads(): vertex buffer too small");
			break;
		}

		slot += 3;

		for (int corner = 0; corner < 3; corner++) {
			HwVertex *target = &vertexBuffer[slot + corner];
			const float *source = corners[firstIndices[corner]];

			target->x = source[0];
			target->y = source[1];
			target->z = source[2];
			target->rhw = source[3];
			target->u = uvFirst[2 * corner];
			target->v = uvFirst[2 * corner + 1];
			target->diffuse = color;
		}

		slot += 3;

		for (int corner = 0; corner < 3; corner++) {
			HwVertex *target = &vertexBuffer[slot + corner];
			const float *source = corners[secondIndices[corner]];

			target->x = source[0];
			target->y = source[1];
			target->z = source[2];
			target->rhw = source[3];
			target->u = uvSecond[2 * corner];
			target->v = uvSecond[2 * corner + 1];
			target->diffuse = color;
		}

		globals->vertexWriteIndex = slot;
	}

	RenderInterface::unlockVertexBuffer(renderMesh->_vertexBuffer);

	int result = api->_displayDevice->_renderDevice->drawPrimitive(kHwTriangleList, vertexBuffer, globals->vertexWriteIndex + 3, 1);

	if ((material->_flagsB & 0x20) != 0) {
		return invokeMaterialCallbacks(mesh, material, first, count);
	}

	return result;
}

} // End of namespace E3d
} // End of namespace ZeroComico
