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

#include "common/debug.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/ustr.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/hw_renderer/g_scene_hw.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const float kFixedPointScale = 65536.0f;
static const float kMinEdgeHeight = 0.000001f;

GScene *Gk3Engine::getScene(int handle) {
	int32 index = handle & 0xFFFF;
	if (index >= _sceneTable->getCount())
		error("Gk3Engine::getScene(): the handle %d is outside the table of %d entries", handle, _sceneTable->getCount());

	return (GScene *)getHandleObject(_sceneTable, handle, "getScene");
}

int Gk3Engine::loadScene(const char *name, const char *lightMapName, int loadNow) {
	int32 index;
	GScene *scene = (GScene *)_sceneTable->findByName(name, &index);
	if (scene) {
		scene->setLightMapName(lightMapName);
	} else {
		if (_hardwareRenderer)
			scene = new GSceneHW(name, lightMapName);
		else
			scene = new GSceneSW(name, lightMapName);

		if (index == -1)
			index = _sceneTable->add(scene);
		else
			_sceneTable->setAtGrow(index, scene);
	}

	if (loadNow)
		scene->load();

	return makeResourceHandle(scene, index);
}

int Gk3Engine::loadSceneHandle(const char *name, int loadNow) {
	return loadScene(name, nullptr, loadNow);
}

bool Gk3Engine::hasSceneModel(int scene, const char *name) {
	return getScene(scene)->hasModel(name);
}

int Gk3Engine::isSceneModelVisible(int scene, const char *name) {
	return getScene(scene)->isModelVisible(name);
}

int Gk3Engine::lockScene(int scene) {
	return getScene(scene)->lock();
}

int Gk3Engine::unlockScene(int scene) {
	return getScene(scene)->unlock();
}

void Gk3Engine::unloadSceneIfUnlocked(int scene) {
	GScene *object = getScene(scene);
	if (object->getLockCount() <= 0)
		object->unload();
}

void Gk3Engine::getSceneName(int scene, char *buffer, int32 size) {
	copyStringTruncating(buffer, getScene(scene)->getName(), size, -1);
}

int Gk3Engine::pickSceneScreenPoint(int scene, const Point *point, char *outModelName, char *outTextureName, int32 nameSize, Vec3 *outPoint) {
	return getScene(scene)->pickScreenPoint(point, outModelName, outTextureName, nameSize, outPoint);
}

int Gk3Engine::traceSceneRay(int scene, const Vec3 *start, const Vec3 *end, char *outModelName, int32 nameSize, Vec3 *outPoint, const char *modelName, uint32 *outTexel, int32 *outLightColor, char *outTextureName) {
	return getScene(scene)->traceRay(start, end, outModelName, nameSize, outPoint, modelName, outTexel, outLightColor, outTextureName);
}

void Gk3Engine::setSceneLightMapName(int scene, const char *name) {
	getScene(scene)->setLightMapName(name);
	onSceneChanged(scene);
}

void Gk3Engine::setSceneModelTexture(int scene, const char *modelName, int texture) {
	GTexture *object = getTexture(texture);
	if (!object) {
		warning("Gk3Engine::setSceneModelTexture(): the texture handle %d is invalid", texture);
		return;
	}

	getScene(scene)->setModelTexture(modelName, object, true);
	onSceneChanged(scene);
}

void Gk3Engine::reloadScene(int scene) {
	GScene *object = getScene(scene);
	int lockCount = object->getLockCount();

	while (object->getLockCount() > 0)
		object->unlock();

	getScene(scene)->reload();

	for (int i = 0; i < lockCount; i++)
		object->lock();

	onSceneChanged(scene);
}

void Gk3Engine::renderScene(int scene, int argument) {
	if (!getRasterState()->sceneDepth)
		error("Attempt to render without calling StartRender");

	getScene(scene)->render(argument);
}

void Gk3Engine::unloadUnlockedScenes() {
	for (int32 i = 0; i < _sceneTable->getCount(); i++) {
		GScene *object = (GScene *)*_sceneTable->elementAt(i);
		if (object && object->getLockCount() <= 0)
			object->unload();
	}
}

