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

#ifndef ZEROCOMICO_E3D_BODY_H
#define ZEROCOMICO_E3D_BODY_H

#include "common/scummsys.h"

#include "zerocomico/e3d/links.h"
#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/scene.h"
#include "zerocomico/e3d/tokenizer.h"

namespace ZeroComico {
namespace E3d {

class Animation;
class Body;
class BodyPart;
class Camera;
class Mesh;
class MeshPart;
class Property;
class Scene;
class SensorBound;
class Sequence;

typedef void (*BodyCallback)(Body *body, int time, int frames);
typedef void (*BodyPartCallback)(BodyPart *part, int time, int frames);

class ScalarTrack {
public:
	int32 _keyCount = 0;
	uint32 _flags = 0;
	float *_keys = nullptr;
	float _keyTime = 0.0f;
	float _keyDuration = 0.0f;
	float *_currentKey = nullptr;
	float _valueDelta = 0.0f;
	float _lastValue = 0.0f;
	int _startIndex = 0;
	int _startFrame = 0;

	static float *setFirstTangent(float *first, float *second, float *third);
	static float *setLastTangent(float *previous, float *beforeLast, float *last);
	static float *setTwoKeyTangentOut(float *first, float *second);
	static float *setTwoKeyTangentIn(float *first, float *second);

	void freeKeys();
	float *load(int full, int count, float *data, int rebase, int firstFrame, int lastFrame);
	int buildTangents();
	int reset();
	int evaluate(float *out, float step);
	void *shareFrom(void *destination);
};

class Vec3Track {
public:
	int32 _keyCount = 0;
	uint32 _flags = 0;
	float *_keys = nullptr;
	float _keyTime = 0.0f;
	float _keyDuration = 0.0f;
	float *_currentKey = nullptr;
	float _length = 0.0f;
	Vec3 _firstValue;
	Vec3 _direction;
	Vec3 _currentValue;
	int _startIndex = 0;
	int _startFrame = 0;

	static float *setFirstTangent(float *first, float *second, float *third);
	static float *setLastTangent(float *previous, float *beforeLast, float *last);
	static float *setTwoKeyTangentOut(float *first, float *second);
	static float *setTwoKeyTangentIn(float *first, float *second);

	void freeKeys();
	float *load(int full, int count, float *data, int rebase, int firstFrame, int lastFrame);
	int buildTangents();
	int reset();
	int advance(int frames);
	int evaluate(float *out, float step);
	void *shareFrom(void *destination);
};

class QuatTrack {
public:
	int32 _keyCount = 0;
	uint32 _flags = 0;
	float *_keys = nullptr;
	float _keyTime = 0.0f;
	float _keyDuration = 0.0f;
	float *_currentKey = nullptr;
	Matrix3 _currentMatrix;
	Matrix3 _startMatrix;
	int _startIndex = 0;
	int _startFrame = 0;

	static int computeTangent(float *previous, float *current, float *next);

