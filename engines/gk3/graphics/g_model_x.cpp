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
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/model_type_registry.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kModelMoveThresholdSquared = 1.0f;
static const int32 kLightRingSize = 4;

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

} // End of namespace Gk3
