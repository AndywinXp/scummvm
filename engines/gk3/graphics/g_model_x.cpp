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
#include "gk3/base/matrix3x2.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/global_light.h"
#include "gk3/graphics/mesh_diffs.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/model_type_registry.h"
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/soft_raster_state.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

static const float kModelMoveThresholdSquared = 1.0f;
static const int32 kLightRingSize = 4;
static const int32 kMaxShadowVertices = 2000;
static const int32 kMaxShadowGroups = 100;
static const int32 kShadowTextureSize = 128;

GModelX::GModelX(const char *name) : GModel(name, 0) {
	initMembers();
}

GModelX::GModelX(void *unused, const char *name) : GModel(unused, name, 0) {
	initMembers();
}

GModelX::GModelX(GModelX *source, const char *name) : GModel(source, name) {
	initMembers();
}

GModelX::~GModelX() {
}

GModelX *GModelX::clone(const char *name) {
	return new GModelX(this, name);
}

void GModelX::serializeFields(Persist *persist) {
	const bool defaultFalse = false;

	GModel::serializeFields(persist);
	Persist::persistBool(persist, "mFixedLighting", &_fixedLighting, &defaultFalse);
	Persist::persistBool(persist, "mFixedShadow", &_fixedShadow, &defaultFalse);
	setLightColor(&_lightColor);
}

void GModelX::registerFactory() {
	ModelTypeEntry entry;

	entry.type = 0;
	entry.create = createModel;
	entry.extra = nullptr;

	ModelTypeRegistry *registry = g_engine->getModelTypeRegistry();

	registry->creators.push_back(entry);
	registry->hasDefaultType = true;
	registry->defaultType = 0;
}

GModel *GModelX::createModel(const char *name, int unused, bool persistConstructor) {
	if (persistConstructor)
		return new GModelX(static_cast<void *>(nullptr), name);

	return new GModelX(name);
}

void GModelX::setVisible(bool visible) {
	GModel::setVisible(visible);
	updateLightFromFloor();
}

void GModelX::setLightColor(const Vec3 *color) {
	GModel::setLightColor(color);

	for (int32 i = 0; i < kLightRingSize; i++)
		_lightRing[i] = *color;

	_moveCountdown = 0;
}

void GModelX::addLightColorSample(const Vec3 *color) {
	_lightRing[_lightRingIndex] = *color;
	_lightRingIndex++;
	if (_lightRingIndex == kLightRingSize)
		_lightRingIndex = 0;

	Vec3 sum = Vec3::zero;

	for (int32 i = 0; i < kLightRingSize; i++) {
		sum.x = sum.x + _lightRing[i].x;
		sum.y = sum.y + _lightRing[i].y;
		sum.z = sum.z + _lightRing[i].z;
	}

	Vec3 average;

	average.x = sum.x / 4.0f;
	average.y = sum.y / 4.0f;
	average.z = sum.z / 4.0f;
	GModel::setLightColor(&average);
}

void GModelX::draw(Rect *outRect) {
	if (!isVisible())
		return;

	GRenderOptions *renderOptions = g_engine->getRenderOptions();
	bool sampleLight = false;

	if (!_fixedLighting)
		sampleLight = renderOptions->getModelShadeMode() >= 4;

	bool shadowFromFloor = false;

	if ((_flags & 0x10) != 0)
		shadowFromFloor = !_fixedShadow;

	bool shadowEnabled = (_flags & 0x10) != 0;

	if (sampleLight || shadowFromFloor) {
		Vec3 point;
		int32 floorState = 0;

		getCenterPosition(&point);

		if (sampleLight) {
			if (_moveCountdown != 4) {
				Vec2 current;

				current.x = point.x;
				current.y = point.z;

				if (current.distanceSquared(&_lastPos) > kModelMoveThresholdSquared) {
					_dirtyFlags |= 2;
					_moveCountdown = 4;
				}
			}

			if (_moveCountdown > 0) {
				if (_moveCountdown == 4) {
					Vec3 color;
					bool found = sampleFloorLight(&point, &color);

					floorState = (!found) + 1;

					if (found)
						addLightColorSample(&color);
				} else {
					int32 index = _lightRingIndex - 1;
					if (index < 0)
						index = 3;

					addLightColorSample(&_lightRing[index]);
				}

				_moveCountdown--;
				_lastPos.x = point.x;
				_lastPos.y = point.z;
			}
		}

		if (shadowFromFloor) {
			if (!floorState)
				floorState = !g_engine->snapPointToFloor(&point, nullptr) + 1;

			if (floorState == 1) {
				point.y = point.y + 0.5;
				_shadowPos.x = point.x;
				_shadowPos.y = point.y;
				_shadowPos.z = point.z;
			} else {
				GModel::setShadowEnabled(false);
			}
		}
	}

	Vec3 savedLightPosition;
	bool debugLight = g_engine->getDebugManagerFlag(0);
	if (debugLight) {
		Vec3 center;

		savedLightPosition = *g_engine->getLightPosition();
		getCenterPosition(&center);

		const Vec3 *camera = g_engine->getCameraPosition();
		Vec3 offset;

		offset.x = camera->x - center.x;
		offset.y = camera->y - center.y;
		offset.z = camera->z - center.z;
		g_engine->setGlobalLight(&offset);
	}

	GModel::draw(outRect);

	if (debugLight)
		g_engine->setGlobalLight(&savedLightPosition);

	GModel::setShadowEnabled(shadowEnabled);
}

