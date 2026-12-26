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

#include "common/scummsys.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/physics.h"

namespace ZeroComico {
namespace E3d {

static const int32 kTokenBufferSize = 1026;

static Property *makeProperty(const char *propertyName, int propertyType, void *propertyValue) {
	Property *property = new Property(propertyName, propertyType, propertyValue);

	property->_rangeMin = -32768.0f;
	property->_rangeMax = 32768.0f;
	return property;
}

int64 SensorBound::compute(Scene *scene, Body *body) {
	NodeListEntry *setEntry = body->_sensorSets._head;
	Vec3 accumulated;
	Vec3 offset;
	float count = 0.0f;

	accumulated._x = 0.0f;
	accumulated._y = 0.0f;
	accumulated._z = 0.0f;
	offset._x = 0.0f;
	offset._y = 0.0f;
	offset._z = 0.0f;

	while (setEntry) {
		SensorSet *set = (SensorSet *)setEntry->item;

		if (!set)
			break;

		if ((set->_flags & 1) != 0) {
			NodeListEntry *meshEntry = set->_meshes._head;

			while (meshEntry) {
				if (!meshEntry->item)
					break;

				SensorSphere *sphere = (SensorSphere *)((Mesh *)meshEntry->item)->_attachment;

				sphere->refresh(scene);
				accumulated.addAssign(&sphere->_center);
				meshEntry = meshEntry->next;
				count = count + 1.0f;
			}
		}

		setEntry = setEntry->next;
	}

	if (count == 0.0f)
		warning("SensorBound::compute(): no active sensor spheres");

	float inverse = 1.0f / count;
	double radius = 0.0;

	accumulated._x = accumulated._x * inverse;
	_centroid._x = accumulated._x;
	accumulated._y = accumulated._y * inverse;
	_centroid._y = accumulated._y;
	accumulated._z = accumulated._z * inverse;
	_centroid._z = accumulated._z;
	setEntry = body->_sensorSets._head;

	while (setEntry) {
		SensorSet *set = (SensorSet *)setEntry->item;

		if (!set)
			break;

		if ((set->_flags & 1) != 0) {
			NodeListEntry *meshEntry = set->_meshes._head;

			while (meshEntry) {
				if (!meshEntry->item)
					break;

				SensorSphere *sphere = (SensorSphere *)((Mesh *)meshEntry->item)->_attachment;
				Vec3 difference;

				offset = *sphere->_center.sub(&difference, &_centroid);

				float value = (float)offset.dot(&offset) + sphere->_radiusSquared * sphere->_mesh->_scale._x;

				if (value > radius)
					radius = value;

				meshEntry = meshEntry->next;
			}
		}

		setEntry = setEntry->next;
	}

	int64 result;

	_radiusSquared = radius;
	memcpy(&result, &_radiusSquared, sizeof(result));
	return result;
}

void Force::release() {
	if (_name)
		delete[] _name;

	_name = nullptr;
}

Force *createForce(char *format) {
	char *forceName = duplicateFormatted(format);

	return new Force(forceName);
}

bool PhysicsEnv::readKeyword(Scene *scene, Tokenizer *tokenizer, char *keyword) {
	char token[kTokenBufferSize];

	if (scumm_stricmp(keyword, "force") != 0) {
		if (scumm_stricmp(keyword, "RandomSeed") != 0) {
			if (scumm_stricmp(keyword, "units_per_meter") != 0) {
				if (scumm_stricmp(keyword, "ticks_per_second") == 0)
					tokenizer->readFloat(&_ticksPerSecond, 0);
			} else {
				tokenizer->readFloat(&_unitsPerMeter, 0);
			}

			return true;
		}

		tokenizer->readUnsigned((uint32 *)&_randomSeed, 0);
		_randomGenerator.seed((uint32)_randomSeed);
		return true;
	}

	token[0] = 0;
	tokenizer->getToken(0, token);

	char *prefixed = scene->prefixName(token);
	Force *force = (Force *)_forces.find(prefixed, kListString);

	if (!force) {
		prefixed = scene->prefixName(token);
		force = createForce(prefixed);
		_forces.append(force, 0);
	}

	force->readProperties(scene, this, tokenizer);
	return true;
}

double PhysicsEnv::randomUnit() {
	return _randomGenerator.nextScaled(0.00003051850947599719);
}

void PhysicsEnv::update(Scene *scene, float elapsed, char mask) {
	if ((mask & 1) != 0) {
		_time = elapsed + _time;

		if (_time > 900000.0f)
			_time = 0.0f;
	}

	if ((mask & 2) != 0) {
		ListIterator iterator;

		iterator._list = &_forces;
		iterator._valid = false;

		while (true) {
			if (!iterator._valid)
				iterator.init(0, nullptr, true, 1);

			void **node = (iterator.*iterator._nextFunc)();

			iterator._valid = node != nullptr;

			if (!node)
				break;

			((Force *)node[1])->prepareStep(this, 1.0f);
		}
	}

	if ((mask & 4) != 0) {
		NodeListEntry *entry = _bodiesWithSensors._head;

		while (entry) {
			Body *body = (Body *)entry->item;

			if (!body)
				break;

			if (body->_sensorBound == nullptr)
				warning("PhysicsEnv::update(): body %s has no sensor bound", body->_name);
			else
				body->_sensorBound->compute(scene, body);

			entry = entry->next;
		}

		entry = _bodiesWithSensors._head;

		while (entry) {
			Body *body = (Body *)entry->item;

			if (!body)
				break;

			NodeListEntry *setEntry = body->_sensorSets._head;

			while (setEntry) {
				SensorSet *set = (SensorSet *)setEntry->item;

				if (!set)
					break;

				if ((set->_flags & 1) != 0)
					set->test(scene, body);
				else
					set->_state = 0;

				setEntry = setEntry->next;
			}

			entry = entry->next;
		}
	}
}

int PhysicsEnv::stepParticles(Scene *scene, float elapsed) {
	int result = 0;

	for (ParticleSystem *system = (ParticleSystem *)scene->_particleSystems.head; system; system = (ParticleSystem *)system->_nextLink)
		result = system->step(scene, this, elapsed);

	return result;
}

int PhysicsEnv::setupParticles(Scene *scene) {
	int result = 0;

	for (ParticleSystem *system = (ParticleSystem *)scene->_particleSystems.head; system; system = (ParticleSystem *)system->_nextLink)
		result = system->prepare(scene, this);

	return result;
}

int PhysicsEnv::rebuildLists(Scene *scene) {
	int result = 0;

	_bodiesWithSensors.reset();

	for (ObjectNode *node = scene->_bodies.head; node; node = node->_nextLink) {
		if (((Body *)node)->_sensorSets._count)
			_bodiesWithSensors.addUnique(node);
	}

	_meshesA.reset();

	for (ObjectNode *node = scene->_meshes.head; node; node = node->_nextLink) {
		if ((((Mesh *)node)->_flags & 0xC) != 0)
			_meshesA.addUnique(node);
	}

	for (ObjectNode *node = scene->_meshes.head; node; node = node->_nextLink) {
		if ((((Mesh *)node)->_flags2 & 8) != 0)
			_meshesA.addUnique(node);
	}

	for (ObjectNode *node = scene->_meshes.head; node; node = node->_nextLink) {
		if ((((Mesh *)node)->_flags2 & 0x10) != 0)
			result = _meshesB.addUnique(node);
	}

	return result;
}

int PhysicsEnv::fillListsFromScene(Scene *scene) {
	_bodiesWithSensors.fillFromSet(&scene->_bodies, (int)kTagBody);
	_meshesA.fillFromSet(&scene->_meshes, (int)kTagMesh);
	return _meshesB.fillFromSet(&scene->_meshes, (int)kTagMesh);
}

float *Force::randomDirection(float *out, PhysicsEnv *environment) {
	if (_angle == 0.0f) {
		out[0] = _direction._x;
		out[1] = _direction._y;
		out[2] = _direction._z;
		return out;
	}

	Vec3 axis;
	Vec3 rotated;
	Vec3 scratch;
	Matrix3 rotation;
	bool sameXY = _direction._x == _direction._y;

	rotated._x = 0.0f;
	rotated._y = 0.0f;
	rotated._z = 0.0f;

	if (sameXY || _direction._y == _direction._z) {
		axis._x = 0.0f;
		axis._y = 1.0f;
		axis._z = 0.0f;
	} else {
		axis._x = _direction._z;
		axis._y = _direction._x;
		axis._z = _direction._y;
	}

	axis = *_direction.cross(&scratch, &axis);

	double first = environment->randomUnit();
	float degrees = (float)((double)_angle * 3.141592653589793);

	degrees = (float)((double)degrees * 0.005555555555555556);

	float swing = (float)(first * degrees) * 0.5f;

	rotation.fromAxisAngle(axis._x, axis._y, axis._z, swing);
	rotated = *_direction.mulMat3To(&scratch, &rotation);

	double second = environment->randomUnit();
	float twist = (float)(second * 6.283185307179586);

	rotation.fromAxisAngle(_direction._x, _direction._y, _direction._z, twist);

	Vec3 *result = rotated.mulMat3To(&scratch, &rotation);

	rotated._x = result->_x;
	rotated._y = result->_y;

	float y = rotated._y;
	float z = result->_z;

	out[0] = rotated._x;
	out[1] = y;
	out[2] = z;
	return out;
}

double Force::randomIntensity(PhysicsEnv *environment) {
	if (_maxIntensity <= _intensity)
		return _intensity;

	float fraction = (float)environment->randomUnit();

	return (1.0f - fraction) * _maxIntensity + fraction * _intensity;
}

Force::Force(char *forceName) : _properties(false) {
	_name = nullptr;
	_self = nullptr;
	_listPrev = nullptr;
	_listNext = nullptr;
	_position._x = 0.0f;
	_position._y = 0.0f;
	_position._z = 0.0f;
	_direction._x = 0.0f;
	_direction._y = 0.0f;
	_direction._z = 0.0f;
	_positionCopy._x = 0.0f;
	_positionCopy._y = 0.0f;
	_positionCopy._z = 0.0f;
	_directionCopy._x = 0.0f;
	_directionCopy._y = 0.0f;
	_directionCopy._z = 0.0f;
	_mode = 0;
	_currentIntensity = 0.0f;
	_invRangeDelta = 0.0;
	_rangeValue = 0.0;
	_rangeSquared = 0.0;
	_maxRangeSquared = 0.0;
	_invLengthCache = 0.0;
	_halfAngle1 = 0.0;
	_halfAngle2 = 0.0;
	_cosHalfAngle1 = 0.0;
	_cosHalfAngle2 = 0.0;
	_invAngleDelta = 0.0;
	_position._x = 0.0f;
	_position._y = 0.0f;
	_position._z = 0.0f;
	_direction._x = 0.0f;
	_direction._z = 0.0f;
	_direction._y = -1.0f;
	_intensity = 1.0f;
	_intensityMultiplier = 1.0f;
	_range = 0.0f;
	_maxRange = 0.0f;
	_angle = 0.0f;
	_angleFalloff = 0.0f;
	_roll = 0.0f;
	_name = forceName;
	_maxIntensity = -1.0f;
	_self = this;
}

bool Force::readProperties(Scene *scene, PhysicsEnv *environment, Tokenizer *tokenizer) {
	char keyword[kTokenBufferSize];
	char targetName[kTokenBufferSize];
	char sourceName[kTokenBufferSize];
	char options[kTokenBufferSize];
	float ticks = environment->_ticksPerSecond;

	if ((scene->_flags & 0x10) != 0) {
		_intensity = 1.0f;
		_maxIntensity = -1.0f;
		_intensityMultiplier = 1.0f;
		_range = 0.0f;
		_maxRange = 0.0f;
		_angle = 0.0f;
		_angleFalloff = 0.0f;
		_roll = 0.0f;
	}

	keyword[0] = 0;

	while (tokenizer->getToken(0, keyword) >= 0 && scumm_stricmp(keyword, "}") != 0) {
		if (scumm_stricmp(keyword, "{") == 0)
			continue;

		if (scumm_stricmp(keyword, "Position") == 0) {
			if (tokenizer->readFloat(&_position._x, 0)) {
				if (tokenizer->readFloat(&_position._y, 0))
					tokenizer->readFloat(&_position._z, 0);
			}
		} else if (scumm_stricmp(keyword, "Direction") == 0) {
			if (tokenizer->readFloat(&_direction._x, 0) && tokenizer->readFloat(&_direction._y, 0))
				tokenizer->readFloat(&_direction._z, 0);
		} else if (scumm_stricmp(keyword, "Angle") == 0) {
			tokenizer->readFloat(&_angle, 0);
		} else if (scumm_stricmp(keyword, "AngleFalloff") == 0) {
			tokenizer->readFloat(&_angleFalloff, 0);
		} else if (scumm_stricmp(keyword, "Roll") == 0) {
			tokenizer->readFloat(&_roll, 0);
		} else if (scumm_stricmp(keyword, "Range") == 0) {
			tokenizer->readFloat(&_range, 0);
		} else if (scumm_stricmp(keyword, "MaxRange") == 0) {
			tokenizer->readFloat(&_maxRange, 0);
		} else if (scumm_stricmp(keyword, "Intensity") == 0) {
			tokenizer->readFloat(&_intensity, 0);
		} else if (scumm_stricmp(keyword, "Intensity_sec") == 0) {
			tokenizer->readFloat(&_intensity, 0);

			if (environment->_ticksPerSecond != 0.0f)
				_intensity = _intensity / ticks * environment->_unitsPerMeter;
		} else if (scumm_stricmp(keyword, "MaxIntensity") == 0) {
			tokenizer->readFloat(&_maxIntensity, 0);
		} else if (scumm_stricmp(keyword, "MaxIntensity_sec") == 0) {
			tokenizer->readFloat(&_maxIntensity, 0);

			if (environment->_ticksPerSecond != 0.0f)
				_maxIntensity = _maxIntensity / ticks * environment->_unitsPerMeter;
		} else if (scumm_stricmp(keyword, "IntensityMultiplier") == 0) {
			tokenizer->readFloat(&_intensityMultiplier, 0);
		} else if (scumm_stricmp(keyword, "Directional") == 0) {
			_mode = 0;
		} else if (scumm_stricmp(keyword, "Conical") == 0) {
			_mode = 1;
		} else if (scumm_stricmp(keyword, "link") == 0) {
			targetName[0] = 0;
			sourceName[0] = 0;
			options[0] = 0;
			tokenizer->getToken(0, targetName);
			tokenizer->getToken(0, sourceName);
			tokenizer->getToken(0, options);

			if (!_properties._count)
				initProperties();

			if (!PropertyLink::create(scene, &_properties, targetName, sourceName, options))
				scene->_api->_debugLog.error("Error trying to link properties in object %s", _name);
		}
	}

	return true;
}

void Force::prepareStep(PhysicsEnv *environment, float scale) {
	float lengthSquared = _direction._x * _direction._x + _direction._y * _direction._y + _direction._z * _direction._z;
	float inverse;

	if (lengthSquared == 0.0f) {
		inverse = 0.0f;
	} else {
		inverse = (float)sqrt((double)lengthSquared);

		if (inverse != 0.0f)
			inverse = 1.0f / inverse;
	}

	_direction._x = inverse * _direction._x;
	_direction._y = inverse * _direction._y;
	_direction._z = inverse * _direction._z;

	float angleValue = _angle;
	float falloffValue = _angleFalloff;
	float rangeStart = _range;
	float rangeEnd = _maxRange;

	if (rangeStart != 0.0f && rangeEnd > rangeStart) {
		_rangeValue = rangeStart;
		_rangeSquared = rangeStart * rangeStart;
		_maxRangeSquared = rangeEnd * rangeEnd;
		_invRangeDelta = 1.0f / (rangeEnd - rangeStart);
	}

	float firstHalf = (float)((double)angleValue * 3.141592653589793);

	firstHalf = (float)((double)firstHalf * 0.005555555555555556);
	firstHalf = firstHalf * 0.5f;
	_halfAngle1 = firstHalf;

	float secondHalf = (float)((double)falloffValue * 3.141592653589793);

	secondHalf = (float)((double)secondHalf * 0.005555555555555556);
	secondHalf = secondHalf * 0.5f;
	_halfAngle2 = secondHalf;
	_cosHalfAngle1 = cos((double)firstHalf);
	_cosHalfAngle2 = cos((double)secondHalf);

	float difference = secondHalf - firstHalf;

	if (difference <= 0.0f)
		_invAngleDelta = 0.0;
	else
		_invAngleDelta = 1.0f / difference;

	_positionCopy._x = _position._x;
	_positionCopy._y = _position._y;
	_positionCopy._z = _position._z;
	_directionCopy._x = _direction._x;
	_directionCopy._y = _direction._y;
	_directionCopy._z = _direction._z;
	_currentIntensity = (float)randomIntensity(environment) * scale;
}

void Force::applyToParticles(PhysicsEnv *environment, ParticleSystem *system, float time) {
	Particle *particle = system->_activeHead;
	Vec3 offset;
	Vec3 thrust;
	Vec3 scratch;
	Vec3 negated;
	Vec3 scaledA;
	Vec3 scaledB;

	offset._x = 0.0f;
	offset._y = 0.0f;
	offset._z = 0.0f;
	thrust = *_direction.scale(&scratch, _currentIntensity);

	if (_mode == 0) {
		for (; particle; particle = particle->_next) {
			Vec3 *scaled = thrust.scale(&scratch, particle->_weight);

			particle->_force.addAssign(scaled);
		}

		return;
	}

	if (_mode != 1)
		return;

	if (_range > 0.0f) {
		for (; particle; particle = particle->_next) {
			offset = *_position.sub(&scratch, &particle->_position);

			float distanceSquared = (float)offset.dot(&offset);
			float rangeFactor;

			if (distanceSquared >= _maxRangeSquared) {
				rangeFactor = 0.0f;
			} else if (distanceSquared <= _rangeSquared) {
				float root;

				if (distanceSquared == 0.0f)
					root = 1.0f;
				else
					root = (float)sqrt((double)distanceSquared);

				rangeFactor = 1.0f;
				_invLengthCache = 1.0f / root;
			} else {
				float root = (float)sqrt((double)distanceSquared);

				_invLengthCache = 1.0f / root;

				float rangeOffset = (float)((double)root - _rangeValue);

				rangeOffset = (float)((double)rangeOffset * _invRangeDelta);
				rangeFactor = 1.0f - rangeOffset;
			}

			float cosine = (float)(-offset.dot(&_direction) * _invLengthCache);
			float angleFactor;

			if (cosine >= _cosHalfAngle1) {
				angleFactor = 1.0f;
			} else if (cosine >= _cosHalfAngle2) {
				float angleOffset = (float)(acos((double)cosine) - _halfAngle1);

				angleOffset = (float)((double)angleOffset * _invAngleDelta);
				angleFactor = 1.0f - angleOffset;
			} else {
				angleFactor = 0.0f;
			}

			if (angleFactor * rangeFactor > 0.0f) {
				float lengthSquared = offset._y * offset._y + offset._z * offset._z + offset._x * offset._x;
				float inverse;

				if (lengthSquared == 0.0f) {
					inverse = 0.0f;
				} else {
					inverse = (float)sqrt((double)lengthSquared);

					if (inverse != 0.0f)
						inverse = 1.0f / inverse;
				}

				float forceScale = _currentIntensity;

				offset._x = inverse * offset._x;
				offset._y = offset._y * inverse;
				offset._z = offset._z * inverse;

				float weight = particle->_weight;

				scaledA = *(*offset.negateTo(&negated)).scale(&scratch, forceScale);
				scaledB = *scaledA.scale(&negated, weight);
				particle->_force.addAssign(&scaledB);
			}
		}
	} else {
		for (; particle; particle = particle->_next) {
			offset = *_position.sub(&scratch, &particle->_position);

			float cosine = (float)(-offset.dot(&_direction) * _invLengthCache);

			if (cosine >= _cosHalfAngle1 || (cosine >= _cosHalfAngle2 && 1.0f - (float)((double)(float)(acos((double)cosine) - _halfAngle1) * _invAngleDelta) > 0.0f)) {
				float lengthSquared = offset._y * offset._y + offset._z * offset._z + offset._x * offset._x;
				float inverse;

				if (lengthSquared == 0.0f) {
					inverse = 0.0f;
				} else {
					inverse = (float)sqrt((double)lengthSquared);

					if (inverse != 0.0f)
						inverse = 1.0f / inverse;
				}

				float forceScale = _currentIntensity;

				offset._x = inverse * offset._x;
				offset._y = offset._y * inverse;
				offset._z = offset._z * inverse;

				float weight = particle->_weight;

				scaledA = *(*offset.negateTo(&negated)).scale(&scratch, forceScale);
				scaledB = *scaledA.scale(&negated, weight);
				particle->_force.addAssign(&scaledB);
			}
		}
	}
}

void PhysicsEnv::releaseAll() {
	ListIterator iterator;

	iterator._list = &_forces;
	iterator._valid = false;

	while (true) {
		if (!iterator._valid)
			iterator.init(0, nullptr, true, 1);

		void **node = (iterator.*iterator._nextFunc)();

		iterator._valid = node != nullptr;

		if (!node)
			break;

		Force *force = (Force *)node[1];

		force->release();
		delete force;
	}

	_forces.clear(false);
}

int SensorSet::test(Scene *scene, Body *body) {
	int hits = 0;
	NodeListEntry *entry = _meshes._head;
	uint32 stamp = (uint32)(int64)scene->_physicsEnv->_time;
	NodeListEntry *following = entry;

	if (body->_sensorBound == nullptr) {
		warning("SensorSet::test(): body %s has no sensor bound", body->_name);
		return 1;
	}

	if (entry) {
		while (entry->item) {
			SensorSphere *sphere = (SensorSphere *)((Mesh *)entry->item)->_attachment;
			Vec3 difference;
			Vec3 scratch;

			if ((double)stamp != sphere->_tickStamp)
				sphere->refresh(scene);

			NodeListEntry *other = scene->_physicsEnv->_bodiesWithSensors._head;

			if (other) {
				do {
					Body *otherBody = (Body *)other->item;

					if (!otherBody)
						break;

					if (otherBody != _holder && otherBody->_sensorBound != nullptr) {
						difference = *otherBody->_sensorBound->_centroid.sub(&scratch, &body->_sensorBound->_centroid);

						if ((float)(body->_sensorBound->_radiusSquared + otherBody->_sensorBound->_radiusSquared) > difference.dot(&difference)) {
							NodeListEntry *setEntry = otherBody->_sensorSets._head;

							while (setEntry) {
								SensorSet *set = (SensorSet *)setEntry->item;

								if (!set)
									break;

								if ((set->_flags & 1) != 0)
									hits |= set->testAgainst(scene, this, sphere);

								setEntry = setEntry->next;
							}
						}
					}

					other = other->next;
				} while (other);

				entry = following;
			}

			following = entry->next;

			if (!following)
				break;

			entry = entry->next;
		}

		if (hits)
			return 1;
	}

	updateState(0, _collider);
	return 1;
}

int SensorSet::updateState(int newState, void *colliderObject) {
	int result = _state;

	switch (result) {
	case 0:
		result = newState;

		if (newState) {
			result = 1;
			_state = 1;
			_collider = colliderObject;
		}

		break;

	case 1:
	case 2:
		result = newState;

		if (newState) {
			if (_collider != colliderObject) {
				_state = 1;

				if (_callback)
					result = _callback(this, colliderObject, _userPointer);
			}

			_state = 2;
		} else {
			_state = 4;

			if (_callback)
				result = _callback(this, nullptr, _userPointer);
		}

		break;

	case 4:
		result = newState;
		_state = newState != 0;
		break;

	default:
		return result;
	}

	return result;
}

int SensorSet::testAgainst(Scene *scene, SensorSet *other, SensorSphere *sphere) {
	NodeListEntry *entry = _meshes._head;
	uint32 stamp = (uint32)(int64)scene->_physicsEnv->_time;
	int all = 1;

	if (entry) {
		while (true) {
			if (!entry->item) {
				if (!all)
					goto notAllHit;

				goto allHit;
			}

			SensorSphere *own = (SensorSphere *)((Mesh *)entry->item)->_attachment;

			if ((double)stamp != own->_tickStamp)
				own->refresh(scene);

			int hit = own->intersects(sphere);

			if (hit) {
				uint32 currentFlags = _flags;

				if ((currentFlags & 2) != 0 && (currentFlags & 8) == 0) {
					_hitPoint = own->_hitPoint;
					other->_hitPoint = sphere->_hitPoint;
					updateState(1, other);

					if (!_callback)
						return 1;

					_callback(this, other, _userPointer);
					return 1;
				}
			}

			entry = entry->next;
			all &= hit;

			if (!entry) {
				if (!all)
					goto notAllHit;

				goto allHit;
			}
		}
	}

allHit:
	{
		uint32 currentFlags = _flags;

		if ((currentFlags & 4) != 0 && (currentFlags & 8) == 0) {
			updateState(1, other);

			if (_callback)
				_callback(this, other, _userPointer);

			return 1;
		}
	}

notAllHit:
	if ((_flags & 8) != 0) {
		updateState(1, other);

		if (_callback)
			_callback(this, nullptr, _userPointer);

		return 1;
	}

	return 0;
}

void SensorSphere::refresh(Scene *scene) {
	int currentMode = _mode;
	Mesh *owner = _mesh;

	_tickStamp = scene->_physicsEnv->_time;

	if (currentMode) {
		if (currentMode == 4) {
			owner->_currentPass = 2;
			owner->_currentProjectedVertices = owner->_projectedVertices[2];
			owner->updateTransform(scene, nullptr);
			_centerPointer = (float *)((char *)owner->_currentProjectedVertices + 16 * owner->_vertexCount);
		}
	} else {
		owner->_currentPass = 2;
		owner->_currentProjectedVertices = owner->_projectedVertices[2];
		owner->updateTransform(scene, nullptr);
		_centerPointer = &owner->_scaledCenter._x;
		_center._x = owner->_scaledCenter._x;
		_center._y = owner->_scaledCenter._y;
		_center._z = owner->_scaledCenter._z;
	}
}

int SensorSet::parse(Scene *scene, Tokenizer *tokenizer, Body *holderBody) {
	char keyword[kTokenBufferSize];
	char token[kTokenBufferSize];
	NodeList meshSet;

	_holder = holderBody;
	keyword[0] = 0;

	while (tokenizer->getToken(0, keyword) >= 0 && scumm_stricmp(keyword, "}") != 0) {
		if (scumm_stricmp(keyword, "{") == 0)
			continue;

		if (scumm_stricmp(keyword, "holder") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);

			Body *body = scene->findBody(scene->prefixName(token));

			if (!body) {
				char *prefixed = scene->prefixName(token);

				return scene->_api->_debugLog.error("SensorSet: Body %s does not exist!", prefixed);
			}

			_holder = body;
		} else if (scumm_stricmp(keyword, "set:") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);
			meshSet.fillFromSet(&scene->_meshes, (int)kTagMesh);
			_meshes.fillByPattern(&meshSet, token, (int)kTagMesh);
			meshSet.clear();
		} else if (scumm_stricmp(keyword, "activated") == 0) {
			_flags |= 1u;
		} else if (scumm_stricmp(keyword, "disactivated") == 0) {
			_flags &= ~1u;
		} else if (scumm_stricmp(keyword, "or_test") == 0) {
			_flags = (_flags & 0xFFFFFFF9) | 2;
		} else if (scumm_stricmp(keyword, "and_test") == 0) {
			_flags = (_flags & 0xFFFFFFF9) | 4;
		} else if (scumm_stricmp(keyword, "not_test") == 0) {
			_flags |= 8u;
		} else if (scumm_stricmp(keyword, "ifnotcollide") == 0) {
			_flags |= 8u;
		} else if (scumm_stricmp(keyword, "ifcollide") == 0) {
			_flags &= ~8u;
		} else if (scumm_stricmp(keyword, "userdata:") == 0) {
			tokenizer->readTypedValues(&_userData, 0);
		}
	}

