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

#include "zerocomico/e3d/material.h"
#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/scene.h"

namespace ZeroComico {

namespace E3d {
class Animation;
class Body;
class BodyPart;
class Camera;
class DisplayBase;
class E3dApi;
class Force;
class Mesh;
class ParticleSystem;
class RenderInterfaceBase;
class SensorSet;
struct DeviceRecord;
struct MeshGroup;
struct StepCallbacks;
}

class Entity;
class EntitySet;
class ZeroComicoEngine;
class LookAt;
class Matrix3;
class Point2;
class TextStream;
class TextStreamContext;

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

class WordReader {
public:
	static bool readWord(Common::SeekableReadStream *stream, char *buffer, int32 capacity);
	static bool readInt(Common::SeekableReadStream *stream, int *value);
	static bool readDouble(Common::SeekableReadStream *stream, double *value);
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
	void *getIdentity(void *destination);
	float *multiplyTo(Matrix3 *, Matrix3 *);
	int setIdentity();
	int fromEulerXYZ(float, float, float);
	int fromAxisAngleRodrigues(float, float, float, float);
};

typedef void (*EntityFrameCallback)(Entity *entity, void *userData, int frame, int frameCount);

typedef void (*EntityFilmCallback)(Entity *entity, void *userData, Entity *other, void *otherUserData, int state);

typedef void (*ChildHookCallback)(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);

struct AnimTableEntry {
	E3d::Animation *animation;
	int32 index;
	int32 frameCount;
	float distance;
	Vec3 direction;
	Vec3 startPosition;
	Vec3 forward;
	Matrix3 startMatrix;
};

class EntityFilm;

class Entity {
public:
	E3d::Body *dllObject;
	E3d::BodyPart *firstChild;
	int kind;
	uint32 flags;
	void *frameCallbackData;
	int saveIndex;
	AnimTableEntry *animTable;
	EntityFilm *film;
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

	Entity(E3d::Body *body, EntitySet *set);
	void setPropertyXY(int mode, float x, float y);
	void getPositionInto(int mode, Vec3 *out);
	void setPositionFlagFirst(int mode, float x, float y, float z);
	void release();
	char *getName();
	void getVector(Vec3 *out, int mode);
	int setBodyParams(int what, float x0, float y0, float x1, float y1, int unused5, int unused6, int unused7);
	void setVectorRaw(float x, float y, float z, int mode);
	void setVector(Vec3 *vector, int mode);
	void setScaledVector(Vec3 *vector);
	void rotate(int mode, float x, float y, float z, float angle);
	void setMatrix(int mode, Matrix3 *matrix);
	void rotateByVector(int mode, Vec3 *axis, float angle);
	void getForwardVector(Vec3 *out);
	void getMatrix(Matrix3 *out);
	void getChildVector(const char *childName, Vec3 *out);
	int setChildFlags(const char *childName, int16 which, int enable);
	int setPosition(float x, float y, float z, int unused);
	void getPosition(Vec3 *out);
	int getCurrentAnimIndex();
	int getAnimPosition(int *out);
	int playAnimByName(const char *animName, int enable);
	int playAnim(int index, int enable);
	int getAnimStatus();
	int setStateFlag(int which, int enable);
	int findAnimIndex(const char *animName);
	int findSequenceIndex(const char *sequenceName);
	int playSequence(int index, float *blend);
	int startPathAnim(int index, float *points, int count);
	int getAnimCount();
	AnimTableEntry *buildAnimTable(AnimTableEntry *table, const char **names, int count);
	void setFlag(int flag, int enable);
	static char *nameOf(int unused1, Entity *entity, int unused2);
	int testFlag(int flag);
	int queryState(char which);
	int setVisibility(char which, int visible);
	int isLinkedTo(Entity *other);
	LookAt *createLookAt(int mask, const char *childName, const char *options, int unused);
	static void dispatchFrameCallbacks(E3d::Body *body, int time, int frames);
	void setFrameCallbacks(int which, EntityFrameCallback callback, void *userData);
	static void childHookCallback(E3d::BodyPart *part, int time, int frames);
	void setChildHook(const char *childName, ChildHookCallback hook, void *userData);
	void clearChildHooks();
	int linkBody(Entity *child, const char *partName);
	int attachChild(Entity *child, const char *childPartName, const char *partName);
	int reparentChild(Entity *child, const char *childPartName, const char *partName);
	int unlinkBody();
	E3d::Mesh *getChildPayload(const char *childName);
	EntityFilm *findFilm(const char *name);
	EntityFilm *attachFilm(const char *name, EntityFilmCallback callback, void *userData);
	int advanceAnimation(int ticks);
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

typedef E3d::NodeList ObjectList;

class BodyHandle {
public:
	E3d::Scene *e3dScene;
	E3d::Mesh *body;
	Entity *entity;
	int32 initialVertexCount;
	int32 initialFaceCount;
	int32 initialGroupCount;
	char *name;
	int32 vertexCount;
	int32 faceCount;
	int32 groupCount;
	float *vertices;
	float *lightAccumulators;
	uint16 *faceVertexIndices;
	float *faceUvs;
	E3d::Matrix3 *rotation;
	E3d::Vec3 *position;