BoundingBox *Gk3Engine::getSceneModelBounds(BoundingBox *out, int scene, const char *name) {
	BoundingBox bounds;

	getScene(scene)->getModelBounds(&bounds, name);
	*out = bounds;
	return out;
}

void Gk3Engine::setAllSceneModelsVisible(int scene, int visible) {
	getScene(scene)->setAllModelsVisible(visible);
	onSceneChanged(scene);
}

void Gk3Engine::setSceneModelVisible(int scene, const char *modelName, int visible) {
	GScene *object = getScene(scene);
	if (object->isModelVisible(modelName) != visible) {
		object->setModelVisible(modelName, visible);
		onSceneChanged(scene);
	}
}

void Gk3Engine::invalidateSceneTexture(int scene, int texture) {
	GScene *object = getScene(scene);
	GTexture *textureObject = getTexture(texture);
	if (!textureObject) {
		warning("Gk3Engine::invalidateSceneTexture(): the texture handle %d is invalid", texture);
		return;
	}

	object->invalidateTexture(textureObject);
	onSceneChanged(scene);
}

void Gk3Engine::rebuildSceneSurfaces(int scene) {
	getScene(scene)->rebuildSurfaces();
}

void Gk3Engine::uploadSceneLightmaps(int scene) {
	getScene(scene)->uploadLightmaps();
}

int Gk3Engine::getSprite(const char *name, int loadNow, int flags) {
	int32 index;
	GSprite *sprite = (GSprite *)_spriteTable->findByName(name, &index);
	if (!sprite) {
		sprite = new GSprite(name, flags);

		if (index == -1)
			index = _spriteTable->add(sprite);
		else
			_spriteTable->setAtGrow(index, sprite);
	}

	if (loadNow)
		sprite->load();

	return makeResourceHandle(sprite, index);
}

int Gk3Engine::loadSprite(const char *name, int flags) {
	int32 index;
	GSprite *sprite = (GSprite *)_spriteTable->findByName(name, &index);
	if (sprite) {
		sprite->load();
		return makeResourceHandle(sprite, index);
	}

	sprite = new GSprite(name, flags);
	if (sprite->loadIfExists()) {
		if (index == -1)
			index = _spriteTable->add(sprite);
		else
			_spriteTable->setAtGrow(index, sprite);

		return makeResourceHandle(sprite, index);
	}

	delete sprite;
	return 0;
}

int Gk3Engine::createSprite(const char *name, int32 width, int32 height, int flags) {
	GSprite *sprite = new GSprite(name, flags);

	sprite->create(width, height);
	sprite->lock();

	int32 index = _spriteTable->add(sprite);
	return makeResourceHandle(sprite, index);
}

void Gk3Engine::blitSprite(int destination, int source, const Point *position, const Rect *sourceRect, const BlitFx *fx) {
	GSprite *sourceSprite = getSpriteObject(source);
	GSprite *destinationSprite = getSpriteObject(destination);
	if (!sourceSprite || !destinationSprite)
		return;

	destinationSprite->blit(sourceSprite, position, sourceRect, fx);
}

void Gk3Engine::blitTextureToSprite(int spriteHandle, int textureHandle, const Point *position, const Rect *clipRect, const BlitFx *fx) {
	GTexture *texture = getTexture(textureHandle);
	GSprite *sprite = getSpriteObject(spriteHandle);
	if (!texture || !sprite)
		return;

	sprite->blitTexture(texture, position, clipRect, fx);
}

void Gk3Engine::addSpriteRef(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->lock();
}

void Gk3Engine::releaseSpriteRef(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->unlock();
}

void Gk3Engine::reloadSpriteByName(const char *name) {
	GSprite *sprite = (GSprite *)_spriteTable->findByName(name, nullptr);
	if (sprite)
		sprite->unlockAll();
}

const Point *Gk3Engine::getSpriteSize(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return nullptr;

	return sprite->getSurface()->getSize();
}

void Gk3Engine::setSpriteTransparent(int handle, uint8 transparent) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->setTransparent(transparent);
}

