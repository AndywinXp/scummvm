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

#ifndef ZEROCOMICO_LUCIFER_H
#define ZEROCOMICO_LUCIFER_H

#include "common/list.h"
#include "common/scummsys.h"
#include "common/stream.h"
#include "graphics/pixelformat.h"

#include "zerocomico/e3d/math.h"

namespace Video {
class FlicDecoder;
}

namespace ZeroComico {

namespace E3d {
class E3dApi;
}

class Entity;
class EntitySet;
class ZeroComicoEngine;
class LookAt;
class Matrix3;
class Point2;
class TextStream;

typedef Common::List<Point2> Point2List;

class Point2 {
public:
	double x;
	double y;

	Point2(double, double);
	Point2();
};

class Segment2 {
public:
	Point2 start;
	Point2 end;
	Point2 normal;

	Segment2(Point2 *, Point2 *);
	Segment2(Segment2 *);
	Segment2();
	void computeNormal();
	Point2 *pointAt(Point2 *, double);
	double length();
	double intersectParam(Segment2 *, int *, int *, double);
	bool isFront(Point2 *, double);
	int classifyPoint(Point2 *, double);
	int classifySegment(Segment2 *, double);
};

class Polygon2 : public Point2List {
public:
	static int readText(Common::SeekableReadStream *stream, Polygon2 *polygon);
};

typedef Common::List<Polygon2> Polygon2List;

class Vec3 : public E3d::Vec3 {
public:
	Vec3();
	Vec3(float x, float y, float z);
	static Vec3 *normalize(Vec3 *result, const Vec3 *v);
	static Vec3 *scale(Vec3 *result, const Vec3 *v, float k);
	static double length(const Vec3 *v);
	static float lengthSquared(const Vec3 *v);
	static float dot(const Vec3 *a, const Vec3 *b);
	static Vec3 *subtract(Vec3 *result, const Vec3 *a, const Vec3 *b);
	static Vec3 *scale(Vec3 *result, float k, const Vec3 *v);
	char *toString();
	Vec3 *addAssign(Vec3 *);
	static Vec3 *add(Vec3 *, Vec3 *, Vec3 *);
	static Vec3 *cross(Vec3 *, Vec3 *, Vec3 *);
	static float distance(Vec3 *, Vec3 *);
	Vec3 *divideAssign(float k);
	int equals(float *);
	float *multiplyComponents(float *);
	static float *divide(float *, const float *, float);
	double length();
	float *subtract(Vec3 *, Vec3 *);
	float *transform(Vec3 *, Matrix3 *);
	float *cross(Vec3 *, Vec3 *);
	double dot(Vec3 *);
	float *normalizeSnapped(Vec3 *);
	float *transformByRows(Matrix3 *, Vec3 *);
};

class Matrix3 : public E3d::Matrix3 {
public:
	Vec3 *transform(Vec3 *out, const Vec3 *in);
	int fromEuler(float, float, float);
	int multiply(Matrix3 *, Matrix3 *);
	int setDiagonal(float, float, float);
	int transposeFrom(Matrix3 *);
	static void *getIdentity(void *);
	float *multiplyTo(Matrix3 *, Matrix3 *);
	int setIdentity();
	int fromEulerXYZ(float, float, float);
	int fromAxisAngleRodrigues(float, float, float, float);
};

typedef void (*EntityFrameCallback)(Entity *entity, void *userData, int frame, int frameCount);

class Entity {
public:
	void *dllObject;
	void *firstChild;
	int kind;
	uint32 flags;
	void *frameCallbackData;
	int saveIndex;
	void *animTable;
	void *film;
	int unk20;
	EntityFrameCallback frameCallbackStart;
	EntityFrameCallback frameCallbackStep;
	EntityFrameCallback frameCallbackEnd;
	int unk30;
	uint32 lookAtFlagMask;
	int unk38;
	int unk3C;
	int unk40;
	int unk44;
	LookAt *lookAt;
	EntitySet *entitySet;