	BodyHandle(E3d::Scene *scene, E3d::Mesh *mesh, Entity *owner);
	Entity *getEntity();
	E3d::MeshGroup *getSubMesh(int index, uint32 *firstFace, int *faceCountOut);
	uint32 setSubMesh(int index, const char *materialName, int firstFace, int faceCountIn);
	int addToScene();
};

class FlcPlayer {
public:
	static E3d::FlcPlayer *create(int flags, const char *fileName, E3d::PixelFormat *format, int width, int height, int pitch, int delay);
	static E3d::FlcPlayer *rewind(E3d::FlcPlayer *player);
	static void destroy(E3d::FlcPlayer *player);
	static void freePalette(E3d::FlcPlayer *player);
	static int nextFrame(E3d::FlcPlayer *player, uint8 *buffer);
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
	E3d::FlcPlayer *player;
	E3d::Font *font;

	Layer(void *object, int kind);
	void refreshSize();
	void *lock();
	int unlock();
	int setColor(int color, int overlay);
	int setTexture(E3d::FlcPlayer *newPlayer, int unused, int delay);
	int refresh();
	E3d::FlcPlayer *loadTexture(const char *fileName, int loop, int delay);
	int tick();
	int savePixmap(const char *fileName);
	int loadPixmap(const char *fileName);
	void copyFrom(Layer *source);
	int setState(int which, int value);
	bool setFont(const char *fontName, float scaleX, float scaleY);
	int fillRect(float x0, float y0, float x1, float y1);
	int draw();
	static double printfColored(Layer *layer, float x, float y, int color, const char *format, ...);
	static void printfAt(Layer *layer, float *x, float *y, const char *format, ...);
	void setOrigin(float x, float y);
	void setRect(char style, float x0, float y0, float x1, float y1);
};

class Scene {
public:
	E3d::Scene *e3dScene;
	ObjectList shownObjects;
	ObjectList shownBodies;
	EntitySet entities;