	if (_holder)
		_holder->_sensorSets.addUnique(this);

	if (scene->_api->_verboseLogging)
		scene->_api->_debugLog.error("Sensor List for %s sensor set:", this->_name);

	return 1;
}

void SensorSet::clearSpheres() {
	_meshes.clear();
}

int SensorSphere::intersects(SensorSphere *other) {
	if (_mode)
		return 0;

	if (other->_mode)
		return 0;

	Vec3 *ownCenter = (Vec3 *)_centerPointer;
	Vec3 difference;
	Vec3 scratch;

	difference = *((Vec3 *)other->_centerPointer)->sub(&scratch, ownCenter);

	float limit = other->_mesh->_scale._x * other->_radiusSquared + _mesh->_scale._x * _radiusSquared;

	if (difference.dot(&difference) >= limit)
		return 0;

	_hitPoint._x = ownCenter->_x;
	_hitPoint._y = ownCenter->_y;
	_hitPoint._z = ownCenter->_z;
	other->_hitPoint._x = ownCenter->_x;
	other->_hitPoint._y = ownCenter->_y;
	other->_hitPoint._z = ownCenter->_z;
	return 1;
}

ParticleSystem::ParticleSystem() : _forces(false), _properties(false) {
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_api = nullptr;
	_position._x = 0.0f;
	_position._y = 0.0f;
	_position._z = 0.0f;
	_color._r = 0.0f;
	_color._g = 0.0f;
	_color._b = 0.0f;
	_color._a = 1.0f;
	_maxColor._r = 0.0f;
	_maxColor._g = 0.0f;
	_maxColor._b = 0.0f;
	_maxColor._a = 1.0f;
	_blendColor._r = 0.0f;
	_blendColor._g = 0.0f;
	_blendColor._b = 0.0f;
	_blendColor._a = 1.0f;
	_endLife._r = 0.0f;
	_endLife._g = 0.0f;
	_endLife._b = 0.0f;
	_endLife._a = 1.0f;
	_poolAllocated = 0;
	_poolCapacity = 0;
	_freeStack = nullptr;
	_freeStackCount = 0;
	_growChunk = 64;
	_particleCapacity = 0;
	_particleCount = 0;
	_particles = nullptr;
	_flags = 0;
	_position._x = 0.0f;
	_position._y = 0.0f;
	_position._z = 0.0f;
	_capacity = 0;
	_rateNum = 1;
	_density = 1.0f;
	_rateMultiplier = 1.0f;
	_rateDelay = 0.0f;
	_emitterMode = 0;
	_weight = 1.0f;
	_maxWeight = 1.0f;
	_life = 500.0f;
	_maxLife = 500.0f;
	_color._r = 1.0f;
	_color._g = 1.0f;
	_color._b = 1.0f;
	_color._a = 1.0f;
	_maxColor._r = 1.0f;
	_maxColor._g = 1.0f;
	_maxColor._b = 1.0f;
	_maxColor._a = 1.0f;
	_blendColor._r = 1.0f;
	_blendColor._g = 1.0f;
	_blendColor._b = 1.0f;
	_blendColor._a = 1.0f;
	_endLife._r = 0.80000001f;
	_endLife._g = 0.80000001f;
	_endLife._b = 0.80000001f;
	_endLife._a = 0.80000001f;
	_initializer = nullptr;
	_materialName[0] = 0;
	_materialName[32] = 0;
	_materialName[33] = 0;
	_materialName[34] = 0;
	_materialName[35] = 0;
	_outputMesh = nullptr;
	_forces._flags |= 2u;
	_emitterMesh = nullptr;
	_userData = nullptr;
	_emitterDuration = -1.0f;
	_liveCount = 0;
	_emissionAccumulator = 0.0f;
	_activeHead = nullptr;
}

