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
	int32 keyCount;
	uint32 flags;
	float *keys;
	float keyTime;
	float keyDuration;
	float *currentKey;
	float valueDelta;
	float lastValue;
	int startIndex;
	int startFrame;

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
	int32 keyCount;
	uint32 flags;
	float *keys;
	float keyTime;
	float keyDuration;
	float *currentKey;
	float length;
	Vec3 firstValue;
	Vec3 direction;
	Vec3 currentValue;
	int startIndex;
	int startFrame;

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
	int32 keyCount;
	uint32 flags;
	float *keys;
	float keyTime;
	float keyDuration;
	float *currentKey;
	Matrix3 currentMatrix;
	Matrix3 startMatrix;
	int startIndex;
	int startFrame;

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
	Vec3Track position;
	Vec3Track scale;
	QuatTrack rotation;
	int visibilityState;
	int32 visibilityCount;
	int *visibilityFrames;
	int visibilityCursor;
	int32 unk0134;
	int32 morphCount;
	int morphIndex;
	float morphTime;
	float morphPreviousFrame;
	Mesh *morphMesh;
	Morph *morphs;
};

class TargetPartAnimation : public PartAnimation {
public:
	Vec3Track position;
};

class CameraPartAnimation : public PartAnimation {
public:
	Vec3Track position;
	ScalarTrack fov;
	ScalarTrack roll;
};

class LightPartAnimation : public PartAnimation {
public:
	Vec3Track position;
	Vec3Track color;
	ScalarTrack roll;
	ScalarTrack falloff;
	ScalarTrack hotspot;
};

class Animation : public ObjectNode {
public:
	int index;
	int32 frameCount;
	float distance;
	Vec3 direction;
	Vec3 startPosition;
	Matrix3 startMatrix;
	int startFrame;
	int endFrame;
};

struct SequenceNode {
	int32 unk0000;
	Animation *animation;
	int32 unk0008;
	SequenceNode *prev;
	SequenceNode *next;
};

struct BlendEntry {
	Animation *from;
	Animation *to;
	SequenceNode *loopNode;
	SequenceNode *exitNode;
};

class LinkedList {
public:
	int32 count;
	SequenceNode *head;
	SequenceNode *tail;

	void remove(SequenceNode *node);
	void clear();
};

class Sequence : public ObjectNode {
public:
	LinkedList startList;
	LinkedList stopList;
	LinkedList loopList;
	LinkedList exitList;
	LinkedList endList;
	BlendEntry *blendTable;
	float *counter;
	float pathTraveled;
	float pathLength;

	static SequenceNode *pickEndAnimation(Sequence *sequence, float time, float *blend);

	void freeTransitions();
	int readProperties(Body *body, Tokenizer *tokenizer);
};

class BodyPart : public ObjectNode {
public:
	uint32 flags;
	int kindTag;
	int32 animationCount;
	int32 animationCapacity;
	PartAnimation *animationHead;
	PartAnimation *animationTail;
	PartAnimation **animationTable;
	float *positionPointer;
	float *matrixPointer;
	Vec3 offset;
	Matrix3 matrix;
	float fractionalTime;
	void *hookFunction;
	void *hookData;
	void *unk0090;
	void *lookAtData;
	BodyPartCallback poseCallback;
	PartAnimation **currentAnimationTable;
	ObjectNode *object;
	char *objectName;
	BodyPart *parent;
	Body *body;
	ObjectNode *owner;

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
	virtual int buildAnimationIndex();
	virtual int getAnimationInfo(int index, Animation *animation, float *scale);
	virtual void *newAnimation();
	virtual int resetAnimation(int index, int flag);
	virtual int update(int index, int time, int frameCount, float step);
	virtual char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame);
	virtual void destroyAnimations();
	virtual int copyAnimations(BodyPart *destination);
	virtual int cloneInto(Scene *scene, const char *suffix);
	virtual int copyLinks(MeshPart *source);

	static MeshPart *createDummy(E3dApi *api, const char *name, float *positionOffset, float *meshOffset);
};

class CameraPart : public BodyPart {
public:
	virtual int buildAnimationIndex();
	virtual void *newAnimation();
	virtual int resetAnimation(int index, int flag);
	virtual int update(int index, int time, int frameCount, float step);
	virtual char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame);
	virtual void destroyAnimations();
	virtual int copyAnimations(BodyPart *destination);
	virtual int cloneInto(Scene *scene, const char *suffix);
};

class TargetPart : public BodyPart {
public:
	virtual int buildAnimationIndex();
	virtual void *newAnimation();
	virtual int resetAnimation(int index, int flag);
	virtual int update(int index, int time, int frameCount, float step);
	virtual char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame);
	virtual void destroyAnimations();
	virtual int copyAnimations(BodyPart *destination);
	virtual int cloneInto(Scene *scene, const char *suffix);
};

class LightPart : public BodyPart {
public:
	virtual int buildAnimationIndex();
	virtual void *newAnimation();
	virtual int resetAnimation(int index, int flag);
	virtual int update(int index, int time, int frameCount, float step);
	virtual char *load(void *animation, int frameCount, void *data, int rebase, int firstFrame, int lastFrame);
	virtual void destroyAnimations();
	virtual int copyAnimations(BodyPart *destination);
	virtual int cloneInto(Scene *scene, const char *suffix);
};

class Body : public ObjectNode {
public:
	uint32 flags;
	int currentAnimationIndex;
	int32 unk0038;
	int defaultValue;
	int32 unk0040;
	float time;
	ObjectList parts;
	int32 animationCount;
	int32 animationCapacity;
	Animation *animationHead;
	Animation *animationTail;
	Animation **animationTable;
	Animation **animationCursor;
	Animation *currentAnimation;
	int32 sequenceCount;
	int32 sequenceCapacity;
	Sequence *sequenceHead;
	Sequence *sequenceTail;
	Sequence **sequenceTable;
	Sequence **sequenceCursor;
	Sequence *currentSequence;
	Vec3 pathEnd;
	Vec3 pathDirection;
	float *pathPoints;
	int sequenceState;
	int pathState;
	int pathLoopCount;
	float leftoverDistance;
	float speedScale;
	SequenceNode *loopCursor;
	SequenceNode *exitCursor;
	SequenceNode *pathLoopCursor;
	SequenceNode *pathFinalNode;
	int32 unk00D4;
	Animation *pathCurrentAnimation;
	BlendEntry *blendEntry;
	Vec3 scale;
	Vec3 position;
	Vec3 rootPreviousPosition;
	Vec3 rootStartPosition;
	Matrix3 rotation;
	NodeList sensorSets;
	Vec3 boundsMin;
	Vec3 boundsMax;
	Vec3 boundsCenter;
	float boundsRadius;
	float boundsRadiusSquared;
	int32 unk01C4[9];
	NodeList secondList;
	Vec3 depthMax;
	Vec3 depthMin;
	BodyCallback startCallback;
	BodyCallback tickCallback;
	BodyCallback endCallback;
	SensorBound *sensorBound;
	int32 unk0274;
	float lastProcessedTime;
	List properties;
	char **userData;

	Body();
	~Body();

	virtual Animation *cloneAnimation(const char *animationName);

	static int rebuildTables(Body *body);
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
