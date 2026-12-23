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
#include "gk3/base/ptr_array.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vector3.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/plane.h"

namespace Gk3 {

static const int32 kMaxConstrainSteps = 1000;
static const int32 kMaxPushOutPasses = 5;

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

} // End of namespace Gk3
