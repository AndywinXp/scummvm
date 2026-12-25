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

namespace {

const int32 kTokenBufferSize = 1026;

Property *makeProperty(const char *propertyName, int propertyType, void *propertyValue) {
	Property *property = new Property(propertyName, propertyType, propertyValue);

	property->rangeMin = -32768.0f;
	property->rangeMax = 32768.0f;
	return property;
}

} // End of anonymous namespace

int64 SensorBound::compute(Scene *scene, Body *body) {
	NodeListEntry *setEntry = body->sensorSets.head;
	Vec3 accumulated;
	Vec3 offset;
	float count = 0.0f;

	accumulated.x = 0.0f;
	accumulated.y = 0.0f;
	accumulated.z = 0.0f;
	offset.x = 0.0f;
	offset.y = 0.0f;
	offset.z = 0.0f;

	while (setEntry) {
		SensorSet *set = (SensorSet *)setEntry->item;

		if (!set)
			break;

		if ((set->flags & 1) != 0) {
			NodeListEntry *meshEntry = set->meshes.head;

			while (meshEntry) {
				if (!meshEntry->item)
					break;

				SensorSphere *sphere = (SensorSphere *)((Mesh *)meshEntry->item)->attachment;

				sphere->refresh(scene);
				accumulated.addAssign(&sphere->center);
				meshEntry = meshEntry->next;
				count = count + 1.0f;
			}
		}

		setEntry = setEntry->next;
	}

	if (count == 0.0f)
		warning("SensorBound::compute(): no active sensor spheres");

	double inverse = 1.0 / (double)count;
	double radius = 0.0;

	accumulated.x = (float)(accumulated.x * inverse);
	centroid.x = accumulated.x;
	accumulated.y = (float)(accumulated.y * inverse);
	centroid.y = accumulated.y;
	accumulated.z = (float)(accumulated.z * inverse);
	centroid.z = accumulated.z;
	setEntry = body->sensorSets.head;

	while (setEntry) {
		SensorSet *set = (SensorSet *)setEntry->item;

		if (!set)
			break;

		if ((set->flags & 1) != 0) {
			NodeListEntry *meshEntry = set->meshes.head;

			while (meshEntry) {
				if (!meshEntry->item)
					break;

				SensorSphere *sphere = (SensorSphere *)((Mesh *)meshEntry->item)->attachment;
				Vec3 difference;

				offset = *sphere->center.sub(&difference, &centroid);

				double value = offset.dot(&offset) + (double)sphere->radiusSquared * sphere->mesh->scale.x;

				if (value > radius)
					radius = value;

				meshEntry = meshEntry->next;
			}
		}

		setEntry = setEntry->next;
	}

	int64 result;

	radiusSquared = radius;
	memcpy(&result, &radiusSquared, sizeof(result));
	return result;
}

void Force::release() {
	if (name)
		delete[] name;

	name = nullptr;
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
					tokenizer->readFloat(&ticksPerSecond, 0);
			} else {
				tokenizer->readFloat(&unitsPerMeter, 0);
			}

			return true;
		}

		tokenizer->readUnsigned((uint32 *)&randomSeed, 0);
		randomState = (uint32)randomSeed;
		return true;
	}

	token[0] = 0;
	tokenizer->getToken(0, token);

	char *prefixed = scene->prefixName(token);
	Force *force = (Force *)forces.find(prefixed, kListString);

	if (!force) {
		prefixed = scene->prefixName(token);
		force = createForce(prefixed);
		forces.append(force, 0);
	}

	force->readProperties(scene, this, tokenizer);
	return true;
}

double PhysicsEnv::randomUnit() {
	randomState = randomState * 214013 + 2531011;

	int value = (int)((randomState >> 16) & 0x7FFF);

	return (double)value * 0.00003051850947599719;
}

void PhysicsEnv::update(Scene *scene, float elapsed, char mask) {
	if ((mask & 1) != 0) {
		double total = (double)elapsed + time;

		time = (float)total;

		if (total > 900000.0)
			time = 0.0f;
	}

	if ((mask & 2) != 0) {
		ListIterator iterator;

		iterator.list = &forces;
		iterator.valid = false;

		while (true) {
			if (!iterator.valid)
				iterator.init(0, nullptr, true, 1);

			void **node = (iterator.*iterator.nextFunc)();

			iterator.valid = node != nullptr;

			if (!node)
				break;

			((Force *)node[1])->prepareStep(this, 1.0f);
		}
	}

	if ((mask & 4) != 0) {
		NodeListEntry *entry = bodiesWithSensors.head;

		while (entry) {
			Body *body = (Body *)entry->item;

			if (!body)
				break;

			if (body->sensorBound == nullptr)
				warning("PhysicsEnv::update(): body %s has no sensor bound", body->name);
			else
				body->sensorBound->compute(scene, body);

			entry = entry->next;
		}

		entry = bodiesWithSensors.head;

		while (entry) {
			Body *body = (Body *)entry->item;

			if (!body)
				break;

			NodeListEntry *setEntry = body->sensorSets.head;

			while (setEntry) {
				SensorSet *set = (SensorSet *)setEntry->item;

				if (!set)
					break;

				if ((set->flags & 1) != 0)
					set->test(scene, body);
				else
					set->state = 0;

				setEntry = setEntry->next;
			}

			entry = entry->next;
		}
	}
}

int PhysicsEnv::stepParticles(Scene *scene, float elapsed) {
	int result = 0;

	for (ParticleSystem *system = (ParticleSystem *)scene->particleSystems.head; system; system = (ParticleSystem *)system->nextLink)
		result = system->step(scene, this, elapsed);

	return result;
}

int PhysicsEnv::setupParticles(Scene *scene) {
	int result = 0;

	for (ParticleSystem *system = (ParticleSystem *)scene->particleSystems.head; system; system = (ParticleSystem *)system->nextLink)
		result = system->prepare(scene, this);

	return result;
}

int PhysicsEnv::rebuildLists(Scene *scene) {
	int result = 0;

	bodiesWithSensors.reset();

	for (ObjectNode *node = scene->bodies.head; node; node = node->nextLink) {
		if (((Body *)node)->sensorSets.count)
			bodiesWithSensors.addUnique(node);
	}

	meshesA.reset();

	for (ObjectNode *node = scene->meshes.head; node; node = node->nextLink) {
		if ((((Mesh *)node)->flags & 0xC) != 0)
			meshesA.addUnique(node);
	}

	for (ObjectNode *node = scene->meshes.head; node; node = node->nextLink) {
		if ((((Mesh *)node)->flags2 & 8) != 0)
			meshesA.addUnique(node);
	}

	for (ObjectNode *node = scene->meshes.head; node; node = node->nextLink) {
		if ((((Mesh *)node)->flags2 & 0x10) != 0)
			result = meshesB.addUnique(node);
	}

	return result;
}

