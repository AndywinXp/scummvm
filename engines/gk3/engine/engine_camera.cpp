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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/base/vector3.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"

namespace Gk3 {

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

	if (clearColor && backBuffer)
		backBuffer->getSurface()->fillRect(color, &viewport, nullptr);

	if (clearDepth && _zBufferPixels) {
		int32 width = viewport.right - viewport.left;

		for (int32 y = viewport.top; y < viewport.bottom; y++)
			fillWords16(_zBufferPixels + y * _displayPitch + 2 * viewport.left, 0xFFFFFFFF, width);
	}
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
