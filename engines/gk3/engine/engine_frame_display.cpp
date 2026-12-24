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
#include "common/system.h"
#include "common/textconsole.h"
#include "graphics/surface.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim_sequence.h"
#include "gk3/base/rect_list.h"
#include "gk3/base/vector3.h"
#include "gk3/engine/g_pause_cookie.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/events/interface_event.h"
#include "gk3/events/cursor_time_event.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generics.h"
#include "gk3/game/scene.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/viewport.h"
#include "gk3/graphics/soft_raster_state.h"
#include "gk3/graphics/hw_renderer/g_scene_hw.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/cursor_spec.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const int32 kResolutionWidths[6] = { 512, 640, 800, 1024, 1280, 1600 };
static const int32 kResolutionHeights[6] = { 384, 480, 600, 768, 1024, 1200 };
static const char *const kRasterizerTypeNames[7] = { "detect", "software", "hardware", "secondary", "rgb", "reference", "guid" };

void Gk3Engine::invalidateScreen() {
	int count = getBufferCount();
	for (int i = 0; i < count; i++) {
		_dirtyRects[i].removeAll();
		_dirtyRects[i].add(&_screenRect);
	}

	if (_currentScene)
		_currentScene->invalidateViewport();
}

void Gk3Engine::sendEventToInterface(const RefPtr<InterfaceEvent> &event) {
	InterfaceMgr *interfaceMgr = getInterfaceMgr();
	if (interfaceMgr)
		interfaceMgr->dispatchEvent(event);
}

void Gk3Engine::renderFullFrame(int32 frameTime) {
	doFrame(frameTime, true, true);
}

void Gk3Engine::doFrame(int32 frameTime, bool gameFrame, bool presentFrame) {
	if (isDeveloperMode() && getDebugManagerFlag(25)) {
		if (_frameTraceLastFrameNumber != _frameCounter) {
			_frameTraceFrameIndex = 0;
			_frameTraceLastDiffMs = 0;
			_frameTraceStartTimeMs = getSystemTime();
		}

		_frameTraceLastFrameNumber = _frameCounter + 1;

		int32 elapsed = getSystemTime() - _frameTraceStartTimeMs;
		int32 index = _frameTraceFrameIndex++;

		warning("Frame %05d, Time %08d msec, Diff %08d msec", index, elapsed, elapsed - _frameTraceLastDiffMs);
		_frameTraceLastDiffMs = elapsed;
	}

	InterfaceMgr *interfaceMgr = _app->getInterfaceMgr();

	interfaceMgr->getCursor()->restartAutoWait();

	if (gameFrame) {
		g_system->getTimeAndDate(_startTime);
		interfaceMgr->dispatchEvent(CursorTimeEvent::create(1028, frameTime));
	}

	if (_app->getGameState()->isStateTwo())
		return;

	if (gameFrame)
		interfaceMgr->pollKeys();

	if (_skipFramesLeft > 0) {
		_lastSkipFrames = _skipFramesLeft;
		_skipFramesLeft--;
	} else {
		_skipFramesLeft = 0;

		if (_redrawFramesLeft > 0) {
			_redrawFramesLeft--;
			invalidateScreen();
		}

		if (_lastSkipFrames == 1 && _currentScene)
			updateAllModelLights();

		RectList *dirtyRects = &_dirtyRects[_currentBuffer];
		RectList *debugRects = &_debugRects[_currentBuffer];
		if (debugRects->getCount() != 0) {
			interfaceMgr->draw(_primarySprite, debugRects);
			debugRects->removeAll();
		}

		interfaceMgr->draw(_primarySprite, dirtyRects);

		if (dirtyRects->getCount() != 0) {
			if (isDeveloperMode() && getDebugManagerFlag(18)) {
				drawRectOutlines(_primarySprite, 0xFF00, dirtyRects);

				for (uint32 i = 0; i < dirtyRects->getCount(); i++) {
					const Rect &rect = dirtyRects->getRect(i);
					Rect top(rect.left, rect.top, rect.right, rect.top + 1);
					Rect bottom(rect.left, rect.bottom - 1, rect.right, rect.bottom);
					Rect left(rect.left, rect.top, rect.left + 1, rect.bottom);
					Rect right(rect.right - 1, rect.top, rect.right, rect.bottom);

					debugRects->add(&top);
					debugRects->add(&bottom);
					debugRects->add(&left);
					debugRects->add(&right);
				}
			}
		}

		dirtyRects->removeAll();

		if ((_engineFlags & 0x200000) != 0) {
			Rect statsRect = updateFpsDisplay();

			dirtyRects->add(&statsRect);
		}

		if (presentFrame) {
			flip();
			_previousBuffer = _currentBuffer;
			_currentBuffer++;
			if (_currentBuffer >= getBufferCount())
				_currentBuffer = 0;
		}

		if (_lastSkipFrames == 1) {
			_lastSkipFrames = 0;
			resumeTime();
			_soundMgr->setPauseNewSounds(false);
			_soundMgr->resumeAllSounds();
		}
	}

	if (!_app->getGameState()->isMovieState())
		unloadStaleAnims(2000);
}