void Gk3Engine::setSpritePixelHitTest(int handle, bool enabled) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->setPixelHitTest(enabled);
}

void Gk3Engine::unloadSpriteIfUnused(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	if (sprite->getLockCount() <= 0)
		sprite->unload();
}

bool Gk3Engine::isSpritePixelOpaque(int handle, const Point *point) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return false;

	return sprite->hitTest(point);
}

void *Gk3Engine::lockSpritePixels(int handle, int32 *pitch) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return nullptr;

	if (pitch)
		*pitch = sprite->getSurface()->getPitch();

	return sprite->lockBits();
}

bool Gk3Engine::saveSprite(int handle, const char *name, int unused) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return false;

	return sprite->getSurface()->save(name, 2, 1);
}

void Gk3Engine::resizeSprite(int handle, const Point *size, bool force) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->resize(size, force);
}

void Gk3Engine::unlockSpritePixels(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->unlockBits();
}

bool Gk3Engine::copySpriteName(int handle, char *destination, int32 size) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return false;

	return copyStringTruncating(destination, sprite->getName(), size, -1);
}

uint32 Gk3Engine::getSpritePixel(int handle, int32 x, int32 y) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return 0;

	return sprite->getPixel(x, y);
}

void Gk3Engine::unloadUnreferencedSprites() {
	for (int32 i = 0; i < _spriteTable->getCount(); i++) {
		GResource *resource = (GResource *)*_spriteTable->elementAt(i);
		if (resource && resource->getLockCount() <= 0)
			resource->unload();
	}
}

void Gk3Engine::reloadSprites() {
	int32 count = _spriteTable->getCount();

	for (int32 i = 0; i < count; i++) {
		GSprite *sprite = (GSprite *)*_spriteTable->elementAt(i);
		if (sprite && (sprite->getFlags() & 2) == 0) {
			int lockCount = sprite->getLockCount();
			if (lockCount <= 0 || (sprite->getFlags() & 4) != 0) {
				sprite->unlockAll();
				sprite->unload();

				for (int j = 0; j < lockCount; j++)
					sprite->lock();
			}
		}
	}
}

void Gk3Engine::fillSpriteRectFactor(int handle, uint32 color, const Rect *rect, float factor) {
	BlitFx fx;

	fx.function = factor != 1.0;
	fx.srcOpacity = factor;
	fillSpriteRect(handle, color, rect, &fx);
}

void Gk3Engine::fillSpriteRect(int handle, uint32 color, const Rect *rect, const BlitFx *fx) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->fillRect(color, rect, fx);
}

int Gk3Engine::getSpriteHandle(const char *name, int loadNow, int flags) {
	return getSprite(name, loadNow, flags);
}

void Gk3Engine::dumpLoadedObjects() {
	int32 total = 0;

	debug("----------------------------------------------------------");
	debug("Name                                X    Y   Bytes    Type Lock      Age");

	for (int32 i = 0; i < _spriteTable->getCount(); i++) {
		GSprite *sprite = (GSprite *)*_spriteTable->elementAt(i);
		if (sprite && sprite->isLoaded() && (sprite->getFlags() & 2) == 0) {
			int lockFlag = sprite->getLockCount() > 0;
			uint32 age = _frameCounter - sprite->getLastUseFrame();

			sprite->touch();

			const Point *size = sprite->getSurface()->getSize();
			int32 bytes = 2 * size->y * size->x;

			debug("%s", Common::String::format("%-32s %4d %4d %7d sprite %4d %8d", sprite->getName(), size->x, size->y, bytes, lockFlag, (int)age).c_str());
			total += bytes;
		}
	}

	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GTexture *texture = (GTexture *)*_textureTable->elementAt(i);
		if (texture && texture->isLoaded()) {
			int lockFlag = texture->getLockCount() > 0;
			uint32 age = _frameCounter - texture->getLastUseFrame();
			GSurface *surface = texture->getSurface(0);
			if (surface) {
				const Point *size = surface->getSize();
				int32 bytes = 2 * size->y * size->x;

				debug("%s", Common::String::format("%-32s %4d %4d %7d texture %4d %8d", texture->getName(), size->x, size->y, bytes, lockFlag, (int)age).c_str());
				total += bytes;
			}
		}
	}

	debug("                                             Total");
	debug("%s", Common::String::format("                                          %8d", total).c_str());
	debug("----------------------------------------------------------");
}