bool ParticleSystem::parse(Scene *scene, Tokenizer *tokenizer) {
	char keyword[kTokenBufferSize];
	char token[kTokenBufferSize];
	char linkTarget[kTokenBufferSize];
	char linkSource[kTokenBufferSize];
	char linkOptions[kTokenBufferSize];
	char script[kTokenBufferSize];
	float ticks = scene->_physicsEnv->_ticksPerSecond;
	int hasNoBody = 0;

	_forces.clear(false);
	keyword[0] = 0;

	while (tokenizer->getToken(0, keyword) >= 0 && scumm_stricmp(keyword, "}") != 0) {
		if (scumm_stricmp(keyword, "{") == 0)
			continue;

		if (scumm_stricmp(keyword, "Position") == 0) {
			if (tokenizer->readFloat(&_position._x, 0)) {
				if (tokenizer->readFloat(&_position._y, 0))
					tokenizer->readFloat(&_position._z, 0);
			}
		} else if (scumm_stricmp(keyword, "Num") == 0) {
			int value = 0;

			tokenizer->readInt(&value, 0);

			uint32 current = (uint32)_capacity;

			if (current) {
				if (current > 1) {
					float ratio = (float)((double)value / (double)(int)(current - 1));

					_density = ratio;

					if (ratio > 1.0f)
						_density = 1.0f;
				}
			} else {
				_capacity = value;
			}
		} else if (scumm_stricmp(keyword, "RateNum") == 0) {
			tokenizer->readUnsigned((uint32 *)&_rateNum, 0);
		} else if (scumm_stricmp(keyword, "MaxRateNum") == 0) {
			_rateNum = _capacity;
		} else if (scumm_stricmp(keyword, "Density") == 0) {
			tokenizer->readFloatScaled(&_density, 1.0f, 0);
		} else if (scumm_stricmp(keyword, "DensityNum") == 0) {
			float divisor = (float)(uint32)_capacity;

			tokenizer->readFloatScaled(&_density, divisor, 0);
		} else if (scumm_stricmp(keyword, "RateMultiplier") == 0) {
			tokenizer->readFloatScaled(&_rateMultiplier, 1.0f, 0);
		} else if (scumm_stricmp(keyword, "RateDelay") == 0) {
			tokenizer->readFloat(&_rateDelay, 0);
			_rateDelay = ticks * _rateDelay;
		} else if (scumm_stricmp(keyword, "Weight") == 0) {
			tokenizer->readFloat(&_weight, 0);
			_weight = (float)((double)_weight * 0.1019367991845056);
		} else if (scumm_stricmp(keyword, "MaxWeight") == 0) {
			tokenizer->readFloat(&_maxWeight, 0);
			_maxWeight = (float)((double)_maxWeight * 0.1019367991845056);
		} else if (scumm_stricmp(keyword, "Mass") == 0) {
			tokenizer->readFloat(&_weight, 0);
		} else if (scumm_stricmp(keyword, "MaxMass") == 0) {
			tokenizer->readFloat(&_maxWeight, 0);
		} else if (scumm_stricmp(keyword, "Life") == 0) {
			tokenizer->readFloat(&_life, 0);
			_life = ticks * _life;
		} else if (scumm_stricmp(keyword, "MaxLife") == 0) {
			tokenizer->readFloat(&_maxLife, 0);
			_maxLife = ticks * _maxLife;
		} else if (scumm_stricmp(keyword, "Color") == 0) {
			Vector4 *components = (Vector4 *)&_color;

			if (tokenizer->readFloat(&_color._r, 0)) {
				if (tokenizer->readFloat(&_color._g, 0)) {
					if (tokenizer->readFloat(&_color._b, 0)) {
						if (tokenizer->readFloat(&_color._a, 0)) {
							float scaled[4];

							components->clamp(0.0f, 255.0f);
							components->scale(scaled, 0.0039215689f);
							_color._r = scaled[0];
							_color._g = scaled[1];
							_color._b = scaled[2];
							_color._a = scaled[3];
						}
					}
				}
			}
		} else if (scumm_stricmp(keyword, "MaxColor") == 0) {
			Vector4 *components = (Vector4 *)&_maxColor;

			if (tokenizer->readFloat(&_maxColor._r, 0) && tokenizer->readFloat(&_maxColor._g, 0) && tokenizer->readFloat(&_maxColor._b, 0) && tokenizer->readFloat(&_maxColor._a, 0)) {
				components->clamp(0.0f, 255.0f);

				float scaledR = _maxColor._r * 0.0039215689f;
				float scaledG = _maxColor._g * 0.0039215689f;
				float scaledB = _maxColor._b * 0.0039215689f;
				float scaledA = _maxColor._a * 0.0039215689f;

				_maxColor._r = scaledR;
				_maxColor._g = scaledG;
				_maxColor._b = scaledB;
				_maxColor._a = scaledA;
			}
		} else if (scumm_stricmp(keyword, "BlendColor") == 0) {
			Vector4 *components = (Vector4 *)&_blendColor;

			if (tokenizer->readFloat(&_blendColor._r, 0) && tokenizer->readFloat(&_blendColor._g, 0) && tokenizer->readFloat(&_blendColor._b, 0) && tokenizer->readFloat(&_blendColor._a, 0)) {
				components->clamp(0.0f, 255.0f);

				float scaledR = _blendColor._r * 0.0039215689f;
				float scaledG = _blendColor._g * 0.0039215689f;
				float scaledB = _blendColor._b * 0.0039215689f;
				float scaledA = _blendColor._a * 0.0039215689f;

				_blendColor._r = scaledR;
				_blendColor._g = scaledG;
				_blendColor._b = scaledB;
				_blendColor._a = scaledA;
			}
		} else if (scumm_stricmp(keyword, "EndLife") == 0) {
			Vector4 *components = (Vector4 *)&_endLife;

			if (tokenizer->readFloat(&_endLife._r, 0) && tokenizer->readFloat(&_endLife._g, 0) && tokenizer->readFloat(&_endLife._b, 0) && tokenizer->readFloat(&_endLife._a, 0)) {
				Color4 converted;
				float scaled[4];
				int32 bits[4];

				components->clamp(0.0f, 100.0f);
				scaled[3] = _endLife._a * 0.0099999998f;
				scaled[2] = _endLife._b * 0.0099999998f;
				converted._r = 0.0f;
				converted._g = 0.0f;
				converted._b = 0.0f;
				converted._a = 1.0f;
				scaled[1] = _endLife._g * 0.0099999998f;
				scaled[0] = _endLife._r * 0.0099999998f;
				memcpy(bits, scaled, sizeof(bits));
				converted.set(bits[0], bits[1], bits[2], bits[3]);
				_endLife._r = converted._r;
				_endLife._g = converted._g;
				_endLife._b = converted._b;
				_endLife._a = converted._a;
			}
		} else if (scumm_stricmp(keyword, "Material") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);

			const char *prefixed = scene->prefixName(token);

			if (strlen(prefixed) >= sizeof(_materialName))
				warning("ParticleSystem::parse(): material name '%s' is cut to %d characters", prefixed, (int)sizeof(_materialName) - 1);

			Common::strlcpy(_materialName, prefixed, sizeof(_materialName));
		} else if (scumm_stricmp(keyword, "Initializer") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);
			_initializer = (Force *)scene->_physicsEnv->_forces.find(scene->prefixName(token), kListString);
		} else if (scumm_stricmp(keyword, "Mesh") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);

			Mesh *found = scene->findMesh(scene->prefixName(token));

			_outputMesh = found;

			if (found) {
				_capacity = found->_vertexCount;
				found->_position._z = 0.0f;
				found->_position._y = 0.0f;
				found->_position._x = 0.0f;
				found->_workTranslation._x = 0.0f;
				found->_workTranslation._y = found->_position._y;
				found->_workTranslation._z = found->_position._z;
				found->_rotation.setIdentity();
				memcpy(found->_workMatrix._m, found->_rotation._m, sizeof(found->_workMatrix._m));
				found->_scale._x = 1.0f;
				found->_scale._y = 1.0f;
				found->_scale._z = 1.0f;
			} else if (!_capacity) {
				_capacity = 128;
			}
		} else if (scumm_stricmp(keyword, "FromMesh") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);
			_emitterMesh = scene->findMesh(scene->prefixName(token));
		} else if (scumm_stricmp(keyword, "FromPosition") == 0) {
			_emitterMode = 1;
		} else if (scumm_stricmp(keyword, "FromVertices") == 0) {
			_emitterMode = 2;
		} else if (scumm_stricmp(keyword, "FromFaces") == 0) {
			_emitterMode = 3;
		} else if (scumm_stricmp(keyword, "FromSurface") == 0) {
			_emitterMode = 4;
		} else if (scumm_stricmp(keyword, "link") == 0) {
			linkTarget[0] = 0;
			linkSource[0] = 0;
			linkOptions[0] = 0;
			tokenizer->getToken(0, linkTarget);
			tokenizer->getToken(0, linkSource);
			tokenizer->getToken(0, linkOptions);

			if (!_properties._count)
				initProperties();

			if (!PropertyLink::create(scene, &_properties, linkTarget, linkSource, linkOptions))
				scene->_api->_debugLog.error("Error trying to link properties in object %s", this->_name);
		} else if (scumm_stricmp(keyword, "addforce") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);

			Force *source = (Force *)scene->_physicsEnv->_forces.find(scene->prefixName(token), kListString);
			char *prefixed = scene->prefixName(token);

			if (!_forces.find(prefixed, kListString)) {
				if (source == nullptr) {
					warning("ParticleSystem::parse(): force '%s' does not exist", prefixed);
				} else {
					void *node = _forces.newNode(source->_name, source->_self);

					_forces.append(node, 0);
				}
			}
		} else if (scumm_stricmp(keyword, "nobody") == 0) {
			hasNoBody = 1;
		} else if (scumm_stricmp(keyword, "userdata:") == 0) {
			tokenizer->readTypedValues(reinterpret_cast<char ***>(&_userData), 0);
		}
	}

	prepare(scene, scene->_physicsEnv);

	if (!hasNoBody) {
		Common::sprintf_s(script, "body %s_pmesh { object mesh %s_pmesh NULL }", this->_name, this->_name);
		scene->parseScript(script, 1, nullptr);
	}

	return true;
}