void Gk3Engine::redrawWithWaitCursor(int color, int drawCursor) {
	AnimSequence *sequence = nullptr;
	Point position(0, 0);

	fillRects(color, nullptr, 0);

	if (drawCursor) {
		Point size;

		sequence = _app->getCursorMgr()->getSpec(CursorMgr::sWaitSpecName, 1)->_sequence;
		sequence->getCelSize(&size, 0);
		position = Point(_screenSize.x / 2 - size.x / 2, _screenSize.y / 2 - size.y / 2);
		sequence->draw(_primarySprite, &position, 0, 0, nullptr);
	}

	flip();
	fillRects(color, nullptr, 0);

	if (drawCursor)
		sequence->draw(_primarySprite, &position, 0, 0, nullptr);

	invalidateScreen();
}

void Gk3Engine::drawRectOutlines(int surface, uint32 color, const RectList *rects) {
	for (uint32 i = 0; i < rects->getCount(); i++)
		drawRectOutline(surface, color, &rects->getRect(i));
}

void Gk3Engine::drawFilledRect(int surface, uint32 penColor, uint32 brushColor, const Rect *rect) {
	fillSpriteRect(surface, brushColor, rect, nullptr);
	drawRectOutline(surface, penColor, rect);
}

void Gk3Engine::advanceGameTime(int32 milliseconds) {
	advanceTime(milliseconds);
	_app->getGenerics()->updateTimers(milliseconds);
	runFrame();
}

int Gk3Engine::getCurrentBuffer() const {
	return _currentBuffer;
}

int Gk3Engine::getPreviousBuffer() const {
	return _previousBuffer;
}

void Gk3Engine::addDirtyRect(const Rect *rect) {
	int count = getBufferCount();
	for (int i = 0; i < count; i++)
		_dirtyRects[i].add(rect);
}

void Gk3Engine::setSkipFrames(int frames) {
	if (_skipFramesLeft < frames)
		_skipFramesLeft = frames;

	_lastSkipFrames = _skipFramesLeft;
}

void Gk3Engine::blitSpriteClipped(int destination, int sprite, const Point *position, const Rect *sourceRect, const RectList *clip, const BlitFx *fx) {
	Point origin(0, 0);
	Rect source;

	if (position)
		origin = *position;

	if (sourceRect) {
		source = *sourceRect;
	} else {
		const Point *size = getSpriteSize(sprite);

		source = Rect(0, 0, size->x, size->y);
	}

	if (!clip) {
		blitSprite(destination, sprite, &origin, &source, fx);
		return;
	}

	if (clip->getCount() == 0)
		return;

	Rect destinationRect(origin.x, origin.y, origin.x + source.right - source.left, origin.y + source.bottom - source.top);
	Point offset(origin.x - source.left, origin.y - source.top);
	RectList clipped;

	if (!clip->clip(&destinationRect, &clipped))
		return;

	for (uint32 i = 0; i < clipped.getCount(); i++) {
		Rect sourcePart = clipped.getRect(i);
		Point destinationPosition(sourcePart.left, sourcePart.top);

		sourcePart -= offset;
		blitSprite(destination, sprite, &destinationPosition, &sourcePart, fx);
	}
}