int Gk3Engine::loadTexture(const char *name, int loadNow, int format, int quality) {
	int32 index;
	GTexture *texture = (GTexture *)_textureTable->findByName(name, &index);
	if (!texture) {
		texture = new GTexture(name, format, quality);

		if (index == -1)
			index = _textureTable->add(texture);
		else
			_textureTable->setAtGrow(index, texture);
	}

	if (loadNow)
		texture->load();

	return makeResourceHandle(texture, index);
}

int Gk3Engine::createTexture(const char *name, int32 width, int32 height, int format) {
	GTexture *texture = new GTexture(name, format, 2);
	Point size(width, height);

	texture->create(&size, true);
	texture->lock();

	int32 index = _textureTable->add(texture);
	return makeResourceHandle(texture, index);
}

void Gk3Engine::unloadTexture(int handle) {
	GTexture *texture = getTexture(handle);
	if (!texture)
		return;

	if (texture->getLockCount() <= 0)
		texture->unload();
}

int Gk3Engine::lockTexture(int handle) {
	GTexture *texture = getTexture(handle);
	if (!texture)
		return 0;

	return texture->lock();
}

int Gk3Engine::unlockTexture(int handle) {
	GTexture *texture = getTexture(handle);
	if (!texture)
		return 0;

	return texture->unlock();
}

Point Gk3Engine::getTextureSize(int handle) {
	GTexture *texture = getTexture(handle);
	Point size(0, 0);

	if (texture) {
		GSurface *surface = texture->getSurface(0);
		if (surface)
			size = *surface->getSize();
	}

	return size;
}

void Gk3Engine::unloadAllTextures() {
	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GResource *resource = (GResource *)*_textureTable->elementAt(i);
		if (resource && resource->getLockCount() <= 0)
			resource->unload();
	}
}

void Gk3Engine::reloadTextures() {
	int32 count = _textureTable->getCount();

	for (int32 i = 0; i < count; i++) {
		GTexture *texture = (GTexture *)*_textureTable->elementAt(i);
		if (texture) {
			int lockCount = texture->getLockCount();
			if (lockCount <= 0 || (texture->getFlags() & 4) != 0) {
				texture->unlockAll();
				texture->unload();

				for (int j = 0; j < lockCount; j++)
					texture->lock();
			}
		}
	}
}

void Gk3Engine::copyTexture(int destination, int source, const Point *position, const Rect *clipRect, const BlitFx *fx) {
	GTexture *sourceTexture = getTexture(source);
	GTexture *destinationTexture = getTexture(destination);
	if (!sourceTexture || !destinationTexture)
		return;

	destinationTexture->copyFrom(sourceTexture, position, clipRect, fx);
}

int Gk3Engine::loadTextureHandle(const char *name, int loadNow, int format) {
	return loadTexture(name, loadNow, format, 2);
}

Rect Gk3Engine::drawTextOnSprite(int spriteHandle, const char *text, const Point *position, uint32 color, uint32 backColor) {
	GSprite *sprite = getSpriteObject(spriteHandle);
	GSurface *surface = sprite->getSurface();
	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	int32 width = font->getStringWidth(text);
	int32 height = font->getFontHeight();
	Rect result(position->x, position->y, position->x + width, position->y + height);

	if (backColor != 0xFF00FF)
		surface->fillRect(backColor, &result, nullptr);

	Graphics::Surface target;
	Graphics::PixelFormat format(2, 5, 6, 5, 0, 11, 5, 0, 0);

	target.init(surface->getWidth(), surface->getHeight(), surface->getPitch(), sprite->lockBits(), format);
	font->drawString(&target, text, position->x, position->y, width, format.RGBToColor(color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF));
	sprite->unlockBits();
	return result;
}