	void freeKeys();
	void *load(int full, int count, void *data, int firstFrame, int lastFrame);
	void buildTangents();
	int reset();
	int resetAndStep(int frames);
	int evaluate(float *out, float step);
	void *shareFrom(void *destination);
};

class PartAnimation : public ObjectNode {
};

class MeshPartAnimation : public PartAnimation {
public:
	Vec3Track _position;
	Vec3Track _scale;
	QuatTrack _rotation;
	int _visibilityState = 0;
	int32 _visibilityCount = 0;
	int *_visibilityFrames = nullptr;
	int _visibilityCursor = 0;
	int32 _morphCount = 0;
	int _morphIndex = 0;
	float _morphTime = 0.0f;
	float _morphPreviousFrame = 0.0f;
	Mesh *_morphMesh = nullptr;
	Morph *_morphs = nullptr;
};

class TargetPartAnimation : public PartAnimation {
public:
	Vec3Track _position;
};

class CameraPartAnimation : public PartAnimation {
public:
	Vec3Track _position;
	ScalarTrack _fov;
	ScalarTrack _roll;
};

class LightPartAnimation : public PartAnimation {
public:
	Vec3Track _position;
	Vec3Track _color;
	ScalarTrack _roll;
	ScalarTrack _falloff;
	ScalarTrack _hotspot;
};

class Animation : public ObjectNode {
public:
	int _index = 0;
	int32 _frameCount = 0;
	float _distance = 0.0f;
	Vec3 _direction;
	Vec3 _startPosition;
	Matrix3 _startMatrix;
	int _startFrame = 0;
	int _endFrame = 0;
};

struct SequenceNode {
	Animation *animation = nullptr;
	SequenceNode *prev = nullptr;
	SequenceNode *next = nullptr;
};

struct BlendEntry {
	Animation *from = nullptr;
	Animation *to = nullptr;
	SequenceNode *loopNode = nullptr;
	SequenceNode *exitNode = nullptr;
};

class LinkedList {
public:
	int32 _count = 0;
	SequenceNode *_head = nullptr;
	SequenceNode *_tail = nullptr;

	void remove(SequenceNode *node);
	void clear();
	SequenceNode *appendSequenceNode(Animation *animation);
};

class Sequence : public ObjectNode {
public:
	LinkedList _startList;
	LinkedList _stopList;
	LinkedList _loopList;
	LinkedList _exitList;
	LinkedList _endList;
	BlendEntry *_blendTable = nullptr;
	float *_counter = nullptr;
	float _pathTraveled = 0.0f;
	float _pathLength = 0.0f;

	static SequenceNode *pickEndAnimation(Sequence *sequence, float time, float *blend);

	void freeTransitions();
	int readProperties(Body *body, Tokenizer *tokenizer);
};

class BodyPart : public ObjectNode {
public:
	uint32 _flags;
	int _kindTag;
	int32 _animationCount;
	int32 _animationCapacity;
	PartAnimation *_animationHead;
	PartAnimation *_animationTail;
	PartAnimation **_animationTable;
	float *_positionPointer;
	float *_matrixPointer;
	Vec3 _offset;
	Matrix3 _matrix;
	float _fractionalTime;
	void *_hookFunction;
	void *_hookData;
	void *_lookAtData;
	BodyPartCallback _poseCallback;
	PartAnimation **_currentAnimationTable;
	ObjectNode *_object;
	char *_objectName;
	BodyPart *_parent;
	Body *_body;
	ObjectNode *_owner;

	BodyPart();

	virtual int buildAnimationIndex();
	virtual int getAnimationInfo(int index, Animation *animation, float *scale);
	virtual void *newAnimation() = 0;
	virtual int resetAnimation(int index, int flag) = 0;
	virtual int update(int index, int time, int frameCount, float step) = 0;
	virtual char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) = 0;
	virtual void destroyAnimations() = 0;
	virtual int copyAnimations(BodyPart *destination) = 0;
	virtual int cloneInto(Scene *scene, const char *suffix) = 0;
	virtual int copyLinks(MeshPart *source);
};

class MeshPart : public BodyPart {
public:
	int buildAnimationIndex() override;
	int getAnimationInfo(int index, Animation *animation, float *scale) override;
	void *newAnimation() override;
	int resetAnimation(int index, int flag) override;
	int update(int index, int time, int frameCount, float step) override;
	char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) override;
	void destroyAnimations() override;
	int copyAnimations(BodyPart *destination) override;
	int cloneInto(Scene *scene, const char *suffix) override;
	int copyLinks(MeshPart *source) override;

	static MeshPart *createDummy(E3dApi *api, const char *name, float *positionOffset, float *meshOffset);
};

class CameraPart : public BodyPart {
public:
	int buildAnimationIndex() override;
	void *newAnimation() override;
	int resetAnimation(int index, int flag) override;
	int update(int index, int time, int frameCount, float step) override;
	char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) override;
	void destroyAnimations() override;
	int copyAnimations(BodyPart *destination) override;
	int cloneInto(Scene *scene, const char *suffix) override;
};