void Gk3Engine::fillRects(uint32 color, const Rect *rects, int32 count) {
	GSprite *backBuffer = getSpriteObject(_primarySprite);
	if (!backBuffer)
		return;

	GSurface *surface = backBuffer->getSurface();

	if (!rects) {
		surface->fillRect(color, nullptr, nullptr);
		return;
	}

	for (int32 i = 0; i < count; i++) {
		Rect clipped;

		if (clipped.intersect(&_clipRect, &rects[i]))
			surface->fillRect(color, &clipped, nullptr);
	}
}

void Gk3Engine::flip() {
	if (_suspended > 0 || !_initialized)
		return;

	Rect clientRect = _clipRect;

	clientRect.offset(&_windowOrigin);
	if (!clientRect.isNonEmpty())
		return;

	GMouse::instance().onBeforeFlip();
	presentBackBuffer(&clientRect);
	GMouse::instance().onAfterFlip();
}

void Gk3Engine::createDisplaySprites() {
	GSprite *primarySprite = new GSprite("(PrimarySprite)");
	Graphics::Surface *screen = g_system->lockScreen();

	if (screen) {
		primarySprite->attachSurface((byte *)screen->getPixels(), _startupWidth, _startupHeight, screen->pitch);
		g_system->unlockScreen();
	} else {
		int32 size = _displayPitch * _startupHeight;

		delete[] _frontShadowPixels;
		_frontShadowPixels = new byte[size];
		memset(_frontShadowPixels, 0, size);
		primarySprite->attachSurface(_frontShadowPixels, _startupWidth, _startupHeight, _displayPitch);
	}

	int32 index = _spriteTable->add(primarySprite);

	_secondarySprite = makeResourceHandle(primarySprite, index);

	GSprite *screenSprite = new GSprite("(ScreenSprite)");

	if (_uiComposite)
		screenSprite->attachSurface(_backBufferPixels, _startupWidth, _startupHeight, _displayPitch, _uiAlphaPixels, _startupWidth);
	else
		screenSprite->attachSurface(_backBufferPixels, _startupWidth, _startupHeight, _displayPitch);

	index = _spriteTable->add(screenSprite);
	_primarySprite = makeResourceHandle(screenSprite, index);

	GSprite *depthSprite = new GSprite("(ZBufferSprite)");

	depthSprite->attachSurface(_zBufferPixels, _startupWidth, _startupHeight, _displayPitch);
	index = _spriteTable->add(depthSprite);
	_zBufferSprite = makeResourceHandle(depthSprite, index);
}

void Gk3Engine::releaseDisplaySprites() {
	if (_secondarySprite) {
		getSpriteObject(_secondarySprite)->unlock();
		_secondarySprite = 0;
	}

	if (_primarySprite) {
		getSpriteObject(_primarySprite)->unlock();
		_primarySprite = 0;
	}

	if (_zBufferSprite) {
		getSpriteObject(_zBufferSprite)->unlock();
		_zBufferSprite = 0;
	}
}

bool Gk3Engine::drawPaintIndicator(bool second, int red, int green, int blue) {
	Rect rect(1, 17, 4, 46);

	if (second)
		rect = Rect(_windowOrigin.x + 1, _windowOrigin.y + 17, _windowOrigin.x + 4, _windowOrigin.y + 46);

	uint32 color;

	if (_paintIndicatorPhase)
		color = (uint8)red | ((uint32)(uint8)green << 8) | ((uint32)(uint8)blue << 16);
	else
		color = (uint8)(red / 2) | ((uint32)(uint8)(green / 2) << 8) | ((uint32)(uint8)(blue / 2) << 16);

	fillSpriteRectFactor(second ? _secondarySprite : _primarySprite, color, &rect, 1.0f);

	bool previousPhase = _paintIndicatorPhase != 0;

	_paintIndicatorPhase = _paintIndicatorPhase == 0;
	return previousPhase;
}