void GModelX::setFixedLighting() {
	_dirtyFlags |= 2;
	_fixedLighting = true;

	Vec3 color;

	color.x = 0.5f * Vec3::one.x;
	color.y = 0.5f * Vec3::one.y;
	color.z = 0.5f * Vec3::one.z;
	setLightColor(&color);

	if (_ambientRange != 0.0f) {
		_dirtyFlags |= 2;
		_ambientRange = 0.0f;
	}
}

Vec3 *GModelX::getCenterPosition(Vec3 *out) {
	touch();

	if ((_flags & 2) != 0) {
		touch();

		if ((_flags & 4) != 0) {
			*out = *getForwardCenter();
		} else {
			Matrix4x3 *transform = getTransformPtr(-1);

			out->x = transform->translateX;
			out->y = transform->translateY;
			out->z = transform->translateZ;
		}
	} else {
		BoundingBox *bounds = getBounds();

		out->x = (bounds->min.x + bounds->max.x) / 2.0f;
		out->y = (bounds->min.y + bounds->max.y) / 2.0f;
		out->z = (bounds->min.z + bounds->max.z) / 2.0f;
	}

	return out;
}

void GModelX::updateLightFromFloor() {
	if (isVisible() && !_fixedLighting) {
		Vec3 center;

		getCenterPosition(&center);

		Vec3 position = center;
		Vec3 color;

		if (sampleFloorLight(&position, &color))
			setLightColor(&color);
	}
}

void GModelX::initMembers() {
	for (int i = 0; i < 3; i++)
		_dirtyRects[i] = Rect::zero;

	_dirtyUntilFrame = 0;
	_fixedLighting = false;
	_fixedShadow = false;
	_lastPos = Vec2::zero;
	_moveCountdown = 4;
	_lightRingIndex = 0;

	for (int32 i = 0; i < kLightRingSize; i++)
		_lightRing[i] = _lightColor;
}

bool GModelX::sampleFloorLight(Vec3 *position, Vec3 *color) {
	Vec3 points[13];
	const double nearOffset = 10.392;
	const double farOffset = 20.784;

	points[0] = *position;
	points[1].x = position->x;
	points[1].y = position->y;
	points[1].z = position->z + 12.0;
	points[2].x = position->x - nearOffset;
	points[2].y = position->y;
	points[2].z = position->z - 6.0;
	points[3].x = position->x + nearOffset;
	points[3].y = position->y;
	points[3].z = position->z - 6.0;
	points[4].x = position->x;
	points[4].y = position->y;
	points[4].z = position->z - 12.0;
	points[5].x = position->x - nearOffset;
	points[5].y = position->y;
	points[5].z = position->z + 6.0;
	points[6].x = position->x + nearOffset;
	points[6].y = position->y;
	points[6].z = position->z + 6.0;
	points[7].x = position->x;
	points[7].y = position->y;
	points[7].z = position->z + 24.0;
	points[8].x = position->x - farOffset;
	points[8].y = position->y;
	points[8].z = position->z - 12.0;
	points[9].x = position->x + farOffset;
	points[9].y = position->y;
	points[9].z = position->z - 12.0;
	points[10].x = position->x;
	points[10].y = position->y;
	points[10].z = position->z - 24.0;
	points[11].x = position->x - farOffset;
	points[11].y = position->y;
	points[11].z = position->z + 12.0;
	points[12].x = position->x + farOffset;
	points[12].y = position->y;
	points[12].z = position->z + 12.0;

	bool centerHit = false;
	int32 firstHit = -1;
	int32 remaining = 13;
	int32 red = 0;
	int32 green = 0;
	int32 blue = 0;

	for (int32 i = 0; i < 13; i++) {
		uint32 colorBytes;

		if (g_engine->snapPointToFloor(&points[i], &colorBytes)) {
			if (firstHit == -1)
				firstHit = i;

			centerHit = true;
			red += (uint8)colorBytes;
			green += (uint8)(colorBytes >> 8);
			blue += (uint8)(colorBytes >> 16);
		} else {
			remaining--;
		}
	}

	if (remaining <= 0) {
		color->x = 0.5f;
		color->y = 0.5f;
		color->z = 0.5f;
	} else {
		if (firstHit)
			centerHit = false;
		else
			position->y = points[0].y;

		float scale = 1.0 / ((double)remaining * 255.0);

		color->x = (float)red * scale;
		color->y = (float)green * scale;
		color->z = (float)blue * scale;
	}

	return centerHit;
}