int PhysicsEnv::fillListsFromScene(Scene *scene) {
	bodiesWithSensors.fillFromSet(&scene->bodies, (int)kTagBody);
	meshesA.fillFromSet(&scene->meshes, (int)kTagMesh);
	return meshesB.fillFromSet(&scene->meshes, (int)kTagMesh);
}

float *Force::randomDirection(float *out, PhysicsEnv *environment) {
	if (angle == 0.0f) {
		out[0] = direction.x;
		out[1] = direction.y;
		out[2] = direction.z;
		return out;
	}

	Vec3 axis;
	Vec3 rotated;
	Vec3 scratch;
	Matrix3 rotation;
	bool sameXY = direction.x == direction.y;

	rotated.x = 0.0f;
	rotated.y = 0.0f;
	rotated.z = 0.0f;

	if (sameXY || direction.y == direction.z) {
		axis.x = 0.0f;
		axis.y = 1.0f;
		axis.z = 0.0f;
	} else {
		axis.x = direction.z;
		axis.y = direction.x;
		axis.z = direction.y;
	}

	axis = *direction.cross(&scratch, &axis);

	double first = environment->randomUnit();
	float swing = (float)(first * ((double)angle * 3.141592653589793 * 0.005555555555555556) * 0.5);

	rotation.fromAxisAngle(axis.x, axis.y, axis.z, swing);
	rotated = *direction.mulMat3To(&scratch, &rotation);

	double second = environment->randomUnit();
	float twist = (float)(second * 6.283185307179586);

	rotation.fromAxisAngle(direction.x, direction.y, direction.z, twist);

	Vec3 *result = rotated.mulMat3To(&scratch, &rotation);

	rotated.x = result->x;
	rotated.y = result->y;

	float y = rotated.y;
	float z = result->z;

	out[0] = rotated.x;
	out[1] = y;
	out[2] = z;
	return out;
}

double Force::randomIntensity(PhysicsEnv *environment) {
	if (maxIntensity <= intensity)
		return intensity;

	double fraction = environment->randomUnit();

	return (1.0 - fraction) * maxIntensity + fraction * intensity;
}

Force::Force(char *forceName) : properties(false) {
	name = nullptr;
	self = nullptr;
	listPrev = nullptr;
	listNext = nullptr;
	position.x = 0.0f;
	position.y = 0.0f;
	position.z = 0.0f;
	direction.x = 0.0f;
	direction.y = 0.0f;
	direction.z = 0.0f;
	positionCopy.x = 0.0f;
	positionCopy.y = 0.0f;
	positionCopy.z = 0.0f;
	unk00B8[0] = 0;
	unk00B8[1] = 0;
	unk00B8[2] = 0;
	directionCopy.x = 0.0f;
	directionCopy.y = 0.0f;
	directionCopy.z = 0.0f;
	mode = 0;
	unk00D0 = 0;
	unk004C = 0;
	unk007C = 0.0;
	currentIntensity = 0.0f;
	invRangeDelta = 0.0;
	rangeValue = 0.0;
	rangeSquared = 0.0;
	maxRangeSquared = 0.0;
	invLengthCache = 0.0;
	halfAngle1 = 0.0;
	halfAngle2 = 0.0;
	cosHalfAngle1 = 0.0;
	cosHalfAngle2 = 0.0;
	invAngleDelta = 0.0;
	position.x = 0.0f;
	position.y = 0.0f;
	position.z = 0.0f;
	direction.x = 0.0f;
	direction.z = 0.0f;
	direction.y = -1.0f;
	intensity = 1.0f;
	intensityMultiplier = 1.0f;
	range = 0.0f;
	maxRange = 0.0f;
	angle = 0.0f;
	angleFalloff = 0.0f;
	roll = 0.0f;
	name = forceName;
	maxIntensity = -1.0f;
	self = this;
}

bool Force::readProperties(Scene *scene, PhysicsEnv *environment, Tokenizer *tokenizer) {
	char keyword[kTokenBufferSize];
	char targetName[kTokenBufferSize];
	char sourceName[kTokenBufferSize];
	char options[kTokenBufferSize];
	float ticks = environment->ticksPerSecond;

	if ((scene->flags & 0x10) != 0) {
		intensity = 1.0f;
		maxIntensity = -1.0f;
		intensityMultiplier = 1.0f;
		range = 0.0f;
		maxRange = 0.0f;
		angle = 0.0f;
		angleFalloff = 0.0f;
		roll = 0.0f;
	}

	keyword[0] = 0;

	while (tokenizer->getToken(0, keyword) >= 0 && scumm_stricmp(keyword, "}") != 0) {
		if (scumm_stricmp(keyword, "{") == 0)
			continue;

		if (scumm_stricmp(keyword, "Position") == 0) {
			if (tokenizer->readFloat(&position.x, 0)) {
				if (tokenizer->readFloat(&position.y, 0))
					tokenizer->readFloat(&position.z, 0);
			}
		} else if (scumm_stricmp(keyword, "Direction") == 0) {
			if (tokenizer->readFloat(&direction.x, 0) && tokenizer->readFloat(&direction.y, 0))
				tokenizer->readFloat(&direction.z, 0);
		} else if (scumm_stricmp(keyword, "Angle") == 0) {
			tokenizer->readFloat(&angle, 0);
		} else if (scumm_stricmp(keyword, "AngleFalloff") == 0) {
			tokenizer->readFloat(&angleFalloff, 0);
		} else if (scumm_stricmp(keyword, "Roll") == 0) {
			tokenizer->readFloat(&roll, 0);
		} else if (scumm_stricmp(keyword, "Range") == 0) {
			tokenizer->readFloat(&range, 0);
		} else if (scumm_stricmp(keyword, "MaxRange") == 0) {
			tokenizer->readFloat(&maxRange, 0);
		} else if (scumm_stricmp(keyword, "Intensity") == 0) {
			tokenizer->readFloat(&intensity, 0);
		} else if (scumm_stricmp(keyword, "Intensity_sec") == 0) {
			tokenizer->readFloat(&intensity, 0);

			if (environment->ticksPerSecond != 0.0f)
				intensity = (float)((double)intensity / ticks * environment->unitsPerMeter);
		} else if (scumm_stricmp(keyword, "MaxIntensity") == 0) {
			tokenizer->readFloat(&maxIntensity, 0);
		} else if (scumm_stricmp(keyword, "MaxIntensity_sec") == 0) {
			tokenizer->readFloat(&maxIntensity, 0);

			if (environment->ticksPerSecond != 0.0f)
				maxIntensity = (float)((double)maxIntensity / ticks * environment->unitsPerMeter);
		} else if (scumm_stricmp(keyword, "IntensityMultiplier") == 0) {
			tokenizer->readFloat(&intensityMultiplier, 0);
		} else if (scumm_stricmp(keyword, "Directional") == 0) {
			mode = 0;
		} else if (scumm_stricmp(keyword, "Conical") == 0) {
			mode = 1;
		} else if (scumm_stricmp(keyword, "link") == 0) {
			targetName[0] = 0;
			sourceName[0] = 0;
			options[0] = 0;
			tokenizer->getToken(0, targetName);
			tokenizer->getToken(0, sourceName);
			tokenizer->getToken(0, options);

			if (!properties.count)
				initProperties();

			if (!PropertyLink::create(scene, &properties, targetName, sourceName, options))
				scene->api->debugLog.error("Error trying to link properties in object %s", name);
		}
	}

	return true;
}