void Gk3Engine::lockSoftwareBuffers() {
	if (!_softwareRenderer)
		return;

	if (_softwareBufferLockDepth++ == 0) {
		GSprite *backBuffer = getSpriteObject(_primarySprite);
		GSprite *depthBuffer = getSpriteObject(_zBufferSprite);
		if (!backBuffer || !depthBuffer)
			return;

		_softBackBufferBits = (uint16 *)backBuffer->lockBits();
		_softDepthBufferBits = (uint16 *)depthBuffer->lockBits();
		getRasterState()->softBackBufferBits = _softBackBufferBits;
		getRasterState()->softDepthBufferBits = _softDepthBufferBits;
	}
}

void Gk3Engine::unlockSoftwareBuffers() {
	if (!_softwareRenderer)
		return;

	if (!--_softwareBufferLockDepth) {
		GSprite *backBuffer = getSpriteObject(_primarySprite);
		GSprite *depthBuffer = getSpriteObject(_zBufferSprite);
		if (!backBuffer || !depthBuffer)
			return;

		backBuffer->unlockBits();
		depthBuffer->unlockBits();
	}
}

Point Gk3Engine::resolveStartupResolution(bool hasWidth, int32 width, bool hasHeight, int32 height) {
	int32 resolvedWidth = width;
	int32 resolvedHeight = height;

	if (hasWidth != hasHeight) {
		if (!hasWidth) {
			int32 index = 0;

			while (index < 6 && height != kResolutionHeights[index])
				index++;

			if (index < 6)
				resolvedWidth = kResolutionWidths[index];
			else
				resolvedWidth = (int32)(int64)((double)kResolutionWidths[0] / (double)kResolutionHeights[0] * (double)height);
		} else {
			int32 index = 0;

			while (index < 6 && width != kResolutionWidths[index])
				index++;

			if (index < 6)
				resolvedHeight = kResolutionHeights[index];
			else
				resolvedHeight = (int32)(int64)((double)kResolutionHeights[0] / (double)kResolutionWidths[0] * (double)width);
		}
	}

	if (!resolvedWidth || !resolvedHeight) {
		resolvedWidth = 640;
		resolvedHeight = 480;
	}

	return Point(resolvedWidth, resolvedHeight);
}

bool Gk3Engine::parseRasterizerName(const char *name, int *type) {
	for (int32 i = 0; i < 7; i++) {
		if (scumm_stricmp(kRasterizerTypeNames[i], name) == 0) {
			*type = i;
			return true;
		}
	}

	if (scumm_stricmp("primary", name) == 0) {
		*type = 2;
		return true;
	}

	return false;
}

Common::String Gk3Engine::getRasterizerTypeName(int type) {
	if (type < 0 || type >= 7) {
		warning("Gk3Engine::getRasterizerTypeName(): type %d out of range", type);
		return "";
	}

	return kRasterizerTypeNames[type];
}

void Gk3Engine::initGraphics() {
	_pauseCookie = new GPauseCookie(false);

	setupDisplay();

	if (_hardwareRenderer)
		GSceneHW::allocateBuffers();
	else
		GSceneSW::allocateBuffers();

	_camera = new GCamera();

	recreateViewportSurfaces();
	createDisplaySprites();
	clearViewport(0, 1, 1);

	if (_hardwareRenderer) {
		_displayFlags &= 0xFFFFFFF8;

		if (_hwDeviceInfo->caps.allowZAccess) {
			HwDeviceDesc desc;

			memset((void *)&desc, 0, sizeof(HwDeviceDesc));
			_hwDevice->getDeviceDesc(&desc);

			if (desc.canLockDepth)
				_displayFlags |= 5;

			if (desc.canBlitDepth)
				_displayFlags |= 3;
		}
	} else {
		_displayFlags |= 7;
	}

	GMouse::instance();
}

