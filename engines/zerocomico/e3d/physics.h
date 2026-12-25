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

#ifndef ZEROCOMICO_E3D_PHYSICS_H
#define ZEROCOMICO_E3D_PHYSICS_H

#include "common/scummsys.h"

#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/scene.h"
#include "zerocomico/e3d/tokenizer.h"

namespace ZeroComico {
namespace E3d {

class Body;
class Mesh;
class ParticleSystem;
class PhysicsEnv;
class Property;
class SensorSet;
class SensorSphere;

typedef int (*SensorCallback)(SensorSet *sensor, void *other, void *userPointer);

class Force {
public:
	char *name;
	Force *self;
	ListNode *listPrev;
	ListNode *listNext;
	Vec3 position;
	Vec3 direction;
	float intensity;
	float maxIntensity;
	float intensityMultiplier;
	float currentIntensity;
	float range;
	float maxRange;
	float angle;
	float angleFalloff;
	float roll;
	int32 unk004C;
	int mode;
	double invRangeDelta;
	double rangeValue;
	double rangeSquared;
	double maxRangeSquared;
	double invLengthCache;
	double unk007C;
	double halfAngle1;
	double halfAngle2;
	double cosHalfAngle1;
	double cosHalfAngle2;
	double invAngleDelta;
	Vec3 positionCopy;
	int32 unk00B8[3];
	Vec3 directionCopy;
	int32 unk00D0;
	List properties;

	Force(char *forceName);

	float *randomDirection(float *out, PhysicsEnv *environment);
	double randomIntensity(PhysicsEnv *environment);
	bool readProperties(Scene *scene, PhysicsEnv *environment, Tokenizer *tokenizer);
	void prepareStep(PhysicsEnv *environment, float scale);
	void applyToParticles(PhysicsEnv *environment, ParticleSystem *system, float time);
	Property *findProperty(const char *propertyName);
	int initProperties();
	void release();
};

class PhysicsEnv {
public:
	List forces;
	NodeList meshesA;
	NodeList bodiesWithSensors;
	NodeList meshesB;
	float time;
	float unitsPerMeter;
	float ticksPerSecond;
	int randomSeed;
	CrtRandom randomGenerator;

	PhysicsEnv();

	bool readKeyword(Scene *scene, Tokenizer *tokenizer, char *keyword);
	void update(Scene *scene, float time, char mask);
	int stepParticles(Scene *scene, float time);
	int setupParticles(Scene *scene);
	int rebuildLists(Scene *scene);
	int fillListsFromScene(Scene *scene);
	void releaseAll();
	double randomUnit();
};

Force *createForce(char *format);

class Particle {
public:
	Vec3 position;
	Vec3 velocity;
	Vec3 force;
	Color4 color;
	float weight;
	float life;
	float fadeStart;
	float invWeight;
	float invFadeStart;
	Particle *next;

	Particle();
};

class ParticleSystem : public ObjectNode {
public:
	uint32 flags;
	Vec3 position;
	int32 capacity;
	int rateNum;
	int32 liveCount;
	float density;
	float rateMultiplier;
	float rateDelay;
	float emissionAccumulator;
	float emitterDuration;
	float life;
	float maxLife;
	float weight;
	float maxWeight;
	Color4 color;
	Color4 maxColor;
	Color4 blendColor;
	Color4 endLife;
	List forces;
	int emitterMode;
	char materialName[36];
	Mesh *outputMesh;
	Mesh *emitterMesh;
	Force *initializer;
	int32 poolCapacity;
	int32 poolAllocated;
	Particle **freeStack;
	int32 freeStackCount;
	int32 growChunk;
	int32 particleCount;
	int32 particleCapacity;
	Particle *particles;
	Particle *activeHead;
	void *userData;
	List properties;

	ParticleSystem();
	~ParticleSystem();

	bool parse(Scene *scene, Tokenizer *tokenizer);
	Mesh *createMesh(Scene *scene, const char *meshName, int count, void *data);
	bool prepare(Scene *scene, PhysicsEnv *environment);
	bool step(Scene *scene, PhysicsEnv *environment, float time);
	Property *findProperty(const char *propertyName);
	void *initProperties();
};

class SensorSphere {
public:
	Mesh *mesh;
	int enabled;
	int mode;
	float fileValue;
	Vec3 center;
	Vec3 fileVector;
	Vec3 hitPoint;
	float radius;
	float radiusSquared;
	float *centerPointer;
	float tickStamp;

	void refresh(Scene *scene);
	int intersects(SensorSphere *other);
};

class SensorSet : public ObjectNode {
public:
	uint32 flags;
	int state;
	NodeList meshes;
	Body *holder;
	void *userPointer;
	void *collider;
	Vec3 hitPoint;
	SensorCallback callback;
	char **userData;

	int test(Scene *scene, Body *body);
	int updateState(int newState, void *colliderObject);
	int testAgainst(Scene *scene, SensorSet *other, SensorSphere *sphere);
	int parse(Scene *scene, Tokenizer *tokenizer, Body *holderBody);
	void clearSpheres();
};

class SensorBound {
public:
	Vec3 centroid;
	double radiusSquared;

	int64 compute(Scene *scene, Body *body);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
