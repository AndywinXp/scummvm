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
#include "gk3/base/point.h"
#include "gk3/base/ptr_array.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vector3.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/plane.h"
#include "gk3/graphics/soft_raster_state.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"

namespace Gk3 {

static const float kEpsilon = 0.000001f;
static const double kPi = 3.1415927;
static const float kTwoPi = 6.2831855f;

static const int32 kMaxConstrainSteps = 1000;
static const int32 kMaxPushOutPasses = 5;

static const int32 kMaxClipVertices = 100;
static const int32 kClipPlaneCount = 6;
static const int32 kClipBits[kClipPlaneCount] = { 1, 2, 4, 8, 0x20, 0x10 };
static const int32 kClipPlanes[kClipPlaneCount] = { 2, 3, 4, 5, 0, 1 };

float Gk3Engine::angleDifference(float first, float second) {
	float result = chopSub(first, second);

	while (result < -kPi)
		result = chopAdd(result, kTwoPi);

	while (result > kPi)
		result = chopSub(result, kTwoPi);

	return result;
}

bool Gk3Engine::isAngleWithin(float first, float second, float tolerance) {
	float difference = chopSub(first, second);

	while (difference < -kPi)
		difference = chopAdd(difference, kTwoPi);

	while (difference > kPi)
		difference = chopSub(difference, kTwoPi);

	return tolerance >= fabs(difference);
}

float Gk3Engine::wrapAngleTwoPi(float angle) {
	float result = angle;

	while (result < -kTwoPi)
		result = chopAdd(result, kTwoPi);

	while (result > kTwoPi)
		result = chopSub(result, kTwoPi);

	return result;
}

Vec2 *Gk3Engine::pixelToWorld(Vec2 *out, const Point *size, const Vec2 *worldSize, const Point *pixel) {
	float worldX = worldSize->x / (double)size->x * (double)pixel->x;
	double worldY = (double)(size->y - pixel->y - 1) * (worldSize->y / (double)size->y);

	if (worldX < (double)worldSize->x) {
		if (worldX <= 0.0)
			worldX = 0.0f;
	} else {
		worldX = worldSize->x - 1.0;
	}

	if (worldY < worldSize->y) {
		if (worldY <= 0.0)
			worldY = 0.0;

		out->x = worldX;
		out->y = worldY;
	} else {
		out->x = worldX;
		out->y = worldSize->y - 1.0;
	}

	return out;
}

Vec3 *Gk3Engine::triangleNormal(Vec3 *out, const Vec3 *first, const Vec3 *second, const Vec3 *third) {
	Vector3 edge1;
	Vector3 edge2;
	Vector3 normal;

	edge2.x = third->x - first->x;
	edge2.y = third->y - first->y;
	edge2.z = third->z - first->z;
	edge1.x = second->x - first->x;
	edge1.y = second->y - first->y;
	edge1.z = second->z - first->z;
	Vector3::cross(&normal.x, &edge1.x, &edge2.x);
	normal.normalize();
	out->x = normal.x;
	out->y = normal.y;
	out->z = normal.z;
	return out;
}

Plane *Gk3Engine::planeFromTriangle(Plane *out, const Vec3 *first, const Vec3 *second, const Vec3 *third) {
	Vector3 edge1;
	Vector3 edge2;
	Vector3 normal;

	edge2.x = third->x - first->x;
	edge2.y = third->y - first->y;
	edge2.z = third->z - first->z;
	edge1.x = second->x - first->x;
	edge1.y = second->y - first->y;
	edge1.z = second->z - first->z;
	Vector3::cross(&normal.x, &edge1.x, &edge2.x);
	normal.normalize();

	float partial = normal.z * first->z + normal.y * first->y;
	float xTerm = normal.x * first->x;

	out->normal.x = normal.x;
	out->normal.y = normal.y;
	out->normal.z = normal.z;
	out->distance = -(partial + xTerm);
	return out;
}

bool Gk3Engine::segmentPlaneIntersect(const Vec3 *start, const Vec3 *end, const Plane *plane, Vec3 *hit) {
	float deltaX = end->x - start->x;
	float deltaY = end->y - start->y;
	float deltaZ = end->z - start->z;
	float denominator = deltaY * plane->normal.y + deltaZ * plane->normal.z + deltaX * plane->normal.x;
	if (fabs(denominator) < kEpsilon)
		return false;

	float t = -((plane->normal.y * start->y + plane->normal.z * start->z + start->x * plane->normal.x + plane->distance) / denominator);
	if (t < 0.000001 || t > 1.0)
		return false;

	if (hit) {
		float offsetY = deltaY * t;
		float offsetZ = deltaZ * t;
		float hitY = offsetY + start->y;
		float hitZ = offsetZ + start->z;

		hit->x = deltaX * t + start->x;
		hit->y = hitY;
		hit->z = hitZ;
	}

	return true;
}

bool Gk3Engine::segmentPolygonIntersect(const Vec3 *start, const Vec3 *end, const Vec3 *vertices, int32 vertexCount, const Plane *plane, Vec3 *hit, const Vec2 *uvs, Vec2 *hitUv) {
	if (!segmentPlaneIntersect(start, end, plane, hit))
		return false;

	if (vertexCount == 3)
		return pointInTriangle(hit, vertices, plane, uvs, hitUv);

	Vec3 triangle[3];
	Vec2 triangleUvs[3];

	triangle[0] = vertices[0];

	if (uvs)
		triangleUvs[0] = uvs[0];

	for (int32 i = 0; i < vertexCount - 2; i++) {
		triangle[1] = vertices[i + 1];
		triangle[2] = vertices[i + 2];

		if (uvs) {
			triangleUvs[1] = uvs[i + 1];
			triangleUvs[2] = uvs[i + 2];
		}

		if (pointInTriangle(hit, triangle, plane, uvs ? triangleUvs : nullptr, hitUv))
			return true;
	}

	return false;
}

bool Gk3Engine::pointInTriangle(const Vec3 *point, const Vec3 *triangle, const Plane *plane, const Vec2 *uvs, Vec2 *hitUv) {
	float absX = fabs(plane->normal.x);
	float absY = fabs(plane->normal.y);
	float absZ = fabs(plane->normal.z);
	float pointU;
	float pointV;
	float edge1U;
	float edge1V;
	float edge2U;
	float edge2V;
	bool projectXz = false;
	bool projectYz = false;

	if (absX <= absY) {
		if (absY > absZ)
			projectXz = true;
	} else if (absX > absZ) {
		projectYz = true;
	}

	if (projectXz) {
		if ((triangle[0].x > point->x && triangle[1].x > point->x && triangle[2].x > point->x)
			|| (triangle[0].z > point->z && triangle[1].z > point->z && triangle[2].z > point->z)
			|| (triangle[0].x < point->x && triangle[1].x < point->x && triangle[2].x < point->x)
			|| (triangle[0].z < point->z && triangle[1].z < point->z && triangle[2].z < point->z))
			return false;

		pointU = point->x - triangle[0].x;
		pointV = point->z - triangle[0].z;
		edge1U = triangle[1].x - triangle[0].x;
		edge1V = triangle[1].z - triangle[0].z;
		edge2U = triangle[2].x - triangle[0].x;
		edge2V = triangle[2].z - triangle[0].z;
	} else if (projectYz) {
		if ((triangle[0].y > point->y && triangle[1].y > point->y && triangle[2].y > point->y)
			|| (triangle[0].z > point->z && triangle[1].z > point->z && triangle[2].z > point->z)
			|| (triangle[0].y < point->y && triangle[1].y < point->y && triangle[2].y < point->y)
			|| (triangle[0].z < point->z && triangle[1].z < point->z && triangle[2].z < point->z))
			return false;

		pointU = point->y - triangle[0].y;
		pointV = point->z - triangle[0].z;
		edge1U = triangle[1].y - triangle[0].y;
		edge1V = triangle[1].z - triangle[0].z;
		edge2U = triangle[2].y - triangle[0].y;
		edge2V = triangle[2].z - triangle[0].z;
	} else {
		if ((triangle[0].x > point->x && triangle[1].x > point->x && triangle[2].x > point->x)
			|| (triangle[0].y > point->y && triangle[1].y > point->y && triangle[2].y > point->y)
			|| (triangle[0].x < point->x && triangle[1].x < point->x && triangle[2].x < point->x)
			|| (triangle[0].y < point->y && triangle[1].y < point->y && triangle[2].y < point->y))
			return false;

		pointU = point->x - triangle[0].x;
		pointV = point->y - triangle[0].y;
		edge1U = triangle[1].x - triangle[0].x;
		edge1V = triangle[1].y - triangle[0].y;
		edge2U = triangle[2].x - triangle[0].x;
		edge2V = triangle[2].y - triangle[0].y;
	}

	float beta;
	float gamma;

	if (fabs(edge1U) >= kEpsilon) {
		float determinant = edge2V * edge1U - edge2U * edge1V;
		if (fabs(determinant) < kEpsilon)
			return false;

		float inverse = 1.0f / determinant;

		beta = (edge1U * pointV - edge1V * pointU) * inverse;
		if (beta < 0.0f || beta > 1.0f)
			return false;

		gamma = (pointU * edge2V - edge2U * pointV) * inverse;
	} else {
		if (fabs(edge2U) < kEpsilon)
			return false;

		beta = pointU / edge2U;
		if (beta < 0.0f || beta > 1.0f)
			return false;

		gamma = (pointV - beta * edge2V) / edge1V;
	}

	if (gamma < 0.0f)
		return false;

	float sum = gamma + beta;
	if (sum > 1.0f)
		return false;

	if (!uvs)
		return true;

	if (!hitUv) {
		warning("Gk3Engine::pointInTriangle(): texture coordinates without a result pointer");
		return true;
	}

	float weight = 1.0f - sum;

	hitUv->x = gamma * uvs[1].x + beta * uvs[2].x + weight * uvs[0].x;
	hitUv->y = weight * uvs[0].y + gamma * uvs[1].y + beta * uvs[2].y;
	return true;
}

bool Gk3Engine::pointInPolygon2D(const Vec2 *point, const Vec2 *polygon, int32 vertexCount) {
	for (int32 i = 0; i < vertexCount - 2; i++) {
		if (pointInTriangle2D(point, &polygon[0], &polygon[i + 1], &polygon[i + 2]))
			return true;
	}

	return false;
}

bool Gk3Engine::pointInTriangle2D(const Vec2 *point, const Vec2 *first, const Vec2 *second, const Vec2 *third) {
	float edge1U = second->x - first->x;
	if (fabs(edge1U) >= kEpsilon) {
		float edge1V = second->y - first->y;
		float edge2U = third->x - first->x;
		float determinant = (third->y - first->y) * edge1U - edge1V * edge2U;
		if (fabs(determinant) < kEpsilon)
			return false;

		float pointU = point->x - first->x;
		float beta = ((point->y - first->y) * edge1U - edge1V * pointU) / determinant;
		if (beta >= 0.0f && beta <= 1.0f) {
			float gamma = (pointU - beta * edge2U) / edge1U;

			if (gamma >= 0.0f && gamma + beta <= 1.0f)
				return true;
		}
	} else {
		float edge2U = third->x - first->x;
		if (fabs(edge2U) < kEpsilon)
			return false;

		float beta = (point->x - first->x) / edge2U;
		if (beta >= 0.0f && beta <= 1.0f) {
			float gamma = (point->y - first->y - (third->y - first->y) * beta) / (second->y - first->y);

			if (gamma >= 0.0f && gamma + beta <= 1.0f)
				return true;
		}
	}

	return false;
}

Vec3 *Gk3Engine::projectPointOnPlane(Vec3 *out, const Vec3 *point, const Plane *plane) {
	float distance = point->x * plane->normal.x + plane->normal.z * point->z + plane->normal.y * point->y + plane->distance;
	float offsetX = distance * plane->normal.x;
	float offsetY = distance * plane->normal.y;
	float projectedX = point->x - offsetX;
	float projectedY = point->y - offsetY;
	float projectedZ = point->z - distance * plane->normal.z;

	out->x = projectedX;
	out->z = projectedZ;
	out->y = projectedY;
	return out;
}

Vec3 *Gk3Engine::closestPointOnSegment(Vec3 *out, const Vec3 *point, const Vec3 *first, const Vec3 *second) {
	float deltaX = second->x - first->x;
	float deltaY = second->y - first->y;
	float deltaZ = second->z - first->z;
	float lengthSquared = deltaZ * deltaZ + deltaY * deltaY + deltaX * deltaX;
	if (fabs(lengthSquared) >= kEpsilon) {
		float t = ((point->x - first->x) * deltaX - deltaY * first->y + deltaY * point->y - deltaZ * first->z + deltaZ * point->z) / lengthSquared;
		if (t >= 0.0f) {
			if (t > 1.0f)
				t = 1.0f;
		} else {
			t = 0.0f;
		}

		float resultX = t * deltaX + first->x;
		float resultY = t * deltaY + first->y;

		out->y = resultY;
		out->x = resultX;
		out->z = deltaZ * t + first->z;
	} else {
		out->x = first->x;
		out->y = first->y;
		out->z = first->z;
	}

	return out;
}

bool Gk3Engine::pushSphereOutOfTriangleFace(Vec3 *center, float radius, const Plane *plane, const Vec3 *triangle) {
	float distance = center->x * plane->normal.x + plane->normal.z * center->z + plane->normal.y * center->y + plane->distance;
	if (distance < -0.000001)
		return false;

	if (distance > radius)
		return false;

	Vec3 projected;

	projectPointOnPlane(&projected, center, plane);

	if (!pointInTriangle(&projected, triangle, plane, nullptr, nullptr))
		return false;

	double push = radius - distance + 0.1;
	Vec3 offset;

	offset.x = push * plane->normal.x;
	offset.y = push * plane->normal.y;
	float offsetZ = push * plane->normal.z;
	center->x = offset.x + center->x;
	center->y = offset.y + center->y;
	center->z = offsetZ + center->z;
	return true;
}

bool Gk3Engine::pushSphereOutOfTriangleEdges(Vec3 *center, float radius, const Plane *plane, const Vec3 *triangle) {
	float distance = plane->normal.z * center->z + plane->normal.y * center->y + center->x * plane->normal.x + plane->distance;
	if (distance < -0.000001 || distance > radius)
		return false;

	Vec3 scratch;
	Vec3 closest1;
	Vec3 closest2;
	Vec3 closest3;

	closest1 = *closestPointOnSegment(&scratch, center, &triangle[0], &triangle[1]);
	closest2 = *closestPointOnSegment(&scratch, center, &triangle[1], &triangle[2]);
	closest3 = *closestPointOnSegment(&scratch, center, &triangle[2], &triangle[0]);

	Vector3 delta;

	delta.x = center->x - closest1.x;
	delta.y = center->y - closest1.y;
	delta.z = center->z - closest1.z;

	float length1 = delta.length();

	delta.x = center->x - closest2.x;
	delta.y = center->y - closest2.y;
	delta.z = center->z - closest2.z;

	float length2 = delta.length();

	delta.x = center->x - closest3.x;
	delta.y = center->y - closest3.y;
	delta.z = center->z - closest3.z;

	double length3 = delta.length();
	float bestLength;
	Vec3 closest;

	if (length1 >= length2 || length1 >= length3) {
		if (length2 >= length1 || length2 >= length3) {
			bestLength = length3;
			closest = closest3;
		} else {
			closest = closest2;
			bestLength = length2;
		}
	} else {
		closest = closest1;
		bestLength = length1;
	}

	if (bestLength > radius)
		return false;

	Vector3 direction;

	direction.x = center->x - closest.x;
	direction.y = center->y - closest.y;
	direction.z = center->z - closest.z;
	direction.normalize();

	double push = radius - bestLength + 0.1;

	direction.x = direction.x * push;
	direction.y = direction.y * push;

	float offsetZ = push * direction.z;

	center->x = direction.x + center->x;
	center->y = direction.y + center->y;
	center->z = offsetZ + center->z;
	return true;
}

bool Gk3Engine::segmentIntersectsSphere(const Vec3 *start, const Vec3 *end, const Vec3 *center, float radiusSquared) {
	float deltaX = end->x - start->x;
	float offsetX = start->x - center->x;
	float deltaY = end->y - start->y;
	float offsetY = start->y - center->y;
	float deltaZ = end->z - start->z;
	float offsetZ = start->z - center->z;
	float lengthSquared = deltaZ * deltaZ + deltaY * deltaY + deltaX * deltaX;
	float dot = offsetZ * deltaZ + offsetY * deltaY + offsetX * deltaX;
	float twiceDot = dot + dot;
	float discriminant = twiceDot * twiceDot - (offsetZ * offsetZ + offsetY * offsetY + offsetX * offsetX - radiusSquared) * lengthSquared * 4.0;
	if (discriminant < 0.0f)
		return false;

	float root = sqrt((double)discriminant);
	float half = lengthSquared * 0.5;
	float first = (root - twiceDot) * half;
	float second = (-twiceDot - root) * half;

	if (first >= 0.0f && first <= 1.0f)
		return true;

	return second >= 0.0f && second <= 1.0f;
}

bool Gk3Engine::segmentBoxIntersect(const Vec3 *start, const Vec3 *end, const BoundingBox *box, Vec3 *hit) {
	float candidateX = 0.0f;
	float candidateY = 0.0f;
	float candidateZ = 0.0f;
	int32 kindX;
	int32 kindY;
	int32 kindZ;
	int32 startOutside = 0;
	int32 endOutside = 0;

	if (start->x >= box->min.x) {
		if (start->x <= box->max.x) {
			kindX = 2;
		} else {
			candidateX = box->max.x;
			kindX = 0;
			startOutside |= 2 << 0;
		}
	} else {
		candidateX = box->min.x;
		kindX = 1;
		startOutside |= 1 << 0;
	}

	if (end->x >= box->min.x) {
		if (end->x > box->max.x)
			endOutside |= 2 << 0;
	} else {
		endOutside |= 1 << 0;
	}

	if (start->y >= box->min.y) {
		if (start->y <= box->max.y) {
			kindY = 2;
		} else {
			candidateY = box->max.y;
			kindY = 0;
			startOutside |= 2 << 2;
		}
	} else {
		candidateY = box->min.y;
		kindY = 1;
		startOutside |= 1 << 2;
	}

	if (end->y >= box->min.y) {
		if (end->y > box->max.y)
			endOutside |= 2 << 2;
	} else {
		endOutside |= 1 << 2;
	}

	if (start->z >= box->min.z) {
		if (start->z <= box->max.z) {
			kindZ = 2;
		} else {
			candidateZ = box->max.z;
			kindZ = 0;
			startOutside |= 2 << 4;
		}
	} else {
		candidateZ = box->min.z;
		kindZ = 1;
		startOutside |= 1 << 4;
	}

	if (end->z >= box->min.z) {
		if (end->z > box->max.z)
			endOutside |= 2 << 4;
	} else {
		endOutside |= 1 << 4;
	}

	if ((startOutside & endOutside) != 0)
		return false;

	if (!startOutside) {
		if (hit)
			*hit = *start;

		return true;
	}

	Vec3 direction;

	direction.x = end->x - start->x;
	direction.y = end->y - start->y;
	direction.z = end->z - start->z;

	float timeX = -1.0f;
	float timeY = -1.0f;
	float timeZ = -1.0f;

	if (kindX != 2 && direction.x != 0.0f)
		timeX = (candidateX - start->x) / direction.x;

	if (kindY != 2 && direction.y != 0.0f)
		timeY = (candidateY - start->y) / direction.y;

	if (kindZ != 2 && direction.z != 0.0f)
		timeZ = (candidateZ - start->z) / direction.z;

	int32 bestAxis = 0;
	float bestTime = timeX;
	if (bestTime < timeY) {
		bestAxis = 1;
		bestTime = timeY;
	}

	if (bestTime < timeZ) {
		bestAxis = 2;
		bestTime = timeZ;
	}

	if (bestTime < -0.001f)
		return false;

	Vec3 point;

	if (bestAxis == 0) {
		point.x = candidateX;
	} else {
		point.x = direction.x * bestTime + start->x;

		if (point.x < box->min.x || point.x > box->max.x)
			return false;
	}

	if (bestAxis == 1) {
		point.y = candidateY;
	} else {
		point.y = direction.y * bestTime + start->y;

		if (point.y < box->min.y || point.y > box->max.y)
			return false;
	}

	if (bestAxis == 2) {
		point.z = candidateZ;
	} else {
		point.z = direction.z * bestTime + start->z;

		if (point.z < box->min.z || point.z > box->max.z)
			return false;
	}

	if (hit)
		*hit = point;

	return true;
}

void Gk3Engine::projectVertices(GVertex *vertices, int32 count) {
	SoftRasterState *raster = g_engine->getRasterState();

	for (int32 i = 0; i < count; i++) {
		float inverseZ = 1.0f / vertices[i].z;
		float depth = raster->projDepthBias * inverseZ;
		float screenX = vertices[i].x * raster->projHalfWidth * inverseZ;
		float screenY = vertices[i].y * raster->projHalfHeight * inverseZ;

		vertices[i].rhw = inverseZ;
		vertices[i].z = depth + raster->projDepthScale;
		vertices[i].y = raster->projCenterY - screenY;
		vertices[i].x = screenX + raster->projCenterX;
	}
}

void Gk3Engine::constrainToBoundaries(float *position, const float *target, float radius, PtrArray *meshes, PtrArray *models) {
	if (meshes->getCount() <= 0) {
		position[0] = target[0];
		position[1] = target[1];
		position[2] = target[2];
		return;
	}

	for (int32 i = 0; i < meshes->getCount(); i++) {
		BoundaryMesh *mesh = static_cast<BoundaryMesh *>(*meshes->elementAt(i));
		if (mesh->getUserValue() == 1) {
			delete mesh;

			BoundaryMesh *rebuilt = g_engine->createBoundaryMesh((uint16)(intptr)*models->elementAt(i), 0);

			meshes->setAtGrow(i, rebuilt);
			static_cast<BoundaryMesh *>(*meshes->elementAt(i))->setUserValue(1);
		}
	}

	Vec3 *current = reinterpret_cast<Vec3 *>(position);
	bool hitSomething = false;
	Vector3 trackedPosition(position[0], position[1], position[2]);
	float stepLength = radius * 0.5f;
	Vec3 start = *current;
	Vec3 previous = *current;

	for (int32 step = 0; step < kMaxConstrainSteps; step++) {
		if (hitSomething)
			break;

		Vector3 difference;

		Vector3::subtract(&difference.x, &current->x, target);

		float remaining = (float)difference.length();
		if (remaining <= stepLength) {
			current->x = target[0];
			current->y = target[1];
			current->z = target[2];
		} else {
			float scale = stepLength / remaining;
			Vector3 toTarget(target[0] - current->x, target[1] - current->y, target[2] - current->z);
			Vector3 scaled(toTarget.x * scale, toTarget.y * scale, toTarget.z * scale);

			current->x = scaled.x + current->x;
			current->y = scaled.y + current->y;
			current->z = scaled.z + current->z;
		}

		for (int32 j = 0; j < meshes->getCount(); j++) {
			BoundaryMesh *mesh = static_cast<BoundaryMesh *>(*meshes->elementAt(j));

			for (int32 pass = 0; pass < kMaxPushOutPasses; pass++) {
				if (!mesh->intersectSphere(current, radius, nullptr))
					break;
			}
		}

		if (trackedPosition.approxEquals(&current->x)) {
			trackedPosition = Vector3(current->x, current->y, current->z);
		} else {
			for (int32 k = 0; k < meshes->getCount(); k++) {
				if (hitSomething)
					break;

				BoundaryMesh *mesh = static_cast<BoundaryMesh *>(*meshes->elementAt(k));
				for (int32 polygon = 0; polygon < mesh->getTriangleCount(); polygon++) {
					if (hitSomething)
						break;

					const Plane *plane = &mesh->getPlanes()[polygon];
					Vec3 hit;

					if (segmentPolygonIntersect(&start, current, &mesh->getTriangles()[3 * polygon], 3, plane, &hit, nullptr, nullptr)) {
						Vector3 direction(hit.x - start.x, hit.y - start.y, hit.z - start.z);

						direction.normalize();

						if (direction.z * plane->normal.z + direction.y * plane->normal.y + direction.x * plane->normal.x < 0.0f) {
							hitSomething = true;
							position[0] = hit.x - direction.x * radius;
							position[1] = hit.y - direction.y * radius;
							position[2] = hit.z - direction.z * radius;
						}
					}
				}
			}
		}

		if ((double)remaining <= (double)stepLength)
			break;

		Vector3 moved(previous.x - current->x, previous.y - current->y, previous.z - current->z);
		if (sqrt((double)(moved.z * moved.z + moved.y * moved.y + moved.x * moved.x)) < 1.0)
			break;

		previous = *current;
	}
}

int32 Gk3Engine::clipPolygon(GVertex *vertices, int32 count, uint32 clipFlags, int32 interpolate) {
	SoftRasterState *raster = g_engine->getRasterState();

	if (clipFlags == 63)
		clipFlags = getClipFlags(&vertices[0].x, count, (int32)sizeof(GVertex));

	if (!clipFlags)
		return count;

	if (clipFlags == 255)
		return 0;

	if (count > kMaxClipVertices) {
		warning("Gk3Engine::clipPolygon(): polygon with %d vertices", count);
		return 0;
	}

	if (!raster->frustumPlanes) {
		warning("Gk3Engine::clipPolygon(): the view has not been set up");
		return 0;
	}

	GVertex bufferA[kMaxClipVertices];
	GVertex bufferB[kMaxClipVertices];

	memcpy(bufferA, vertices, sizeof(GVertex) * count);

	GVertex *source = bufferA;
	int32 result = count;

	for (int32 i = 0; i < kClipPlaneCount; i++) {
		if ((clipFlags & kClipBits[i]) == 0)
			continue;

		uint32 remaining = clipFlags & ~kClipBits[i];
		GVertex *destination = vertices;

		if (remaining != 0)
			destination = (source == bufferA) ? bufferB : bufferA;

		result = clipPolygonToPlane(destination, source, result, &raster->frustumPlanes[kClipPlanes[i]], interpolate);
		if (result < 2)
			return 0;

		clipFlags = remaining;
		source = destination;
	}

	return result;
}

int32 Gk3Engine::clipPolygonToPlane(GVertex *destination, const GVertex *source, int32 count, const Plane *plane, int32 interpolate) {
	if (count <= 0)
		return 0;

	float limit = -plane->distance;
	float currentDistance = source[0].z * plane->normal.z + source[0].y * plane->normal.y + source[0].x * plane->normal.x;
	bool currentInside = currentDistance >= limit;
	int32 outCount = 0;

	for (int32 i = 0; i < count; i++) {
		const GVertex *current = &source[i];
		const GVertex *next = &source[(i + 1) % count];

		if (currentInside) {
			destination[outCount] = *current;
			outCount++;
		}

		float nextDistance = next->y * plane->normal.y + plane->normal.z * next->z + next->x * plane->normal.x;
		bool nextInside = nextDistance >= limit;
		if (currentInside != nextInside) {
			float t = (limit - currentDistance) / (nextDistance - currentDistance);
			GVertex *out = &destination[outCount];
			float deltaX = next->x - current->x;
			float deltaY = next->y - current->y;
			float deltaZ = next->z - current->z;

			out->x = deltaX * t + current->x;
			out->y = deltaY * t + current->y;
			out->z = deltaZ * t + current->z;

			if ((interpolate & 1) != 0) {
				out->u = (next->u - current->u) * t + current->u;
				out->v = (next->v - current->v) * t + current->v;
			}

			if ((interpolate & 2) != 0) {
				out->u2 = (next->u2 - current->u2) * t + current->u2;
				out->v2 = (next->v2 - current->v2) * t + current->v2;
			}

			if ((interpolate & 4) != 0) {
				int32 nextRed = (next->color >> 16) & 0xFF;
				int32 currentRed = (current->color >> 16) & 0xFF;
				int32 nextGreen = (next->color >> 8) & 0xFF;
				int32 currentGreen = (current->color >> 8) & 0xFF;
				int32 nextBlue = next->color & 0xFF;
				int32 currentBlue = current->color & 0xFF;
				int32 nextAlpha = (next->color >> 24) & 0xFF;
				int32 currentAlpha = (current->color >> 24) & 0xFF;
				uint32 red = (uint8)(int64)((double)(nextRed - currentRed) * t + (double)currentRed);
				uint32 green = (uint8)(int64)((double)(nextGreen - currentGreen) * t + (double)currentGreen);
				uint32 blue = (uint8)(int64)((double)(nextBlue - currentBlue) * t + (double)currentBlue);
				uint32 alpha = (uint8)(int64)((double)(nextAlpha - currentAlpha) * t + (double)currentAlpha);

				out->color = blue | (green << 8) | (red << 16) | (alpha << 24);
			}

			if ((interpolate & 8) != 0)
				out->color = current->color;

			outCount++;
		}

		currentDistance = nextDistance;
		currentInside = nextInside;
	}

	return outCount;
}

int32 Gk3Engine::getClipFlags(const float *points, int32 count, int32 stride) {
	ModelDrawState *state = g_engine->getModelDrawState();
	SoftRasterState *raster = g_engine->getRasterState();
	int32 combined = 0;
	int32 common = 255;
	const byte *bytes = (const byte *)points;

	if (count <= 0)
		return 255;

	for (int32 i = 0; i < count; i++) {
		const float *point = (const float *)(bytes + i * stride);
		float z = point[2];
		float negativeZ = -z;
		int32 flags = 0;

		if (point[0] > z)
			flags = 2;

		if (negativeZ > point[0])
			flags |= 1;

		if (point[1] > z)
			flags |= 4;

		if (negativeZ > point[1])
			flags |= 8;

		if (z < state->nearClipZ)
			flags |= 0x20;

		if (z > raster->farClipZ)
			flags |= 0x10;

		combined |= flags;
		common &= flags;
	}

	if (common)
		return 255;

	return combined;
}

int32 Gk3Engine::getClipFlagsIndexed(const Vec3 *points, const uint16 *indices, int32 count) {
	ModelDrawState *state = g_engine->getModelDrawState();
	SoftRasterState *raster = g_engine->getRasterState();
	int32 combined = 0;
	int32 common = 255;

	if (count <= 0)
		return 255;

	for (int32 i = 0; i < count; i++) {
		const Vec3 *point = &points[indices[i]];
		float z = point->z;
		float negativeZ = -z;
		int32 flags = 0;

		if (point->x > z)
			flags = 2;

		if (negativeZ > point->x)
			flags |= 1;

		if (point->y > z)
			flags |= 4;

		if (negativeZ > point->y)
			flags |= 8;

		if (z < state->nearClipZ)
			flags |= 0x20;

		if (z > raster->farClipZ)
			flags |= 0x10;

		common &= flags;
		combined |= flags;
	}

	if (common)
		return 255;

	return combined;
}

void Gk3Engine::resetDrawnExtents() {
	SoftRasterState *raster = g_engine->getRasterState();

	if (g_engine->isHardwareRenderer()) {
		HwExtents extents;

		extents.minX = 1000.0f;
		extents.maxX = -1000.0f;
		extents.minY = 1000.0f;
		extents.maxY = -1000.0f;
		extents.minZ = 1000.0f;
		extents.maxZ = -1000.0f;
		HwDeviceInfo::checkResult(g_engine->getHwDeviceInfo()->device->setClipExtents(&extents), false);
		return;
	}

	raster->softExtentsLeft = 0x7FFF;
	raster->softExtentsTop = 0x7FFF;
	raster->softExtentsRight = -32767;
	raster->softExtentsBottom = -32767;
}

void Gk3Engine::zeroSoftExtents() {
	SoftRasterState *raster = g_engine->getRasterState();

	raster->softExtentsBottom = 0;
	raster->softExtentsRight = 0;
	raster->softExtentsTop = 0;
	raster->softExtentsLeft = 0;
}

Rect Gk3Engine::getDrawnExtents() {
	SoftRasterState *raster = g_engine->getRasterState();

	if (g_engine->isHardwareRenderer()) {
		HwExtents extents;

		HwDeviceInfo::checkResult(g_engine->getHwDeviceInfo()->device->getClipExtents(&extents), false);
		return Rect((int32)extents.minX, (int32)extents.minY, (int32)extents.maxX + 1, (int32)extents.maxY + 1);
	}

	return Rect(raster->softExtentsLeft, raster->softExtentsTop, raster->softExtentsRight, raster->softExtentsBottom);
}

bool Gk3Engine::getDefaultIncrementalRendering() {
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();

	if (g_engine->isSoftwareRenderer() || !info)
		return true;

	if (!info->caps.defaultIncRendering)
		return false;

	return (g_engine->getDisplayFlags() & 1) != 0;
}

bool Gk3Engine::isSphereInFrustum(const Vec3 *center, float radius) {
	float depth = g_engine->getCameraFovScale() * radius + center->z;
	if (depth < 0.0f)
		return false;

	float extent = radius + depth;
	if (-center->x > extent)
		return false;

	if (extent < center->x)
		return false;

	float height = g_engine->getCameraAspectScale() * radius + depth;
	return -center->y <= height && height >= center->y;
}

uint32 Gk3Engine::getSphereClipFlags(const Vec3 *center, float radius, uint32 clipFlags) {
	ModelDrawState *state = g_engine->getModelDrawState();
	SoftRasterState *raster = g_engine->getRasterState();
	float verticalExtent = g_engine->getCameraAspectScale() * radius;
	float depthExtent = g_engine->getCameraFovScale() * radius;

	if ((clipFlags & 1) != 0) {
		if (-center->x - radius - depthExtent > center->z)
			return 255;

		if (depthExtent - center->x + radius < center->z)
			clipFlags &= 0xFFFFFFFE;
	}

	if ((clipFlags & 2) != 0) {
		if (center->x - radius - depthExtent > center->z)
			return 255;

		if (depthExtent + center->x + radius < center->z)
			clipFlags &= ~2u;
	}

	if ((clipFlags & 8) != 0) {
		if (-center->y - verticalExtent - depthExtent > center->z)
			return 255;

		if (depthExtent - center->y + verticalExtent < center->z)
			clipFlags &= ~8u;
	}

	if ((clipFlags & 4) != 0) {
		if (center->y - verticalExtent - depthExtent > center->z)
			return 255;

		if (depthExtent + center->y + verticalExtent < center->z)
			clipFlags &= ~4u;
	}

	if ((clipFlags & 0x20) != 0) {
		if (depthExtent + center->z < state->nearClipZ)
			return 255;

		if (center->z - depthExtent > state->nearClipZ)
			clipFlags &= ~0x20u;
	}

	if ((clipFlags & 0x10) != 0) {
		if (center->z - depthExtent > raster->farClipZ)
			return 255;

		if (depthExtent + center->z < raster->farClipZ)
			clipFlags &= ~0x10u;
	}

	return clipFlags;
}

void Gk3Engine::drawWireBox(const Vec3 *corners, uint32 color) {
	drawWireLine(&corners[0], &corners[3], color);
	drawWireLine(&corners[3], &corners[2], color);
	drawWireLine(&corners[2], &corners[1], color);
	drawWireLine(&corners[1], &corners[0], color);
	drawWireLine(&corners[4], &corners[7], color);
	drawWireLine(&corners[7], &corners[6], color);
	drawWireLine(&corners[6], &corners[5], color);
	drawWireLine(&corners[5], &corners[4], color);
	drawWireLine(&corners[4], &corners[0], color);
	drawWireLine(&corners[5], &corners[1], color);
	drawWireLine(&corners[7], &corners[3], color);
	drawWireLine(&corners[6], &corners[2], color);
}

void Gk3Engine::drawWireLine(const Vec3 *first, const Vec3 *second, uint32 color) {
	GVertex vertices[kMaxClipVertices];

	vertices[0].x = first->x;
	vertices[0].y = first->y;
	vertices[0].z = first->z;
	vertices[1].x = second->x;
	vertices[1].y = second->y;
	vertices[1].z = second->z;

	if (clipPolygon(vertices, 2, 63, 1) >= 2) {
		projectVertices(vertices, 2);
		vertices[0].color = color;
		vertices[1].color = color;

		if (g_engine->isHardwareRenderer())
			drawWireLineHardware(vertices, 2);
		else
			drawLines(vertices, 2);
	}
}

GTexture *Gk3Engine::getTexMgrDebugTexture(int32 width, int32 height) {
	int32 bytes = 2 * width * height;
	const char *name;

	if (bytes >= 0x20000)
		name = "TexMgr128K";
	else if (bytes >= 0x10000)
		name = "TexMgr64K";
	else if (bytes >= 0x8000)
		name = "TexMgr32K";
	else
		name = "TexMgrOther";

	int handle = loadTexture(name, 0, 1, 2);
	return getTexture(handle);
}

} // End of namespace Gk3