void Gk3Engine::releaseGraphics() {
	delete _pauseCookie;
	_pauseCookie = nullptr;
	delete _renderOptions;
	_renderOptions = nullptr;

	if (_mouse)
		_mouse->shutdown();

	releaseDisplaySprites();
	stopAllMorphs(0);
	stopAllAnims(0xFFFF, 0);
	_inFatalError = 1;

	delete _camera;
	_camera = nullptr;

	if (_hardwareRenderer)
		GSceneHW::freeBuffers();
	else
		GSceneSW::freeBuffers();

	releaseRasterState();
	_effectTable->deleteAll();

	for (int32 i = 0; i < _animTable->getCount(); i++) {
		GResource *anim = (GResource *)*_animTable->elementAt(i);
		while (anim && anim->getLockCount() > 0)
			anim->unlock();
	}

	_animTable->deleteAll();
	_modelTable->deleteAll();
	_sceneTable->deleteAll();
	_spriteTable->deleteAll();
	_bitmap8Table->deleteAll();

	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GTexture *texture = (GTexture *)*_textureTable->elementAt(i);
		if (texture && texture->getSurfaceCount() <= 1) {
			delete texture;
			_textureTable->setAtGrow(i, nullptr);
		}
	}

	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GTexture *texture = (GTexture *)*_textureTable->elementAt(i);
		if (texture && texture->getSurfaceCount() > 1) {
			texture->touch();
			delete texture;
			_textureTable->setAtGrow(i, nullptr);
		}
	}

	_textureTable->removeAll();
	releaseDisplay();
}

void Gk3Engine::reinitGraphics() {
	releaseGraphics();
	_inFatalError = 0;
	_initialized = false;
	initDisplayState();
	initGraphics();
	reloadTextures();
	reloadSprites();
	_initialized = true;
}

GCamera *Gk3Engine::getCamera() const {
	return _camera;
}

void Gk3Engine::setCameraHeading(float heading, int update) {
	_camera->setHorizAngle(heading, update);
}

void Gk3Engine::setCameraPitch(float pitch, int update) {
	_camera->setVertAngle(pitch, update);
}

void Gk3Engine::setCameraTarget(const Vec3 *target, int update) {
	_camera->setTargetPos(target, update);
}

void Gk3Engine::setCameraFromPosition(const Vec3 *eye) {
	_camera->setEyePos(eye);
}

void Gk3Engine::setCameraDistance(float distance, int update) {
	_camera->setViewDistance(distance, update);
}

float Gk3Engine::getCameraHeading() const {
	return _camera->getHorizAngle();
}

float Gk3Engine::getCameraPitch() const {
	return _camera->getVertAngle();
}

const Vec3 *Gk3Engine::getCameraPosition() {
	return _camera->getEyePos();
}

const Vec3 *Gk3Engine::getCameraTarget() {
	return _camera->getTargetPos();
}

Vec3 *Gk3Engine::getCameraDirection(Vec3 *outDirection) {
	const Vec3 *position = g_engine->getCameraPosition();
	const Vec3 *target = g_engine->getCameraTarget();
	Vector3 direction(target->x - position->x, target->y - position->y, target->z - position->z);

	direction.normalize();
	outDirection->x = direction.x;
	outDirection->y = direction.y;
	outDirection->z = direction.z;
	return outDirection;
}

float Gk3Engine::getCameraDistance() const {
	return _camera->getViewDist();
}

void Gk3Engine::updateCamera() {
	_camera->updateTransform();
}

float Gk3Engine::getCameraAspectScale() const {
	return _camera->getAspectScale();
}

float Gk3Engine::getCameraFovScale() const {
	return _camera->getFovScale();
}

void Gk3Engine::getCameraViewToWorld(Matrix4x3 *out) {
	_camera->getViewToWorld(out);
}

const Vec3 *Gk3Engine::getLightPosition() const {
	return &_lightPosition;
}

void Gk3Engine::setGlobalLight(const Vec3 *position) {
	_lightPosition = *position;
}

int Gk3Engine::getShadowType() const {
	return _shadowType;
}

void Gk3Engine::setShadowType(int type, int shadowSprite) {
	_shadowType = type;
	_shadowTexture = shadowSprite;

	if (type == 1 && !shadowSprite)
		_shadowType = 0;

	onSceneChanged(0);
}

const Vec3 *Gk3Engine::getShadowLightPosition() const {
	return &_shadowLightPosition;
}

bool Gk3Engine::getShadowsEnabled() const {
	return _shadowsEnabled;
}

int Gk3Engine::getDefaultShadowTexture() const {
	return _shadowTexture;
}

