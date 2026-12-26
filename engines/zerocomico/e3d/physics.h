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
	char *_name;
	Force *_self;
	ListNode *_listPrev;
	ListNode *_listNext;
	Vec3 _position;
	Vec3 _direction;
	float _intensity;
	float _maxIntensity;
	float _intensityMultiplier;
	float _currentIntensity;
	float _range;
	float _maxRange;
	float _angle;
	float _angleFalloff;
	float _roll;
	int _mode;
	double _invRangeDelta;
	double _rangeValue;
	double _rangeSquared;
	double _maxRangeSquared;
	double _invLengthCache;
	double _halfAngle1;
	double _halfAngle2;
	double _cosHalfAngle1;
	double _cosHalfAngle2;
	double _invAngleDelta;
	Vec3 _positionCopy;
	Vec3 _directionCopy;
	List _properties;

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
	List _forces;
	NodeList _meshesA;
	NodeList _bodiesWithSensors;
	NodeList _meshesB;
	float _time;
	float _unitsPerMeter;
	float _ticksPerSecond;
	int _randomSeed;
	CrtRandom _randomGenerator;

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
	Vec3 _position;
	Vec3 _velocity;
	Vec3 _force;
	Color4 _color;
	float _weight;
	float _life;
	float _fadeStart;
	float _invWeight;
	float _invFadeStart;
	Particle *_next;

	Particle();
};

class ParticleSystem : public ObjectNode {
public:
	uint32 _flags;
	Vec3 _position;
	int32 _capacity;
	int _rateNum;
	int32 _liveCount;
	float _density;
	float _rateMultiplier;
	float _rateDelay;
	float _emissionAccumulator;
	float _emitterDuration;
	float _life;
	float _maxLife;
	float _weight;
	float _maxWeight;
	Color4 _color;
	Color4 _maxColor;
	Color4 _blendColor;
	Color4 _endLife;
	List _forces;
	int _emitterMode;
	char _materialName[36];
	Mesh *_outputMesh;
	Mesh *_emitterMesh;
	Force *_initializer;
	int32 _poolCapacity;
	int32 _poolAllocated;
	Particle **_freeStack;
	int32 _freeStackCount;
	int32 _growChunk;
	int32 _particleCount;
	int32 _particleCapacity;
	Particle *_particles;
	Particle *_activeHead;
	void *_userData;
	List _properties;

	ParticleSystem();
	~ParticleSystem() override;

	bool parse(Scene *scene, Tokenizer *tokenizer);
	Mesh *createMesh(Scene *scene, const char *meshName, int count, void *data);
	bool prepare(Scene *scene, PhysicsEnv *environment);
	bool step(Scene *scene, PhysicsEnv *environment, float time);
	Property *findProperty(const char *propertyName);
	void *initProperties();
};

class SensorSphere {
public:
	Mesh *_mesh = nullptr;
	int _enabled = 0;
	int _mode = 0;
	float _fileValue = 0.0f;
	Vec3 _center;
	Vec3 _fileVector;
	Vec3 _hitPoint;
	float _radius = 0.0f;
	float _radiusSquared = 0.0f;
	float *_centerPointer = nullptr;
	float _tickStamp = 0.0f;

	void refresh(Scene *scene);
	int intersects(SensorSphere *other);
};

class SensorSet : public ObjectNode {
public:
	uint32 _flags = 0;
	int _state = 0;
	NodeList _meshes;
	Body *_holder = nullptr;
	void *_userPointer = nullptr;
	void *_collider = nullptr;
	Vec3 _hitPoint;
	SensorCallback _callback = nullptr;
	char **_userData = nullptr;

	int test(Scene *scene, Body *body);
	int updateState(int newState, void *colliderObject);
	int testAgainst(Scene *scene, SensorSet *other, SensorSphere *sphere);
	int parse(Scene *scene, Tokenizer *tokenizer, Body *holderBody);
	void clearSpheres();
};

class SensorBound {
public:
	Vec3 _centroid;
	double _radiusSquared = 0.0;

	int64 compute(Scene *scene, Body *body);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