	Entity(void *, EntitySet *);
	void *setPropertyXY(int, float, float);
	static int getPositionInto(void *, void *);
	void setPositionFlagFirst(int, float, float, float);
	void release();
	char *getName();
	float *getVector(Vec3 *, int);
	int setBodyParams(int, int, int, int, int, int, int, int);
	int *setVectorRaw(int, int, int, int);
	int *setVector(Vec3 *, int);
	int *setScaledVector(Vec3 *);
	void rotate(int, float, float, float, float);
	float *setMatrix(int, Matrix3 *);
	void rotateByVector(int, Vec3 *, float);
	float *getForwardVector(Vec3 *);
	int getMatrix(Matrix3 *);
	int getChildVector(const char *, int *);
	int setChildFlags(const char *, int16, int);
	int setPosition(float, float, float, int);
	float *getPosition(Vec3 *);
	int getCurrentAnimIndex();
	int getAnimPosition(int *);
	int playAnimByName(const char *, int);
	int playAnim(int, int);
	int getAnimStatus();
	int setStateFlag(int, int);
	int findAnimIndex(const char *);
	int findSequenceIndex(const char *);
	int playSequence(int, int);
	int startPathAnim(int, int, int);
	int getAnimCount();
	float *buildAnimTable(Matrix3 *, const char **, int, int);
	uint32 *setFlag(int, int);
	static int nameOf(int, Entity *, int);
	int testFlag(int flag);
	int queryState(char);
	int setVisibility(char, int);
	int isLinkedTo(Entity *);
	int createLookAt(int, const char *, const char *, int);
	static void *dispatchFrameCallbacks(void *, int, int);
	void *setFrameCallbacks(int, void *, void *);
	static int childHookCallback(void *, int, int);
	int *setChildHook(const char *, void *, void *);
	int *clearChildHooks();
	int linkBody(Entity *, const char *);
	int attachChild(Entity *, const char *, const char *);
	int reparentChild(Entity *, const char *, const char *);
	int unlinkBody();
	int getChildPayload(const char *);
	int findFilm(const char *);
	int *attachFilm(const char *, int, int);
	int advanceAnimation(int);
};

class EntitySetNode {
public:
	int unk0;
	Entity *entity;
	int unk8;
	EntitySetNode *prev;
	EntitySetNode *next;
};

class EntitySet {
public:
	int32 count;
	EntitySetNode *head;
	EntitySetNode *tail;
	char name[32];
	int32 liveCount;
	char filterText[512];
	int fillMode;
	int unk234;
	int iterateMode;
	const char *patternText;
	char token[32];
	EntitySetNode *cursor;
	TextStream *patternStream;

	EntitySet(const char *);
	EntitySet();
	~EntitySet();
	int add(Entity *);
	int addNoCheck(Entity *);
	int removeEntity(Entity *);
	int removeByName(const char *);
	int clear();
	Entity *find(const char *);
	int beginIterate(int, const char *);
	static int hasChar(const char *, int);
	Entity *next();
	int appendNode(Entity *);
};

class ObjectList {
public:
	int32 count;
	int32 arrayCapacity;
	int unk08;
	void *head;
	void *tail;
	void *array;
	TextStream *pattern;

	ObjectList();
	~ObjectList();
	void clear();
	int reserve(int);
	int appendNode(void *);
	int addUnique(void *);
	void *find(void *);
	int reset();
	int copyFrom(ObjectList *);
	int findByName(const char *, int);
	int nameOf(int);
};

class BodyHandle {
public:
	void *sceneHandle;
	void *body;
	Entity *entity;
	uint8 unk000C[52];

	BodyHandle(int, void *, Entity *);
	Entity *getEntity();
	void *getSubMesh(int, uint32 *, int *);
	uint32 setSubMesh(int, const char *, int, int);
	int addToScene();
};

class FlcPlayer {
public:
	Video::FlicDecoder *decoder;
	uint8 *palette;