Mesh *ParticleSystem::createMesh(Scene *scene, const char *meshName, int count, void *data) {
	Mesh *mesh = scene->createMesh(meshName);

	mesh->allocate(_capacity, 0, 1);

	MeshGroup *group = (MeshGroup *)mesh->_groups;

	Common::strlcpy(group->materialName, _materialName, sizeof(group->materialName));
	group->faceCount = 0;
	group->firstIndexOffset = 0;
	mesh->_position._z = 0.0f;
	mesh->_position._y = 0.0f;
	mesh->_position._x = 0.0f;
	mesh->_workTranslation._x = mesh->_position._x;
	mesh->_workTranslation._y = mesh->_position._y;
	mesh->_workTranslation._z = mesh->_position._z;
	mesh->_rotation.setIdentity();
	memcpy(mesh->_workMatrix._m, mesh->_rotation._m, sizeof(mesh->_workMatrix._m));
	mesh->_scale._x = 1.0f;
	mesh->_scale._y = 1.0f;
	mesh->_scale._z = 1.0f;

	if (mesh->_lightAccumulators)
		free(mesh->_lightAccumulators);

	mesh->_lightAccumulators = (float *)malloc(16 * (_capacity + 8));
	mesh->_normalCount = mesh->_vertexCount;
	mesh->computeBounds();
	mesh->_flags |= 6u;
	return mesh;
}