void Force::prepareStep(PhysicsEnv *environment, float scale) {
	double lengthSquared = (double)direction.x * direction.x + (double)direction.y * direction.y + (double)direction.z * direction.z;
	double inverse;

	if (lengthSquared == 0.0) {
		inverse = 0.0;
	} else {
		inverse = sqrt(lengthSquared);

		if (inverse != 0.0)
			inverse = 1.0 / inverse;
	}

	direction.x = (float)(inverse * direction.x);
	direction.y = (float)(inverse * direction.y);
	direction.z = (float)(inverse * direction.z);

	double angleValue = angle;
	double falloffValue = angleFalloff;
	double rangeStart = range;
	float rangeEnd = maxRange;

	if (rangeStart != 0.0 && rangeEnd > rangeStart) {
		rangeValue = rangeStart;
		rangeSquared = rangeStart * rangeStart;
		maxRangeSquared = (double)rangeEnd * rangeEnd;
		invRangeDelta = 1.0 / (rangeEnd - rangeStart);
	}

	double firstHalf = angleValue * 3.141592653589793 * 0.005555555555555556 * 0.5;

	halfAngle1 = firstHalf;

	double secondHalf = falloffValue * 3.141592653589793 * 0.005555555555555556 * 0.5;

	halfAngle2 = secondHalf;
	cosHalfAngle1 = cos(firstHalf);
	cosHalfAngle2 = cos(secondHalf);

	double difference = secondHalf - firstHalf;

	if (difference <= 0.0)
		invAngleDelta = 0.0;
	else
		invAngleDelta = 1.0 / difference;

	positionCopy.x = position.x;
	positionCopy.y = position.y;
	positionCopy.z = position.z;
	directionCopy.x = direction.x;
	directionCopy.y = direction.y;
	directionCopy.z = direction.z;
	currentIntensity = (float)(randomIntensity(environment) * scale);
}

void Force::applyToParticles(PhysicsEnv *environment, ParticleSystem *system, float time) {
	Particle *particle = system->activeHead;
	Vec3 offset;
	Vec3 thrust;
	Vec3 scratch;
	Vec3 negated;
	Vec3 scaledA;
	Vec3 scaledB;

	offset.x = 0.0f;
	offset.y = 0.0f;
	offset.z = 0.0f;
	thrust = *direction.scale(&scratch, currentIntensity);

	if (mode == 0) {
		for (; particle; particle = particle->next) {
			Vec3 *scaled = thrust.scale(&scratch, particle->weight);

			particle->force.addAssign(scaled);
		}

		return;
	}

	if (mode != 1)
		return;

	if (range > 0.0f) {
		for (; particle; particle = particle->next) {
			offset = *position.sub(&scratch, &particle->position);

			double distanceSquared = offset.dot(&offset);
			float rangeFactor;

			if (distanceSquared >= maxRangeSquared) {
				rangeFactor = 0.0f;
			} else if (distanceSquared <= rangeSquared) {
				double root;

				if (distanceSquared == 0.0)
					root = 1.0;
				else
					root = sqrt(distanceSquared);

				rangeFactor = 1.0f;
				invLengthCache = 1.0 / root;
			} else {
				double root = sqrt(distanceSquared);

				invLengthCache = 1.0 / root;
				rangeFactor = (float)(1.0 - (root - rangeValue) * invRangeDelta);
			}

			double cosineValue = -offset.dot(&direction) * invLengthCache;
			float cosine = (float)cosineValue;
			double angleFactor;

			if (cosineValue >= cosHalfAngle1)
				angleFactor = 1.0;
			else if (cosine >= cosHalfAngle2)
				angleFactor = 1.0 - (acos((double)cosine) - halfAngle1) * invAngleDelta;
			else
				angleFactor = 0.0;

			if (angleFactor * rangeFactor > 0.0) {
				double lengthSquared = (double)offset.y * offset.y + (double)offset.z * offset.z + (double)offset.x * offset.x;
				double inverse;

				if (lengthSquared == 0.0) {
					inverse = 0.0;
				} else {
					inverse = sqrt(lengthSquared);

					if (inverse != 0.0)
						inverse = 1.0 / inverse;
				}

				float forceScale = currentIntensity;

				offset.x = (float)(inverse * offset.x);
				offset.y = (float)((double)offset.y * inverse);
				offset.z = (float)((double)offset.z * inverse);

				float weight = particle->weight;

				scaledA = *(*offset.negateTo(&negated)).scale(&scratch, forceScale);
				scaledB = *scaledA.scale(&negated, weight);
				particle->force.addAssign(&scaledB);
			}
		}
	} else {
		for (; particle; particle = particle->next) {
			offset = *position.sub(&scratch, &particle->position);

			double cosineValue = -offset.dot(&direction) * invLengthCache;
			float cosine = (float)cosineValue;

			if (cosineValue >= cosHalfAngle1 || (cosine >= cosHalfAngle2 && 1.0 - (acos((double)cosine) - halfAngle1) * invAngleDelta > 0.0)) {
				double lengthSquared = (double)offset.y * offset.y + (double)offset.z * offset.z + (double)offset.x * offset.x;
				double inverse;

				if (lengthSquared == 0.0) {
					inverse = 0.0;
				} else {
					inverse = sqrt(lengthSquared);

					if (inverse != 0.0)
						inverse = 1.0 / inverse;
				}

				float forceScale = currentIntensity;

				offset.x = (float)(inverse * offset.x);
				offset.y = (float)((double)offset.y * inverse);
				offset.z = (float)((double)offset.z * inverse);

				float weight = particle->weight;

				scaledA = *(*offset.negateTo(&negated)).scale(&scratch, forceScale);
				scaledB = *scaledA.scale(&negated, weight);
				particle->force.addAssign(&scaledB);
			}
		}
	}
}

void PhysicsEnv::releaseAll() {
	ListIterator iterator;

	iterator.list = &forces;
	iterator.valid = false;

	while (true) {
		if (!iterator.valid)
			iterator.init(0, nullptr, true, 1);

		void **node = (iterator.*iterator.nextFunc)();

		iterator.valid = node != nullptr;

		if (!node)
			break;

		Force *force = (Force *)node[1];

		force->release();
		delete force;
	}

	forces.clear(false);
}

