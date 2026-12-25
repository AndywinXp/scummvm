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

namespace {

const uint32 kRenderInterfaceKind = 1629705848;
const int32 kInvalidArgument = -2147024809;

uint32 floatBits(float value) {
	uint32 bits;

	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

TextureEffect *findTextureEffect(E3dApi *api, int index) {
	int32 count = api->textureEffects.count;

	if (!count) {
		return nullptr;
	}

	int32 position = index % count;

	if (position < 0) {
		::warning("findTextureEffect(): negative effect index");
		return nullptr;
	}

	if (api->textureEffects.indexTable) {
		return static_cast<TextureEffect *>(api->textureEffects.indexTable[position]);
	}

	TextureEffect *effect = static_cast<TextureEffect *>(api->textureEffects.head);

	for (int32 i = 0; effect && i != position; i++) {
		effect = static_cast<TextureEffect *>(effect->nextLink);
	}

	return effect;
}

void callTextureEffect(E3dApi *api, Texture *texture, int argument) {
	TextureEffect *effect = findTextureEffect(api, texture->userEffectIndex);

	if (!effect) {
		::warning("callTextureEffect(): texture %s has no effect", texture->name);
		return;
	}

	effect->callback(texture, argument);
}

void freeObjectList(ObjectList *list) {
	if (list->indexTable) {
		free(list->indexTable);
		list->indexTable = nullptr;
	}

	list->head = nullptr;
	list->tail = nullptr;
	list->count = 0;
	list->indexCapacity = 0;
}

} // End of anonymous namespace

RenderInterface::~RenderInterface() {
	context.release();

	if ((context.format.flags & 1) != 0 && context.format.palette) {
		free(context.format.palette);
		context.format.palette = nullptr;
	}
}

Texture *RenderTexture::clone(int flag) {
	RenderTexture *result = new RenderTexture();

	result->api = api;
	memcpy(result->name, name, sizeof(name));
	result->tag = tag;
	result->prevLink = prevLink;
	result->nextLink = nextLink;
	result->flags = flags;
	result->path = path;
	result->width = width;
	result->height = height;
	result->pitch = pitch;
	result->color = color;
	result->offsetU = offsetU;
	result->offsetIncU = offsetIncU;
	result->offsetV = offsetV;
	result->offsetIncV = offsetIncV;
	result->rotationAngle = rotationAngle;
	result->pivotU = pivotU;
	result->pivotV = pivotV;
	result->rotationInc = rotationInc;
	result->colorKeyLow = colorKeyLow;
	result->colorKeyHigh = colorKeyHigh;
	result->pixelFormat = pixelFormat;
	result->pixmap = pixmap;
	result->alphaCompare = alphaCompare;
	result->userEffectState = userEffectState;
	result->userEffectIndex = userEffectIndex;
	memcpy(result->userEffectArgs, userEffectArgs, sizeof(userEffectArgs));
	result->subTextures = subTextures;
	result->sharedTexture = sharedTexture;
	result->userData = userData;
	result->minFilter = minFilter;
	result->magFilter = magFilter;
	result->field128 = field128;
	result->field12C = field12C;
	result->addressMode = addressMode;

	for (int i = 0; i < 6; i++) {
		result->stageOps[i] = stageOps[i];
	}

	result->uScale = uScale;
	result->vScale = vScale;
	result->pixmap = nullptr;
	result->subTextures = nullptr;
	result->userData = nullptr;
	result->surface = nullptr;
	result->pitch = 0;
	return result;
}

void *RenderTexture::lock(int flag) {
	return api->displayFramework.lockSurface(static_cast<HwTexture *>(surface), flag);
}

void RenderTexture::unlock(int flag) {
	api->displayFramework.unlockSurface(static_cast<HwTexture *>(surface));
}

void RenderTexture::release() {
	Texture::release();

	if ((flags & 0x2000) != 0) {
		if (api->verboseLogging) {
			api->debugLog.error("dx_i: TextureClone Destroy %s", name);
		}

		surface = nullptr;
		return;
	}

	if (surface) {
		delete static_cast<HwTexture *>(surface);
	}

	ObjectList *list = &api->textures;

	if (nextLink) {
		if (prevLink) {
			prevLink->nextLink = nextLink;
			nextLink->prevLink = prevLink;
		} else {
			list->head = nextLink;
			nextLink->prevLink = nullptr;
		}

		list->count--;
	} else if (!prevLink) {
		list->tail = nullptr;
		list->head = nullptr;
		list->count = 0;
	} else {
		prevLink->nextLink = nullptr;
		list->tail = prevLink;
		list->count--;
	}

	api->textureMemoryUsed -= width * height * pixelFormat.bytesPerPixel;

	if (api->verboseLogging) {
		api->debugLog.error("Detroy Texture %s(%d), %d", name, width * height * pixelFormat.bytesPerPixel, api->textureMemoryUsed);
	}

	surface = nullptr;
}

int RenderTexture::applyColorKey() {
	uint32 low = (uint32)(((int64)colorKeyLow.b) | ((((int64)colorKeyLow.g) | ((uint32)(int64)colorKeyLow.r << 8)) << 8));
	uint32 high = (uint32)(((int64)colorKeyHigh.b) | ((((int64)colorKeyHigh.g) | ((uint32)(int64)colorKeyHigh.r << 8)) << 8));

	static_cast<HwTexture *>(surface)->setColorKey(low, high);
	return 0;
}

int RenderTexture::createSurface(const uint32 *descriptor, int flag) {
	surface = api->displayFramework.createTextureSurface(width, height, descriptor, flag);

	if (surface) {
		return 1;
	}

	return api->debugLog.error("DX:Error Creating Texture Surface");
}

RenderTexture::RenderTexture() {
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	colorKeyLow.b = 0.0f;
	colorKeyLow.g = 0.0f;
	colorKeyLow.r = 0.0f;
	colorKeyHigh.b = 0.0f;
	colorKeyHigh.g = 0.0f;
	colorKeyHigh.r = 0.0f;
	pixelFormat.flags = 0;
	pixelFormat.palette = nullptr;
	width = 0;
	height = 0;
	pitch = 0;
	color.r = 1.0f;
	flags = 0;
	color.b = 1.0f;
	color.g = 1.0f;
	color.a = 1.0f;
	vScale = 1.0f;
	uScale = 1.0f;
	userEffectIndex = 0;
	userData = nullptr;
	userEffectState = 1;
	userEffectArgs[0] = 0;
	path = nullptr;
	offsetU = 0.0f;
	offsetIncU = 0.0f;
	offsetV = 0.0f;
	offsetIncV = 0.0f;
	rotationAngle = 0.0f;
	pivotU = 0.0f;
	pivotV = 0.0f;
	rotationInc = 0.0f;
	pixmap = nullptr;
	subTextures = nullptr;
	sharedTexture = nullptr;
	alphaCompare = -1.0f;
	surface = nullptr;
	magFilter = 0;
	minFilter = 0;
	field128 = 0;
	field12C = 0;
	addressMode = 0;
	stageOps[0] = 4;
	stageOps[1] = 2;
	stageOps[2] = 0;
	stageOps[3] = 4;
	stageOps[4] = 2;
	stageOps[5] = 1;
}

int RenderTexture::writePixels(uint8 *source, int sourceWidth, int sourceHeight, uint8 *sourceFormat, int sourcePitch) {
	char *buffer = static_cast<char *>(lock(0));

	api->pixelFormats.convert(source, sourceWidth, sourceHeight, reinterpret_cast<PixelFormat *>(sourceFormat), sourcePitch, buffer, width, height, &pixelFormat, pitch, 0);
	unlock(0);
	return 0;
}

int RenderTexture::readPixels(char *destination, int destinationWidth, int destinationHeight, uint8 *destinationFormat, int destinationPitch) {
	uint8 *buffer = static_cast<uint8 *>(lock(1));

	api->pixelFormats.convert(buffer, width, height, &pixelFormat, pitch, destination, destinationWidth, destinationHeight, reinterpret_cast<PixelFormat *>(destinationFormat), destinationPitch, 0);
	unlock(0);
	return 0;
}

RenderMaterial::RenderMaterial() {
	for (int i = 0; i < 768; i++) {
		colorTable[i] = 0.0f;
	}

	for (int i = 0; i < 17; i++) {
		surfaceMaterial[i] = 0.0f;
	}

	shadeMode = 0;
	blendEnable = 0;
	fieldDC = 1;
	zWrite = 1;
	zFunc = 1;
	blendDst = 1;
	blendSrc = 2;
}

int RenderMaterial::release() {
	if (texture) {
		Texture *oldTexture = texture;

		oldTexture->release();

		if ((oldTexture->pixelFormat.flags & 1) != 0 && oldTexture->pixelFormat.palette) {
			free(oldTexture->pixelFormat.palette);
			oldTexture->pixelFormat.palette = nullptr;
		}

		delete oldTexture;
		texture = nullptr;
	}

	return Material::release();
}

int RenderMaterial::buildColorTable() {
	makeColorTable();
	return 1;
}

RenderInterface::RenderInterface(E3dApi *apiPointer, const char *optionText)
	: context(apiPointer) {
	api = apiPointer;
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	fieldA8 = 0;
	fieldAC = 0;
	currentCamera = nullptr;
	flags = 0;
	display = nullptr;
	animatedTextures = nullptr;
	kind = kRenderInterfaceKind;

	int32 number = api->displayFramework.renderGlobals.renderInterfaceCount++;

	Common::sprintf_s(name, "RI:DirectX7,%d", number);
	fieldB0 = 0;
	fieldB4 = 0;
	deviceIndex = 0;

	for (int i = 0; i < 16; i++) {
		worldMatrix[i] = 0.0f;
	}

	worldMatrix[15] = 1.0f;
	worldMatrix[10] = 1.0f;
	worldMatrix[5] = 1.0f;
	worldMatrix[0] = 1.0f;

	if (optionText) {
		context.parseOptions(optionText);
	} else {
		context.parseOptions("zbuffer doublebuffer");
	}
}

int RenderInterface::queryVideoMemory(int *total, int *available, int flag) {
	HwDevice *device = api->displayDevice->renderDevice;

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
	RenderGlobals *globals = &api->displayFramework.renderGlobals;

	if (api->verboseLogging) {
		api->debugLog.error("dx_: Preparing!");
	}

	if ((scene->flags & 0x200) != 0) {
		setState(8, 0, 1, 0, 0);
	}

	int32 maxVertices = 0;
	int32 maxFaces = 0;

	globals->vertexCapacity = 0;
	globals->triangleCapacity = 0;

	for (ObjectNode *node = scene->meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);

		if (maxVertices < mesh->vertexCount) {
			maxVertices = mesh->vertexCount;
			globals->vertexCapacity = maxVertices;
		}

		if (maxFaces < mesh->faceCount) {
			maxFaces = mesh->faceCount;
			globals->triangleCapacity = maxFaces;
		}
	}

	globals->vertexCapacity = 6 * maxFaces;

	if (globals->vertexBuffer) {
		free(globals->vertexBuffer);
	}

	globals->vertexBuffer = static_cast<HwVertex *>(malloc(sizeof(HwVertex) * (size_t)globals->vertexCapacity));

	if (!globals->vertexBuffer) {
		return api->debugLog.error("Error Allocating VertexBuffer DATA");
	}

	memset(globals->vertexBuffer, 0, sizeof(HwVertex) * (size_t)globals->vertexCapacity);

	if (globals->vertexBufferS) {
		free(globals->vertexBufferS);
	}

	globals->vertexBufferS = static_cast<uint8 *>(malloc(36 * (size_t)globals->vertexCapacity));

	if (!globals->vertexBufferS) {
		return api->debugLog.error("Error Allocating VertexBuffer_S DATA");
	}

	memset(globals->vertexBufferS, 0, 36 * (size_t)globals->vertexCapacity);

	if (globals->triangleBuffer) {
		free(globals->triangleBuffer);
	}

	globals->triangleBuffer = static_cast<uint8 *>(malloc(6 * (size_t)globals->triangleCapacity));

	if (!globals->triangleBuffer) {
		return api->debugLog.error("Error Allocating TriangleBuffer DATA");
	}