bool ParticleSystem::prepare(Scene *scene, PhysicsEnv *environment) {
	if (!_capacity)
		return false;

	if (!_outputMesh) {
		const char *meshName = scene->_api->_paths.formatTemp("%s_pmesh", this->_name);

		if (!scene->findMesh(meshName)) {
			Mesh *mesh = createMesh(scene, meshName, _capacity, _materialName);

			_outputMesh = mesh;
			scene->_meshes.append(mesh);

			if (!_emitterMode)
				_emitterMode = 1;
		}
	}

	int32 wanted = _capacity;

	_activeHead = nullptr;

	if (wanted > _particleCapacity) {
		Particle *grown = new Particle[wanted];

		if (_particles) {
			for (int32 i = 0; i < _particleCount; i++)
				grown[i] = _particles[i];

			delete[] _particles;
			_particleCapacity = 0;
			_particleCount = 0;
			_particles = nullptr;
		}

		_particles = grown;
		_particleCapacity = wanted;
	}

	_particleCount = wanted;

	int32 poolWanted = _capacity;

	if (poolWanted > _poolAllocated) {
		Particle **stack = new Particle *[poolWanted];

		if (_freeStack) {
			for (int32 i = 0; i < _poolCapacity; i++)
				stack[i] = _freeStack[i];

			delete[] _freeStack;
			_poolAllocated = 0;
			_poolCapacity = 0;
			_freeStack = nullptr;
		}

		_freeStack = stack;
		_poolAllocated = poolWanted;
	}

	_poolCapacity = poolWanted;
	_freeStackCount = 0;

	for (int32 index = _capacity - 1; index >= 0; index--) {
		Particle *entry = &_particles[index];
		bool push = false;

		if (_freeStackCount < _poolCapacity) {
			push = true;
		} else if (_growChunk) {
			int32 newCapacity = _growChunk + _poolCapacity;

			if (newCapacity <= _poolAllocated) {
				_poolCapacity = newCapacity;
				push = true;
			} else {
				Particle **stack = new Particle *[newCapacity];

				if (_freeStack) {
					for (int32 i = 0; i < _poolCapacity; i++)
						stack[i] = _freeStack[i];

					delete[] _freeStack;
					_poolAllocated = 0;
					_poolCapacity = 0;
					_freeStack = nullptr;
				}

				_freeStack = stack;
				_poolAllocated = newCapacity;
				_poolCapacity = newCapacity;
				push = true;
			}
		}

		if (push) {
			_freeStack[_freeStackCount] = entry;
			_freeStackCount++;
		}
	}

	_liveCount = 0;
	_emissionAccumulator = 0.0f;
	_emitterDuration = -1.0f;
	return true;
}

