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
#include "gk3/base/matrix4x3.h"
#include "gk3/graphics/bsp_trace_entry.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/model_draw_state.h"

namespace Gk3 {

static const int32 kTraceStackSize = 400;
static const float kSideTolerance = -0.001f;
static const float kDegreesToRadians = 0.0174532924f;

static const Vec3 kSkyboxCubeVertices[8] = {
	{ -1.0f, 1.0f, -1.0f },
	{ 1.0f, 1.0f, -1.0f },
	{ -1.0f, -1.0f, -1.0f },
	{ 1.0f, -1.0f, -1.0f },
	{ -1.0f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 1.0f },
	{ -1.0f, -1.0f, 1.0f },
	{ 1.0f, -1.0f, 1.0f }
};

static const int kSkyboxFaceCorners[6][4] = {
	{ 0, 4, 6, 2 },
	{ 5, 1, 3, 7 },
	{ 1, 0, 2, 3 },
	{ 4, 5, 7, 6 },
	{ 4, 0, 1, 5 },
	{ 2, 6, 7, 3 }
};

Vec3 GScene::halfSum(const Vec3 &first, const Vec3 &second) {
	Vec3 result;

	result.x = (first.x + second.x) * 0.5f;
	result.y = (first.y + second.y) * 0.5f;
	result.z = (first.z + second.z) * 0.5f;
	return result;
}

void GScene::setQuad(GVertex *quad, const Vec3 &first, const Vec3 &second, const Vec3 &third, const Vec3 &fourth) {
	memset(quad, 0, 4 * sizeof(GVertex));
	quad[0].x = first.x;
	quad[0].y = first.y;
	quad[0].z = first.z;
	quad[1].x = second.x;
	quad[1].y = second.y;
	quad[1].z = second.z;
	quad[1].u = 1.0f;
	quad[2].x = third.x;
	quad[2].y = third.y;
	quad[2].z = third.z;
	quad[2].u = 1.0f;
	quad[2].v = 1.0f;
	quad[3].x = fourth.x;
	quad[3].y = fourth.y;
	quad[3].z = fourth.z;
	quad[3].v = 1.0f;
}

int GScene::pickScreenPoint(const Point *point, char *outModelName, char *outTextureName, int32 nameSize, Vec3 *outPoint) {
	Vec3 start;
	Vec3 end;

	touch();
	g_engine->unprojectScreenPoint(point, &start, &end);

	if (traceRay(&start, &end, outModelName, nameSize, outPoint, nullptr, nullptr, nullptr, outTextureName))
		return 1;

	const Vec3 *cameraPosition = g_engine->getCameraPosition();
	Vec3 direction;

	direction.x = start.x - cameraPosition->x;
	direction.y = start.y - cameraPosition->y;
	direction.z = start.z - cameraPosition->z;
	return pickSkybox(&direction, outModelName, nameSize, nullptr, outTextureName);
}

int GScene::traceRay(const Vec3 *start, const Vec3 *end, char *outModelName, int32 nameSize, Vec3 *outPoint, const char *modelName, uint32 *outTexel, int32 *outLightColor, char *outTextureName) {
	BspTraceEntry stack[kTraceStackSize];
	int32 top = 0;
	bool anyModel = true;
	int modelIndex = 0;
	Vec3 segmentStart = *start;
	Vec3 segmentEnd = *end;

	touch();

	if (modelName) {
		anyModel = false;
		modelIndex = findModel(modelName);
		if (modelIndex == -1)
			return 0;
	}

	if (_rootNode != 0xFFFF) {
		top = 1;
		stack[0] = BspTraceEntry(_rootNode, &segmentStart, &segmentEnd);
	}

	while (top != 0) {
		top--;

		BspTraceEntry entry = stack[top];
		int node = entry.node;

		segmentStart = entry.start;
		segmentEnd = entry.end;

		if (entry.kind == 1) {
			while (node != 0xFFFF) {
				const BspNode *bspNode = &_nodes[node];
				const Plane *plane = &_planes[bspNode->plane];
				float startDistance = segmentStart.y * plane->normal.y + segmentStart.x * plane->normal.x + segmentStart.z * plane->normal.z + plane->distance;
				float endDistance = segmentEnd.y * plane->normal.y + segmentEnd.x * plane->normal.x + segmentEnd.z * plane->normal.z + plane->distance;
				int startSide;
				int endSide;

				if (startDistance >= kSideTolerance)
					startSide = startDistance > -kSideTolerance;
				else
					startSide = -1;

				if (endDistance >= kSideTolerance)
					endSide = endDistance > -kSideTolerance;
				else
					endSide = -1;

				if (startSide != 0) {
					if (startSide == endSide) {
						if (startSide >= 0)
							node = bspNode->frontChild;
						else
							node = bspNode->backChild;

						continue;
					}
				} else if (endSide == 0) {
					break;
				}

				if (top + 2 > kTraceStackSize) {
					warning("GScene::traceRay(): the trace stack of %d entries is full", kTraceStackSize);
					return 0;
				}

				float deltaY = segmentEnd.y - segmentStart.y;
				float deltaZ = segmentEnd.z - segmentStart.z;
				float fraction = startDistance / (startDistance - endDistance);
				Vec3 split;

				split.x = (segmentEnd.x - segmentStart.x) * fraction + segmentStart.x;
				split.y = deltaY * fraction + segmentStart.y;
				split.z = deltaZ * fraction + segmentStart.z;

				if (startSide <= endSide) {
					if (bspNode->frontChild != 0xFFFF) {
						stack[top] = BspTraceEntry(bspNode->frontChild, &split, &segmentEnd);
						top++;
					}

					stack[top] = BspTraceEntry(node, &split, -1);
					top++;
					node = bspNode->backChild;
					segmentEnd = split;
				} else {
					if (bspNode->backChild != 0xFFFF) {
						stack[top] = BspTraceEntry(bspNode->backChild, &split, &segmentEnd);
						top++;
					}

					stack[top] = BspTraceEntry(node, &split, 1);
					top++;
					node = bspNode->frontChild;
				}
			}

			continue;
		}

		const BspNode *bspNode = &_nodes[node];
		const Plane *plane = &_planes[bspNode->plane];
		const BspPolygon *polygon;
		int32 polygonCount;

		if (entry.side > 0) {
			polygon = &_polygons[bspNode->frontPolygonStart];
			polygonCount = bspNode->frontPolygonCount;
		} else {
			polygon = &_polygons[bspNode->backPolygonStart];
			polygonCount = bspNode->backPolygonCount;
		}

		for (int i = 0; i < polygonCount; i++, polygon++) {
			if (!anyModel && _surfaces[polygon->surface].modelIndex != modelIndex)
				continue;

			if (!intersectPolygon(&entry.start, polygon, plane, outTexel, outLightColor, nameSize, outTextureName))
				continue;

			if (outPoint)
				*outPoint = entry.start;

			if (outModelName)
				Gk3Engine::copyStringToBuffer(outModelName, _modelNames[_surfaces[polygon->surface].modelIndex], nameSize);

			return 1;
		}
	}

	return 0;
}

int GScene::intersectPolygon(const Vec3 *point, const BspPolygon *polygon, const Plane *plane, uint32 *outTexel, int32 *outLightColor, int32 nameSize, char *outTextureName) {
	const GSceneSurface *surface = &_surfaces[polygon->surface];
	GTexture *texture = surface->texture;

	if (!_modelVis[surface->modelIndex])
		return 0;

	int32 triangleCount = polygon->vertexCount - 2;
	if (triangleCount <= 0)
		return 0;

	Vec2 hitUv = Vec2::zero;
	bool hit = false;

	for (int i = 0; i < triangleCount; i++) {
		int32 first = polygon->firstIndex;
		Vec3 triangle[3];
		Vec2 uvs[3];

		triangle[0] = _vertices[_polygonVertexIndices[first]];
		triangle[1] = _vertices[_polygonVertexIndices[first + i + 1]];
		triangle[2] = _vertices[_polygonVertexIndices[first + i + 2]];
		uvs[0] = _uvs[_polygonUvIndices[first]];
		uvs[1] = _uvs[_polygonUvIndices[first + i + 1]];
		uvs[2] = _uvs[_polygonUvIndices[first + i + 2]];

		if (!Gk3Engine::pointInTriangle(point, triangle, plane, uvs, &hitUv))
			continue;

		if (outTextureName)
			Gk3Engine::copyStringTruncating(outTextureName, texture->getName(), nameSize, -1);

		GSurface *textureSurface = texture->getSurface(0);
		if ((textureSurface->getFlags() & GSurface::kFlagTransparent) == 0 && (surface->flags & 0x10) == 0 && !outTexel) {
			hit = true;
			break;
		}

		int32 width = textureSurface->getWidth();
		int32 height = textureSurface->getHeight();
		int32 texelX = (int32)(float)((double)width * hitUv.x) & (width - 1);
		int32 texelY = (int32)(float)((double)height * hitUv.y) & (height - 1);
		if (!textureSurface->isTransparentAt(texelX, texelY)) {
			uint32 pixel = textureSurface->getPixel(texelX, texelY);

			if (outTexel)
				*outTexel = pixel;

			hit = true;
			break;
		}
	}

	if (!hit)
		return 0;

	if (!outLightColor)
		return 1;

	if (!_lightMapSet) {
		*outLightColor = 0xFFFFFF;
		return 1;
	}

	GSurface *lightMap = _lightMapSet->getSurface(polygon->surface);
	int32 lightMapWidth = lightMap->getWidth();
	int32 lightMapHeight = lightMap->getHeight();
	float u = (float)(((double)(hitUv.x + surface->lightMapU0) * surface->lightMapUScale) * (double)lightMapWidth);
	float v = (float)(((double)(hitUv.y + surface->lightMapV0) * surface->lightMapVScale) * (double)lightMapHeight);
	int32 x0 = (int32)u;
	int32 y0 = (int32)v;
	float fractionX = u - (float)x0;
	float fractionY = v - (float)y0;
	int32 x1 = (int32)(int64)(u + 1.0f);
	int32 y1 = (int32)(int64)(v + 1.0f);

	if (x0 >= 0) {
		if (x0 > lightMapWidth - 1)
			x0 = lightMapWidth - 1;
	} else {
		x0 = 0;
	}

	if (y0 >= 0) {
		if (y0 > lightMapHeight - 1)
			y0 = lightMapHeight - 1;
	} else {
		y0 = 0;
	}

	if (x1 >= 0) {
		if (x1 > lightMapWidth - 1)
			x1 = lightMapWidth - 1;
	} else {
		x1 = 0;
	}

	if (y1 >= 0) {
		if (y1 > lightMapHeight - 1)
			y1 = lightMapHeight - 1;
	} else {
		y1 = 0;
	}

	uint32 pixel00 = lightMap->getPixel(x0, y0);
	uint32 pixel01 = lightMap->getPixel(x0, y1);
	uint32 pixel10 = lightMap->getPixel(x1, y0);
	uint32 pixel11 = lightMap->getPixel(x1, y1);
	float inverseY = 1.0f - fractionY;
	float inverseX = 1.0f - fractionX;
	float red = ((float)(pixel10 & 0xFF) * inverseY + (float)(pixel11 & 0xFF) * fractionY) * fractionX + ((float)(pixel00 & 0xFF) * inverseY + (float)(pixel01 & 0xFF) * fractionY) * inverseX;
	float green = ((float)((pixel10 >> 8) & 0xFF) * inverseY + (float)((pixel11 >> 8) & 0xFF) * fractionY) * fractionX + ((float)((pixel00 >> 8) & 0xFF) * inverseY + (float)((pixel01 >> 8) & 0xFF) * fractionY) * inverseX;
	float blue = ((float)((pixel10 >> 16) & 0xFF) * inverseY + (float)((pixel11 >> 16) & 0xFF) * fractionY) * fractionX + ((float)((pixel00 >> 16) & 0xFF) * inverseY + (float)((pixel01 >> 16) & 0xFF) * fractionY) * inverseX;

	*outLightColor = (int32)((uint8)(int)red | ((uint8)(int)green << 8) | ((uint8)(int)blue << 16));
	return 1;
}

void GScene::drawSkybox() {
	const Vec3 *eye = g_engine->getCamera()->getEyePos();
	Matrix4x3 rotation = Matrix4x3::identity;
	Vec3 world[8];
	Vec3 view[8];

	rotation.rotateY(_azimuth * kDegreesToRadians);
	rotation.transformPoints(&world[0].x, &kSkyboxCubeVertices[0].x, 8, 12);

	for (int i = 0; i < 8; i++) {
		world[i].x = eye->x + world[i].x;
		world[i].y = eye->y + world[i].y;
		world[i].z = eye->z + world[i].z;
	}

	g_engine->getModelDrawState()->viewMatrix.transformPoints(&view[0].x, &world[0].x, 8, 12);

	for (int face = 0; face < 6; face++) {
		const int *corner = kSkyboxFaceCorners[face];
		const Vec3 &first = view[corner[0]];
		const Vec3 &second = view[corner[1]];
		const Vec3 &third = view[corner[2]];
		const Vec3 &fourth = view[corner[3]];
		GVertex quad[100];

		if (_skyboxSplit) {
			Vec3 firstSecond = halfSum(second, first);
			Vec3 firstFourth = halfSum(fourth, first);
			Vec3 secondThird = halfSum(third, second);
			Vec3 thirdFourth = halfSum(fourth, third);
			Vec3 center = halfSum(thirdFourth, firstSecond);

			if (_skybox[face]) {
				setQuad(quad, first, firstSecond, center, firstFourth);
				drawSkyboxFace(face, quad, 4);
			}

			if (_skybox[face + 6]) {
				setQuad(quad, firstSecond, second, secondThird, center);
				drawSkyboxFace(face + 6, quad, 4);
			}

			if (_skybox[face + 12]) {
				setQuad(quad, firstFourth, center, thirdFourth, fourth);
				drawSkyboxFace(face + 12, quad, 4);
			}

			if (_skybox[face + 18]) {
				setQuad(quad, center, secondThird, third, thirdFourth);
				drawSkyboxFace(face + 18, quad, 4);
			}
		} else if (_skybox[face]) {
			setQuad(quad, first, second, third, fourth);
			drawSkyboxFace(face, quad, 4);
		}
	}
}

int GScene::pickSkybox(const Vec3 *direction, char *outName, int32 outNameSize, uint32 *outColor, char *outBitmapName) {
	Matrix4x3 rotation = Matrix4x3::identity;
	Vec3 rotated;

	rotation.rotateY(_azimuth * -kDegreesToRadians);
	rotation.transformPoints(&rotated.x, &direction->x, 1, 12);

	double absoluteX = fabs(rotated.x);
	double absoluteY = fabs(rotated.y);
	double absoluteZ = fabs(rotated.z);
	int selector = 0;

	if (absoluteX == 0.0 && absoluteY == 0.0 && absoluteZ == 0.0) {
		warning("GScene::pickSkybox(): the direction is the zero vector");
		return 0;
	}

	if (absoluteX > absoluteY)
		selector = 4;

	if (absoluteX > absoluteZ)
		selector |= 2;

	if (absoluteY > absoluteZ)
		selector |= 1;

	int face;
	float u;
	float v;

	switch (selector) {
	case 0:
	case 4:
		u = (float)((rotated.x / rotated.z + 1.0) * 0.5);

		if (rotated.z > 0.0f) {
			face = 3;
			v = (float)((1.0 - rotated.y / rotated.z) * 0.5);
		} else {
			face = 2;
			v = (float)((rotated.y / rotated.z + 1.0) * 0.5);
		}

		break;

	case 1:
	case 3:
		u = (float)((1.0 - rotated.z / rotated.y) * 0.5);

		if (rotated.y > 0.0f) {
			face = 4;
			v = (float)((rotated.x / rotated.y + 1.0) * 0.5);
		} else {
			face = 5;
			v = (float)((1.0 - rotated.x / rotated.y) * 0.5);
		}

		break;

	case 6:
	case 7:
		u = (float)((1.0 - rotated.z / rotated.x) * 0.5);

		if (rotated.x <= 0.0f) {
			face = 0;
			v = (float)((rotated.y / rotated.x + 1.0) * 0.5);
		} else {
			face = 1;
			v = (float)((1.0 - rotated.y / rotated.x) * 0.5);
		}

		break;

	default:
		return 0;
	}

	if (!_skyboxMask[face])
		return 0;

	GBitmap8 *bitmap = g_engine->getBitmap8Object(_skyboxMask[face]);
	int32 y = (int32)((float)bitmap->getHeight() * v);
	int32 x = (int32)((float)bitmap->getWidth() * u);
	int pixel = bitmap->getPixel(x, y);
	if (!pixel)
		return 0;

	Common::String skyboxName = Common::String::format("Skybox_%d", pixel);

	Gk3Engine::copyStringTruncating(outName, skyboxName.c_str(), outNameSize, -1);

	if (outBitmapName) {
		if (_skybox[face])
			Gk3Engine::copyStringTruncating(outBitmapName, _skybox[face]->getName(), outNameSize, -1);
		else
			Gk3Engine::copyStringTruncating(outBitmapName, bitmap->getName(), outNameSize, -1);
	}

	if (outColor) {
		if (_skybox[face]) {
			GSurface *surface = _skybox[face]->getSurface(0);
			int32 colorX = (int32)((float)surface->getWidth() * u);
			int32 colorY = (int32)((float)surface->getHeight() * v);

			*outColor = surface->getPixel(colorX, colorY);
			return 1;
		}

		*outColor = 0;
	}

	return 1;
}

} // End of namespace Gk3