Rect Gk3Engine::updateFpsDisplay() {
	int32 time = getTime();

	_fpsSampleFrames++;

	if (time - _fpsSampleTime > 500) {
		int32 elapsed = time - _fpsSampleTime;

		_fpsSampleTime = time;

		double sample = (double)_fpsSampleFrames * 1000.0;

		_fpsSampleFrames = 0;
		_smoothedFps = (float)((sample / (double)elapsed + _smoothedFps) * 0.5);
	}

	Rect result(0, 0, 0, 0);

	if (_smoothedFps != -1.0f) {
		Common::String text;

		if (_softwareRenderer) {
			SoftRasterState *raster = getRasterState();

			text = Common::String::format("%.1f fps, %d surfs built, %d/%d tris, surf cache %d", _smoothedFps, raster->statSurfacesBuilt, raster->statTrianglesDrawn, raster->statTrianglesSubmitted, (int32)_sceneSWState->surfaceCacheBytes);
		} else {
			SoftRasterState *raster = getRasterState();

			text = Common::String::format("%.1f fps, %d/%d tris", _smoothedFps, raster->statTrianglesDrawn, raster->statTrianglesSubmitted);
		}

		if (_displayConfig.fullScreen) {
			const Point origin(0, 0);

			result = drawTextOnSprite(_primarySprite, text.c_str(), &origin, 0xFFFFFF, 0);
		} else {
			g_system->setWindowCaption(Common::U32String(text));
		}
	}

	return result;
}

void Gk3Engine::drawShadowQuad(const Vec3 *corner0, const Vec3 *corner1) {
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();
	GVertex quad[4];

	memset(quad, 0, sizeof(quad));

	Vec3 corner;

	state->viewMatrix.transformPoints(&quad[0].x, &corner0->x, 1, 12);

	corner.x = corner1->x;
	corner.y = corner0->y;
	corner.z = corner0->z;
	state->viewMatrix.transformPoints(&quad[1].x, &corner.x, 1, 12);
	state->viewMatrix.transformPoints(&quad[2].x, &corner1->x, 1, 12);

	corner.x = corner0->x;
	corner.y = corner1->y;
	corner.z = corner1->z;
	state->viewMatrix.transformPoints(&quad[3].x, &corner.x, 1, 12);

	quad[0].u = raster->shadowUvMin;
	quad[0].v = raster->shadowUvMin;
	quad[1].u = raster->shadowUvMax;
	quad[1].v = raster->shadowUvMin;
	quad[2].u = raster->shadowUvMax;
	quad[2].v = raster->shadowUvMax;
	quad[3].u = raster->shadowUvMin;
	quad[3].v = raster->shadowUvMax;
	g_engine->resetDrawnExtents();

	uint16 faces[4];
	uint32 faceColor = 0xFFFFFFFF;

	faces[0] = 0;
	faces[1] = 1;
	faces[2] = 2;
	faces[3] = 0;

	HwDeviceInfo *info = g_engine->getHwDeviceInfo();

	if (g_engine->isHardwareRenderer())
		GSceneHW::setBlendStates(info, false);

	for (int32 i = 0; i < 2; i++) {
		GVertex triangle[3];

		triangle[0] = quad[0];
		triangle[1] = quad[i + 1];
		triangle[2] = quad[i + 2];

		if (g_engine->isHardwareRenderer())
			drawFacesHardware(triangle, 3, faces, 1, 0x3F, &faceColor, true);
		else
			drawPerspectiveTriangles(triangle, 3, faces, 1, 0x3F, &faceColor, true);
	}

	if (g_engine->isHardwareRenderer()) {
		GSceneHW::applyRenderState(info, kHwStateAlphaBlendEnable, 0);
		GSceneHW::applyRenderState(info, kHwStateZWriteEnable, 1);
	}
}