int SensorSet::test(Scene *scene, Body *body) {
	int hits = 0;
	NodeListEntry *entry = meshes.head;
	uint32 stamp = (uint32)(int64)scene->physicsEnv->time;
	NodeListEntry *following = entry;

	if (body->sensorBound == nullptr) {
		warning("SensorSet::test(): body %s has no sensor bound", body->name);
		return 1;
	}

	if (entry) {
		while (entry->item) {
			SensorSphere *sphere = (SensorSphere *)((Mesh *)entry->item)->attachment;
			Vec3 difference;
			Vec3 scratch;

			if ((double)stamp != sphere->tickStamp)
				sphere->refresh(scene);

			NodeListEntry *other = scene->physicsEnv->bodiesWithSensors.head;

			if (other) {
				do {
					Body *otherBody = (Body *)other->item;

					if (!otherBody)
						break;

					if (otherBody != holder && otherBody->sensorBound != nullptr) {
						difference = *otherBody->sensorBound->centroid.sub(&scratch, &body->sensorBound->centroid);

						if (body->sensorBound->radiusSquared + otherBody->sensorBound->radiusSquared > difference.dot(&difference)) {
							NodeListEntry *setEntry = otherBody->sensorSets.head;

							while (setEntry) {
								SensorSet *set = (SensorSet *)setEntry->item;

								if (!set)
									break;

								if ((set->flags & 1) != 0)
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

	updateState(0, collider);
	return 1;
}

int SensorSet::updateState(int newState, void *colliderObject) {
	int result = state;

	switch (result) {
	case 0:
		result = newState;

		if (newState) {
			result = 1;
			state = 1;
			collider = colliderObject;
		}

		break;

	case 1:
	case 2:
		result = newState;

		if (newState) {
			if (collider != colliderObject) {
				state = 1;

				if (callback)
					result = callback(this, colliderObject, userPointer);
			}

			state = 2;
		} else {
			state = 4;

			if (callback)
				result = callback(this, nullptr, userPointer);
		}

		break;

	case 4:
		result = newState;
		state = newState != 0;
		break;

	default:
		return result;
	}

	return result;
}

int SensorSet::testAgainst(Scene *scene, SensorSet *other, SensorSphere *sphere) {
	NodeListEntry *entry = meshes.head;
	uint32 stamp = (uint32)(int64)scene->physicsEnv->time;
	int all = 1;

	if (entry) {
		while (true) {
			if (!entry->item) {
				if (!all)
					goto notAllHit;

				goto allHit;
			}

			SensorSphere *own = (SensorSphere *)((Mesh *)entry->item)->attachment;

			if ((double)stamp != own->tickStamp)
				own->refresh(scene);

			int hit = own->intersects(sphere);

			if (hit) {
				uint32 currentFlags = flags;

				if ((currentFlags & 2) != 0 && (currentFlags & 8) == 0) {
					hitPoint = own->hitPoint;
					other->hitPoint = sphere->hitPoint;
					updateState(1, other);

					if (!callback)
						return 1;

					callback(this, other, userPointer);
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
		uint32 currentFlags = flags;

		if ((currentFlags & 4) != 0 && (currentFlags & 8) == 0) {
			updateState(1, other);

			if (callback)
				callback(this, other, userPointer);

			return 1;
		}
	}

notAllHit:
	if ((flags & 8) != 0) {
		updateState(1, other);

		if (callback)
			callback(this, nullptr, userPointer);

		return 1;
	}

	return 0;
}

void SensorSphere::refresh(Scene *scene) {
	int currentMode = mode;
	Mesh *owner = mesh;

	tickStamp = scene->physicsEnv->time;

	if (currentMode) {
		if (currentMode == 4) {
			owner->currentPass = 2;
			owner->currentProjectedVertices = owner->projectedVertices[2];
			owner->updateTransform(scene, nullptr);
			centerPointer = (float *)((char *)owner->currentProjectedVertices + 16 * owner->vertexCount);
		}
	} else {
		owner->currentPass = 2;
		owner->currentProjectedVertices = owner->projectedVertices[2];
		owner->updateTransform(scene, nullptr);
		centerPointer = &owner->scaledCenter.x;
		center.x = owner->scaledCenter.x;
		center.y = owner->scaledCenter.y;
		center.z = owner->scaledCenter.z;
	}
}

int SensorSet::parse(Scene *scene, Tokenizer *tokenizer, Body *holderBody) {
	char keyword[kTokenBufferSize];
	char token[kTokenBufferSize];
	NodeList meshSet;

	holder = holderBody;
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

				return scene->api->debugLog.error("SensorSet: Body %s does not exist!", prefixed);
			}

			holder = body;
		} else if (scumm_stricmp(keyword, "set:") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);
			meshSet.fillFromSet(&scene->meshes, (int)kTagMesh);
			meshes.fillByPattern(&meshSet, token, (int)kTagMesh);
			meshSet.clear();
		} else if (scumm_stricmp(keyword, "activated") == 0) {
			flags |= 1u;
		} else if (scumm_stricmp(keyword, "disactivated") == 0) {
			flags &= ~1u;
		} else if (scumm_stricmp(keyword, "or_test") == 0) {
			flags = (flags & 0xFFFFFFF9) | 2;
		} else if (scumm_stricmp(keyword, "and_test") == 0) {
			flags = (flags & 0xFFFFFFF9) | 4;
		} else if (scumm_stricmp(keyword, "not_test") == 0) {
			flags |= 8u;
		} else if (scumm_stricmp(keyword, "ifnotcollide") == 0) {
			flags |= 8u;
		} else if (scumm_stricmp(keyword, "ifcollide") == 0) {
			flags &= ~8u;
		} else if (scumm_stricmp(keyword, "userdata:") == 0) {
			tokenizer->readTypedValues(&userData, 0);
		}
	}

	if (holder)
		holder->sensorSets.addUnique(this);

	if (scene->api->verboseLogging)
		scene->api->debugLog.error("Sensor List for %s sensor set:", this->name);

	return 1;
}

void SensorSet::clearSpheres() {
	meshes.clear();
}

int SensorSphere::intersects(SensorSphere *other) {
	if (mode)
		return 0;

	if (other->mode)
		return 0;

	Vec3 *ownCenter = (Vec3 *)centerPointer;
	Vec3 difference;
	Vec3 scratch;

	difference = *((Vec3 *)other->centerPointer)->sub(&scratch, ownCenter);

	float limit = (float)((double)other->mesh->scale.x * other->radiusSquared + (double)mesh->scale.x * radiusSquared);

	if (difference.dot(&difference) >= limit)
		return 0;

	hitPoint.x = ownCenter->x;
	hitPoint.y = ownCenter->y;
	hitPoint.z = ownCenter->z;
	other->hitPoint.x = ownCenter->x;
	other->hitPoint.y = ownCenter->y;
	other->hitPoint.z = ownCenter->z;
	return 1;
}

ParticleSystem::ParticleSystem() : forces(false), properties(false) {
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	api = nullptr;
	position.x = 0.0f;
	position.y = 0.0f;
	position.z = 0.0f;
	color.r = 0.0f;
	color.g = 0.0f;
	color.b = 0.0f;
	color.a = 1.0f;
	maxColor.r = 0.0f;
	maxColor.g = 0.0f;
	maxColor.b = 0.0f;
	maxColor.a = 1.0f;
	blendColor.r = 0.0f;
	blendColor.g = 0.0f;
	blendColor.b = 0.0f;
	blendColor.a = 1.0f;
	endLife.r = 0.0f;
	endLife.g = 0.0f;
	endLife.b = 0.0f;
	endLife.a = 1.0f;
	poolAllocated = 0;
	poolCapacity = 0;
	freeStack = nullptr;
	freeStackCount = 0;
	growChunk = 64;
	particleCapacity = 0;
	particleCount = 0;
	particles = nullptr;
	flags = 0;
	position.x = 0.0f;
	position.y = 0.0f;
	position.z = 0.0f;
	capacity = 0;
	rateNum = 1;
	density = 1.0f;
	rateMultiplier = 1.0f;
	rateDelay = 0.0f;
	emitterMode = 0;
	weight = 1.0f;
	maxWeight = 1.0f;
	life = 500.0f;
	maxLife = 500.0f;
	color.r = 1.0f;
	color.g = 1.0f;
	color.b = 1.0f;
	color.a = 1.0f;
	maxColor.r = 1.0f;
	maxColor.g = 1.0f;
	maxColor.b = 1.0f;
	maxColor.a = 1.0f;
	blendColor.r = 1.0f;
	blendColor.g = 1.0f;
	blendColor.b = 1.0f;
	blendColor.a = 1.0f;
	endLife.r = 0.80000001f;
	endLife.g = 0.80000001f;
	endLife.b = 0.80000001f;
	endLife.a = 0.80000001f;
	initializer = nullptr;
	materialName[0] = 0;
	materialName[32] = 0;
	materialName[33] = 0;
	materialName[34] = 0;
	materialName[35] = 0;
	outputMesh = nullptr;
	forces.flags |= 2u;
	emitterMesh = nullptr;
	userData = nullptr;
	emitterDuration = -1.0f;
	liveCount = 0;
	emissionAccumulator = 0.0f;
	activeHead = nullptr;
}

bool ParticleSystem::parse(Scene *scene, Tokenizer *tokenizer) {
	char keyword[kTokenBufferSize];
	char token[kTokenBufferSize];
	char linkTarget[kTokenBufferSize];
	char linkSource[kTokenBufferSize];
	char linkOptions[kTokenBufferSize];
	char script[kTokenBufferSize];
	float ticks = scene->physicsEnv->ticksPerSecond;
	int hasNoBody = 0;

	forces.clear(false);
	keyword[0] = 0;

	while (tokenizer->getToken(0, keyword) >= 0 && scumm_stricmp(keyword, "}") != 0) {
		if (scumm_stricmp(keyword, "{") == 0)
			continue;

		if (scumm_stricmp(keyword, "Position") == 0) {
			if (tokenizer->readFloat(&position.x, 0)) {
				if (tokenizer->readFloat(&position.y, 0))
					tokenizer->readFloat(&position.z, 0);
			}
		} else if (scumm_stricmp(keyword, "Num") == 0) {
			int value = 0;

			tokenizer->readInt(&value, 0);

			uint32 current = (uint32)capacity;

			if (current) {
				if (current > 1) {
					double ratio = (double)value / (double)(int)(current - 1);

					density = (float)ratio;

					if (ratio > 1.0)
						density = 1.0f;
				}
			} else {
				capacity = value;
			}
		} else if (scumm_stricmp(keyword, "RateNum") == 0) {
			tokenizer->readUnsigned((uint32 *)&rateNum, 0);
		} else if (scumm_stricmp(keyword, "MaxRateNum") == 0) {
			rateNum = capacity;
		} else if (scumm_stricmp(keyword, "Density") == 0) {
			tokenizer->readFloatScaled(&density, 1.0f, 0);
		} else if (scumm_stricmp(keyword, "DensityNum") == 0) {
			float divisor = (float)(uint32)capacity;

			tokenizer->readFloatScaled(&density, divisor, 0);
		} else if (scumm_stricmp(keyword, "RateMultiplier") == 0) {
			tokenizer->readFloatScaled(&rateMultiplier, 1.0f, 0);
		} else if (scumm_stricmp(keyword, "RateDelay") == 0) {
			tokenizer->readFloat(&rateDelay, 0);
			rateDelay = ticks * rateDelay;
		} else if (scumm_stricmp(keyword, "Weight") == 0) {
			tokenizer->readFloat(&weight, 0);
			weight = (float)((double)weight * 0.1019367991845056);
		} else if (scumm_stricmp(keyword, "MaxWeight") == 0) {
			tokenizer->readFloat(&maxWeight, 0);
			maxWeight = (float)((double)maxWeight * 0.1019367991845056);
		} else if (scumm_stricmp(keyword, "Mass") == 0) {
			tokenizer->readFloat(&weight, 0);
		} else if (scumm_stricmp(keyword, "MaxMass") == 0) {
			tokenizer->readFloat(&maxWeight, 0);
		} else if (scumm_stricmp(keyword, "Life") == 0) {
			tokenizer->readFloat(&life, 0);
			life = ticks * life;
		} else if (scumm_stricmp(keyword, "MaxLife") == 0) {
			tokenizer->readFloat(&maxLife, 0);
			maxLife = ticks * maxLife;
		} else if (scumm_stricmp(keyword, "Color") == 0) {
			Vector4 *components = (Vector4 *)&color;

			if (tokenizer->readFloat(&color.r, 0)) {
				if (tokenizer->readFloat(&color.g, 0)) {
					if (tokenizer->readFloat(&color.b, 0)) {
						if (tokenizer->readFloat(&color.a, 0)) {
							float scaled[4];

							components->clamp(0.0f, 255.0f);
							components->scale(scaled, 0.0039215689f);
							color.r = scaled[0];
							color.g = scaled[1];
							color.b = scaled[2];
							color.a = scaled[3];
						}
					}
				}
			}
		} else if (scumm_stricmp(keyword, "MaxColor") == 0) {
			Vector4 *components = (Vector4 *)&maxColor;

			if (tokenizer->readFloat(&maxColor.r, 0) && tokenizer->readFloat(&maxColor.g, 0) && tokenizer->readFloat(&maxColor.b, 0) && tokenizer->readFloat(&maxColor.a, 0)) {
				components->clamp(0.0f, 255.0f);

				float scaledR = maxColor.r * 0.0039215689f;
				float scaledG = maxColor.g * 0.0039215689f;
				float scaledB = maxColor.b * 0.0039215689f;
				float scaledA = maxColor.a * 0.0039215689f;

				maxColor.r = scaledR;
				maxColor.g = scaledG;
				maxColor.b = scaledB;
				maxColor.a = scaledA;
			}
		} else if (scumm_stricmp(keyword, "BlendColor") == 0) {
			Vector4 *components = (Vector4 *)&blendColor;

			if (tokenizer->readFloat(&blendColor.r, 0) && tokenizer->readFloat(&blendColor.g, 0) && tokenizer->readFloat(&blendColor.b, 0) && tokenizer->readFloat(&blendColor.a, 0)) {
				components->clamp(0.0f, 255.0f);

				float scaledR = blendColor.r * 0.0039215689f;
				float scaledG = blendColor.g * 0.0039215689f;
				float scaledB = blendColor.b * 0.0039215689f;
				float scaledA = blendColor.a * 0.0039215689f;

				blendColor.r = scaledR;
				blendColor.g = scaledG;
				blendColor.b = scaledB;
				blendColor.a = scaledA;
			}
		} else if (scumm_stricmp(keyword, "EndLife") == 0) {
			Vector4 *components = (Vector4 *)&endLife;

			if (tokenizer->readFloat(&endLife.r, 0) && tokenizer->readFloat(&endLife.g, 0) && tokenizer->readFloat(&endLife.b, 0) && tokenizer->readFloat(&endLife.a, 0)) {
				Color4 converted;
				float scaled[4];
				int32 bits[4];

				components->clamp(0.0f, 100.0f);
				scaled[3] = endLife.a * 0.0099999998f;
				scaled[2] = endLife.b * 0.0099999998f;
				converted.r = 0.0f;
				converted.g = 0.0f;
				converted.b = 0.0f;
				converted.a = 1.0f;
				scaled[1] = endLife.g * 0.0099999998f;
				scaled[0] = endLife.r * 0.0099999998f;
				memcpy(bits, scaled, sizeof(bits));
				converted.set(bits[0], bits[1], bits[2], bits[3]);
				endLife.r = converted.r;
				endLife.g = converted.g;
				endLife.b = converted.b;
				endLife.a = converted.a;
			}
		} else if (scumm_stricmp(keyword, "Material") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);

			const char *prefixed = scene->prefixName(token);

			if (strlen(prefixed) >= sizeof(materialName))
				warning("ParticleSystem::parse(): material name '%s' is cut to %d characters", prefixed, (int)sizeof(materialName) - 1);

			Common::strlcpy(materialName, prefixed, sizeof(materialName));
		} else if (scumm_stricmp(keyword, "Initializer") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);
			initializer = (Force *)scene->physicsEnv->forces.find(scene->prefixName(token), kListString);
		} else if (scumm_stricmp(keyword, "Mesh") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);

			Mesh *found = scene->findMesh(scene->prefixName(token));

			outputMesh = found;

			if (found) {
				capacity = found->vertexCount;
				found->position.z = 0.0f;
				found->position.y = 0.0f;
				found->position.x = 0.0f;
				found->workTranslation.x = 0.0f;
				found->workTranslation.y = found->position.y;
				found->workTranslation.z = found->position.z;
				found->rotation.setIdentity();
				memcpy(found->workMatrix.m, found->rotation.m, sizeof(found->workMatrix.m));
				found->scale.x = 1.0f;
				found->scale.y = 1.0f;
				found->scale.z = 1.0f;
			} else if (!capacity) {
				capacity = 128;
			}
		} else if (scumm_stricmp(keyword, "FromMesh") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);
			emitterMesh = scene->findMesh(scene->prefixName(token));
		} else if (scumm_stricmp(keyword, "FromPosition") == 0) {
			emitterMode = 1;
		} else if (scumm_stricmp(keyword, "FromVertices") == 0) {
			emitterMode = 2;
		} else if (scumm_stricmp(keyword, "FromFaces") == 0) {
			emitterMode = 3;
		} else if (scumm_stricmp(keyword, "FromSurface") == 0) {
			emitterMode = 4;
		} else if (scumm_stricmp(keyword, "link") == 0) {
			linkTarget[0] = 0;
			linkSource[0] = 0;
			linkOptions[0] = 0;
			tokenizer->getToken(0, linkTarget);
			tokenizer->getToken(0, linkSource);
			tokenizer->getToken(0, linkOptions);

			if (!properties.count)
				initProperties();

			if (!PropertyLink::create(scene, &properties, linkTarget, linkSource, linkOptions))
				scene->api->debugLog.error("Error trying to link properties in object %s", this->name);
		} else if (scumm_stricmp(keyword, "addforce") == 0) {
			token[0] = 0;
			tokenizer->getToken(0, token);

			Force *source = (Force *)scene->physicsEnv->forces.find(scene->prefixName(token), kListString);
			char *prefixed = scene->prefixName(token);

			if (!forces.find(prefixed, kListString)) {
				if (source == nullptr) {
					warning("ParticleSystem::parse(): force '%s' does not exist", prefixed);
				} else {
					void *node = forces.newNode(source->name, source->self);

					forces.append(node, 0);
				}
			}
		} else if (scumm_stricmp(keyword, "nobody") == 0) {
			hasNoBody = 1;
		} else if (scumm_stricmp(keyword, "userdata:") == 0) {
			tokenizer->readTypedValues(reinterpret_cast<char ***>(&userData), 0);
		}
	}

	prepare(scene, scene->physicsEnv);

	if (!hasNoBody) {
		Common::sprintf_s(script, "body %s_pmesh { object mesh %s_pmesh NULL }", this->name, this->name);
		scene->parseScript(script, 1, nullptr);
	}

	return true;
}

Mesh *ParticleSystem::createMesh(Scene *scene, const char *meshName, int count, void *data) {
	Mesh *mesh = scene->createMesh(meshName);

	mesh->allocate(capacity, 0, 1);

	MeshGroup *group = (MeshGroup *)mesh->groups;

	Common::strlcpy(group->materialName, materialName, sizeof(group->materialName));
	group->faceCount = 0;
	group->firstIndexOffset = 0;
	mesh->position.z = 0.0f;
	mesh->position.y = 0.0f;
	mesh->position.x = 0.0f;
	mesh->workTranslation.x = mesh->position.x;
	mesh->workTranslation.y = mesh->position.y;
	mesh->workTranslation.z = mesh->position.z;
	mesh->rotation.setIdentity();
	memcpy(mesh->workMatrix.m, mesh->rotation.m, sizeof(mesh->workMatrix.m));
	mesh->scale.x = 1.0f;
	mesh->scale.y = 1.0f;
	mesh->scale.z = 1.0f;

	if (mesh->lightAccumulators)
		free(mesh->lightAccumulators);

	mesh->lightAccumulators = (float *)malloc(16 * (capacity + 8));
	mesh->normalCount = mesh->vertexCount;
	mesh->computeBounds();
	mesh->flags |= 6u;
	return mesh;
}

bool ParticleSystem::prepare(Scene *scene, PhysicsEnv *environment) {
	if (!capacity)
		return false;

	if (!outputMesh) {
		const char *meshName = scene->api->paths.formatTemp("%s_pmesh", this->name);

		if (!scene->findMesh(meshName)) {
			Mesh *mesh = createMesh(scene, meshName, capacity, materialName);

			outputMesh = mesh;
			scene->meshes.append(mesh);

			if (!emitterMode)
				emitterMode = 1;
		}
	}

	int32 wanted = capacity;

	activeHead = nullptr;

	if (wanted > particleCapacity) {
		Particle *grown = new Particle[wanted];

		if (particles) {
			for (int32 i = 0; i < particleCount; i++)
				grown[i] = particles[i];

			delete[] particles;
			particleCapacity = 0;
			particleCount = 0;
			particles = nullptr;
		}

		particles = grown;
		particleCapacity = wanted;
	}

	particleCount = wanted;

	int32 poolWanted = capacity;

	if (poolWanted > poolAllocated) {
		Particle **stack = new Particle *[poolWanted];

		if (freeStack) {
			for (int32 i = 0; i < poolCapacity; i++)
				stack[i] = freeStack[i];

			delete[] freeStack;
			poolAllocated = 0;
			poolCapacity = 0;
			freeStack = nullptr;
		}

		freeStack = stack;
		poolAllocated = poolWanted;
	}

	poolCapacity = poolWanted;
	freeStackCount = 0;

	for (int32 index = capacity - 1; index >= 0; index--) {
		Particle *entry = &particles[index];
		bool push = false;

		if (freeStackCount < poolCapacity) {
			push = true;
		} else if (growChunk) {
			int32 newCapacity = growChunk + poolCapacity;

			if (newCapacity <= poolAllocated) {
				poolCapacity = newCapacity;
				push = true;
			} else {
				Particle **stack = new Particle *[newCapacity];

				if (freeStack) {
					for (int32 i = 0; i < poolCapacity; i++)
						stack[i] = freeStack[i];

					delete[] freeStack;
					poolAllocated = 0;
					poolCapacity = 0;
					freeStack = nullptr;
				}

				freeStack = stack;
				poolAllocated = newCapacity;
				poolCapacity = newCapacity;
				push = true;
			}
		}

		if (push) {
			freeStack[freeStackCount] = entry;
			freeStackCount++;
		}
	}

	liveCount = 0;
	emissionAccumulator = 0.0f;
	emitterDuration = -1.0f;
	return true;
}

bool ParticleSystem::step(Scene *scene, PhysicsEnv *environment, float elapsed) {
	Mesh *output = outputMesh;
	BodyPart *part = output->boundPart;

	if (!part || !part->body || !part->body->unk0038) {
		output->vertexCount = 0;
		return false;
	}

	if (!environment)
		environment = scene->physicsEnv;

	float *vertices = output->vertices;
	float *accumulators = output->lightAccumulators;

	if (emitterDuration >= 0.0f) {
		if (emitterDuration == 0.0f) {
			density = 0.0f;
		} else {
			double remaining = (double)emitterDuration - elapsed;

			emitterDuration = (float)remaining;

			if (remaining < 0.0) {
				emitterDuration = 0.0f;
				density = 0.0f;
			}
		}
	}

	emissionAccumulator = elapsed + emissionAccumulator;

	if (rateMultiplier == 0.0f)
		emissionAccumulator = 0.0f;

	int32 total = capacity;
	uint32 limit = (uint32)(int64)((double)(uint32)(total - 1) * density);

	if (emissionAccumulator >= rateDelay && (uint32)liveCount < (uint32)(int64)((double)(uint32)(total - 1) * density)) {
		int64 emitCount = (int64)((double)(uint32)rateNum * rateMultiplier);
		bool emitAll = (int32)emitCount == total;
		int32 emitted = 0;
		int32 wanted = (int32)emitCount;

		while (emitted < wanted) {
			if ((uint32)liveCount >= limit)
				break;

			float fraction = (float)environment->randomUnit();
			int32 stackCount = freeStackCount;

			if (!stackCount)
				break;

			Particle *particle = freeStack[stackCount - 1];

			freeStackCount = stackCount - 1;

			if (!particle)
				break;

			uint32 mode = emitterMode;
			Mesh *source = emitterMesh;

			if (mode == 1 || source == nullptr) {
				particle->position.x = position.x;
				particle->position.y = position.y;
				particle->position.z = position.z;
			} else if (mode > 1 && mode <= 4 && source->vertexCount) {
				int64 vertexIndex;

				if (emitAll)
					vertexIndex = emitted;
				else
					vertexIndex = (int64)((double)source->vertexCount * fraction);

				Vec3 vertex = *(Vec3 *)&source->vertices[3 * vertexIndex];
				Vec3 rotated;
				Vec3 moved;
				Vec3 *sum = vertex.mulMat3To(&rotated, &source->rotation)->add(&moved, &source->position);

				particle->position = *sum;
			}

			Force *initial = initializer;

			if (initial) {
				Vec3 direction;
				Vec3 scaled;
				float magnitude = (float)initial->randomIntensity(environment);

				initial->randomDirection(&direction.x, environment);
				particle->velocity = *direction.scale(&scaled, magnitude);
			} else {
				particle->velocity.x = 0.0f;
				particle->velocity.y = 0.0f;
				particle->velocity.z = 0.0f;
			}

			particle->force.z = 0.0f;

			double remainder = 1.0 - fraction;

			particle->force.y = 0.0f;
			particle->force.x = 0.0f;

			double particleWeight = (double)maxWeight * remainder + (double)fraction * weight + 0.001;

			particle->weight = (float)particleWeight;
			particle->invWeight = (float)(1.0 / particleWeight);

			double particleLife = (double)maxLife * remainder + (double)fraction * life + 0.001;

			particle->life = (float)particleLife;

			double fade = particleLife * endLife.r;

			particle->fadeStart = (float)fade;
			particle->invFadeStart = (float)(1.0 / fade);

			float maxR = (float)(remainder * maxColor.r);
			float maxG = (float)(remainder * maxColor.g);
			float maxB = (float)(remainder * maxColor.b);
			double maxA = remainder * maxColor.a;
			double minR = (double)fraction * color.r;
			float minG = (float)((double)fraction * color.g);
			float minB = (float)((double)fraction * color.b);
			float minA = (float)((double)fraction * color.a);

			particle->color.r = (float)(minR + maxR);
			particle->color.g = (float)(maxG + minG);
			particle->color.b = (float)(maxB + minB);
			particle->color.a = (float)(maxA + minA);

			if (activeHead) {
				particle->next = activeHead;
				activeHead = particle;
			} else {
				activeHead = particle;
				particle->next = nullptr;
			}

			emitted++;
			liveCount++;
		}

		emissionAccumulator = emissionAccumulator - rateDelay;
	}

	Particle *current = activeHead;
	Particle *previousAlive = nullptr;

	while (current) {
		double remainingLife = (double)current->life - elapsed;

		current->life = (float)remainingLife;

		if (remainingLife <= 0.0) {
			bool push = false;

			if (freeStackCount < poolCapacity) {
				push = true;
			} else if (growChunk) {
				int32 newCapacity = growChunk + poolCapacity;

				if (newCapacity <= poolAllocated) {
					poolCapacity = newCapacity;
					push = true;
				} else {
					Particle **stack = new Particle *[newCapacity];

					if (freeStack) {
						for (int32 i = 0; i < poolCapacity; i++)
							stack[i] = freeStack[i];

						delete[] freeStack;
						poolAllocated = 0;
						poolCapacity = 0;
						freeStack = nullptr;
					}

					freeStack = stack;
					poolAllocated = newCapacity;
					poolCapacity = newCapacity;
					push = true;
				}
			}

			if (push) {
				freeStack[freeStackCount] = current;
				freeStackCount++;
			}

			if (liveCount-- == 1)
				break;

			if (previousAlive)
				previousAlive->next = current->next;
		} else {
			current->force.x = 0.0f;
			current->force.y = 0.0f;
			current->force.z = 0.0f;
			previousAlive = current;
		}

		current = current->next;
	}

	if (!liveCount)
		activeHead = nullptr;

	ListIterator iterator;

	iterator.list = &forces;
	iterator.valid = false;

	while (true) {
		if (!iterator.valid)
			iterator.init(0, nullptr, true, 1);

		void **node = (iterator.*iterator.nextFunc)();

		iterator.valid = node != nullptr;

		if (!node)
			break;

		((Force *)node[1])->applyToParticles(environment, this, elapsed);
	}

	Particle *live = activeHead;
	int32 count = 0;

	if (environment->ticksPerSecond == 0.0f)
		warning("ParticleSystem::step(): ticks per second is zero");

	float stepTime = elapsed / environment->ticksPerSecond;

	if (live) {
		float *vertex = vertices;
		float *accumulator = accumulators + 1;

		do {
			Vec3 scaled;
			Vec3 scaledByTime;

			live->force.scale(&scaled, live->invWeight)->scale(&scaledByTime, stepTime);
			live->velocity.addAssign(&scaledByTime);
			live->position.addAssign(&live->velocity);
			vertex[0] = live->position.x;
			vertex[1] = live->position.y;
			vertex[2] = live->position.z;

			if (live->fadeStart < live->life) {
				*(accumulator - 1) = live->color.r;
				*accumulator = live->color.g;
				accumulator[1] = live->color.b;
				accumulator[2] = live->color.a;
			} else {
				double blend = (double)live->invFadeStart * live->life;

				accumulator[2] = (float)(blend * live->color.a + (1.0 - blend) * blendColor.a);
				*(accumulator - 1) = (float)(blend * live->color.r + (1.0 - blend) * blendColor.r);
				*accumulator = (float)(blend * live->color.g + (1.0 - blend) * blendColor.g);
				accumulator[1] = (float)(blend * live->color.b + (1.0 - blend) * blendColor.b);
			}

			live = live->next;
			accumulator += 4;
			count++;
			vertex += 3;
		} while (live);
	}

	outputMesh->vertexCount = count;
	outputMesh->computeBounds();
	return true;
}

ParticleSystem::~ParticleSystem() {
	forces.clear(true);

	List *list = &properties;
	ListIterator iterator;

	iterator.list = list;
	iterator.valid = false;
	iterator.init(0, nullptr, true, 1);

	void **node = (iterator.*iterator.nextFunc)();

	iterator.valid = node != nullptr;

	while (node) {
		void *value = node[1];

		if (value)
			::operator delete(value);

		if (node != value && (list->flags & 2) == 0)
			delete (Property *)node;

		node = (iterator.*iterator.nextFunc)();
		iterator.valid = node != nullptr;
	}

	list->clear(false);
}

Particle::Particle() {
	position.x = 0.0f;
	position.y = 0.0f;
	position.z = 0.0f;
	velocity.x = 0.0f;
	velocity.y = 0.0f;
	velocity.z = 0.0f;
	force.x = 0.0f;
	force.y = 0.0f;
	force.z = 0.0f;
	color.b = 0.0f;
	color.g = 0.0f;
	color.r = 0.0f;
	color.a = 1.0f;
	position.x = 0.0f;
	position.y = 0.0f;
	position.z = 0.0f;
	velocity.x = 0.0f;
	force.x = 0.0f;
	velocity.y = 0.0f;
	force.y = 0.0f;
	velocity.z = 0.0f;
	force.z = 0.0f;
	color.r = 255.0f;
	color.g = 255.0f;
	color.b = 255.0f;
	color.a = 255.0f;
	weight = 1.0f;
	life = 70.0f;
	next = nullptr;
	fadeStart = 0.0f;
	invWeight = 0.0f;
	invFadeStart = 0.0f;
}

Property *Force::findProperty(const char *propertyName) {
	if (!properties.count)
		initProperties();

	return (Property *)properties.find(propertyName, kListStringNoCase);
}

int Force::initProperties() {
	properties.append(makeProperty("position", 262156, &position), 0);
	properties.append(makeProperty("direction", 262156, &direction), 0);
	properties.append(makeProperty("intensity", 131076, &intensity), 0);
	properties.append(makeProperty("intensity_multiplier", 131076, &intensityMultiplier), 0);
	properties.append(makeProperty("range", 131076, &range), 0);
	properties.append(makeProperty("maxRange", 131076, &maxRange), 0);
	properties.append(makeProperty("angle", 131076, &angle), 0);
	properties.append(makeProperty("angleFalloff", 131076, &angleFalloff), 0);
	return properties.count;
}

Property *ParticleSystem::findProperty(const char *propertyName) {
	if (!properties.count)
		initProperties();

	return (Property *)properties.find(propertyName, kListStringNoCase);
}

void *ParticleSystem::initProperties() {
	properties.append(makeProperty("position", 262156, &position), 0);
	properties.append(makeProperty("posX", 131076, &position.x), 0);
	properties.append(makeProperty("posY", 131076, &position.y), 0);
	properties.append(makeProperty("posZ", 131076, &position.z), 0);
	properties.append(makeProperty("rateMultiplier", 131076, &rateMultiplier), 0);
	return properties.append(makeProperty("Density", 131076, &density), 0);
}

PhysicsEnv::PhysicsEnv() : forces(false) {
	time = 0.0f;
	unitsPerMeter = 0.0f;
	ticksPerSecond = 0.0f;
	randomSeed = 0;
	randomState = 1;
}

} // End of namespace E3d
} // End of namespace ZeroComico