	static uint8 *create(int, const char *fileName, int16 *, int, int, int, int);
	static uint32 *rewind(uint32 *);
	static void destroy(void *block);
	void freePalette();
	static int nextFrame(uint32 *, int);
};

class Layer {
public:
	int kind;
	void *object;
	int32 bytesPerPixel;
	int width;
	int height;
	int pitch;
	int frameDelay;
	int32 frameCountdown;
	FlcPlayer *player;
	void *font;

	Layer(void *, int);
	int lock();
	int unlock();
	int setColor(int, int);
	int setTexture(int, int, int);
	int refresh();
	int loadTexture(const char *, int, int);
	int tick();
	int savePixmap(const char *);
	int loadPixmap(const char *);
	void copyFrom(Layer *);
	uint32 setState(int, int);
	bool setFont(const char *, float, float);
	int fillRect(float, float, float, float);
	int draw();
	static double printfColored(Layer *, float, float, int, const char *, ...);
	static void *printfAt(Layer *, float *, float *, const char *, ...);
	void setOrigin(float, float);
	void setRect(char, float, float, float, float);
};

class Scene {
public:
	void *handle;
	ObjectList shownObjects;
	ObjectList shownBodies;
	EntitySet entities;

	Scene(const char *);
	~Scene();
	Entity *findEntity(const char *);
	void setCameraByName(const char *name, int mode);
	void destroy();
	int load(int);
	int getEntitySet(int, int, int, void *);
	bool setMeshMorph(int, int, int, double);
	EntitySet *newEntitySet(int mode, const char *pattern, const char *name, int kind, int excludeFlags);
	int fillEntitySet(EntitySet *dest, int mode, const char *pattern, int kind, int excludeFlags);
	int resetTransient();
	int showSet(EntitySet *);
	int show(Entity *, char);
	int showByName(const char *);
	int hide(Entity *);
	int loadData(const char *, char);
	bool runScript(const char *, int);
	bool resetParticles();
	int makeCurrent(int);
	int setViewport(int, int, int, int);
	void setCamera(Entity *, int);
	int findParticlesByName(const char *name);
	int findPhysicsForce(const char *);
	Entity *createObject(Vec3 *, int, const char *);
	int initLayerList();
	Layer *getLayer(const char *, int, int);
	BodyHandle *cloneBody(const char *, const char *);
	BodyHandle *createSprite(const char *, int, int, int);
	int getBodySizes(const char *, int *, int *, int *);
	BodyHandle *wrapBody(const char *);
};

class Lucifer {
public:
	char scriptPath[1024];
	char engineDllPath[256];
	int logsEnabled;
	int extraLogsEnabled;
	float targetFrameRate;
	E3d::E3dApi *api;
	ZeroComicoEngine *engine;
	int32 displayWidth;
	int32 displayHeight;
	int32 displayBitsPerPixel;
	int32 displayBytesPerPixel;
	Graphics::PixelFormat displayFormat;
	int lastCharacter;
	int showFps;
	int showPressedKeys;
	int showVersion;
	float framesPerSecond;
	int32 screenshotCounter;
	Scene *currentScene;
	int pumpMessagesFlag;

	Lucifer(ZeroComicoEngine *engine);
	int readConfig(const char *, int);
	int setProgressCounter(void *);
	int setLogFlags(int);
	void setTimeScale(float);
	int readKeyboard(void *);
	int anyKeyDown(void *);
	int getLastChar();
	int setDataRoot(void *);
	int changeDirectory(void *);
	int setQuitCallback(void *);
	int getDisplaySize(int *);
	int openDisplayFromList(int, int, int);
	int openDisplay(int, int, int, int, int);
	int closeDisplay();
	int getInterface(int);
	int pollInput(int, int, int, int, int, int);
	int pumpMessages();
	int presentDisplay();
	void beginFrame(int);
	void stepSceneTimed(int, int, int, int, int, int, int, int);
	int prepareView(void *);
	int drawScene(void *);
	int endScene();
	int drawBackPixmaps(void *);
	int drawFrontPixmaps(void *);
	int stepPhysics(void *);
	int renderFrame();
	int endFrame();
	int saveScreenshotNumbered(const char *, int);
	int setCharHook(void *);
	void writeReport(const char *);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_LUCIFER_H
