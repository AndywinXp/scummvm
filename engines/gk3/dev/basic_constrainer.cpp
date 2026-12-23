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
#include "gk3/base/vec3.h"
#include "gk3/base/vector3.h"
#include "gk3/dev/basic_constrainer.h"
#include "gk3/game/scene.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

BasicConstrainer::BasicConstrainer() : _maxTries(1), _model(0) {
}

BasicConstrainer::BasicConstrainer(int dynamicCtor) : Constrainer(dynamicCtor), _maxTries(0), _model(0) {
}

BasicConstrainer::~BasicConstrainer() {
}

BasicConstrainer *BasicConstrainer::createInstance() {
	return new BasicConstrainer(0);
}

void BasicConstrainer::serializeFieldsCallback(BasicConstrainer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void BasicConstrainer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const int defaultModel = 0;

	Persist::persistValue(persist, "mMaxTries", &_maxTries, &defaultZero);
	persist->persistVector("mConstraints", &_constraints, 1);
	persist->persistVector("mData", &_data, 1);
	persist->persistModelHandle("mModel", &_model, &defaultModel);
}

int BasicConstrainer::addPinConstraint(int flags, float value) {
	addConstraint(flags, value);
	return addConstraint(flags | 4, value);
}

int BasicConstrainer::addConstraint(int flags, float value) {
	uint32 word = (uint32)flags | ((uint32)_data.size() << 16);

	_constraints.push_back(word);
	_data.push_back(value);
	return (int)_constraints.size() - 1;
}

int BasicConstrainer::addPinConstraintXYZ(int flags, float value) {
	addPinConstraint(flags, value);
	addPinConstraint(flags | 1, value);
	return addPinConstraint(flags | 2, value);
}

int BasicConstrainer::addConstraintNoValue(int flags) {
	uint32 word = (uint32)flags | 0xFFFF0000;

	_constraints.push_back(word);
	return (int)_constraints.size() - 1;
}

bool BasicConstrainer::snapPointToFloor(float *point) {
	Vec3 probe;
	bool snapped = false;

	probe.x = point[0];
	probe.y = point[1] + 6.0f;
	probe.z = point[2];

	if (g_engine->getCurrentScene()->snapPointToFloor(&probe, nullptr)) {
		snapped = true;
	} else {
		probe.y = 1073741824.0f;

		if (g_engine->getCurrentScene()->snapPointToFloor(&probe, nullptr))
			snapped = true;
	}

	if (snapped)
		point[1] = probe.y;

	return snapped;
}

bool BasicConstrainer::constrain(float *position, float *rotation, float *scale) {
	bool changed = false;
	float *vector = nullptr;
	float *component = nullptr;
	int tries = _maxTries;

	do {
		bool modified = false;

		if (_constraints.empty())
			return changed;

		for (uint32 index = 0; index < _constraints.size(); index++) {
			uint32 word = _constraints[index];
			uint32 kind = word & 0xE0;
			if (kind == 0x80) {
				Scene *scene = g_engine->getCurrentScene();

				scene->refreshBoundaryBox();

				BoundingBox box = scene->getLastBoundaryBox();
				Vec3 saved;

				saved.x = position[0];
				saved.y = position[1];
				saved.z = position[2];

				Vec3 current = Vec3::maximum(saved, box.min);

				current = Vec3::minimum(current, box.max);
				position[0] = current.x;
				position[1] = current.y;
				position[2] = current.z;

				Vector3 clamped(position[0], position[1], position[2]);

				if (!clamped.approxEquals(&saved.x))
					modified = true;
			} else if (kind == 0x40) {
				if (_model) {
					BoundingBox box = *g_engine->getModelBoundingBox(_model);
					Vec3 point;
					float highest = -2147483648.0f;
					bool found = false;

					point.x = box.min.x;
					point.y = box.max.y;
					point.z = box.min.z;

					if (snapPointToFloor(&point.x)) {
						if (point.y > highest)
							highest = point.y;

						found = true;
					}

					point.x = box.max.x;
					point.y = box.max.y;
					point.z = box.min.z;

					if (snapPointToFloor(&point.x)) {
						if (point.y > highest)
							highest = point.y;

						found = true;
					}

					point.x = box.max.x;
					point.y = box.max.y;
					point.z = box.max.z;

					if (snapPointToFloor(&point.x)) {
						if (point.y > highest)
							highest = point.y;

						found = true;
					}

					point.x = box.min.x;
					point.y = box.max.y;
					point.z = box.max.z;

					if (snapPointToFloor(&point.x)) {
						if (point.y > highest)
							highest = point.y;

						found = true;
					}

					if (found) {
						Vector3 pair[2];
						float span[3];

						modified = true;
						pair[0].x = box.min.x;
						pair[0].y = box.min.y;
						pair[0].z = box.min.z;
						pair[1].x = box.max.x;
						pair[1].y = box.max.y;
						pair[1].z = box.max.z;
						pair[0].spanOfPair(span);
						position[1] = span[1] * 0.5f + highest;
					}
				} else if (snapPointToFloor(position)) {
					modified = true;
				}
			} else if (kind == 0) {
				uint32 dataIndex = word >> 16;
				if (dataIndex >= _data.size()) {
					warning("BasicConstrainer::constrain(): constraint %u refers to missing data %u", index, dataIndex);
					continue;
				}

				float limit = _data[dataIndex];
				uint32 vectorSelect = word & 0x18;
				if (vectorSelect == 0)
					vector = position;
				else if (vectorSelect == 8)
					vector = rotation;
				else if (vectorSelect == 16)
					vector = scale;

				if (!vector) {
					warning("BasicConstrainer::constrain(): constraint %u selects no vector", index);
					continue;
				}

				uint32 componentSelect = word & 3;
				if (componentSelect == 0)
					component = vector;
				else if (componentSelect == 1)
					component = vector + 1;
				else if (componentSelect == 2)
					component = vector + 2;

				if (!component) {
					warning("BasicConstrainer::constrain(): constraint %u selects no component", index);
					continue;
				}

				if ((word & 4) != 0) {
					if (limit < *component) {
						*component = limit;
						modified = true;
					}
				} else if (limit > *component) {
					*component = limit;
					modified = true;
				}
			}
		}

		if (!modified)
			break;

		tries--;
		changed = true;
	} while (tries > 0);

	return changed;
}

} // End of namespace Gk3