void Gk3Engine::getViewport(Rect *out, float *nearDistance, float *farDistance, float *fov) {
	int32 width;
	int32 height;

	_camera->getViewport(&width, &height, nearDistance, farDistance, fov);

	if (out) {
		out->bottom = height + _viewportOrigin.y;
		out->left = _viewportOrigin.x;
		out->top = _viewportOrigin.y;
		out->right = width + _viewportOrigin.x;
	}
}

void Gk3Engine::setViewport(const Rect *rect, float nearDistance, float farDistance, float fov, int rebuild) {
	int32 width;
	int32 height;

	_camera->getViewport(&width, &height, nullptr, nullptr, nullptr);

	if (_clipRect.left > rect->left || _clipRect.top > rect->top || rect->right > _clipRect.right || rect->bottom > _clipRect.bottom)
		error("Viewport rectangle is outside screen boundaries.");

	int32 newWidth = rect->right - rect->left;
	int32 newHeight = rect->bottom - rect->top;
	bool sizeChanged = width != newWidth || height != newHeight;

	_camera->setViewport(newWidth, newHeight, nearDistance, farDistance, fov);
	_viewportOrigin.x = rect->left;
	_viewportOrigin.y = rect->top;

	if (sizeChanged && rebuild)
		recreateViewportSurfaces();
}

void Gk3Engine::clearViewport(uint32 color, int clearColor, int clearDepth) {
	GSprite *backBuffer = getSpriteObject(_primarySprite);
	Rect viewport;

	getViewport(&viewport, nullptr, nullptr, nullptr);

	if (_uiComposite && backBuffer) {
		clearViewportComposite(color, clearColor);
	} else if (clearColor && backBuffer) {
		backBuffer->getSurface()->fillRect(color, &viewport, nullptr);
		refreshHardwareScene();
	}

	if (clearDepth && _hwDevice) {
		_hwDevice->clearDepth(&viewport);
	} else if (clearDepth && _zBufferPixels) {
		int32 width = viewport.right - viewport.left;

		for (int32 y = viewport.top; y < viewport.bottom; y++)
			fillWords16(_zBufferPixels + y * _displayPitch + 2 * viewport.left, 0xFFFFFFFF, width);
	}
}

void Gk3Engine::clearUiRect(const Rect *rect) {
	Rect area;

	if (!_uiAlphaPixels || !_backBufferPixels || !area.intersect(&_clipRect, rect))
		return;

	int32 width = area.right - area.left;

	for (int32 y = area.top; y < area.bottom; y++) {
		memset(_backBufferPixels + y * _displayPitch + area.left * 2, 0, (size_t)(width * 2));
		memset(_uiAlphaPixels + y * _startupWidth + area.left, 0, (size_t)width);
	}
}

bool Gk3Engine::isUiRectOpaque(const Rect *rect) const {
	Rect area;

	if (!_uiAlphaPixels || !area.intersect(&_clipRect, rect))
		return false;

	for (int32 y = area.top; y < area.bottom; y++) {
		const byte *row = _uiAlphaPixels + y * _startupWidth;

		for (int32 x = area.left; x < area.right; x++) {
			if (row[x] != 255)
				return false;
		}
	}

	return true;
}

void Gk3Engine::clearViewportComposite(uint32 color, int clearColor) {
	GSprite *backBuffer = getSpriteObject(_primarySprite);
	Rect viewport;

	getViewport(&viewport, nullptr, nullptr, nullptr);

	if (!_offscreenSceneActive && !_sceneRestoreActive) {
		if (!clearColor && isUiRectOpaque(&viewport)) {
			_hwDevice->uploadUi(_backBufferPixels, _displayPitch, _uiAlphaPixels, _startupWidth, &viewport);
			_hwDevice->bakeUiIntoScene(&viewport);
		}

		clearUiRect(&viewport);
	}

	if (!clearColor)
		return;

	uint32 packed = backBuffer->getSurface()->packColor(color);
	uint32 red = (packed >> 11) & 0x1F;
	uint32 green = (packed >> 5) & 0x3F;
	uint32 blue = packed & 0x1F;

	_hwDevice->clearSceneColor(&viewport, (byte)((red * 255 + 15) / 31), (byte)((green * 255 + 31) / 63), (byte)((blue * 255 + 15) / 31));
}

