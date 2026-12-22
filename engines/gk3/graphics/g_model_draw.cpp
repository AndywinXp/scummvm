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
#include "gk3/base/vector3.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_lod_key.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/model_draw_state.h"

namespace Gk3 {

static const uint32 kEngineFlagShowBoundBoxes = 0x80000;
static const uint32 kEngineFlagShowTexSizes = 0x1000000;
static const uint32 kWireframeColor = 0xFFB400B4;
static const float kByteToUnit = 0.0039215689f;

uint32 Gk3Engine::packColor(const Vec3 *rgb) {
	uint32 red = (uint8)(int64)(rgb->x * 255.0);
	uint32 green = (uint8)(int64)(rgb->y * 255.0);
	uint32 blue = (uint8)(int64)(rgb->z * 255.0);
	return 0xFF000000 | (red << 16) | (green << 8) | blue;
}

void GModel::draw(Rect *outRect) {
	ModelDrawState *state = g_engine->getModelDrawState();
	GRenderOptions *renderOptions = g_engine->getRenderOptions();

	touch();
	state->lodDistance = renderOptions->getLodScale() * _lodDistance;
	state->modelLightColor = _lightColor;
	state->wireframeColor = kWireframeColor;
	state->modelAmbientRange = _ambientRange;

	if (g_engine->isSoftwareRenderer() && state->modelAmbientRange > _swAmbientRange)
		state->modelAmbientRange = _swAmbientRange;

	bool lighting2xSupported = g_engine->isSoftwareRenderer();

	state->lighting2x = (renderOptions->getFlags() & 2) != 0 && lighting2xSupported;

	if ((renderOptions->getFlags() & 2) != 0) {
		if (lighting2xSupported) {
			state->lighting2x = true;
			state->modelAmbientRange = state->modelAmbientRange * 0.5;

			if (state->modelLightColor.x > renderOptions->getMaxLighting2x())
				state->modelLightColor.x = renderOptions->getMaxLighting2x();

			if (state->modelLightColor.y > renderOptions->getMaxLighting2x())
				state->modelLightColor.y = renderOptions->getMaxLighting2x();

			if (state->modelLightColor.z > renderOptions->getMaxLighting2x())
				state->modelLightColor.z = renderOptions->getMaxLighting2x();
		} else {
			state->modelLightColor.x = state->modelLightColor.x + state->modelLightColor.x;
			state->modelLightColor.y = state->modelLightColor.y + state->modelLightColor.y;
			state->modelLightColor.z = state->modelLightColor.z + state->modelLightColor.z;
		}
	}

	g_engine->resetDrawnExtents();
	_dirtyFlags &= ~2;

	switch (state->curModelShadeMode) {
	case 0:
		return;
	case 1:
	case 2:
	case 3:
		state->meshLightingMode = 0;
		break;
	case 4:
		state->meshLightingMode = 2;
		break;
	case 5:
		if (g_engine->isHardwareRenderer()) {
			touch();
			state->meshLightingMode = (~_flags & 2) | 1;
		} else {
			state->meshLightingMode = 2;
		}

		break;
	default:
		break;
	}

	touch();

	if ((_flags & 2) != 0)
		applyCameraYawAboutCenter();

	Matrix4x3 modelView;
	Matrix4x3 *modelMatrix;

	if (memcmp(&_transform, &Matrix4x3::identity, sizeof(Matrix4x3)) == 0) {
		modelView = state->viewMatrix;
		modelMatrix = nullptr;
	} else {
		modelView = _transform;
		modelView.multiply(&state->viewMatrix);
		modelMatrix = &_transform;
	}

	BoundingBox *bounds = getBounds();
	Vec3 minimum = bounds->min;
	Vec3 maximum = bounds->max;
	Vec3 corners[8];

	corners[0].x = minimum.x;
	corners[0].y = minimum.y;
	corners[0].z = minimum.z;
	corners[1].x = minimum.x;
	corners[1].y = minimum.y;
	corners[1].z = maximum.z;
	corners[2].x = maximum.x;
	corners[2].y = minimum.y;
	corners[2].z = maximum.z;
	corners[3].x = maximum.x;
	corners[3].y = minimum.y;
	corners[3].z = minimum.z;
	corners[4].x = minimum.x;
	corners[4].y = maximum.y;
	corners[4].z = minimum.z;
	corners[5].x = minimum.x;
	corners[5].y = maximum.y;
	corners[5].z = maximum.z;
	corners[6] = maximum;
	corners[7].x = maximum.x;
	corners[7].y = maximum.y;
	corners[7].z = minimum.z;
	state->viewMatrix.transformPoints(&corners[0].x, &corners[0].x, 8, 12);

	if (Gk3Engine::getClipFlags(&corners[0].x, 8, 12) == 255) {
		g_engine->zeroSoftExtents();

		if (outRect) {
			outRect->bottom = 0;
			outRect->right = 0;
			outRect->top = 0;
			outRect->left = 0;
		}

		return;
	}

	if ((g_engine->getEngineFlags() & kEngineFlagShowBoundBoxes) != 0)
		Gk3Engine::drawWireBox(corners, 0xFFFFFFFF);

	Vec3 sum;

	sum.x = maximum.x + minimum.x;
	sum.y = maximum.y + minimum.y;
	sum.z = maximum.z + minimum.z;

	Vec3 center;

	center.x = sum.x * 0.5f;
	center.y = sum.y * 0.5f;
	center.z = sum.z * 0.5f;

	const Vec3 *lightPosition = g_engine->getLightPosition();
	float rayZ = center.z - lightPosition->z;
	float rayY = center.y - lightPosition->y;
	float rayX = center.x - lightPosition->x;
	Vector3 ray(rayX, rayY, rayZ);

	ray.normalize();
	state->lightRayDirection.x = ray.x;
	state->lightRayDirection.y = ray.y;
	state->lightRayDirection.z = ray.z;

	float nearestZ = 2147483648.0f;

	for (int32 i = 0; i < 8; i++) {
		if (nearestZ > corners[i].z)
			nearestZ = corners[i].z;
	}

	if (nearestZ < state->nearClipZ)
		nearestZ = state->nearClipZ;

	state->softMipLevel = 0;

	if (state->lodDistance <= 0.0f) {
		state->lodLevel = 0.0f;
	} else {
		double level = log((double)(nearestZ / state->lodDistance)) / log(2.0) + 1.0;

		state->lodLevel = level;

		if (level < 0.0)
			state->lodLevel = 0.0f;
	}

	for (int32 i = 0; i < _meshCount; i++) {
		GMesh *mesh = _meshes[i];

		if (mesh->isVisible(-1)) {
			mesh->updateTransformedVertices();

			if ((_flags & 8) != 0 && state->curModelShadeMode >= 4)
				mesh->computeFaceNormals();

			mesh->draw(modelMatrix, &modelView);
		}
	}

	if (outRect)
		*outRect = g_engine->getDrawnExtents();

	if ((_flags & 0x10) != 0 && g_engine->getShadowType()) {
		Rect shadowRect;

		drawShadow(&shadowRect);

		if (!outRect)
			return;

		if (shadowRect.left < shadowRect.right && shadowRect.top < shadowRect.bottom)
			outRect->unite(&shadowRect);
	}

	if (outRect) {
		outRect->left = outRect->left - 1;
		outRect->top = outRect->top - 1;
		outRect->right = outRect->right + 2;
		outRect->bottom = outRect->bottom + 2;
	}
}

void GMesh::draw(const Matrix4x3 *modelMatrix, const Matrix4x3 *modelView) {
	ModelDrawState *state = g_engine->getModelDrawState();
	Matrix4x3 meshView = _matrix;

	meshView.multiply(modelView);

	BoundingBox *box = getBoundingBox();
	Vec3 corners[8];

	corners[0].x = box->min.x;
	corners[0].y = box->min.y;
	corners[0].z = box->min.z;
	corners[1].x = box->min.x;
	corners[1].y = box->min.y;
	corners[1].z = box->max.z;
	corners[2].x = box->max.x;
	corners[2].y = box->min.y;
	corners[2].z = box->max.z;
	corners[3].x = box->max.x;
	corners[3].y = box->min.y;
	corners[3].z = box->min.z;
	corners[4].x = box->min.x;
	corners[4].y = box->max.y;
	corners[4].z = box->min.z;
	corners[5].x = box->min.x;
	corners[5].y = box->max.y;
	corners[5].z = box->max.z;
	corners[6] = box->max;
	corners[7].x = box->max.x;
	corners[7].y = box->max.y;
	corners[7].z = box->min.z;
	meshView.transformPoints(&corners[0].x, &corners[0].x, 8, 12);

	if ((g_engine->getEngineFlags() & kEngineFlagShowBoundBoxes) != 0)
		Gk3Engine::drawWireBox(corners, 0xFFFFFF80);

	int32 clipFlags = Gk3Engine::getClipFlags(&corners[0].x, 8, 12);

	if (clipFlags == 255)
		return;

	if (state->meshLightingMode == 3) {
		if ((_owner->_flags & 8) != 0) {
			computeSmoothedNormals();
		} else {
			Matrix4x3 inverse = _matrix;

			if (modelMatrix)
				inverse.multiply(modelMatrix);

			inverse.invert();

			Matrix4x3 rotation = inverse;

			rotation.translateX = 0.0f;
			rotation.translateY = 0.0f;
			rotation.translateZ = 0.0f;
			rotation.transformPoints(&state->lightRayDirection.x, &state->lightRayDirection.x, 1, 12);
		}
	}

	for (int32 i = 0; i < _groupCount; i++) {
		GMeshGroup *group = _groups[i];

		if ((group->_flags & 8) != 0)
			group->draw(&meshView, clipFlags);
	}
}

void GMeshGroup::draw(const Matrix4x3 *modelView, int32 clipFlags) {
	ModelDrawState *state = g_engine->getModelDrawState();
	const uint16 *faces = _faces;
	int32 faceCount = _faceCount;
	const uint16 *vertexMap = nullptr;
	int32 vertexCount = _vertexCount;

	if ((_flags & 4) != 0)
		vertexCount = _vertexCount - 4;

	state->scratchVertices.resize(_vertexCount);
	state->scratchColors.resize(_faceCount);

	if (_lodKeyCount) {
		int32 index = (int32)(int64)state->lodLevel;

		if (_lodKeyCount - 1 < index)
			index = _lodKeyCount - 1;

		GLodKey *lodKey = _lodKeys[index];

		if (lodKey) {
			vertexMap = lodKey->_vertexMap;

			if (vertexMap)
				vertexCount = lodKey->_vertexCount;

			if (lodKey->_faces) {
				faces = lodKey->_faces;
				faceCount = lodKey->_faceCount;
			}
		}
	}

	GVertex *vertices = state->scratchVertices.data();
	uint32 *colors = state->scratchColors.data();

	for (int32 i = 0; i < vertexCount; i++) {
		int32 source = vertexMap ? vertexMap[i] : i;

		modelView->transformPoints(&vertices[i].x, &_vertices[source].x, 1, 12);
		vertices[i].u = _uvs[source].x;
		vertices[i].v = _uvs[source].y;
	}

	state->meshBaseColor.x = (double)(_color & 0xFF) * kByteToUnit;
	state->meshBaseColor.y = (double)((_color >> 8) & 0xFF) * kByteToUnit;
	state->meshBaseColor.z = (double)((_color >> 16) & 0xFF) * kByteToUnit;

	int32 lightingMode = state->meshLightingMode;

	if (lightingMode == 3) {
		if ((_flags & 1) != 0) {
			for (int32 i = 0; i < vertexCount; i++) {
				int32 source = vertexMap ? vertexMap[i] : i;
				float dot = -(state->lightRayDirection.z * _normals[source].z + state->lightRayDirection.y * _normals[source].y + state->lightRayDirection.x * _normals[source].x);

				if (dot < 0.0f)
					dot = 0.0f;

				float scale = (dot + dot - 1.0) * state->modelAmbientRange;
				Vec3 rgb;

				rgb.x = state->meshBaseColor.x * (state->modelLightColor.x + scale);
				rgb.y = state->meshBaseColor.y * (state->modelLightColor.y + scale);
				rgb.z = state->meshBaseColor.z * (state->modelLightColor.z + scale);

				if (rgb.x < 0.0f)
					rgb.x = 0.0f;

				if (rgb.y < 0.0f)
					rgb.y = 0.0f;

				if (rgb.z < 0.0f)
					rgb.z = 0.0f;

				if (rgb.x > 1.0f)
					rgb.x = 1.0f;

				if (rgb.y > 1.0f)
					rgb.y = 1.0f;

				if (rgb.z > 1.0f)
					rgb.z = 1.0f;

				vertices[i].color = Gk3Engine::packColor(&rgb);
			}
		} else {
			lightingMode = 2;
		}
	}

	if (lightingMode == 0 || lightingMode == 1) {
		Vec3 rgb;

		if (lightingMode == 0) {
			rgb = state->meshBaseColor;
		} else {
			rgb.x = state->modelLightColor.x * state->meshBaseColor.x;
			rgb.y = state->meshBaseColor.y * state->modelLightColor.y;
			rgb.z = state->meshBaseColor.z * state->modelLightColor.z;
		}

		if (state->lighting2x) {
			rgb.x = rgb.x * 0.5;
			rgb.y = rgb.y * 0.5;
			rgb.z = rgb.z * 0.5;
		}

		if (rgb.x < 0.0f)
			rgb.x = 0.0f;

		if (rgb.y < 0.0f)
			rgb.y = 0.0f;

		if (rgb.z < 0.0f)
			rgb.z = 0.0f;

		if (rgb.x > 1.0f)
			rgb.x = 1.0f;

		if (rgb.y > 1.0f)
			rgb.y = 1.0f;

		if (rgb.z > 1.0f)
			rgb.z = 1.0f;

		uint32 color = 0xFF000000 | ((uint32)(uint8)(int64)(rgb.x * 255.0) << 16) | ((uint32)(uint8)(int64)(rgb.y * 255.0) << 8) | (uint32)(uint8)(int64)(rgb.z * 255.0);

		for (int32 i = 0; i < faceCount; i++)
			colors[i] = color;
	} else if (lightingMode == 2) {
		for (int32 i = 0; i < faceCount; i++) {
			const uint16 *face = &faces[4 * i];
			Vec3 normal;

			if (vertexMap)
				Gk3Engine::triangleNormal(&normal, &_transformedVertices[vertexMap[face[0]]], &_transformedVertices[vertexMap[face[1]]], &_transformedVertices[vertexMap[face[2]]]);
			else
				Gk3Engine::triangleNormal(&normal, &_transformedVertices[face[0]], &_transformedVertices[face[1]], &_transformedVertices[face[2]]);

			double dot = -(normal.z * state->lightRayDirection.z + normal.y * state->lightRayDirection.y + normal.x * state->lightRayDirection.x);

			if (dot < 0.0)
				dot = 0.0;

			double scale = (dot + dot - 1.0) * state->modelAmbientRange;
			Vec3 rgb;

			rgb.x = state->meshBaseColor.x * (float)(scale + state->modelLightColor.x);
			rgb.y = state->meshBaseColor.y * (float)(scale + state->modelLightColor.y);
			rgb.z = state->meshBaseColor.z * (float)(scale + state->modelLightColor.z);

			if (rgb.x < 0.0f)
				rgb.x = 0.0f;

			if (rgb.y < 0.0f)
				rgb.y = 0.0f;

			if (rgb.z < 0.0f)
				rgb.z = 0.0f;

			if (rgb.x > 1.0f)
				rgb.x = 1.0f;

			if (rgb.y > 1.0f)
				rgb.y = 1.0f;

			if (rgb.z > 1.0f)
				rgb.z = 1.0f;

			colors[i] = Gk3Engine::packColor(&rgb);
		}
	}

	GTexture *texture = _texture;

	state->currentTexture = _texture;

	if (_texture && (g_engine->getEngineFlags() & kEngineFlagShowTexSizes) != 0) {
		GSurface *surface = _texture->getSurface(0);

		texture = g_engine->getTexMgrDebugTexture(surface->getWidth(), surface->getHeight());
		state->currentTexture = texture;
	}

	if (g_engine->isHardwareRenderer()) {
		if (lightingMode == 3)
			Gk3Engine::drawFacesHardware(vertices, vertexCount, faces, faceCount, clipFlags, nullptr, false);
		else
			Gk3Engine::drawFacesHardware(vertices, vertexCount, faces, faceCount, clipFlags, colors, false);
	} else if (texture) {
		if ((_flags & 2) != 0)
			Gk3Engine::drawPerspectiveTriangles(vertices, vertexCount, faces, faceCount, clipFlags, colors, false);
		else
			Gk3Engine::drawAffineTriangles(vertices, vertexCount, faces, faceCount, clipFlags, colors);
	} else {
		Gk3Engine::drawFlatTriangles(vertices, vertexCount, faces, faceCount, clipFlags, colors);
	}
}

} // End of namespace Gk3
