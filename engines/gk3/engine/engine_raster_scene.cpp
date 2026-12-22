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

#include "gk3/gk3.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vector3.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

void Gk3Engine::setupView() {
	SoftRasterState *raster = getRasterState();
	ModelDrawState *state = getModelDrawState();

	if (raster->sceneDepth)
		return;

	*static_cast<SoftRasterBlock *>(raster) = SoftRasterBlock();

	state->meshLightingMode = 0;
	state->modelLightColor = Vec3::zero;
	state->modelAmbientRange = 0.0f;
	state->meshBaseColor = Vec3::zero;
	state->lightRayDirection = Vec3::zero;
	state->lighting2x = false;
	state->wireframeColor = 0;
	state->lodDistance = 0.0f;
	state->lodLevel = 0.0f;
	state->softMipLevel = 0;
	state->currentTexture = nullptr;

	GCamera *camera = getCamera();
	int32 width;
	int32 height;

	camera->getViewport(&width, &height, nullptr, nullptr, nullptr);
	raster->frustumPlanes = camera->getClipPlanes();
	state->nearClipZ = -raster->frustumPlanes[0].distance;
	raster->farClipZ = raster->frustumPlanes[1].distance;
	raster->viewportRight = _viewportOrigin.x + width;
	raster->viewportLeft = _viewportOrigin.x;
	raster->viewportTop = _viewportOrigin.y;
	raster->viewportBottom = _viewportOrigin.y + height;
	raster->softRowOffsets = _softRowOffsets;
	raster->softViewportWidth = _clipRect.right - _clipRect.left;
	raster->softViewportHeight = _clipRect.bottom - _clipRect.top;
	raster->softRowPitchBytes = raster->softRowOffsets[1];
	raster->softRowPitchPixels = raster->softRowPitchBytes / 2;
	state->viewMatrix = *camera->getTransform();
	raster->curSceneShadeMode = _renderOptions->getSceneShadeMode();
	state->curModelShadeMode = _renderOptions->getModelShadeMode();

	const Vec3 *shadowLight = getShadowLightPosition();
	Vector3 direction;

	direction.x = -shadowLight->x;
	direction.y = -shadowLight->y;
	direction.z = -shadowLight->z;
	direction.normalize();
	raster->negShadowLightPosNormalized.x = direction.x;
	raster->negShadowLightPosNormalized.y = direction.y;
	raster->negShadowLightPosNormalized.z = direction.z;

	if (fabs(raster->negShadowLightPosNormalized.y) < 0.000001f)
		raster->negShadowLightPosNormalized.y = 0.000001f;

	float depthScale = raster->farClipZ * 0.99998999f / (raster->farClipZ - state->nearClipZ);

	raster->viewportHalfWidth = width >> 1;
	raster->viewportHalfHeight = height >> 1;
	raster->projDepthScale = depthScale;
	raster->projDepthBias = -(depthScale * state->nearClipZ);
	raster->projHalfWidth = width >> 1;
	raster->projHalfHeight = height >> 1;
	raster->projCenterX = raster->viewportLeft + raster->projHalfWidth;
	raster->projCenterY = raster->viewportTop + raster->projHalfHeight;

	if (_softwareRenderer) {
		raster->projDepthScale = raster->projDepthScale * 65535.0f;
		raster->projDepthBias = raster->projDepthBias * 65535.0f;
	}
}

void Gk3Engine::unprojectScreenPoint(const Point *screenPoint, Vec3 *outNear, Vec3 *outFar) {
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();
	Matrix4x3 viewToWorld;

	g_engine->setupView();
	viewToWorld.m00 = 2147483600.0f;
	g_engine->getCameraViewToWorld(&viewToWorld);
	outNear->x = (screenPoint->x - raster->viewportHalfWidth - raster->viewportLeft) * state->nearClipZ / raster->viewportHalfWidth;
	outNear->y = (raster->viewportHalfHeight + raster->viewportTop - screenPoint->y) * state->nearClipZ / raster->viewportHalfHeight;
	outNear->z = state->nearClipZ;
	outFar->x = raster->farClipZ * outNear->x / state->nearClipZ;
	outFar->y = raster->farClipZ * outNear->y / state->nearClipZ;
	outFar->z = raster->farClipZ;
	viewToWorld.transformPoints(&outNear->x, &outNear->x, 1, 12);
	viewToWorld.transformPoints(&outFar->x, &outFar->x, 1, 12);
}

int32 Gk3Engine::beginScene() {
	SoftRasterState *raster = getRasterState();
	if (!raster->sceneDepth) {
		setupView();
		raster->statTrianglesDrawn = 0;
		raster->statTrianglesSubmitted = 0;
		raster->statSurfacesBuilt = 0;

		if (_softwareRenderer) {
			initBlendMasks();
			return ++raster->sceneDepth;
		}

		beginSceneHardware();
	}

	return ++raster->sceneDepth;
}

void Gk3Engine::endScene() {
	SoftRasterState *raster = getRasterState();
	if (raster->sceneDepth > 0 && !--raster->sceneDepth) {
		if (_softwareRenderer)
			endSceneSoftware();
		else
			endSceneHardware();
	}
}

} // End of namespace Gk3