void Gk3Engine::restoreSceneTarget() {
	if (!_uiComposite || !_hwDevice || _offscreenSceneActive || !_currentScene)
		return;

	Viewport *viewport = _currentScene->getViewport();

	if (!viewport)
		return;

	RectList clip;

	_hwDevice->invalidateUiUpload();
	clip.add(&_screenRect);
	_sceneRestoreActive = true;
	viewport->draw(_primarySprite, &clip);
	_sceneRestoreActive = false;
}

bool Gk3Engine::captureComposite(byte *destination, int32 pitch, const Rect *rect, bool withCursor) {
	if (!_uiComposite || !_hwDevice)
		return false;

	Rect full(0, 0, _startupWidth, _startupHeight);

	_hwDevice->uploadUi(_backBufferPixels, _displayPitch, _uiAlphaPixels, _startupWidth, &full);
	return _hwDevice->readComposite(destination, pitch, rect, withCursor);
}

int Gk3Engine::acquireScreenCapture(GAutoSprite *holder, bool withCursor) {
	if (!_uiComposite)
		return _primarySprite;

	holder->create("ScreenCapture", _startupWidth, _startupHeight, 0);

	int handle = holder->getHandle();
	int32 pitch = 0;
	byte *bits = (byte *)lockSpritePixels(handle, &pitch);
	bool captured = false;

	if (bits) {
		Rect full(0, 0, _startupWidth, _startupHeight);

		captured = captureComposite(bits, pitch, &full, withCursor);
		unlockSpritePixels(handle);
	}

	if (!captured) {
		warning("Gk3Engine::acquireScreenCapture(): the screen could not be captured");
		holder->release();
		return _primarySprite;
	}

	return handle;
}

int Gk3Engine::acquireRasterCapture(GAutoSprite *holder, bool withCursor) {
	if (!_uiComposite)
		return _primarySprite;

	holder->create("ScreenCapture", _rasterWidth, _rasterHeight, 0);

	int handle = holder->getHandle();
	int32 pitch = 0;
	byte *bits = (byte *)lockSpritePixels(handle, &pitch);
	bool captured = false;

	if (bits) {
		Rect full(0, 0, _startupWidth, _startupHeight);
		Rect raster(0, 0, _rasterWidth, _rasterHeight);

		_hwDevice->uploadUi(_backBufferPixels, _displayPitch, _uiAlphaPixels, _startupWidth, &full);
		captured = _hwDevice->readCompositeRaster(bits, pitch, &raster, withCursor);
		unlockSpritePixels(handle);
	}

	if (!captured) {
		warning("Gk3Engine::acquireRasterCapture(): the screen could not be captured");
		holder->release();
		return _primarySprite;
	}

	return handle;
}

bool Gk3Engine::beginOffscreenScene(int32 width, int32 height) {
	if (!_uiComposite || !_hwDevice || _offscreenSceneActive)
		return false;

	if (!_hwDevice->beginOffscreenScene(width, height))
		return false;

	_offscreenSceneActive = true;
	return true;
}

bool Gk3Engine::endOffscreenScene(byte *destination, int32 pitch, const Rect *rect) {
	if (!_offscreenSceneActive)
		return false;

	_offscreenSceneActive = false;
	return _hwDevice->endOffscreenScene(destination, pitch, rect);
}

void Gk3Engine::presentUiNow() {
	if (_uiComposite)
		flip();
}

void Gk3Engine::copyViewportRect(byte *destination, int32 destinationPitch, int32 destinationX, int32 destinationY, const byte *source, int32 sourcePitch, int32 sourceX, int32 sourceY, int32 width, int32 height) {
	for (int32 y = 0; y < height; y++) {
		memcpy(destination + (destinationY + y) * destinationPitch + 2 * destinationX, source + (sourceY + y) * sourcePitch + 2 * sourceX, 2 * width);
	}
}