	Scene(const char *name);
	~Scene();
	Entity *findEntity(const char *entityName);
	void setCameraByName(const char *name, int mode);
	void destroy();
	int load(int unused);
	Entity *getEntitySet(const char *pattern, int kind, int excludeFlags, EntitySet **result);
	bool setMeshMorph(E3d::Mesh *mesh, E3d::Mesh *partnerA, E3d::Mesh *partnerB, double weight);
	EntitySet *newEntitySet(int mode, const char *pattern, const char *name, int kind, int excludeFlags);
	int fillEntitySet(EntitySet *dest, int mode, const char *pattern, int kind, int excludeFlags);
	int resetTransient();
	int showSet(EntitySet *set);
	int show(Entity *entity, char alreadyShown);
	int showByName(const char *meshName);
	int hide(Entity *entity);
	int loadData(const char *path, char skipMask);
	bool runScript(const char *text, int unused);
	bool resetParticles();
	int makeCurrent(int unused);
	int setViewport(float x0, float y0, float x1, float y1);
	void setCamera(Entity *entity, int unused);
	E3d::ParticleSystem *findParticlesByName(const char *particleName);
	E3d::Vec3 *findPhysicsForce(const char *forceName);
	Entity *createObject(E3d::Body *source, const char *prefix, const char *newName);
	static int initLayerList();
	Layer *getLayer(const char *name, int kind, Layer **slot);
	BodyHandle *cloneBody(const char *meshName, const char *spriteName);
	BodyHandle *createSprite(const char *name, int vertices, int triangles, int groups);
	int getBodySizes(const char *meshName, int *vertices, int *triangles, int *groups);
	BodyHandle *wrapBody(const char *meshName);
};

struct LayerListNode {
	char name[32];
	int unk20;
	LayerListNode *prev;
	LayerListNode *next;
	Layer *layer;
	Layer **slot;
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
	int luciferVerboseLogFlag;
	int luciferLogsEnabled;
	LayerListNode *layerListHead;
	LayerListNode *layerListTail;
	int32 layerListCount;
	int layerListUnused;
	void *layerListSortedArray;
	const char *startScriptText;
	char engineVersionText[256];
	E3d::DeviceRecord *displayDeviceList;
	int displayDeviceCount;
	E3d::DisplayBase *displayObject;
	E3d::RenderInterfaceBase *renderContext;
	int displayOpened;
	int enabled3D;
	float timeScale;
	float lastRunningTimeScale;
	uint8 *keyboardState;
	void (*debugKeyCallback)();
	int32 displayWidth;
	int32 displayHeight;
	int32 displayPitch;
	int32 displayBytesPerPixel;
	E3d::PixelFormat displayFormat;
	int lastCharacter;
	int showFps;
	int showPressedKeys;
	int showVersion;
	float framesPerSecond;
	int32 screenshotCounter;
	Scene *currentScene;
	E3d::Camera *currentSceneCameraBody;
	Entity *currentSceneCameraEntity;
	int pumpEventsFlag;

	Lucifer(ZeroComicoEngine *engine);
	int loadEngine();
	int readConfig(const char *text, int fromMemory);
	int setProgressCounter(int *counter);
	int setLogFlags(int flags);
	void setTimeScale(float scale);
	int readKeyboard(uint8 *buffer);
	int anyKeyDown(uint8 *buffer);
	int getLastChar();
	int setDataRoot(const char *path);
	int changeDirectory(const char *path);
	int setQuitCallback(void (*callback)());
	E3d::DeviceRecord *getDisplaySize(int *count);
	int openDisplayFromList(int deviceIndex, int modeIndex, int unused);
	int openDisplay(int deviceIndex, int width, int height, int bits);
	int resizeDisplay(int width, int height);
	int closeDisplay();
	int pollInput(int *lastCharCode, int *lastKeyCode, int *mouseX, int *mouseY, int *buttonLeft, int *buttonRight);
	int pumpEvents();
	int presentDisplay();
	void beginFrame(int timeFrozen);
	void stepSceneTimed(E3d::StepCallback callback0, int argument0, E3d::StepCallback callback1, int argument1, E3d::StepCallback callback2, int argument2, E3d::StepCallback callback3, int argument3);
	int prepareView(Scene *scene);
	int drawScene(Scene *scene);
	int endScene();
	int drawBackPixmaps(Scene *scene);
	int drawFrontPixmaps(Scene *scene);
	int stepPhysics(Scene *scene);
	int renderFrame();
	int endFrame();
	int saveScreenshotNumbered(const char *name, int number);
	int setCharHook(void (*hook)(int *character));
	void writeReport(const char *path);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_LUCIFER_H