bool ParticleSystem::step(Scene *scene, PhysicsEnv *environment, float elapsed) {
	Mesh *output = _outputMesh;
	BodyPart *part = output->_boundPart;

	if (!part || !part->_body || !part->_body->_shown) {
		output->_vertexCount = 0;
		return false;
	}

	if (!environment)
		environment = scene->_physicsEnv;

	float *vertices = output->_vertices;
	float *accumulators = output->_lightAccumulators;

	if (_emitterDuration >= 0.0f) {
		if (_emitterDuration == 0.0f) {
			_density = 0.0f;
		} else {
			_emitterDuration = _emitterDuration - elapsed;

			if (_emitterDuration < 0.0f) {
				_emitterDuration = 0.0f;
				_density = 0.0f;
			}
		}
	}

	_emissionAccumulator = elapsed + _emissionAccumulator;

	if (_rateMultiplier == 0.0f)
		_emissionAccumulator = 0.0f;

	int32 total = _capacity;
	uint32 limit = (uint32)(int64)(float)((double)(uint32)(total - 1) * _density);

	if (_emissionAccumulator >= _rateDelay && (uint32)_liveCount < (uint32)(int64)(float)((double)(uint32)(total - 1) * _density)) {
		int64 emitCount = (int64)(float)((double)(uint32)_rateNum * _rateMultiplier);
		bool emitAll = (int32)emitCount == total;
		int32 emitted = 0;
		int32 wanted = (int32)emitCount;

		while (emitted < wanted) {
			if ((uint32)_liveCount >= limit)
				break;

			float fraction = (float)environment->randomUnit();
			int32 stackCount = _freeStackCount;

			if (!stackCount)
				break;

			Particle *particle = _freeStack[stackCount - 1];

			_freeStackCount = stackCount - 1;

			if (!particle)
				break;

			uint32 mode = _emitterMode;
			Mesh *source = _emitterMesh;

			if (mode == 1 || source == nullptr) {
				particle->_position._x = _position._x;
				particle->_position._y = _position._y;
				particle->_position._z = _position._z;
			} else if (mode > 1 && mode <= 4 && source->_vertexCount) {
				int64 vertexIndex;

				if (emitAll)
					vertexIndex = emitted;
				else
					vertexIndex = (int64)(float)((double)source->_vertexCount * fraction);

				Vec3 vertex = *(Vec3 *)&source->_vertices[3 * vertexIndex];
				Vec3 rotated;
				Vec3 moved;
				Vec3 *sum = vertex.mulMat3To(&rotated, &source->_rotation)->add(&moved, &source->_position);

				particle->_position = *sum;
			}

			Force *initial = _initializer;

			if (initial) {
				Vec3 direction;
				Vec3 scaled;
				float magnitude = (float)initial->randomIntensity(environment);

				initial->randomDirection(&direction._x, environment);
				particle->_velocity = *direction.scale(&scaled, magnitude);
			} else {
				particle->_velocity._x = 0.0f;
				particle->_velocity._y = 0.0f;
				particle->_velocity._z = 0.0f;
			}

			particle->_force._z = 0.0f;

			float remainder = 1.0f - fraction;

			particle->_force._y = 0.0f;
			particle->_force._x = 0.0f;

			float particleWeight = (float)((double)(_maxWeight * remainder + fraction * _weight) + 0.001);

			particle->_weight = particleWeight;
			particle->_invWeight = 1.0f / particleWeight;

			float particleLife = (float)((double)(_maxLife * remainder + fraction * _life) + 0.001);

			particle->_life = particleLife;

			float fade = particleLife * _endLife._r;

			particle->_fadeStart = fade;
			particle->_invFadeStart = 1.0f / fade;

			float maxR = remainder * _maxColor._r;
			float maxG = remainder * _maxColor._g;
			float maxB = remainder * _maxColor._b;
			float maxA = remainder * _maxColor._a;
			float minR = fraction * _color._r;
			float minG = fraction * _color._g;
			float minB = fraction * _color._b;
			float minA = fraction * _color._a;

			particle->_color._r = minR + maxR;
			particle->_color._g = maxG + minG;
			particle->_color._b = maxB + minB;
			particle->_color._a = maxA + minA;

			if (_activeHead) {
				particle->_next = _activeHead;
				_activeHead = particle;
			} else {
				_activeHead = particle;
				particle->_next = nullptr;
			}

			emitted++;
			_liveCount++;
		}

		_emissionAccumulator = _emissionAccumulator - _rateDelay;
	}

	Particle *current = _activeHead;
	Particle *previousAlive = nullptr;

	while (current) {
		current->_life = current->_life - elapsed;

		if (current->_life <= 0.0f) {
			bool push = false;

			if (_freeStackCount < _poolCapacity) {
				push = true;
			} else if (_growChunk) {
				int32 newCapacity = _growChunk + _poolCapacity;

				if (newCapacity <= _poolAllocated) {
					_poolCapacity = newCapacity;
					push = true;
				} else {
					Particle **stack = new Particle *[newCapacity];

					if (_freeStack) {
						for (int32 i = 0; i < _poolCapacity; i++)
							stack[i] = _freeStack[i];

						delete[] _freeStack;
						_poolAllocated = 0;
						_poolCapacity = 0;
						_freeStack = nullptr;
					}

					_freeStack = stack;
					_poolAllocated = newCapacity;
					_poolCapacity = newCapacity;
					push = true;
				}
			}

			if (push) {
				_freeStack[_freeStackCount] = current;
				_freeStackCount++;
			}

			if (_liveCount-- == 1)
				break;

			if (previousAlive)
				previousAlive->_next = current->_next;
		} else {
			current->_force._x = 0.0f;
			current->_force._y = 0.0f;
			current->_force._z = 0.0f;
			previousAlive = current;
		}

		current = current->_next;
	}

	if (!_liveCount)
		_activeHead = nullptr;

	ListIterator iterator;

	iterator._list = &_forces;
	iterator._valid = false;

	while (true) {
		if (!iterator._valid)
			iterator.init(0, nullptr, true, 1);

		void **node = (iterator.*iterator._nextFunc)();

		iterator._valid = node != nullptr;

		if (!node)
			break;

		((Force *)node[1])->applyToParticles(environment, this, elapsed);
	}

	Particle *live = _activeHead;
	int32 count = 0;

	if (environment->_ticksPerSecond == 0.0f)
		warning("ParticleSystem::step(): ticks per second is zero");

	float stepTime = elapsed / environment->_ticksPerSecond;

	if (live) {
		float *vertex = vertices;
		float *accumulator = accumulators + 1;

		do {
			Vec3 scaled;
			Vec3 scaledByTime;

			live->_force.scale(&scaled, live->_invWeight)->scale(&scaledByTime, stepTime);
			live->_velocity.addAssign(&scaledByTime);
			live->_position.addAssign(&live->_velocity);
			vertex[0] = live->_position._x;
			vertex[1] = live->_position._y;
			vertex[2] = live->_position._z;

			if (live->_fadeStart < live->_life) {
				*(accumulator - 1) = live->_color._r;
				*accumulator = live->_color._g;
				accumulator[1] = live->_color._b;
				accumulator[2] = live->_color._a;
			} else {
				float blend = live->_invFadeStart * live->_life;
				float remaining = 1.0f - blend;

				accumulator[2] = blend * live->_color._a + remaining * _blendColor._a;
				*(accumulator - 1) = blend * live->_color._r + remaining * _blendColor._r;
				*accumulator = blend * live->_color._g + remaining * _blendColor._g;
				accumulator[1] = blend * live->_color._b + remaining * _blendColor._b;
			}

			live = live->_next;
			accumulator += 4;
			count++;
			vertex += 3;
		} while (live);
	}

	_outputMesh->_vertexCount = count;
	_outputMesh->computeBounds();
	return true;
}