class TargetPart : public BodyPart {
public:
	int buildAnimationIndex() override;
	void *newAnimation() override;
	int resetAnimation(int index, int flag) override;
	int update(int index, int time, int frameCount, float step) override;
	char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) override;
	void destroyAnimations() override;
	int copyAnimations(BodyPart *destination) override;
	int cloneInto(Scene *scene, const char *suffix) override;
};

class LightPart : public BodyPart {
public:
	int buildAnimationIndex() override;
	void *newAnimation() override;
	int resetAnimation(int index, int flag) override;
	int update(int index, int time, int frameCount, float step) override;
	char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) override;
	void destroyAnimations() override;
	int copyAnimations(BodyPart *destination) override;
	int cloneInto(Scene *scene, const char *suffix) override;
};

class Body : public ObjectNode {
public:
	uint32 _flags;
	int _currentAnimationIndex;
	int32 _shown;
	int _defaultValue;
	float _time;
	ObjectList _parts;
	int32 _animationCount;
	int32 _animationCapacity;
	Animation *_animationHead;
	Animation *_animationTail;
	Animation **_animationTable;
	Animation **_animationCursor;
	Animation *_currentAnimation;
	int32 _sequenceCount;
	int32 _sequenceCapacity;
	Sequence *_sequenceHead;
	Sequence *_sequenceTail;
	Sequence **_sequenceTable;
	Sequence **_sequenceCursor;
	Sequence *_currentSequence;
	Vec3 _pathEnd;
	Vec3 _pathDirection;
	float *_pathPoints;
	int _sequenceState;
	int _pathState;
	int _pathLoopCount;
	float _leftoverDistance;
	float _speedScale;
	SequenceNode *_loopCursor;
	SequenceNode *_exitCursor;
	SequenceNode *_pathLoopCursor;
	SequenceNode *_pathFinalNode;
	Animation *_pathCurrentAnimation;
	BlendEntry *_blendEntry;
	Vec3 _scale;
	Vec3 _position;
	Vec3 _rootPreviousPosition;
	Vec3 _rootStartPosition;
	Matrix3 _rotation;
	NodeList _sensorSets;
	Vec3 _boundsMin;
	Vec3 _boundsMax;
	Vec3 _boundsCenter;
	float _boundsRadius;
	float _boundsRadiusSquared;
	NodeList _secondList;
	Vec3 _depthMax;
	Vec3 _depthMin;
	BodyCallback _startCallback;
	BodyCallback _tickCallback;
	BodyCallback _endCallback;
	SensorBound *_sensorBound;
	float _lastProcessedTime;
	List _properties;
	char **_userData;

	Body();
	~Body() override;

	virtual Animation *cloneAnimation(const char *animationName);

	static int rebuildTables(Body *body);
	Animation *findAnimation(const char *animationName);
	BodyPart *createPart(Scene *scene, int dummy, float *firstTriple, float *secondTriple, char *partName, char *parentName);
	int *readParts(Scene *scene, int *data);
	char *readAnimation(int index, char *data);
	int computeAnimationInfo(float *scaleValues);
	int buildTables();
	int playByName(char *animationName, float blend);
	int playByIndex(int index, float blend);
	int startAnimation(Animation *animation, float blend, int keepSequence);
	int applyRootTransform(BodyPart *part);
	int queueSequenceByName(char *sequenceName, float *blend);
	int runPathSequence(int index, float *points, int count);
	int queueSequence(int index, float *blend);
	int updateSequence(Sequence *sequence, float stepTime, int tick);
	int step(float stepTime, int tick);
	int setFlags(int mask, int value);
	int readProperties(Scene *scene, Tokenizer *tokenizer);
	int hasVisibleMeshPart();
	Body *cloneHeader(Scene *scene, char *cloneName, Body *target);
	int cloneParts(Scene *scene, const char *suffix, Body *target);
	Property *findProperty(const char *propertyName);
	void *initProperties();
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