	memset(globals->triangleBuffer, 0, 6 * (size_t)globals->triangleCapacity);

	if (api->verboseLogging) {
		api->debugLog.error("dx_: Prepared!");
	}

	if (api->displayDevice) {
		context.queryCaps(api->displayDevice->renderDevice);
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
	RenderGlobals *globals = &api->displayFramework.renderGlobals;

	fillSequence(globals->vertexPointerTable, globals->triangleScratchVertices, 3, 32);
	fillSequence(globals->vertexPointerTableS, globals->triangleScratchVerticesS, 3, 36);
	globals->lastRenderInterface = this;

	if (currentCamera) {
		context.invFarDepth = currentCamera->invFarDepth;
		context.projScaleX = currentCamera->invFarDepth * currentCamera->focal;
		context.projScaleY = currentCamera->focalAspect * context.invFarDepth;
		context.invProjScaleX = (float)(1.0 / (double)context.projScaleX);
		context.invProjScaleY = (float)(1.0 / (double)context.projScaleY);
		context.farDepth = currentCamera->farDepth;
	}

	context.centerX = api->viewport.centerX;
	context.centerY = api->viewport.centerY;

	HwDevice *device = api->displayDevice->renderDevice;

	if (!device->isReady()) {
		return 1;
	}

	context.setViewport(api->viewport.x0, api->viewport.y0, api->viewport.x1, api->viewport.y1);

	if ((flags & 4) == 0) {
		beginFrame();
	}

	RenderContext *savedContext = RenderContext::getCurrent(api);

	RenderContext::setCurrent(api, &context);

	if ((scene->flags & 0x1000) != 0) {
		device->setRenderState(kHwStateAntialias, 2);
	} else {
		device->setRenderState(kHwStateAntialias, 0);
	}

	device->beginScene();

	Camera *camera = currentCamera;

	if (camera && (camera->flags & 0x200) != 0 && (context.rasterCaps & 0x100) != 0) {
		uint32 color = ((uint32)(int64)(camera->fogColor.b * 255.0)) | ((((uint32)(int64)(camera->fogColor.g * 255.0)) | ((uint32)(int64)(camera->fogColor.r * 255.0) << 8)) << 8);

		setFog(device, floatBits(camera->fogStart), floatBits(camera->fogEnd), 0x3F28F5C3, color, 3);
	}

	device->setRenderState(kHwStateClipping, 1);
	device->setRenderState(kHwStateLighting, 0);
	device->setRenderState(kHwStateExtents, 0);
	device->setRenderState(kHwStateCullMode, 2);
	device->setRenderState(kHwStateSpecularEnable, 0);
	api->displayDevice->depthKind = 1;
	device->setRenderState(kHwStateZEnable, 1);
	device->setRenderState(kHwStateZWriteEnable, 1);
	device->setRenderState(kHwStateZFunc, 4);
	device->setRenderState(kHwStateZEnable, api->displayDevice->depthKind);
	RenderInterfaceBase::renderingPipeline(scene);
	device->endScene();

	if ((flags & 4) == 0) {
		slot19();
	}

	if ((flags & 4) == 0) {
		present(0);
	}

	RenderContext::setCurrent(api, savedContext);
	return 1;
}

void RenderMaterial::makeColorTable() {
	if (api->verboseLogging) {
		api->debugLog.error("sono nella Makecolortable di dx_");
	}

	double level = (double)specularLevel * 0.01;
	float power = specularPower;
	float angle = 90.0f;
	float levelLimit = (float)level;

	if (power == 0.0f) {
		power = 1.0f;
	}

	if (level > 1.0) {
		levelLimit = 1.0f;
	}

	for (int i = 0; i < 256; i++) {
		double cosine = cos((double)angle * 3.141592653589793 * 0.005555555555555556);
		float lambert = (float)cosine;
		double specularTerm = pow(cosine, (double)power) * (double)levelLimit;
		double red = specularTerm * (double)specular.r + (double)lambert * (double)diffuse.r + (double)ambient.r;
		double green = specularTerm * (double)specular.g + (double)lambert * (double)diffuse.g + (double)ambient.g;
		double blue = specularTerm * (double)specular.b + (double)lambert * (double)diffuse.b + (double)ambient.b;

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

		colorTable[3 * i] = (float)(red * 255.0);
		colorTable[3 * i + 1] = (float)(green * 255.0);
		colorTable[3 * i + 2] = (float)(blue * 255.0);
		angle = (float)((double)angle - 0.3515625);
	}
}

RenderTexture *RenderMaterial::createTexture(const char *textureName, const char *texturePath) {
	RenderTexture *result = new RenderTexture();

	result->api = api;
	Common::strlcpy(result->name, textureName, sizeof(result->name));
	result->path = texturePath;
	return result;
}

Material *RenderInterface::createMaterial() {
	RenderMaterial *result = new RenderMaterial();

	result->api = api;
	return result;
}

Mesh *RenderInterface::createMesh() {
	RenderMesh *result = new RenderMesh();

	result->api = api;
	return result;
}

Camera *RenderInterface::createCamera() {
	RenderCamera *result = new RenderCamera();

	result->api = api;
	return result;
}

int RenderInterface::endDefineMaterials(Scene *scene) {
	RenderGlobals *globals = &api->displayFramework.renderGlobals;

	if (api->progressCounter) {
		++*api->progressCounter;
	}

	globals->materialDefineInterface = this;
	RenderContext::setCurrent(api, &context);

	RenderContext *current = RenderContext::getCurrent(api);
	int fieldValue = api->displayDevice->field100 - 1;

	current->fieldB4 = fieldValue;

	if (fieldValue < 0) {
		api->debugLog.fatalError("This Device does not have texture capabilities!!!!");
	}

	if (current->fieldB4 > 0) {
		api->debugLog.error("This Device has MultiTexture Capabilities! %d", current->fieldB4);
	}

	if (!context.texelFormats) {
		context.queryTexelFormats();
	}

	for (ObjectNode *node = materials.head; node; node = node->nextLink) {
		RenderMaterial *material = static_cast<RenderMaterial *>(node);

		if (api->verboseLogging) {
			api->debugLog.error("dx_Working on: %s .%d %d...............", material->name, material->flagsD, material->flagsC);
		}

		if (!defineMaterial(this, scene, material)) {
			return 0;
		}

		if (api->verboseLogging) {
			api->debugLog.error("ok fine loop... %s", material->name);
		}
	}

	RenderContext::setCurrent(api, current);
	api->debugLog.error("dx_: %s EndDefineMaterials(), Textures: %d bytes", scene->name, api->textureMemoryUsed);
	return 1;
}

RenderTexture *RenderInterface::findTexture(const char *textureName) {
	for (ObjectNode *node = api->textures.head; node; node = node->nextLink) {
		if (!scumm_stricmp(textureName, node->name)) {
			return static_cast<RenderTexture *>(node);
		}
	}

	return nullptr;
}

int RenderInterface::initTexture(Scene *scene, RenderMaterial *material, RenderTexture *texture) {
	RenderGlobals *globals = &api->displayFramework.renderGlobals;
	DisplayDevice *device = api->displayDevice;
	TexelFormat texel;
	int32 width = 0;
	int32 height = 0;
	int32 requestedWidth;
	int32 requestedHeight;
	bool notFound = false;

	if (api->progressCounter) {
		++*api->progressCounter;
	}

	memset(&texel, 0, sizeof(texel));
	texel.format.flags = 0;
	texel.format.palette = nullptr;

	RenderContext *current = RenderContext::getCurrent(api);

	if (api->verboseLogging) {
		api->debugLog.error("DX:Initialize Single Texture named %s", texture->name);
	}

	int textureFlags = (uint8)texture->flags;
	char formatFlags = 2;

	texture->magFilter = 1;
	texture->minFilter = 1;
	texture->field12C = 1;
	texture->field128 = 2;
	texture->stageOps[0] = 4;
	texture->addressMode = 0;

	switch (textureFlags) {
	case 1:
		texture->stageOps[0] = 4;
		texture->stageOps[1] = 2;
		texture->stageOps[2] = 0;
		break;

	case 2:
		texture->color.a = 0.5f;
		material->opacity = 0.5f;
		texture->stageOps[0] = 12;
		texture->stageOps[1] = 2;
		texture->stageOps[2] = 0;
		break;

	case 8:
		texture->stageOps[0] = 7;
		texture->stageOps[1] = 2;
		texture->stageOps[2] = 0;
		break;

	case 64:
		texture->color.a = 1.0f;
		material->opacity = 1.0f;
		material->opacity = texture->color.a;
		texture->stageOps[0] = 12;
		texture->stageOps[1] = 2;
		texture->stageOps[2] = 0;

		if (api->verboseLogging) {
			api->debugLog.error("DX:texture has alpha blending effect");
		}

		break;

	case 32:
		material->opacity = texture->color.a;
		texture->stageOps[0] = 12;
		texture->stageOps[1] = 2;
		texture->stageOps[2] = 0;

		if (api->verboseLogging) {
			api->debugLog.error("DX:texture has alpha blending effect");
		}

		break;

	default:
		break;
	}

	texture->stageOps[3] = 4;
	texture->stageOps[4] = 2;
	texture->stageOps[5] = 0;

	if ((texture->flags & 0x18000) != 0 && api->verboseLogging) {
		api->debugLog.error("DX:texture has alpha channel");
	}

	if ((texture->flags & 0x8000) != 0) {
		formatFlags = 6;
	}

	if ((texture->flags & 0x10000) != 0) {
		formatFlags |= 8;
	}

	if ((texture->flags & 0x800) != 0) {
		formatFlags = (char)((uint8)formatFlags | 0x80);
	}

	current->chooseTexelFormat(formatFlags, &texel);

	if (api->verboseLogging) {
		api->debugLog.error("DX:texture has %dbit pf", texel.format.bitsPerPixel);
	}

	api->pixelFormats.setConvertFlag(texel.channelTables);
	api->paths.changeDirectory(texture->path);

	RenderTexture *existing = nullptr;

	for (ObjectNode *node = api->textures.head; node; node = node->nextLink) {
		if (!scumm_stricmp(texture->name, node->name)) {
			existing = static_cast<RenderTexture *>(node);
			break;
		}
	}

	if (api->verboseLogging) {
		const char *texturePath = texture->path;

		if (!texturePath) {
			texturePath = "???";
		}

		api->debugLog.error("DX:texture loading %s on path %s cd: %s", texture->name, texturePath, api->paths.getCurrentDirectory());
	}

	if (texture->name[0] == 42) {
		if (!texture->width || !texture->height) {
			int result = api->debugLog.error("DX6:Error: Image %s needs a size!", texture->name);

			if ((texel.format.flags & 1) != 0 && texel.format.palette) {
				free(texel.format.palette);
			}

			return result;
		}

		width = texture->width;
		height = texture->height;
	} else if (!existing && !ImageLoader::probe(api, texture->name, &width, &height, nullptr)) {
		notFound = true;
	}

	if (texture->width) {
		requestedWidth = texture->width;
		width = requestedWidth;
	} else {
		requestedWidth = width;
	}

	if (texture->height) {
		requestedHeight = texture->height;
		height = requestedHeight;
	} else {
		requestedHeight = height;
	}

	texture->width = 1;

	if (requestedWidth > 1) {
		int32 doubled;

		do {
			doubled = 2 * texture->width;
			texture->width = doubled;
		} while (requestedWidth > doubled);
	}

	texture->height = 1;

	if (requestedHeight > 1) {
		int32 doubled;

		do {
			doubled = 2 * texture->height;
			texture->height = doubled;
		} while (requestedHeight > doubled);
	}

	if ((current->fieldB0 & 0x20) != 0) {
		int32 squareWidth = texture->width;
		int32 squareHeight = texture->height;

		if (squareWidth <= squareHeight) {
			texture->width = squareHeight;
		} else {
			texture->height = squareWidth;
		}
	}

	int32 widthLimit = globals->textureWidthLimit;
	int32 maxWidth = device->maxTextureWidth;
	int32 maxHeight = device->maxTextureHeight;
	int32 minWidth = device->minTextureWidth;
	int32 minHeight = device->minTextureHeight;

	if (globals->textureWidthLimit > 0) {
		if (globals->textureWidthLimit > maxWidth) {
			widthLimit = device->maxTextureWidth;
			globals->textureWidthLimit = widthLimit;
		}

		if (widthLimit < minWidth) {
			widthLimit = minWidth;
			globals->textureWidthLimit = minWidth;
		}

		if (texture->width > widthLimit) {
			texture->width = widthLimit;
		}
	} else if (texture->width > maxWidth) {
		texture->width = maxWidth;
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

		if (texture->height > heightLimit) {
			texture->height = heightLimit;
		}
	} else if (texture->height > maxHeight) {
		texture->height = maxHeight;
	}

	if (texture->width < minWidth) {
		texture->width = minWidth;
	}

	if (texture->height < minHeight) {
		texture->height = minHeight;
	}

	if (api->verboseLogging) {
		api->debugLog.error("DX:Texture size %d %d / min: %d %d max: %d %d", texture->width, texture->height, minWidth, minHeight, maxWidth, maxHeight);
	}

	if (!existing || existing == texture || (texture->surface && (texture->flags & 0x2000) != 0)) {
		HwTexture *surface = static_cast<HwTexture *>(texture->surface);
		bool created = false;

		if (!surface || (texture->flags & 0x2000) != 0) {
			created = true;

			if (!texture->createSurface(texel.rawFormat, 0)) {
				api->debugLog.fatalError("DX:Error Creating Texture Surface");
			}

			texture->pixelFormat = texel.format;
			texture->flags &= ~0x2000u;

			if (api->verboseLogging) {
				api->debugLog.error("DX:Texture Surface Created");
			}
		} else {
			int surfaceWidth = 0;
			int surfaceHeight = 0;

			if (!api->displayFramework.getSurfaceDesc(surface, nullptr, &surfaceWidth, &surfaceHeight, &texture->pitch, nullptr)) {
				if ((texel.format.flags & 1) != 0 && texel.format.palette) {
					free(texel.format.palette);
				}

				return 0;
			}

			PixelFormat &wanted = texel.format;
			PixelFormat &present = texture->pixelFormat;
			bool sameFormat = wanted.flags == present.flags && wanted.bitsPerPixel == present.bitsPerPixel && wanted.bytesPerPixel == present.bytesPerPixel;

			for (int i = 0; i < 4; i++) {
				if (wanted.bitCount[i] != present.bitCount[i] || wanted.mask[i] != present.mask[i] || wanted.shift[i] != present.shift[i]) {
					sameFormat = false;
				}
			}

			if (surfaceWidth != texture->width || surfaceHeight != texture->height || !sameFormat) {
				api->textureMemoryUsed -= surfaceHeight * surfaceWidth * texture->pixelFormat.bytesPerPixel;
				texture->release();
				texture->createSurface(texel.rawFormat, 0);
			}

			texture->pixelFormat = texel.format;

			if (api->verboseLogging) {
				api->debugLog.error("DX:Texture Surface RiCreated");
			}
		}

		if (!api->displayFramework.getSurfaceDesc(static_cast<HwTexture *>(texture->surface), nullptr, nullptr, nullptr, &texture->pitch, nullptr)) {
			if ((texel.format.flags & 1) != 0 && texel.format.palette) {
				free(texel.format.palette);
			}

			return 0;
		}

		const char *textureName = texture->name;

		if (texture->name[0] == 42) {
			uint8 *pixels = api->displayFramework.lockSurface(static_cast<HwTexture *>(texture->surface), 0);

			if (pixels) {
				for (int i = 0; i < texture->height; i++) {
					memset(pixels, 0x7F, texture->width * texture->pixelFormat.bytesPerPixel);
					pixels += texture->pitch;
				}
			}

			api->displayFramework.unlockSurface(static_cast<HwTexture *>(texture->surface));

			if (api->verboseLogging) {
				api->debugLog.error("DX:Texture New,image cleaned");
			}
		} else {
			uint8 *pixels = api->displayFramework.lockSurface(static_cast<HwTexture *>(texture->surface), 0);

			if (!pixels) {
				int result = api->debugLog.error("Cant Lock the texture");

				if ((texel.format.flags & 1) != 0 && texel.format.palette) {
					free(texel.format.palette);
				}

				return result;
			}

			if (notFound) {
				uint8 *row = pixels;

				for (int i = 0; i < texture->height; i++) {
					memset(row, 0x7F, texture->width * texture->pixelFormat.bytesPerPixel);
					row += texture->pitch;
				}

				if ((scene->flags & 0x400000) != 0) {
					api->debugLog.showMessage("DX: Texture %s not found!", texture->name);
				}

				textureName = texture->name;
				api->debugLog.warning("DX: Warning!! Texture %s not found!", texture->name);

				if (api->verboseLogging) {
					api->debugLog.error("DX:Texture not found!,image cleaned");
				}
			} else {
				if (!ImageLoader::loadConverted(api, texture->name, texture->width, texture->height, &texture->pixelFormat, pixels, texture->pitch)) {
					if ((texel.format.flags & 1) != 0 && texel.format.palette) {
						free(texel.format.palette);
					}

					return 0;
				}

				if (api->verboseLogging) {
					api->debugLog.error("DX:Texture image loaded");
				}
			}

			if ((material->flagsB & 0x10) != 0) {
				api->debugLog.warning("copy %s final", textureName);
			} else {
				api->debugLog.warning("rem not used! copy %s final", textureName);
			}

			api->displayFramework.unlockSurface(static_cast<HwTexture *>(texture->surface));
		}

		if (created) {
			api->textureMemoryUsed += texture->width * texture->height * texel.format.bytesPerPixel;

			if (api->textures.head) {
				api->textures.tail->nextLink = texture;
				texture->prevLink = api->textures.tail;
				texture->nextLink = nullptr;
				api->textures.tail = texture;
				api->textures.count++;
			} else {
				api->textures.head = texture;
				api->textures.tail = texture;
				api->textures.head->prevLink = nullptr;
				texture->prevLink = nullptr;
				api->textures.count = 1;
			}

			if (api->verboseLogging) {
				api->debugLog.error("DX:Texture Pool.Add,%d (%d)", api->textureMemoryUsed, texture->width * texture->height * texel.format.bytesPerPixel);
			}
		}
	} else {
		texture->flags |= 0x2000u;
		texture->pitch = existing->pitch;
		texture->pixelFormat = existing->pixelFormat;
		texture->width = existing->width;
		texture->height = existing->height;
		texture->surface = existing->surface;
		texture->sharedTexture = existing;

		if (existing->subTextures) {
			texture->subTextures = existing->subTextures;
		}

		if (api->verboseLogging) {
			api->debugLog.error("DX:Texture Surface Cloned, %d", api->textureMemoryUsed);
		}
	}

	texture->uScale = texture->color.g;
	texture->vScale = texture->color.b;

	if ((texture->flags & 0x200) != 0) {
		texture->applyColorKey();
	}

	if ((scene->flags & 0x80) != 0 && (material->flagsB & 0x200) == 0) {
		texture->flags |= 0x500u;
	}

	if ((scene->flags & 0x1000000) != 0) {
		texture->flags = texture->flags & 0xFFFFFBFF;
	} else if ((texture->flags & 0x100) != 0) {
		texture->magFilter = 2;
		texture->minFilter = 2;
	}

	if ((material->flagsB & 0x200) != 0) {
		texture->addressMode = 3;
		texture->stageOps[0] = 2;
	}

	api->pixelFormats.setConvertFlag(nullptr);

	if (api->verboseLogging) {
		api->debugLog.error("DX:Texture setup ok");
	}

	if ((texel.format.flags & 1) != 0 && texel.format.palette) {
		free(texel.format.palette);
	}

	return 1;
}

int RenderInterface::defineMaterial(RenderInterface *renderInterface, Scene *scene, RenderMaterial *material) {
	E3dApi *api = renderInterface->api;

	RenderContext::getCurrent(api);

	if (api->verboseLogging) {
		api->debugLog.error("..........\nDX:Begin Define Single Material on %s, scene %s", material->name, scene->name);
	}

	int textureType = material->flagsD & 0x1F;

	material->blendEnable = 0;

	int result = 1;

	if (textureType == 2) {
		result = renderInterface->setupTexture(scene, material, static_cast<RenderTexture *>(material->texture));
	}

	if (textureType != 2 || result != 0) {
		if ((scene->flags & 0x400) != 0) {
			material->flagsC = 0;
		}

		switch (material->flagsC) {
		case 0:
		case 1:
			material->shadeMode = 1;
			break;

		case 2:
		case 3:
		case 4:
			material->shadeMode = 2;
			break;

		default:
			break;
		}

		switch (material->field80) {
		case 1:
			material->blendSrc = 9;
			material->blendDst = 1;
			material->zWrite = 0;
			material->blendEnable = 1;
			break;

		case 2:
			material->opacity = 0.5f;
			material->blendSrc = 5;
			material->blendDst = 6;
			material->zWrite = 0;
			material->blendEnable = 1;
			break;

		case 8:
			material->blendSrc = 2;
			material->blendDst = 2;
			material->zWrite = 0;
			material->blendEnable = 1;
			break;

		case 0x20:
			material->blendSrc = 5;
			material->blendDst = 6;
			material->zWrite = 0;
			material->blendEnable = 1;
			break;

		case 0x40:
			material->blendSrc = 5;
			material->blendDst = 6;
			material->zWrite = 0;
			material->blendEnable = 1;
			material->opacity = 1.0f;
			break;

		default:
			break;
		}

		for (int i = 0; i < 12; i++) {
			material->surfaceMaterial[i] = 1.0f;
		}

		material->surfaceMaterial[16] = 50.0f;

		if (api->verboseLogging) {
			api->debugLog.error("DX:Filter choice", material->name);
		}

		int shadowMode = material->fieldDC;

		if (shadowMode == 2 || shadowMode == 4) {
			scene->flags |= 4u;
		}

		MaterialDrawFn function = drawParticleQuads;

		if ((material->flagsB & 0x800) == 0) {
			function = drawMeshFaces;
		}

		material->drawFunction = function;
		material->drawFunctionAlt = function;
		material->zFunc = (material->flagsB & 0x2000) != 0;
		material->zWrite = (material->flagsB & 0x1000) != 0;

		if (api->verboseLogging) {
			api->debugLog.error("DX:End Define Single Material on %s, scene %s \n ,,,,,,,,,,,,,", material->name, scene->name);
		}

		return 1;
	}

	return result;
}

int RenderMaterial::refresh() {
	Material::prepareFlags();
	return RenderInterface::defineMaterial(api->displayFramework.renderGlobals.materialDefineInterface, api->currentScene, this);
}

int RenderInterface::destroy() {
	RenderInterfaceBase::destroy();
	api->debugLog.error("*****************************************************");
	api->debugLog.error("Texture space allocated after destroy:");
	api->debugLog.error(" mem: %d , tpool %d", api->textureMemoryUsed, api->textures.count);
	return api->debugLog.error("*****************************************************");
}

int RenderInterface::attachDisplay(DisplayBase *newDisplay) {
	if (!newDisplay) {
		return 0;
	}

	display = newDisplay;
	context.width = newDisplay->width;
	context.height = newDisplay->height;
	context.pitch = newDisplay->pitch;
	api->windowWidth = (float)newDisplay->width;
	api->windowHeight = (float)newDisplay->height;
	api->updateUiScale(newDisplay->height);

	if (api->displayDevice) {
		context.queryCaps(api->displayDevice->renderDevice);
		return 1;
	}

	return api->debugLog.error(":dx_-RENDER is imcompatible with the given giWindow Gfx Interface");
}

int RenderInterface::setState(int a, int b, int c, int d, int e) {
	RenderGlobals *globals = &api->displayFramework.renderGlobals;
	int result = a;

	if (a >= 3 || b) {
		HwDevice *device = api->displayDevice->renderDevice;

		result = a - 1;

		switch (a) {
		case 1:
			fieldA8 = b;
			break;

		case 2:
			fieldAC = b;
			break;

		case 6:
			flags |= 4u;
			break;

		case 7:
			result = e;
			context.clearColor = e | ((d | (c << 8)) << 8);
			break;

		case 9:
			result = e | ((d | (c << 8)) << 8);
			context.field20 = result;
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
			result = device->setRenderState(kHwStateZEnable, api->displayDevice->depthKind);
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
	if (display) {
		display->present(flag);
	}
}

uint8 *RenderInterface::lockBackBuffer(int flag) {
	if (flag == 1 && display) {
		return display->lock(0);
	}

	return nullptr;
}

int RenderInterface::unlockBackBuffer(int flag) {
	int result = flag - 1;

	if (flag == 1) {
		if (display) {
			return display->unlock(0);
		}
	}

	return result;
}

int RenderInterface::beginFrame() {
	return context.clearViewport();
}

int RenderInterface::selectDevice(const char *deviceName, int flag) {
	RenderGlobals *globals = &api->displayFramework.renderGlobals;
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
				api->deviceList.selectedDeviceIndex = globals->deviceRecords[i].deviceIndex;
				deviceIndex = api->deviceList.selectedDeviceIndex;

				if ((context.options & 2) != 0) {
					api->displayFramework.frameworkFlags |= kDisplayDepthBuffer;
					context.flags |= 0x10u;
					return 1;
				}

				return 1;
			}
		}
	}