void Gk3Engine::fillShadowTriangle(GVertex *first, GVertex *second, GVertex *third) {
	SoftRasterState *raster = g_engine->getRasterState();
	GVertex *a = first;
	GVertex *b = second;
	GVertex *c = third;

	if ((third->y - first->y) * (second->x - first->x) - (second->y - first->y) * (third->x - first->x) < 0.001f)
		return;

	raster->statTrianglesDrawn++;

	while (true) {
		int32 topRow = floatBitsToInt(a->v2);
		if (topRow <= floatBitsToInt(b->v2) && topRow <= floatBitsToInt(c->v2))
			break;

		GVertex *rotated = a;

		a = b;
		b = c;
		c = rotated;
	}

	int32 topRow = floatBitsToInt(a->v2);
	int32 rowB = floatBitsToInt(b->v2);
	int32 rowC = floatBitsToInt(c->v2);
	if (topRow >= rowB && topRow >= rowC)
		return;

	float leftHeight = c->y - a->y;
	if (leftHeight > kMinEdgeHeight) {
		float slope = (c->x - a->x) * (1.0f / leftHeight) * kFixedPointScale;

		raster->shadowLeftEdgeSlope = floatToInt32(slope);
		raster->shadowLeftEdgeX = floatBitsToInt(a->u2);
	}

	float rightHeight = b->y - a->y;
	if (rightHeight > kMinEdgeHeight) {
		float slope = (b->x - a->x) / rightHeight * kFixedPointScale;

		raster->shadowRightEdgeSlope = floatToInt32(slope);
		raster->shadowRightEdgeX = floatBitsToInt(a->u2);
	}

	if (rowB >= rowC) {
		if (rowB > topRow) {
			fillShadowRows(topRow, rowC);

			float lowerHeight = b->y - c->y;
			if (lowerHeight > kMinEdgeHeight) {
				float slope = (b->x - c->x) * (1.0f / lowerHeight) * kFixedPointScale;

				raster->shadowLeftEdgeSlope = floatToInt32(slope);
				raster->shadowLeftEdgeX = floatBitsToInt(c->u2);
			}

			fillShadowRows(rowC, rowB);
		}
	} else {
		fillShadowRows(topRow, rowB);

		float lowerHeight = c->y - b->y;
		if (lowerHeight > kMinEdgeHeight) {
			float slope = (c->x - b->x) / lowerHeight * kFixedPointScale;

			raster->shadowRightEdgeSlope = floatToInt32(slope);
			raster->shadowRightEdgeX = floatBitsToInt(b->u2);
		}

		fillShadowRows(rowB, rowC);
	}
}

void Gk3Engine::fillShadowRows(int32 firstRow, int32 endRow) {
	SoftRasterState *raster = g_engine->getRasterState();
	uint32 index = (uint32)raster->softRowOffsets[firstRow] >> 1;

	for (int32 row = firstRow; row < endRow; row++) {
		int32 count = (raster->shadowRightEdgeX >> 16) - (raster->shadowLeftEdgeX >> 16);
		if (count > 0)
			fillWords16(&raster->softBackBufferBits[index + (raster->shadowLeftEdgeX >> 16)], raster->softFlatColor, count);

		raster->shadowLeftEdgeX += raster->shadowLeftEdgeSlope;
		index += raster->softRowPitchPixels;
		raster->shadowRightEdgeX += raster->shadowRightEdgeSlope;
	}
}

Vec2 *Gk3Engine::minPoint2(Vec2 *out, const Vec2 *first, const Vec2 *second) {
	const float *y = &second->y;
	const float *x = &second->x;

	if (second->y >= first->y)
		y = &first->y;

	if (second->x >= first->x)
		x = &first->x;

	float resultX = *x;
	float resultY = *y;

	out->x = resultX;
	out->y = resultY;
	return out;
}

Vec2 *Gk3Engine::maxPoint2(Vec2 *out, const Vec2 *first, const Vec2 *second) {
	const float *y = &second->y;
	const float *x = &second->x;

	if (first->y >= second->y)
		y = &first->y;

	if (first->x >= second->x)
		x = &first->x;

	float resultX = *x;
	float resultY = *y;

	out->x = resultX;
	out->y = resultY;
	return out;
}

} // End of namespace Gk3