ParticleSystem::~ParticleSystem() {
	_forces.clear(true);

	List *list = &_properties;
	ListIterator iterator;

	iterator._list = list;
	iterator._valid = false;
	iterator.init(0, nullptr, true, 1);

	void **node = (iterator.*iterator._nextFunc)();

	iterator._valid = node != nullptr;

	while (node) {
		void *value = node[1];

		if (value)
			operator delete(value);

		if (node != value && (list->_flags & 2) == 0)
			delete (Property *)node;

		node = (iterator.*iterator._nextFunc)();
		iterator._valid = node != nullptr;
	}

	list->clear(false);
}

Particle::Particle() {
	_position._x = 0.0f;
	_position._y = 0.0f;
	_position._z = 0.0f;
	_velocity._x = 0.0f;
	_velocity._y = 0.0f;
	_velocity._z = 0.0f;
	_force._x = 0.0f;
	_force._y = 0.0f;
	_force._z = 0.0f;
	_color._b = 0.0f;
	_color._g = 0.0f;
	_color._r = 0.0f;
	_color._a = 1.0f;
	_position._x = 0.0f;
	_position._y = 0.0f;
	_position._z = 0.0f;
	_velocity._x = 0.0f;
	_force._x = 0.0f;
	_velocity._y = 0.0f;
	_force._y = 0.0f;
	_velocity._z = 0.0f;
	_force._z = 0.0f;
	_color._r = 255.0f;
	_color._g = 255.0f;
	_color._b = 255.0f;
	_color._a = 255.0f;
	_weight = 1.0f;
	_life = 70.0f;
	_next = nullptr;
	_fadeStart = 0.0f;
	_invWeight = 0.0f;
	_invFadeStart = 0.0f;
}