void GModel::drawShadow(Rect *outRect) {
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();

	outRect->bottom = 0;
	outRect->right = 0;
	outRect->top = 0;
	outRect->left = 0;

	if (!g_engine->getShadowsEnabled())
		return;

	touch();

	BoundingBox *bounds = getBounds();
	Vec3 corner0 = bounds->min;
	Vec3 corner1 = bounds->max;

	touch();

	if ((_flags & 0x20) != 0 || g_engine->getShadowType() == 1) {
		float halfX = (corner1.x - corner0.x) * 0.5f;
		float halfZ = (corner1.z - corner0.z) * 0.5f;

		corner0.x = _shadowPos.x - halfX;
		corner0.y = _shadowPos.y;
		corner0.z = halfZ + _shadowPos.z;
		corner1.x = halfX + _shadowPos.x;
		corner1.y = _shadowPos.y;
		corner1.z = _shadowPos.z - halfZ;
		raster->shadowUvMin = 0.0f;
		raster->shadowUvMax = 1.0f;

		if (_shadowTexture)
			state->currentTexture = g_engine->getTexture(_shadowTexture);
		else
			state->currentTexture = g_engine->getTexture(g_engine->getDefaultShadowTexture());

		Gk3Engine::drawShadowQuad(&corner0, &corner1);

		if (outRect)
			*outRect = g_engine->getDrawnExtents();

		return;
	}

	if (!raster->shadowTexture) {
		raster->shadowTextureSize = kShadowTextureSize;
		raster->shadowClearColor = 0xFFFFFF;

		if (g_engine->isHardwareRenderer()) {
			const PixelFormatInfo *format = Gk3Engine::getPixelFormat(1);

			raster->shadowWhitePixel = (uint16)(0xFFu >> format->red.loss << format->red.shift) | (uint16)(0xFF00u >> (format->green.loss + 8) << format->green.shift) | (uint16)(0xFF0000u >> (format->blue.loss + 16) << format->blue.shift);
			raster->shadowGreyPixel = (uint16)(0x80u >> format->red.loss << format->red.shift) | (uint16)(0x80u >> format->green.loss << format->green.shift) | (uint16)(0x80u >> format->blue.loss << format->blue.shift);
		} else {
			raster->shadowWhitePixel = 0xFFFF;
			raster->shadowGreyPixel = 33808;
		}

		int handle = g_engine->createTexture("<shadow_tex>", kShadowTextureSize, kShadowTextureSize, 1);

		raster->shadowTexture = g_engine->getTexture(handle);

		int32 pitch = raster->shadowTexture->getSurface(0)->getPitch();
		int32 offset = 0;

		for (int32 i = 0; i < raster->shadowTextureSize; i++) {
			raster->shadowRowOffsets[i] = offset;
			offset += pitch;
		}

		raster->shadowRowOffsets[raster->shadowTextureSize] = offset - pitch;
	}

	raster->shadowUvMin = 2.0f / raster->shadowTextureSize;
	raster->shadowUvMax = 1.0f - raster->shadowUvMin;

	Matrix4x3 projection = Matrix4x3::identity;

	projection.translateY = _shadowPos.y;
	projection.m11 = 0.0f;
	projection.m10 = -(raster->negShadowLightPosNormalized.x / raster->negShadowLightPosNormalized.y);
	projection.m12 = -(raster->negShadowLightPosNormalized.z / raster->negShadowLightPosNormalized.y);

	Vec3 corners[8];

	corners[0].x = corner0.x;
	corners[0].y = corner0.y;
	corners[0].z = corner0.z;
	corners[1].x = corner0.x;
	corners[1].y = corner0.y;
	corners[1].z = corner1.z;
	corners[2].x = corner1.x;
	corners[2].y = corner0.y;
	corners[2].z = corner1.z;
	corners[3].x = corner1.x;
	corners[3].y = corner0.y;
	corners[3].z = corner0.z;
	corners[4].x = corner0.x;
	corners[4].y = corner1.y;
	corners[4].z = corner0.z;
	corners[5].x = corner0.x;
	corners[5].y = corner1.y;
	corners[5].z = corner1.z;
	corners[6] = corner1;
	corners[7].x = corner1.x;
	corners[7].y = corner1.y;
	corners[7].z = corner0.z;
	projection.transformPoints(&corners[0].x, &corners[0].x, 8, 12);

	Vec3 minimum;
	Vec3 maximum;

	minimum.x = 2147483600.0f;
	minimum.y = 2147483600.0f;
	minimum.z = 2147483600.0f;
	maximum.x = -2147483600.0f;
	maximum.y = -2147483600.0f;
	maximum.z = -2147483600.0f;

	for (int32 i = 0; i < 8; i++) {
		minimum = Vec3::minimum(minimum, corners[i]);
		maximum = Vec3::maximum(maximum, corners[i]);
	}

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

	if (Gk3Engine::getClipFlags(&corners[0].x, 8, 12) == 255)
		return;

	projection.rotateX(-1.5707964f);

	if (memcmp(&_transform, &Matrix4x3::identity, sizeof(Matrix4x3)) != 0) {
		Matrix4x3 rotated = projection;

		projection = _transform;
		projection.multiply(&rotated);
	}

	Vec2 points[kMaxShadowVertices];
	const uint16 *facePointers[kMaxShadowGroups];
	int32 vertexCounts[kMaxShadowGroups];
	int32 faceCounts[kMaxShadowGroups];
	int32 groupTotal = 0;
	int32 pointTotal = 0;

	for (int32 meshIndex = 0; meshIndex < _meshCount; meshIndex++) {
		GMesh *mesh = _meshes[meshIndex];
		Matrix4x3 meshMatrix = mesh->_matrix;

		meshMatrix.multiply(&projection);

		if (mesh->_groupCount + groupTotal > kMaxShadowGroups)
			return;

		for (int32 groupIndex = 0; groupIndex < mesh->_groupCount; groupIndex++) {
			const uint16 *outline = mesh->_groups[groupIndex]->getShadowOutline(&meshMatrix, &points[pointTotal], kMaxShadowVertices - pointTotal, &vertexCounts[groupTotal], &faceCounts[groupTotal]);

			facePointers[groupTotal] = outline;

			if (!outline)
				return;

			pointTotal += vertexCounts[groupTotal];
			groupTotal++;
		}
	}

	Vec2 minimum2D;
	Vec2 maximum2D;

	minimum2D.x = 2147483600.0f;
	minimum2D.y = 2147483600.0f;
	maximum2D.x = -2147483600.0f;
	maximum2D.y = -2147483600.0f;

	for (int32 i = 0; i < pointTotal; i++) {
		Vec2 current;

		Gk3Engine::minPoint2(&current, &minimum2D, &points[i]);
		minimum2D = current;
		Gk3Engine::maxPoint2(&current, &maximum2D, &points[i]);
		maximum2D = current;
	}

	Matrix3x2 fit;

	fit.m00 = 1.0f;
	fit.m01 = 0.0f;
	fit.m10 = 0.0f;
	fit.m11 = 1.0f;
	fit.translateX = 0.0f;
	fit.translateY = 0.0f;
	fit.translateX = fit.translateX - minimum2D.x;
	fit.translateY = fit.translateY - maximum2D.y;

	float usable = raster->shadowTextureSize - 4;
	float scaleY = usable / (minimum2D.y - maximum2D.y);
	float scaleX = usable / (maximum2D.x - minimum2D.x);

	fit.scale(scaleX, scaleY);
	fit.translateX = fit.translateX + 2.0f;
	fit.translateY = fit.translateY + 2.0f;
	fit.transformPoints(&points[0].x, &points[0].x, pointTotal);
	raster->shadowTexture->getSurface(0)->fillRect(raster->shadowClearColor, nullptr, nullptr);

	SoftRasterBlock saved = *raster;

	raster->softBackBufferBits = (uint16 *)raster->shadowTexture->getSurface(0)->lock(0xFFFF);
	raster->softViewportWidth = raster->shadowTextureSize;
	raster->viewportTop = 0;
	raster->softRowPitchBytes = 2 * raster->shadowTextureSize;
	raster->viewportLeft = 0;
	raster->viewportHalfHeight = raster->shadowTextureSize >> 1;
	raster->viewportHalfWidth = raster->shadowTextureSize >> 1;
	raster->viewportBottom = raster->shadowTextureSize;
	raster->softViewportHeight = raster->shadowTextureSize;
	raster->softRowPitchPixels = raster->shadowTextureSize;
	raster->softRowOffsets = raster->shadowRowOffsets;
	raster->viewportRight = raster->shadowTextureSize;
	raster->softFlatColor = (uint16)raster->shadowGreyPixel;

	float lastRow = (float)(raster->shadowTextureSize - 1);
	int32 vertexOffset = 0;

	state->currentTexture = nullptr;

	for (int32 groupIndex = 0; groupIndex < groupTotal; groupIndex++) {
		const uint16 *face = facePointers[groupIndex];

		for (int32 faceIndex = 0; faceIndex < faceCounts[groupIndex]; faceIndex++) {
			GVertex triangle[3];

			memset(triangle, 0, sizeof(triangle));

			for (int32 corner = 0; corner < 3; corner++) {
				const Vec2 *point = &points[vertexOffset + face[4 * faceIndex + corner]];
				float pointY = lastRow - point->y;
				float scaledX = point->x * 65536.0f;
				float biasedY = pointY + 0.5f;

				triangle[corner].x = point->x;
				triangle[corner].y = pointY;
				triangle[corner].z = 0.0f;
				triangle[corner].u2 = Gk3Engine::intBitsToFloat(Gk3Engine::floatToInt32(scaledX));
				triangle[corner].v2 = Gk3Engine::intBitsToFloat(Gk3Engine::floatToInt32(biasedY));
			}

			Gk3Engine::fillShadowTriangle(&triangle[0], &triangle[1], &triangle[2]);
		}

		vertexOffset += vertexCounts[groupIndex];
	}

	raster->shadowTexture->getSurface(0)->unlock();
	raster->shadowTexture->markDirty();
	*static_cast<SoftRasterBlock *>(raster) = saved;

	corner0.x = minimum2D.x;
	corner0.y = _shadowPos.y;
	corner0.z = minimum2D.y;
	corner1.x = maximum2D.x;
	corner1.y = _shadowPos.y;
	corner1.z = maximum2D.y;
	state->currentTexture = raster->shadowTexture;
	Gk3Engine::drawShadowQuad(&corner0, &corner1);

	if (outRect)
		*outRect = g_engine->getDrawnExtents();
}

bool MeshDiffs::persist(Persist *persist, const char *name) {
	const uint32 defaultZeroUnsigned = 0;

	persist->beginObject(name);

	bool result = Persist::persistHexValue(persist, "mMeshDiffs", &flags, &defaultZeroUnsigned);

	PersistScope scope(persist, "mMeshGroups", kScopeNone);
	int32 count = groups.size();
	Common::String countKey = scope.getName() + "-count";
	bool groupsResult = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("MeshDiffs::persist(): negative group count %d", count);
		count = 0;
	}

	groups.resize(count);

	bool elementsResult = true;

	for (int32 i = 0; i < count; i++) {
		Common::String key = scope.getName() + Gk3Engine::toString(i);

		if (!Persist::persistHexValue(persist, key.c_str(), &groups[i], &defaultZeroUnsigned))
			elementsResult = false;
	}

	if (!elementsResult)
		groupsResult = false;

	if (!groupsResult)
		result = false;

	persist->endObject();
	return result;
}

bool GlobalLight::persist(Persist *archive, const char *name) {
	archive->beginObject(name);

	bool result = Persist::persistVec3(archive, "pos", &pos, &Vec3::zero);

	archive->endObject();
	return result;
}

} // End of namespace Gk3