	if (flag >= 0 && flag < count) {
		deviceIndex = globals->deviceRecords[flag].deviceIndex;

		if ((context.options & 2) != 0) {
			api->displayFramework.frameworkFlags |= kDisplayDepthBuffer;
			context.flags |= 0x10u;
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
	RenderGlobals *globals = &api->displayFramework.renderGlobals;
	int32 found = 0;

	globals->deviceCount = 0;

	if (!api->deviceList.enumerate()) {
		api->debugLog.error("EnumDX7 Fault!");
		return nullptr;
	}

	AdapterRecord *adapters = nullptr;
	int adapterCount = 0;

	api->deviceList.getDevices(&adapters, &adapterCount);

	DeviceRecord **result = static_cast<DeviceRecord **>(malloc(16 * sizeof(DeviceRecord *)));

	if (api->displayDevice) {
		context.queryCaps(api->displayDevice->renderDevice);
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
				::warning("RenderInterface::queryDevices(): too many devices");
				continue;
			}

			DeviceRecord *record = &globals->deviceRecords[found];

			Common::sprintf_s(record->name, "dx: %s", adapters[i].name);
			result[found] = record;

			if (!globals->devicesEnumerated) {
				buildModeStrings(record, &adapters[i]);
				record->deviceIndex = i;
				record->renderInterface = this;

				void *node = list.newNode(record, record);

				list.append(node, 0);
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
	return &list;
}

DisplayBase *RenderInterface::openWindow(void *windowHandle, int x, int y, int width, int height, DisplayDriver *driver) {
	DisplayFramework *framework = &api->displayFramework;

	if (windowHandle) {
		framework->predefinedWindow = windowHandle;
	}

	DisplayDriver defaultDriver(api, "directx7");
	DisplayDriver *used = driver;

	if (!used) {
		used = &defaultDriver;
	}

	DisplayBase *opened = used->openWindow(x, y, width, height);

	if (attachDisplay(opened)) {
		openedDisplay = opened;
		return opened;
	}

	if (opened) {
		if ((opened->format.flags & 1) != 0) {
			if (opened->format.palette) {
				free(opened->format.palette);
				opened->format.palette = nullptr;
			}
		}

		delete opened;
	}

	return nullptr;
}

DisplayBase *RenderInterface::openFullscreen(void *windowHandle, int width, int height, int bits, DisplayDriver *driver) {
	DisplayFramework *framework = &api->displayFramework;

	if (windowHandle) {
		framework->predefinedWindow = windowHandle;
	}

	if (!bits) {
		bits = 16;
	}

	DisplayDriver defaultDriver(api, "directx7 backbuffer");
	DisplayDriver *used = driver;

	if (!used) {
		used = &defaultDriver;
	}

	DisplayBase *opened = used->openFullscreen(width, height, bits);

	if (!opened && bits == 32) {
		opened = used->openFullscreen(width, height, 16);
	}

	if (attachDisplay(opened)) {
		openedDisplay = opened;
		return opened;
	}

	if (opened) {
		if ((opened->format.flags & 1) != 0) {
			if (opened->format.palette) {
				free(opened->format.palette);
				opened->format.palette = nullptr;
			}
		}

		delete opened;
	}

	return nullptr;
}

int RenderInterface::makeProjectionMatrix(float *out, int width, int height, float fieldOfView, float nearPlane, float farPlane, float aspect) {
	float depthRange = (float)((double)farPlane - (double)nearPlane);

	if (fabs((double)depthRange) < 0.009999999776482582) {
		return kInvalidArgument;
	}

	if (fabs(sin((double)fieldOfView * 0.5)) < 0.009999999776482582) {
		return kInvalidArgument;
	}

	memset(out, 0, 16 * sizeof(float));
	out[11] = 1.0f;

	double cotangent = 1.0 / tan((double)fieldOfView * 0.5);
	float scale = farPlane / depthRange;

	out[0] = (float)cotangent;
	out[10] = scale;
	out[5] = (float)(cotangent * (double)aspect);
	out[14] = -(scale * nearPlane);
	return 0;
}

int RenderInterface::prepareCamera(Scene *scene, Camera *camera) {
	camera->updateView();

	int result = RenderInterfaceBase::prepareCamera(scene, camera);

	if (!scene->currentPass) {
		DisplayDevice *device = api->displayDevice;
		float aspect = (float)((double)device->viewportWidth / (double)device->viewportHeight * (double)camera->aspect);
		float projection[16];

		device->setTransform(kHwTransformWorld, worldMatrix);

		float farPlane = (float)((double)camera->farDepth + 1.0);
		float fieldOfView = (float)((double)camera->fov * 3.141592653589793 * 0.005555555555555556);

		makeProjectionMatrix(projection, device->viewportWidth, device->viewportHeight, fieldOfView, api->displayFramework.renderGlobals.specialClipFront, farPlane, aspect);
		device->setTransform(kHwTransformProjection, projection);
	}

	return result;
}

int RenderInterface::transformMeshes(Scene *scene, Camera *camera) {
	return RenderInterfaceBase::transformMeshes(scene, camera);
}

int RenderMesh::allocate(int newVertexCount, int newFaceCount, int newGroupCount) {
	int result = Mesh::allocate(newVertexCount, newFaceCount, newGroupCount);

	if (vertexBuffer) {
		return result;
	}

	if (!vertexCount) {
		return result;
	}

	vertexBuffer = static_cast<HwScreenVertex *>(calloc((size_t)vertexCount + 8, sizeof(HwScreenVertex)));

	if (vertexBuffer) {
		return result;
	}

	api->debugLog.showMessage("Error in vertex buffers!");
	return 0;
}

RenderMesh::RenderMesh() {
	vertexBuffer = nullptr;
}

RenderMesh::~RenderMesh() {
	if (vertexBuffer) {
		free(vertexBuffer);
	}

	vertexBuffer = nullptr;
}

uint32 RenderMesh::transformVertices(Scene *scene, Camera *camera) {
	if (currentPass == 1 || scene->selectedRenderInterface->kind != kRenderInterfaceKind) {
		return Mesh::transformVertices(scene, camera);
	}

	if ((flags & 0x10000) != 0) {
		static_cast<Skin *>(attachment)->updateNormals(scene, camera);
	}

	if ((flags & 0x100000) != 0) {
		computeNormals();
		flags &= ~0x100000u;
	}

	float factor = 1.0f;

	if (camera) {
		factor = camera->invFarDepth;
	}

	if (currentPass == 2) {
		factor = 1.0f;
	}

	float *objectVertices = vertices;
	void *destinationVertices = currentProjectedVertices;

	if (!objectVertices) {
		return api->debugLog.error("Error! Mesh %s without objvertex", name);
	}

	if (!destinationVertices) {
		return api->debugLog.error("Error! Mesh %s without destvertex", name);
	}

	Vec3 scaled;
	Vec3 *rows = reinterpret_cast<Vec3 *>(workMatrix.m);

	rows[0] = *rows[0].scale(&scaled, factor);
	rows[1] = *rows[1].scale(&scaled, factor);
	rows[2] = *rows[2].scale(&scaled, factor);
	workTranslation.x = factor * workTranslation.x;
	workTranslation.y = factor * workTranslation.y;
	workTranslation.z = factor * workTranslation.z;
	rotation.normalizeRows(normalizedRotation.m);

	if (currentPass == 2 || !camera) {
		api->vertexTransform.transformVerticesFn(api, workMatrix.m, &workTranslation.x, vertexCount, vertices, destinationVertices);

		Vec3 zero;

		memset(&zero, 0, sizeof(zero));

		if (viewNormals) {
			api->vertexTransform.transformVerticesFn(api, normalizedRotation.m, &zero.x, normalCount, normals, viewNormals);
		}
	} else {
		Vec3 offset;
		Vec3 direction;
		Vec3 temporary;
		Vec3 sum;
		Vec3 translation;
		Matrix3 combined;
		float viewMatrix[16];

		Vec3 *eye = &camera->source;

		translation = *position.sub(&offset, eye);

		if ((flags & 0x40000) != 0 && attachment && static_cast<MeshSprite *>(attachment)->useUvRect) {
			direction = *camera->target.sub(&temporary, eye);

			double lengthSquaredValue = (double)direction.y * (double)direction.y + (double)direction.z * (double)direction.z + (double)direction.x * (double)direction.x;
			double inverse;

			if (lengthSquaredValue == 0.0) {
				inverse = 0.0;
			} else {
				inverse = sqrt(lengthSquaredValue);

				if (inverse != 0.0) {
					inverse = 1.0 / inverse;
				}
			}

			float depth = position.z;

			direction.x = (float)((double)direction.x * inverse);
			direction.y = (float)((double)direction.y * inverse);
			direction.z = (float)((double)direction.z * inverse);
			translation = *eye->add(&sum, direction.scale(&temporary, depth));
			translation.subAssign(eye);
			translation.x = position.x;
			translation.y = position.y;
			translation.z = position.z;
		} else {
			translation.mulMat3(&camera->viewMatrix);
		}

		if ((flags & 0x40000) != 0) {
			combined = rotation;
		} else {
			combined.multiply(camera->viewMatrix.m, rotation.m);
		}

		makeMatrix4x4(combined.m, &translation.x, viewMatrix);
		RenderInterface::processVertices(api, &vertexBuffer, viewMatrix, vertices, vertexCount);
	}

	flags = flags & 0xFFEFFFFF;
	return flags;
}

int RenderCamera::applyDepthCue(Mesh *mesh) {
	float *accumulators = mesh->lightAccumulators;

	if (mesh->currentPass == 2) {
		return 0;
	}

	if (!accumulators) {
		return 1;
	}

	uint8 *runLengths = mesh->vertexRunLengths;
	float *meshVertices = mesh->vertices;
	int runStep = 1;
	uint8 singleRun[4] = { 1, 0, 0, 0 };

	if (!runLengths) {
		runLengths = singleRun;
		runStep = 0;
	}

	int remaining = 0;
	float nearLimit = fogStart * invFarDepth;
	float farLimit = fogEnd * invFarDepth;
	float inverseRange = (float)(1.0 / ((double)farLimit - (double)nearLimit));

	for (int i = 0; i < mesh->normalCount; i++) {
		float depth = (float)((double)meshVertices[2] * (double)mesh->workMatrix.m[8] + (double)meshVertices[1] * (double)mesh->workMatrix.m[7] + (double)meshVertices[0] * (double)mesh->workMatrix.m[6] + (double)mesh->workTranslation.z);

		if (depth > 0.0) {
			if (depth < (double)farLimit) {
				if (depth > (double)nearLimit) {
					double factor = 1.0 - ((double)depth - (double)nearLimit) * (double)inverseRange;

					accumulators[0] = (float)(factor * (double)accumulators[0]);
					accumulators[1] = (float)(factor * (double)accumulators[1]);
					accumulators[2] = (float)(factor * (double)accumulators[2]);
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
	api = nullptr;
	name[0] = 0;
	tag = 0;
	prevLink = nullptr;
	nextLink = nullptr;
	kind = 0;
	flags = 0;
	field38 = 0.0f;
	currentCamera = nullptr;
	list40.init();
	materials.init();
	pixmaps.init();
	animationTime = 0.0f;
	animatedTextures = nullptr;
	openedDisplay = nullptr;
	display = nullptr;
	fieldA8 = 0;
	fieldAC = 0;
}

Material *RenderInterfaceBase::findMaterial(const char *materialName) {
	if (!materialName) {
		return nullptr;
	}

	for (ObjectNode *node = materials.head; node; node = node->nextLink) {
		if (!scumm_stricmp(materialName, node->name)) {
			return static_cast<Material *>(node);
		}
	}

	return nullptr;
}

int RenderInterfaceBase::emptySlot1(int a, int b, int c, int d) {
	return 0;
}

void RenderInterfaceBase::copyState(const RenderInterfaceBase *state) {
	flags |= 0x10000u;
	list40 = state->list40;
	materials = state->materials;
}

int RenderInterfaceBase::endDefineMaterials(Scene *scene) {
	return 0;
}

int RenderInterfaceBase::prepare(Scene *scene) {
	return 1;
}

int RenderInterfaceBase::testFlag(int flag) {
	return (flag & flags) != 0;
}

int RenderInterfaceBase::setState(int a, int b, int c, int d, int e) {
	return 0;
}

int RenderInterfaceBase::emptySlot12(int a, int b, int c, int d) {
	return 0;
}

void RenderInterfaceBase::slot13() {
}

int RenderInterfaceBase::emptySlot14(int a) {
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

void RenderInterfaceBase::slot19() {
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

RenderInterfaceBase *RenderInterfaceBase::returnThis(int a) {
	return this;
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

int RenderInterfaceBase::emptySlot32(int a) {
	return 0;
}

int RenderInterfaceBase::emptySlot33(Texture *texture) {
	return 0;
}

int RenderInterfaceBase::emptySlot34(int a, int b, int c) {
	return 0;
}

int RenderInterfaceBase::emptySlot35(int a, int b, int c, int d) {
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

	target->flags = flags;
	target->path = path;
	target->width = width;
	target->height = height;
	target->pitch = pitch;
	target->color = color;
	target->offsetU = offsetU;
	target->offsetIncU = offsetIncU;
	target->offsetV = offsetV;
	target->offsetIncV = offsetIncV;
	target->rotationAngle = rotationAngle;
	target->pivotU = pivotU;
	target->pivotV = pivotV;
	target->rotationInc = rotationInc;
	target->colorKeyLow = colorKeyLow;
	target->colorKeyHigh = colorKeyHigh;
	target->pixelFormat = pixelFormat;
	target->pixmap = pixmap;
	target->alphaCompare = alphaCompare;
	target->userEffectState = userEffectState;
	target->userEffectIndex = userEffectIndex;
	memcpy(target->userEffectArgs, userEffectArgs, sizeof(userEffectArgs));
	target->subTextures = subTextures;
	target->sharedTexture = sharedTexture;
	target->userData = userData;
	target->minFilter = minFilter;
	target->magFilter = magFilter;
	target->field128 = field128;
	target->field12C = field12C;
	target->addressMode = addressMode;

	for (int i = 0; i < 6; i++) {
		target->stageOps[i] = stageOps[i];
	}

	target->uScale = uScale;
	target->vScale = vScale;
	target->userData = nullptr;
	target->surface = nullptr;
	target->subTextures = nullptr;
	return destination;
}

int RenderMaterial::copyTo(RenderMaterial *destination) {
	int result = 0;

	destination->flagsA = flagsA;
	destination->flagsB = flagsB;
	destination->flagsC = flagsC;
	destination->flagsD = flagsD;
	destination->fillModeIndex = fillModeIndex;
	destination->unk003C = unk003C;
	destination->drawFunctionAlt = drawFunctionAlt;
	destination->drawFunction = drawFunction;
	destination->ambient = ambient;
	destination->diffuse = diffuse;
	destination->specular = specular;
	destination->field6C = field6C;
	destination->specularPower = specularPower;
	destination->specularLevel = specularLevel;
	destination->field80 = field80;
	destination->opacity = opacity;
	destination->distanceNear = distanceNear;
	destination->distanceFar = distanceFar;
	destination->particleParamA = particleParamA;
	destination->particleParamB = particleParamB;
	destination->field98 = field98;

	if (texture) {
		RenderTexture *copy = destination->createTexture(texture->name, texture->path);

		texture->copyHeader(copy);
		destination->texture = copy;
	}

	const char *texturePath = nullptr;

	if (texture) {
		texturePath = texture->path;
	} else if (lightMap || bumpMap) {
		::warning("RenderMaterial::copyTo(): material %s has no base texture", name);
	}

	if (lightMap) {
		RenderTexture *copy = destination->createTexture(lightMap->name, texturePath);

		lightMap->copyHeader(copy);
		destination->lightMap = copy;
	}

	if (bumpMap) {
		RenderTexture *copy = destination->createTexture(bumpMap->name, texturePath);

		result = bumpMap->copyHeader(copy) != nullptr;
		destination->bumpMap = copy;
	}

	for (SubMaterial *source = subMaterialHead; source; source = source->next) {
		SubMaterial *entry = new SubMaterial();

		entry->name[0] = 0;
		entry->index = 0;
		entry->next = nullptr;
		entry->prev = nullptr;
		entry->index = source->index;
		memcpy(entry->name, source->name, sizeof(entry->name));

		if (destination->subMaterialHead) {
			destination->subMaterialTail->next = entry;
			entry->prev = destination->subMaterialTail;
			entry->next = nullptr;
			destination->subMaterialTail = entry;
			destination->subMaterialCount++;
		} else {
			destination->subMaterialHead = entry;
			destination->subMaterialTail = entry;
			entry->next = nullptr;
			entry->prev = nullptr;
			destination->subMaterialCount = 1;
		}
	}

	destination->flagsB |= 0x8000;
	destination->userData = userData;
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
							options |= 4u;
						}
					} else {
						options |= 2u;
					}
				} else {
					options |= 1u;
				}
			} else {
				doubleBuffer = 1;
			}
		} else {
			doubleBuffer = 1;
		}
	}

	return (int)tokenizer.close();
}

char RenderContext::clearDepth() {
	char result = (char)flags;

	if ((flags & 0x10) != 0) {
		int32 rect[4];

		rect[0] = 0;
		rect[1] = 0;
		rect[2] = width;
		rect[3] = height;
		return (char)api->displayDevice->renderDevice->clear(rect, false, true, clearColor);
	}

	return result;
}

int RenderContext::clearTarget() {
	int32 rect[4];

	rect[0] = 0;
	rect[1] = 0;
	rect[2] = width;
	rect[3] = height;
	return api->displayDevice->renderDevice->clear(rect, true, false, clearColor);
}

int RenderContext::chooseTexelFormat(char flag, TexelFormat *result) {
	int preferenceA[3] = { 15, 16, 32 };
	int preferenceB[3] = { 32, 16, 15 };
	int *preference = preferenceA;

	if (flag < 0) {
		preference = preferenceB;
	}

	TexelFormat *found = nullptr;
	int32 count = texelFormatCount;

	if ((flag & 0xC) != 0) {
		for (int32 pass = 0; pass < count && !found; pass++) {
			for (int i = 0; i < 3 && !found; i++) {
				for (int32 j = 0; j < count; j++) {
					TexelFormat *candidate = &texelFormats[j];

					if ((candidate->format.flags & 2) != 0 && (flag & 8) != 0 && candidate->format.bitCount[3] == 1) {
						if (candidate->format.bitsPerPixel == preference[i]) {
							found = candidate;
							break;
						}
					} else if ((candidate->format.flags & 2) != 0 && candidate->format.bitCount[3] != 1 && candidate->format.bitsPerPixel == preference[i]) {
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
					if (texelFormats[j].format.bitsPerPixel == preference[i]) {
						found = &texelFormats[j];
						break;
					}
				}
			}
		}

		if (!found) {
			for (int32 j = 0; j < count; j++) {
				if ((texelFormats[j].format.flags & 1) != 0) {
					found = &texelFormats[j];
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

	rect[0] = (int32)(int64)api->viewport.x0;
	rect[1] = (int32)(int64)api->viewport.y0;
	rect[2] = (int32)(int64)api->viewport.x1;
	rect[3] = (int32)(int64)api->viewport.y1;

	HwDevice *device = api->displayDevice->renderDevice;

	if ((flags & 0x10) == 0) {
		return device->clear(rect, true, false, clearColor);
	}

	return device->clear(rect, true, true, clearColor);
}

void RenderContext::setCurrent(E3dApi *api, RenderContext *context) {
	api->currentRenderContext = context;
}

RenderContext *RenderContext::getCurrent(E3dApi *api) {
	return api->currentRenderContext;
}

RenderContext::RenderContext(E3dApi *apiPointer) {
	api = apiPointer;
	format.flags = 0;
	format.palette = nullptr;
	flags = 0;
	width = 0;
	pitch = 0;
	field10 = 0;
	height = 0;
	options = 0;
	field48 = 0;
	doubleBuffer = 0;
	texelFormatCount = 0;
	rasterCaps = 0;
	texelFormats = nullptr;
	api->displayDevice = nullptr;
	clearColor = 0;
	fieldB4 = 0;
	field20 = 0xFFFFFF;
	fieldB0 = 0;
	projScaleX = 0.0f;
	invProjScaleX = 0.0f;
	projScaleY = 0.0f;
	invProjScaleY = 0.0f;
	invFarDepth = 0.0f;
	farDepth = 0.0f;
	centerX = 0.0f;
	centerY = 0.0f;
}

void RenderContext::release() {
	api->debugLog.debug("dx_: Release Context");

	if (texelFormats) {
		free(texelFormats);
	}

	texelFormats = nullptr;
	field48 = 0;
}

void RenderContext::queryTexelFormats() {
	api->debugLog.debug("dx_: Query Texture Formats:");

	if (api->displayDevice) {
		HwDevice *device = api->displayDevice->renderDevice;
		int32 formatCount = device->getTextureFormatCount();
		uint32 descriptor[8];

		if (texelFormats) {
			free(texelFormats);
			texelFormats = nullptr;
		}

		api->debugLog.debug("dx_: TexelFormats:");
		texelFormatCount = 0;

		for (int32 i = 0; i < formatCount; i++) {
			device->getTextureFormat(i, descriptor);
			texelFormatCallback(descriptor);
		}

		texelFormats = static_cast<TexelFormat *>(malloc(sizeof(TexelFormat) * (size_t)texelFormatCount));

		if (!texelFormats) {
			api->debugLog.fatalError("Cant alloc tftable");
		}

		texelFormatCount = 0;

		for (int32 i = 0; i < formatCount; i++) {
			device->getTextureFormat(i, descriptor);
			texelFormatCallback(descriptor);
		}
	}
}

int RenderContext::texelFormatCallback(const uint32 *description) {
	if (!texelFormats) {
		++texelFormatCount;
		return 1;
	}

	uint32 desc[8];

	memcpy(desc, description, sizeof(desc));

	if ((desc[1] & 8) == 0 && (description[1] & 0xE0000) == 0) {
		TexelFormat *entry = &texelFormats[texelFormatCount];

		api->displayFramework.convertPixelFormat(desc, &entry->format);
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

		api->debugLog.debug("dx_: ->Texel(bpp %d,type: %s%s%s,mask: %08X %08X %08X %08X", desc[3], alphaText, rgbText, paletteText, desc[4], desc[5], desc[6], desc[7]);

		if (desc[3] < 0x10u) {
			entry->channelTables = nullptr;
		} else {
			entry->channelTables = createChannelTables(&entry->format);
		}

		++texelFormatCount;
	}

	return 1;
}

int RenderContext::queryCaps(HwDevice *device) {
	HwDeviceDesc description;

	device->getDeviceDesc(&description);
	fieldB0 = description.textureCaps;
	rasterCaps = description.rasterCaps;
	return 0;
}

int RenderContext::setViewport(float x0, float y0, float x1, float y1) {
	RenderGlobals *globals = &api->displayFramework.renderGlobals;

	api->viewport.x0 = x0;
	api->viewport.y0 = y0;
	api->viewport.x1 = x1;
	api->viewport.y1 = y1;

	int result = globals->viewportInitialized;

	if (!globals->viewportInitialized) {
		globals->viewportInitialized = true;

		HwDevice *device = api->displayDevice->renderDevice;

		if ((flags & 0x10) != 0) {
			device->setRenderState(kHwStateZEnable, 1);
			device->setRenderState(kHwStateZWriteEnable, 1);
			device->setRenderState(kHwStateZFunc, 4);
			device->setRenderState(kHwStateZEnable, api->displayDevice->depthKind);

			if (api->displayDevice->depthKind == 2) {
				api->debugLog.error("Using W-Buffering!!!");
			}
		}

		device->setRenderState(kHwStateCullMode, 1);
		return device->setRenderState(kHwStateSpecularEnable, 0);
	}

	return result;
}

void RenderInterface::sortTrianglesByKey(E3dApi *api, int count, TriangleSortRecord **input, TriangleSortRecord **output) {
	uint16 *counts = api->displayFramework.renderGlobals.triangleSortCounts;

	if (count > 0) {
		memset(counts, 0, sizeof(api->displayFramework.renderGlobals.triangleSortCounts));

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
				::warning("RenderInterface::sortTrianglesByKey(): bucket position out of range");
			} else {
				output[position - 1] = input[i];
			}

			counts[key]--;
		}
	}
}

int RenderInterfaceBase::destroy() {
	if ((flags & 0x10000) != 0) {
		return 0;
	}

	if (animatedTextures) {
		for (NodeListEntry *entry = animatedTextures->head; entry; entry = entry->next) {
			Texture *texture = static_cast<Texture *>(entry->item);

			if (!texture) {
				break;
			}

			if ((texture->flags & 0x4000) != 0) {
				callTextureEffect(api, texture, 4);
			}
		}

		delete animatedTextures;
	}

	animatedTextures = nullptr;

	ObjectNode *node = materials.head;

	while (node) {
		ObjectNode *following = node->nextLink;
		Material *material = static_cast<Material *>(node);

		material->release();
		delete material;
		node = following;
	}

	freeObjectList(&materials);

	node = list40.head;

	while (node) {
		ObjectNode *following = node->nextLink;
		Texture *texture = static_cast<Texture *>(node);

		texture->release();

		if ((texture->pixelFormat.flags & 1) != 0 && texture->pixelFormat.palette) {
			free(texture->pixelFormat.palette);
			texture->pixelFormat.palette = nullptr;
		}

		delete texture;
		node = following;
	}

	freeObjectList(&list40);

	node = pixmaps.head;

	while (node) {
		ObjectNode *following = node->nextLink;

		delete static_cast<Pixmap *>(node);
		node = following;
	}

	freeObjectList(&pixmaps);
	return 0;
}

Pixmap *RenderInterfaceBase::createPixmap(int type) {
	if (type == 1) {
		LegacyScreenMap *map = new LegacyScreenMap(api);

		map->reset(1);
		map->display = openedDisplay;
		map->renderInterface = this;
		map->format = nullptr;
		map->create(&openedDisplay->format, openedDisplay->width, openedDisplay->height, openedDisplay->pitch, nullptr, reinterpret_cast<uint8 *>(this), 1, 1, 0);
		map->renderInterface = this;
		return map;
	}

	Pixmap *pixmap = new Pixmap(api, (char)type, nullptr, 0, 0);

	pixmap->renderInterface = this;
	return pixmap;
}

Material *RenderInterfaceBase::createMaterial() {
	Material *material = new Material();

	material->api = api;
	return material;
}

Mesh *RenderInterfaceBase::createMesh() {
	Mesh *mesh = new Mesh();

	mesh->api = api;
	return mesh;
}

Camera *RenderInterfaceBase::createCamera() {
	Camera *camera = new Camera();

	camera->api = api;
	return camera;
}

int RenderInterfaceBase::setupTexture(Scene *scene, RenderMaterial *material, RenderTexture *texture) {
	SubTextures *subTextureList = texture->subTextures;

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
	RenderInterfaceBase *selected = scene->selectedRenderInterface;
	uint32 sceneFlags = scene->flags;
	int effectInstalled = 0;
	ObjectNode **materialTable = selected->materials.indexTable;
	uint32 allPasses = sceneFlags & 0x100000;

	scene->sortedTriangleCount = 0;
	scene->deferredGroupCount = 0;
	setState(11, 0, 0, 0, 0);

	bool shadowPass = scene->shadowRenderInterface == scene->selectedRenderInterface;

	if (!materialTable && scene->activeMeshList->count) {
		api->debugLog.fatalError("ERROR {RI->RenderingPipeline(), mtable == NULL }");
	}

	scene->activeMeshList->sort(-268195141, RenderInterfaceBase::compareMeshDepth);

	for (NodeListEntry *entry = scene->activeMeshList->head; entry; entry = entry->next) {
		Mesh *item = static_cast<Mesh *>(entry->item);

		if (!item) {
			break;
		}

		item->status = 2;

		if (!allPasses && (item->flags2 & 0x80000000) != 0) {
			continue;
		}

		uint32 itemFlags = item->flags;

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

		itemFlags = item->flags;

		if (((itemFlags & 0x10020001) == 0 || (shadowPass && (itemFlags & 0x20000000) != 0)) && (item->passFlags[item->currentPass] & 0x400) == 0) {
			int pass = scene->currentPass;

			item->currentPass = pass;
			item->currentProjectedVertices = item->projectedVertices[pass];

			if ((itemFlags & 0x800) != 0) {
				item->collectSortedTriangles(&scene->sortedTriangleCount, scene->triangleBuffer);
			} else {
				MeshGroup *group = static_cast<MeshGroup *>(item->groups);

				for (int j = 0; j < item->groupCount; j++, group++) {
					Material *material = static_cast<Material *>(materialTable[group->materialIndex]);

					if (!material) {
						::warning("RenderInterfaceBase::renderingPipeline(): mesh %s uses an undefined material", item->name);
						continue;
					}

					if ((material->flagsB & 0x4000) != 0) {
						void **deferred = static_cast<void **>(scene->deferredGroupBuffer);

						deferred[2 * scene->deferredGroupCount + 1] = item;
						deferred[2 * scene->deferredGroupCount] = group;
						scene->deferredGroupCount++;
					} else {
						material->drawFunction(item, material, group->firstIndexOffset, group->faceCount);
					}
				}
			}
		}
	}

	int32 deferredCount = scene->deferredGroupCount;

	if (deferredCount) {
		void **deferred = static_cast<void **>(scene->deferredGroupBuffer);

		for (int32 k = deferredCount - 1; k >= 0; k--) {
			MeshGroup *group = static_cast<MeshGroup *>(deferred[2 * k]);
			Mesh *item = static_cast<Mesh *>(deferred[2 * k + 1]);
			Material *material = static_cast<Material *>(materialTable[group->materialIndex]);

			if (!material) {
				::warning("RenderInterfaceBase::renderingPipeline(): deferred group uses an undefined material");
				continue;
			}

			material->drawFunction(item, material, group->firstIndexOffset, group->faceCount);
		}
	}

	if (scene->sortedTriangleCount) {
		TriangleSortRecord **sortedList = static_cast<TriangleSortRecord **>(scene->sortedTriangleBuffer);

		RenderInterface::sortTrianglesByKey(api, scene->sortedTriangleCount, static_cast<TriangleSortRecord **>(scene->triangleBuffer), sortedList);

		for (int32 m = 0; m < scene->sortedTriangleCount; m++) {
			TriangleSortRecord *record = sortedList[m];
			Material *material = static_cast<Material *>(materialTable[record->materialIndex]);

			if (!material) {
				::warning("RenderInterfaceBase::renderingPipeline(): sorted triangle uses an undefined material");
				continue;
			}

			material->drawFunctionAlt(record->mesh, material, record->indexOffset, 1);
		}
	}

	if (scene->selectedRenderInterface != scene->shadowRenderInterface) {
		scene->currentPass = 0;
	}

	if (animatedTextures) {
		if (scene->currentPass != 1) {
			for (NodeListEntry *entry = animatedTextures->head; entry; entry = entry->next) {
				Texture *texture = static_cast<Texture *>(entry->item);

				if (!texture) {
					return 1;
				}

				if ((texture->flags & 0x4000) != 0 && texture->userEffectState) {
					callTextureEffect(api, texture, 1);
				}
			}
		}
	}

	return 1;
}

int RenderInterfaceBase::compareMeshDepth(const void *a, const void *b) {
	NodeListEntry *entryA = *static_cast<NodeListEntry *const *>(a);
	NodeListEntry *entryB = *static_cast<NodeListEntry *const *>(b);
	Mesh *meshA = static_cast<Mesh *>(entryA->item);
	Mesh *meshB = static_cast<Mesh *>(entryB->item);
	const float *depthA = &meshA->maxZ.x;
	const float *depthB = &meshB->maxZ.x;
	double difference = (double)depthA[meshA->currentPass] - (double)depthB[meshB->currentPass];

	if (difference > 0.0) {
		return 1;
	}

	if (difference >= 0.0) {
		return 0;
	}

	return -1;
}

void RenderInterfaceBase::updateAnimation(int a, float time) {
	bool wrapped = false;

	if (time < 1.0f) {
		float sum = time + animationTime;

		animationTime = sum;

		if (!(sum < 1.0f)) {
			wrapped = true;
			animationTime = (float)((double)sum - 1.0);
		}
	} else {
		wrapped = true;
	}

	if (!animatedTextures || a) {
		animationTime = 0.0f;

		if (!animatedTextures) {
			animatedTextures = new NodeList();
			animatedTextures->reserve(3 * materials.count);
		}

		animatedTextures->reset();

		for (ObjectNode *node = materials.head; node; node = node->nextLink) {
			Material *material = static_cast<Material *>(node);
			Texture *maps[3] = { material->texture, material->lightMap, material->bumpMap };

			for (int i = 0; i < 3; i++) {
				if (maps[i]) {
					uint32 mapFlags = maps[i]->flags;

					if ((mapFlags & 0xC4000) != 0 && (mapFlags & 0x2000) == 0) {
						animatedTextures->addUnique(maps[i]);
					}
				}
			}
		}
	}

	if ((animatedTextures && wrapped) || a) {
		int argument = a != 0 ? 2 : 0;

		for (NodeListEntry *entry = animatedTextures->head; entry; entry = entry->next) {
			Texture *texture = static_cast<Texture *>(entry->item);

			if (!texture) {
				break;
			}

			if ((texture->flags & 0x4000) != 0) {
				if (texture->userEffectState) {
					callTextureEffect(api, texture, argument);
				}
			}
		}
	}

	if (animatedTextures) {
		for (NodeListEntry *entry = animatedTextures->head; entry; entry = entry->next) {
			Texture *texture = static_cast<Texture *>(entry->item);

			if (!texture) {
				break;
			}

			if ((texture->flags & 0x40000) != 0) {
				double offset = (double)time * (double)texture->offsetIncU + (double)texture->offsetU;
				double fraction = offset - ceil(offset);

				texture->offsetU = (float)fraction;

				if (fraction < 0.0) {
					texture->offsetU = (float)(fraction + 1.0);
				}

				offset = (double)time * (double)texture->offsetIncV + (double)texture->offsetV;
				fraction = offset - ceil(offset);
				texture->offsetV = (float)fraction;

				if (fraction < 0.0) {
					texture->offsetV = (float)(fraction + 1.0);
				}
			}

			if ((texture->flags & 0x80000) != 0) {
				double angle = (double)time * (double)texture->rotationInc + (double)texture->rotationAngle;
				double scaled = angle * 0.002777777777777778;
				double fraction = scaled - ceil(scaled);

				if (fraction < 0.0) {
					fraction = fraction + 1.0;
				}

				texture->rotationAngle = (float)(fraction * 360.0);
			}
		}
	}
}

int RenderInterfaceBase::prepareCamera(Scene *scene, Camera *camera) {
	RenderGlobals *globals = &api->displayFramework.renderGlobals;
	bool grouped = false;
	uint32 allPasses = scene->flags & 0x100000;

	currentCamera = camera;
	globals->depthScanExtent[0] = -9.9999999e36f;
	globals->depthScanExtent[1] = -9.9999999e36f;
	globals->depthScanReciprocal[0] = -9.9999999e36f;
	globals->depthScanReciprocal[1] = -9.9999999e36f;
	camera->farDepth = -9.9999999e36f;

	for (NodeListEntry *entry = scene->activeMeshList->head; entry; entry = entry->next) {
		Mesh *mesh = static_cast<Mesh *>(entry->item);

		if (!mesh) {
			break;
		}

		bool plain = (mesh->flags & 0x200000) == 0;

		mesh->litMask = 0;

		if (plain) {
			if (grouped) {
				globals->depthScanExtent[1] = camera->farDepth;
				camera->farDepth = -9.9999999e36f;
				grouped = false;
			}
		} else {
			grouped = true;
		}

		int pass = scene->currentPass;

		mesh->currentPass = pass;
		mesh->currentProjectedVertices = mesh->projectedVertices[pass];

		if (allPasses || (mesh->flags2 & 0x80000000) == 0) {
			uint32 meshFlags = mesh->flags;

			if ((meshFlags & 0x10000001) == 0 || (meshFlags & 0x20000000) != 0) {
				mesh->applyBlend();
				mesh->updateTransform(scene, camera);
			}
		}
	}

	if (camera->rangesFar > 0.0f) {
		camera->farDepth = camera->rangesFar;
	}

	if ((camera->flags & 0x400) != 0 && camera->farDepth < (double)camera->fogEnd) {
		camera->farDepth = camera->fogEnd;
	}

	globals->depthScanExtent[0] = camera->farDepth;

	for (int i = 0; i < 2; i++) {
		if (globals->depthScanExtent[i] <= 0.0f) {
			globals->depthScanExtent[i] = 4096.0f;
		}

		globals->depthScanReciprocal[i] = (float)(1.0 / (double)globals->depthScanExtent[i]);
	}

	return 1;
}

int RenderInterfaceBase::transformMeshes(Scene *scene, Camera *camera) {
	RenderGlobals *globals = &api->displayFramework.renderGlobals;

	currentCamera = camera;
	prepareCamera(scene, camera);
	api->currentClipFront = globals->clipFront;

	uint32 start = api->timing.readTimeStamp();
	uint32 allPasses = scene->flags & 0x100000;

	for (NodeListEntry *entry = scene->activeMeshList->head; entry; entry = entry->next) {
		Mesh *item = static_cast<Mesh *>(entry->item);

		if (!item) {
			break;
		}

		int depthIndex = (item->flags >> 21) & 1;

		camera->farDepth = globals->depthScanExtent[depthIndex];
		camera->invFarDepth = globals->depthScanReciprocal[depthIndex];

		if ((allPasses || (int32)item->flags2 >= 0) && ((!((item->flags & 0x10000001) | ((item->passFlags[item->currentPass] >> 10) & 1))) || (item->flags & 0x20000000) != 0)) {
			item->transformVertices(scene, camera);
		}
	}

	api->debugLog.debugCounterG += (int32)(api->timing.readTimeStamp() - start);
	return 1;
}

int RenderInterfaceBase::lightMeshes(Scene *scene, Camera *camera) {
	Camera *view = camera;

	if (!view) {
		view = static_cast<Camera *>(scene->cameras.head);
	}

	api->sceneMasterColor = &scene->masterColor;

	uint32 hasLitmap = scene->flags & 0x200;
	uint32 allPasses = scene->flags & 0x100000;

	if ((scene->flags & 0x400) != 0) {
		return 1;
	}

	for (Light *light = static_cast<Light *>(scene->lights.head); light; light = static_cast<Light *>(light->nextLink)) {
		if ((light->flags & 0x1022) != 0) {
			continue;
		}

		for (NodeListEntry *entry = light->excludedMeshes.head; entry; entry = entry->next) {
			if (!entry->item) {
				break;
			}

			static_cast<Mesh *>(entry->item)->setFlags(0x8000);
		}

		for (NodeListEntry *entry = scene->activeMeshList->head; entry; entry = entry->next) {
			Mesh *item = static_cast<Mesh *>(entry->item);

			if (!item) {
				break;
			}

			int32 excludedCount = light->excludedCount;
			uint32 excluded = item->flags & 0x8000;

			if (excludedCount) {
				int found = 0;

				for (int32 i = 0; i < excludedCount; i++) {
					if (item->meshId == light->excludedIds[i]) {
						found = 1;
						break;
					}
				}

				excluded |= found;
			}

			item->clearFlags(0x8000);

			if ((!hasLitmap || (item->flags & 0x400000) == 0) && (allPasses || (item->flags2 & 0x80000000) == 0) && (item->flags & 0x10020001) == 0 && (item->passFlags[item->currentPass] & 0x400) == 0 && !excluded && item->lightingFlags && item->normalInfo) {
				int pass = scene->currentPass;

				item->currentPass = pass;
				item->currentProjectedVertices = item->projectedVertices[pass];

				Matrix3 product;

				product.multiply(view->viewMatrix.m, item->normalizedRotation.m);

				int lit;

				if ((item->flags2 & 0x40) == 0) {
					lit = 1;
				} else if ((light->flags & 1) == 0) {
					if ((light->flags & 0x10) == 0) {
						lit = light->illuminateMeshOmni(item, item->litMask, &product);
					} else {
						lit = light->illuminateMeshOmniAttenuated(item, item->litMask, &product);
					}
				} else if ((light->flags & 0x10) == 0) {
					lit = light->illuminateMeshSpot(item, item->litMask, &product);
				} else {
					lit = light->illuminateMeshSpotAttenuated(item, item->litMask, &product);
				}

				if (lit) {
					item->litMask = -1;
				}
			}
		}
	}

	uint32 skipFlags = 0x10000000;

	if (hasLitmap) {
		skipFlags = 272629760;
	}

	for (NodeListEntry *entry = scene->activeMeshList->head; entry; entry = entry->next) {
		Mesh *item = static_cast<Mesh *>(entry->item);

		if (!item) {
			break;
		}

		if (!item->litMask && item->lightingFlags && (skipFlags & item->flags) == 0) {
			item->resetLightAccumulators();
		}
	}

	if (view) {
		if ((view->flags & 0x400) != 0) {
			for (NodeListEntry *entry = scene->activeMeshList->head; entry; entry = entry->next) {
				Mesh *item = static_cast<Mesh *>(entry->item);

				if (!item) {
					break;
				}

				if (!((item->flags & 0x10020001) | ((item->passFlags[item->currentPass] >> 10) & 1))) {
					if (item->lightingFlags) {
						view->applyDepthCue(item);
					}
				}
			}
		}
	}

	return 1;
}

int ScreenMap::blitSurface(void *destination, const uint32 *sourceFormat, int x0, int y0, int x1, int y1, const uint8 *source, int sourceWidth, int sourceHeight, int sourceX0, int sourceY0, int sourceX1, int sourceY1, int sourcePitch, int colorKey, char flag, int *result) {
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

	blitSurface(map->backBufferSurface, map->surfaceFormat, x0, y0, x1, y1, buffer, source->width, source->height, sourceX0, sourceY0, sourceX1, sourceY1, source->pitch, -1, 1, &source->field98);
	source->unlock(0, -1);
	return true;
}

bool ScreenMap::blitColorKey(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	ScreenMap *map = static_cast<ScreenMap *>(destination);
	uint8 keyRed = (uint8)(int64)(source->colorKey.r * 255.0);
	uint8 keyGreen = (uint8)(int64)(source->colorKey.g * 255.0);
	uint8 keyBlue = (uint8)(int64)(source->colorKey.b * 255.0);
	int colorKey = (int)(((uint32)keyRed << 16) | ((uint32)keyGreen << 8) | keyBlue);
	uint8 *buffer = static_cast<uint8 *>(source->getBuffer(1, -1));

	blitSurface(map->backBufferSurface, map->surfaceFormat, x0, y0, x1, y1, buffer, source->width, source->height, sourceX0, sourceY0, sourceX1, sourceY1, source->pitch, colorKey, 1, &source->field98);
	source->unlock(0, -1);
	return true;
}

Pixmap *RenderInterface::createPixmap(int type) {
	static const PixmapBlitFn screenMapBlitTable[4] = { ScreenMap::blitCopy, ScreenMap::blitColorKey, ScreenMap::blitCopy, ScreenMap::blitColorKey };

	if (type == 1) {
		ScreenMap *map = new ScreenMap(api);

		map->reset(1);
		map->backBufferSurface = nullptr;
		map->display = openedDisplay;
		map->renderInterface = this;
		map->blitTable = screenMapBlitTable;
		map->create(&openedDisplay->format, openedDisplay->width, openedDisplay->height, openedDisplay->pitch, nullptr, reinterpret_cast<uint8 *>(this), 1, 1, 0);

		void *surface = openedDisplay->getObject(3);

		map->backBufferSurface = surface;

		int32 surfaceWidth;
		int32 surfaceHeight;
		int32 surfacePitch;

		static_cast<HwDevice *>(surface)->getBackBufferInfo(&surfaceWidth, &surfaceHeight, &surfacePitch, map->surfaceFormat);
		map->renderInterface = this;
		map->displayRelative = true;
		return map;
	}

	Pixmap *pixmap = new Pixmap(api, (char)type, nullptr, 0, 0);

	pixmap->renderInterface = this;
	return pixmap;
}

bool ScreenMap::resizeToDisplay(int displayWidth, int displayHeight, int displayPitch) {
	width = displayWidth;
	height = displayHeight;
	pitch = displayPitch;
	return true;
}

void *ScreenMap::getBuffer(int frame, int flag) {
	return display->lock(1);
}

bool ScreenMap::unlock(int frame, int flag) {
	display->unlock(0);
	return true;
}

void *LegacyScreenMap::getBuffer(int frame, int flag) {
	return display->lock(1);
}

bool LegacyScreenMap::unlock(int frame, int flag) {
	display->unlock(0);
	return true;
}

bool RenderInterface::processVertices(E3dApi *api, HwScreenVertex **buffer, const float *viewMatrix, const float *vertices, int32 vertexCount) {
	if (!vertexCount) {
		return false;
	}

	DisplayDevice *device = api->displayDevice;

	if (!*buffer) {
		*buffer = static_cast<HwScreenVertex *>(calloc((size_t)vertexCount + 8, sizeof(HwScreenVertex)));

		if (!*buffer) {
			api->debugLog.showMessage("Error in vertex buffers!");
			return false;
		}
	}

	device->setTransform(kHwTransformView, viewMatrix);

	float combined[16];
	float intermediate[16];
	const float *world = device->worldMatrix;
	const float *view = device->viewMatrix;
	const float *projection = device->projectionMatrix;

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
			::warning("RenderInterface::processVertices(): vertex %d has a zero w", i);
			output[i].x = 0.0f;
			output[i].y = 0.0f;
			output[i].z = 0.0f;
			output[i].rhw = 0.0f;
			continue;
		}

		float inverse = 1.0f / clipW;

		output[i].x = (float)device->viewportX + (clipX * inverse + 1.0f) * 0.5f * (float)device->viewportWidth;
		output[i].y = (float)device->viewportY + (1.0f - clipY * inverse) * 0.5f * (float)device->viewportHeight;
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
	E3dApi *api = mesh->api;
	RenderGlobals *globals = &api->displayFramework.renderGlobals;
	RenderMesh *renderMesh = static_cast<RenderMesh *>(mesh);
	uint16 *faceVertexIndices = mesh->faceVertexIndices;
	uint16 *faceNormalIndices = mesh->faceNormalIndices;
	float *faceUvs = mesh->faceUvs;
	uint32 lighting = (~api->currentScene->flags >> 10) & 1;

	if ((material->flagsD & 2) != 0 && !faceUvs) {
		int result = api->debugLog.showMessage("DEL TUO SIGNORE! la mesh %s non ha mappatura e usa il materiale %s", mesh->name, material->name);

		material->flagsD &= ~2u;
		return result;
	}

	Texture *texture = material->texture;
	const uint8 *normalIndexBytes = reinterpret_cast<const uint8 *>(faceNormalIndices) + first;
	float *uvPointer = faceUvs ? &faceUvs[first] : nullptr;
	bool textured = (material->flagsD & 2) != 0 && texture;

	if (texture && texture->subTextures) {
		material->applyRenderStates(2, -1, 0);
	} else {
		material->applyRenderStates(-1, -1, 0);
	}

	HwVertex *vertexBuffer = globals->vertexBuffer;

	globals->vertexWriteIndex = 0;

	double red = (double)material->diffuse.r * (double)api->sceneMasterColor->r * 255.0;
	double green = (double)api->sceneMasterColor->g * (double)material->diffuse.g * 255.0;
	double blue = (double)api->sceneMasterColor->b * (double)material->diffuse.b * 255.0;
	double alphaValue = (double)api->sceneMasterColor->a * (double)material->opacity * 255.0;

	if (alphaValue < 0.0) {
		alphaValue = 0.0;
	}

	if (alphaValue > 255.0) {
		alphaValue = 255.0;
	}

	if (red < 0.0) {
		red = 0.0;
	}

	if (red > 255.0) {
		red = 255.0;
	}

	if (green < 0.0) {
		green = 0.0;
	}

	if (green > 255.0) {
		green = 255.0;
	}

	if (blue < 0.0) {
		blue = 0.0;
	}

	if (blue > 255.0) {
		blue = 255.0;
	}

	int64 alpha = (int64)alphaValue;
	double sine = 0.0;
	double cosine = 0.0;

	if (texture && (texture->flags & 0x80000) != 0) {
		double radians = (double)texture->rotationAngle * 3.141592653589793 * 0.005555555555555556;

		sine = sin(radians);
		cosine = cos(radians);
	}

	if ((material->flagsB & 0x400) != 0) {
		double fade = 0.0;
		float depth = (&mesh->maxZ.x)[mesh->currentPass];
		float nearDistance = material->distanceNear;
		float farDistance = material->distanceFar;

		if (depth > (double)nearDistance) {
			if (depth < (double)farDistance) {
				fade = ((double)farDistance - (double)depth) / ((double)farDistance - (double)nearDistance);
			}
		} else {
			fade = 1.0;
		}

		alpha = (int64)(fade * (double)material->opacity * 255.0);
	}

	uint32 alphaShifted = (uint32)alpha << 8;
	uint32 constantColor = (uint32)(int64)blue | ((((uint32)(int64)green) | (((alphaShifted | (uint32)(int64)red) << 8))) << 8);
	bool spriteQuad = (mesh->flags & 0x40000) != 0 && mesh->attachment && static_cast<MeshSprite *>(mesh->attachment)->useUvRect;
	HwScreenVertex spriteVertices[5];
	HwScreenVertex *projected;

	if (!spriteQuad) {
		projected = RenderInterface::lockVertexBuffer(renderMesh->vertexBuffer);
	} else {
		const float *meshVertices = mesh->vertices;

		for (int i = 0; i < 5; i++) {
			if (i < mesh->vertexCount) {
				spriteVertices[i].x = api->windowWidth * meshVertices[3 * i];
				spriteVertices[i].y = api->windowHeight * meshVertices[3 * i + 1];
			} else {
				::warning("RenderInterface::drawMeshFaces(): sprite quad reads past the vertices");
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
				::warning("RenderInterface::drawMeshFaces(): vertex buffer too small");
				break;
			}

			HwVertex *target = &vertexBuffer[slot];
			const uint8 *normalPointer = indexBytes;
			float *uv = uvPointer;

			for (int corner = 0; corner < 3; corner++) {
				uint16 vertexIndex = *reinterpret_cast<const uint16 *>(normalPointer + vertexDelta);
				uint16 normalIndex = *reinterpret_cast<const uint16 *>(normalPointer);
				const HwScreenVertex *screen = &projected[vertexIndex];
				float *accumulators = mesh->lightAccumulators;

				target->x = screen->x;
				target->y = screen->y;
				target->z = screen->z;
				target->rhw = screen->rhw;

				if (lighting && material->flagsC && accumulators) {
					int64 lightRed = (int64)(red * (double)accumulators[4 * normalIndex]);
					int64 lightGreen = (int64)(green * (double)accumulators[4 * normalIndex + 1]);
					int64 lightBlue = (int64)(blue * (double)accumulators[4 * normalIndex + 2]);

					target->diffuse = (uint32)lightBlue | ((((uint32)lightGreen) | ((alphaShifted | (uint32)lightRed) << 8)) << 8);
				} else {
					target->diffuse = constantColor;
				}

				if (textured) {
					if ((texture->flags & 0x20000) != 0) {
						const float *normals = &mesh->viewNormals[4 * normalIndex];

						target->u = (float)(((double)normals[1] * (double)texture->uScale + 1.0) * 0.5);
						target->v = (float)((1.0 - (double)normals[2] * (double)texture->vScale) * 0.5);
					} else {
						target->u = texture->uScale * uv[0];
						target->v = uv[1] * texture->vScale;
					}

					uint32 textureFlags = texture->flags;

					if ((textureFlags & 0xC0000) != 0) {
						if ((textureFlags & 0x80000) != 0) {
							double offsetU = (double)target->u - (double)texture->pivotU;
							double offsetV = (double)target->v - (double)texture->pivotV;

							target->u = (float)(offsetU * cosine - offsetV * sine + (double)texture->pivotU);
							target->v = (float)(offsetV * cosine + offsetU * sine + (double)texture->pivotV);
						}

						if ((texture->flags & 0x40000) != 0) {
							target->u = texture->offsetU + target->u;
							target->v = texture->offsetV + target->v;
						}
					}

					if (texture->subTextures) {
						float frameU;
						float frameV;

						texture->subTextures->getFrameInfo(&frameU, &frameV);
						target->u = texture->subTextures->uStep * target->u + frameU;
						target->v = texture->subTextures->vStep * target->v + frameV;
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
		RenderInterface::unlockVertexBuffer(renderMesh->vertexBuffer);
	}

	int result = api->displayDevice->renderDevice->drawPrimitive(kHwTriangleList, vertexBuffer, globals->vertexWriteIndex + 3, 1);

	if ((material->flagsB & 0x20) != 0) {
		return invokeMaterialCallbacks(mesh, material, first, count);
	}

	return result;
}

int RenderInterface::drawParticleQuads(Mesh *mesh, Material *material, int first, int count) {
	E3dApi *api = mesh->api;
	RenderGlobals *globals = &api->displayFramework.renderGlobals;
	RenderMesh *renderMesh = static_cast<RenderMesh *>(mesh);
	RenderContext *current = RenderContext::getCurrent(api);
	Texture *texture = material->texture;

	material->applyRenderStates(-1, -1, 0);

	HwVertex *vertexBuffer = globals->vertexBuffer;

	globals->vertexWriteIndex = 0;

	double red = (double)material->diffuse.r * (double)api->sceneMasterColor->r * 255.0;
	double green = (double)api->sceneMasterColor->g * (double)material->diffuse.g * 255.0;
	double blue = (double)api->sceneMasterColor->b * (double)material->diffuse.b * 255.0;
	double alphaValue = (double)api->sceneMasterColor->a * (double)material->opacity * 255.0;

	if (alphaValue < 0.0) {
		alphaValue = 0.0;
	}

	if (alphaValue > 255.0) {
		alphaValue = 255.0;
	}

	if (red < 0.0) {
		red = 0.0;
	}

	if (red > 255.0) {
		red = 255.0;
	}

	if (green < 0.0) {
		green = 0.0;
	}

	if (green > 255.0) {
		green = 255.0;
	}

	if (blue < 0.0) {
		blue = 0.0;
	}

	if (blue > 255.0) {
		blue = 255.0;
	}

	int32 alpha = (int32)(int64)alphaValue;

	if ((material->flagsB & 0x400) != 0) {
		double fade = 0.0;
		float depth = (&mesh->maxZ.x)[mesh->currentPass];
		float nearDistance = material->distanceNear;
		float farDistance = material->distanceFar;

		if (depth > (double)nearDistance) {
			if (depth < (double)farDistance) {
				fade = ((double)farDistance - (double)depth) / ((double)farDistance - (double)nearDistance);
			}
		} else {
			fade = 1.0;
		}

		alpha = (int32)(int64)(fade * (double)material->opacity * 255.0);
	}

	const int firstIndices[3] = { 0, 1, 2 };
	const int secondIndices[3] = { 0, 2, 3 };
	float halfWidth = (float)((double)material->particleParamA * (double)current->projScaleX * (double)current->farDepth);
	float halfHeight = (float)((double)material->particleParamB * (double)current->projScaleY);
	float uvFirst[6] = { 9.999999747378752e-05f, 9.999999747378752e-05f, 9.999999747378752e-05f, 0.9998999834060669f, 0.9998999834060669f, 0.9998999834060669f };
	float uvSecond[6] = { 9.999999747378752e-05f, 9.999999747378752e-05f, 0.9998999834060669f, 0.9998999834060669f, 0.9998999834060669f, 9.999999747378752e-05f };

	halfHeight = (float)((double)halfHeight * (double)current->farDepth);

	float negativeHeight = -halfHeight;

	if (texture) {
		uint32 textureFlags = texture->flags;

		if ((textureFlags & 0xC0000) != 0) {
			double radians = (double)texture->rotationAngle * 3.141592653589793 * 0.005555555555555556;
			float sine = (float)sin(radians);
			double cosine = cos(radians);

			for (int i = 0; i < 6; i++) {
				float *pair = i < 3 ? &uvFirst[2 * i] : &uvSecond[2 * (i - 3)];

				if ((textureFlags & 0x80000) != 0) {
					double offsetU = (double)pair[0] - (double)texture->pivotU;
					double offsetV = (double)pair[1] - (double)texture->pivotV;

					pair[0] = (float)(offsetU * cosine - offsetV * (double)sine + (double)texture->pivotU);
					pair[1] = (float)(offsetV * cosine + offsetU * (double)sine + (double)texture->pivotV);
				}

				if ((textureFlags & 0x40000) != 0) {
					pair[0] = texture->offsetU + pair[0];
					pair[1] = texture->offsetV + pair[1];
				}
			}
		}
	}

	HwScreenVertex *projected = RenderInterface::lockVertexBuffer(renderMesh->vertexBuffer);
	int32 slot = 0;

	for (int32 i = 0; i < mesh->vertexCount; i++) {
		float *accumulators = &mesh->lightAccumulators[4 * i];
		int64 lightRed = (int64)(red * (double)accumulators[0]);
		int64 lightGreen = (int64)(green * (double)accumulators[1]);
		int64 lightBlue = (int64)(blue * (double)accumulators[2]);
		uint32 color = (uint32)lightBlue | ((((uint32)lightGreen) | ((((uint32)alpha << 8) | (uint32)lightRed) << 8)) << 8);
		float size = (float)((double)accumulators[3] * (double)projected[i].rhw);
		float deltaX = (float)((double)size * (double)halfWidth);
		float deltaY = (float)((double)size * (double)negativeHeight);
		float corners[4][4];

		corners[0][0] = projected[i].x - deltaX;
		corners[0][1] = projected[i].y - deltaY;
		corners[1][0] = corners[0][0];
		corners[1][1] = deltaY + projected[i].y;
		corners[2][0] = deltaX + projected[i].x;
		corners[2][1] = corners[1][1];
		corners[3][0] = corners[2][0];
		corners[3][1] = corners[0][1];

		for (int c = 0; c < 4; c++) {
			corners[c][2] = projected[i].z;
			corners[c][3] = projected[i].rhw;
		}

		if (slot + 9 > globals->vertexCapacity) {
			::warning("RenderInterface::drawParticleQuads(): vertex buffer too small");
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

	RenderInterface::unlockVertexBuffer(renderMesh->vertexBuffer);

	int result = api->displayDevice->renderDevice->drawPrimitive(kHwTriangleList, vertexBuffer, globals->vertexWriteIndex + 3, 1);

	if ((material->flagsB & 0x20) != 0) {
		return invokeMaterialCallbacks(mesh, material, first, count);
	}

	return result;
}

} // End of namespace E3d
} // End of namespace ZeroComico