Property *Force::findProperty(const char *propertyName) {
	if (!_properties._count)
		initProperties();

	return (Property *)_properties.find(propertyName, kListStringNoCase);
}

int Force::initProperties() {
	_properties.append(makeProperty("position", 262156, &_position), 0);
	_properties.append(makeProperty("direction", 262156, &_direction), 0);
	_properties.append(makeProperty("intensity", 131076, &_intensity), 0);
	_properties.append(makeProperty("intensity_multiplier", 131076, &_intensityMultiplier), 0);
	_properties.append(makeProperty("range", 131076, &_range), 0);
	_properties.append(makeProperty("maxRange", 131076, &_maxRange), 0);
	_properties.append(makeProperty("angle", 131076, &_angle), 0);
	_properties.append(makeProperty("angleFalloff", 131076, &_angleFalloff), 0);
	return _properties._count;
}

Property *ParticleSystem::findProperty(const char *propertyName) {
	if (!_properties._count)
		initProperties();

	return (Property *)_properties.find(propertyName, kListStringNoCase);
}

void *ParticleSystem::initProperties() {
	_properties.append(makeProperty("position", 262156, &_position), 0);
	_properties.append(makeProperty("posX", 131076, &_position._x), 0);
	_properties.append(makeProperty("posY", 131076, &_position._y), 0);
	_properties.append(makeProperty("posZ", 131076, &_position._z), 0);
	_properties.append(makeProperty("rateMultiplier", 131076, &_rateMultiplier), 0);
	return _properties.append(makeProperty("Density", 131076, &_density), 0);
}

PhysicsEnv::PhysicsEnv() : _forces(false) {
	_time = 0.0f;
	_unitsPerMeter = 0.0f;
	_ticksPerSecond = 0.0f;
	_randomSeed = 0;
}

} // End of namespace E3d
} // End of namespace ZeroComico