void Gk3Engine::saveViewport() {
	Rect viewport;

	getViewport(&viewport, nullptr, nullptr, nullptr);

	int32 width = viewport.right - viewport.left;
	int32 height = viewport.bottom - viewport.top;

	if (!_savedViewportColor || !_savedViewportDepth) {
		warning("Gk3Engine::saveViewport(): the saved viewport surfaces do not exist");
		return;
	}

	if (width > _savedViewportWidth || height > _savedViewportHeight) {
		warning("Gk3Engine::saveViewport(): the viewport is larger than the saved viewport surfaces");
		return;
	}

	flushHardwareScene();
	copyViewportRect(_savedViewportColor, 2 * _savedViewportWidth, 0, 0, _backBufferPixels, _displayPitch, viewport.left, viewport.top, width, height);

	if ((_displayFlags & 2) != 0 || (_displayFlags & 4) != 0)
		copyViewportRect(_savedViewportDepth, 2 * _savedViewportWidth, 0, 0, _zBufferPixels, _displayPitch, viewport.left, viewport.top, width, height);
}

void Gk3Engine::restoreViewportColor(const RectList *clipRects) {
	Rect viewport;

	getViewport(&viewport, nullptr, nullptr, nullptr);

	if (!_savedViewportColor) {
		warning("Gk3Engine::restoreViewportColor(): the saved viewport surfaces do not exist");
		return;
	}

	if (viewport.right - viewport.left > _savedViewportWidth || viewport.bottom - viewport.top > _savedViewportHeight) {
		warning("Gk3Engine::restoreViewportColor(): the viewport is larger than the saved viewport surfaces");
		return;
	}

	flushHardwareScene();

	for (uint32 i = 0; i < clipRects->getCount(); i++) {
		const Rect &clip = clipRects->getRect(i);
		Rect area;

		area.left = clip.left < viewport.left ? viewport.left : clip.left;
		area.top = clip.top < viewport.top ? viewport.top : clip.top;
		area.right = viewport.right < clip.right ? viewport.right : clip.right;
		area.bottom = viewport.bottom < clip.bottom ? viewport.bottom : clip.bottom;
		if (!area.isNonEmpty())
			continue;

		copyViewportRect(_backBufferPixels, _displayPitch, area.left, area.top, _savedViewportColor, 2 * _savedViewportWidth, area.left - _viewportOrigin.x, area.top - _viewportOrigin.y, area.right - area.left, area.bottom - area.top);
	}

	refreshHardwareScene();
}

void Gk3Engine::restoreViewportDepth(const RectList *clipRects) {
	Rect viewport;

	getViewport(&viewport, nullptr, nullptr, nullptr);

	if (!_savedViewportDepth) {
		warning("Gk3Engine::restoreViewportDepth(): the saved viewport surfaces do not exist");
		return;
	}

	if (viewport.right - viewport.left > _savedViewportWidth || viewport.bottom - viewport.top > _savedViewportHeight) {
		warning("Gk3Engine::restoreViewportDepth(): the viewport is larger than the saved viewport surfaces");
		return;
	}

	for (uint32 i = 0; i < clipRects->getCount(); i++) {
		Rect area;

		if (!area.intersect(&clipRects->getRect(i), &viewport))
			area = Rect(0, 0, 0, 0);

		if (area.left >= area.right || area.top >= area.bottom)
			continue;

		if ((_displayFlags & 2) != 0 || (_displayFlags & 4) != 0)
			copyViewportRect(_zBufferPixels, _displayPitch, area.left, area.top, _savedViewportDepth, 2 * _savedViewportWidth, area.left - _viewportOrigin.x, area.top - _viewportOrigin.y, area.right - area.left, area.bottom - area.top);
	}
}

void Gk3Engine::recreateViewportSurfaces() {
	delete[] _savedViewportColor;
	delete[] _savedViewportDepth;
	_savedViewportColor = nullptr;
	_savedViewportDepth = nullptr;

	int32 width;
	int32 height;

	_camera->getViewport(&width, &height, nullptr, nullptr, nullptr);
	_savedViewportWidth = width;
	_savedViewportHeight = height;
	_savedViewportColor = new byte[2 * width * height];
	_savedViewportDepth = new byte[2 * width * height];
}

} // End of namespace Gk3
