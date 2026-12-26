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
	double _x;
	double _y;

	Point2(double newX, double newY);
	Point2();
};

class Segment2 {
public:
	Point2 _start;
	Point2 _end;
	Point2 _normal;

	Segment2(Point2 *first, Point2 *second);
	Segment2(Segment2 *other);
	Segment2();
	void computeNormal();
	Point2 *pointAt(Point2 *result, double parameter);
	double length();
	double intersectParam(Segment2 *other, int *parallelFree, int *ahead, double epsilon);
	bool isFront(Point2 *point, double epsilon);
	int classifyPoint(Point2 *point, double epsilon);
	int classifySegment(Segment2 *other, double epsilon);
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
	static Vec3 *normalize(Vec3 *result, const Vec3 *source);
	static Vec3 *scale(Vec3 *result, const Vec3 *source, float factor);
	static double length(const Vec3 *vector);
	static float lengthSquared(const Vec3 *vector);
	static float dot(const Vec3 *first, const Vec3 *second);
	static Vec3 *subtract(Vec3 *result, const Vec3 *minuend, const Vec3 *subtrahend);
	static Vec3 *scale(Vec3 *result, float factor, const Vec3 *source);
	char *toString();
	Vec3 *addAssign(Vec3 *other);
	static Vec3 *add(Vec3 *result, Vec3 *first, Vec3 *second);
	static Vec3 *cross(Vec3 *result, Vec3 *first, Vec3 *second);
	static float distance(Vec3 *first, Vec3 *second);
	Vec3 *divideAssign(float divisor);
	int equals(float *other);
	float *multiplyComponents(float *factors);
	static float *divide(float *result, const float *source, float divisor);
	double length();
	float *subtract(Vec3 *result, Vec3 *other);
	float *transform(Vec3 *result, Matrix3 *matrix);
	float *cross(Vec3 *result, Vec3 *other);
	double dot(Vec3 *other);
	float *normalizeSnapped(Vec3 *result);
	float *transformByRows(Matrix3 *matrix, Vec3 *result);
};

class Matrix3 : public E3d::Matrix3 {
public:
	Vec3 *transform(Vec3 *result, const Vec3 *source);
	int fromEuler(float angleX, float angleY, float angleZ);
	int multiply(Matrix3 *first, Matrix3 *second);
	int setDiagonal(float scaleX, float scaleY, float scaleZ);
	int transposeFrom(Matrix3 *source);
	void *getIdentity(void *destination);
	float *multiplyTo(Matrix3 *destination, Matrix3 *other);
	int setIdentity();
	int fromEulerXYZ(float angleX, float angleY, float angleZ);
	int fromAxisAngleRodrigues(float axisX, float axisY, float axisZ, float angle);
};

typedef void (*EntityFrameCallback)(Entity *entity, void *userData, int frame, int frameCount);

typedef void (*EntityFilmCallback)(Entity *entity, void *userData, Entity *other, void *otherUserData, int state);

typedef void (*ChildHookCallback)(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);

struct AnimTableEntry {
	E3d::Animation *animation = nullptr;
	int32 index = 0;
	int32 frameCount = 0;
	float distance = 0.0f;
	Vec3 direction;
	Vec3 startPosition;
	Vec3 forward;
	Matrix3 startMatrix;
};

class EntityFilm;

class Entity {
public:
	E3d::Body *_dllObject;
	E3d::BodyPart *_firstChild;
	int _kind;
	uint32 _flags;
	void *_frameCallbackData;
	int _saveIndex;
	AnimTableEntry *_animTable;
	EntityFilm *_film;
	int _cutFlags;
	EntityFrameCallback _frameCallbackStart;
	EntityFrameCallback _frameCallbackStep;
	EntityFrameCallback _frameCallbackEnd;
	uint32 _lookAtFlagMask;
	LookAt *_lookAt;
	EntitySet *_entitySet;

	Entity(E3d::Body *body, EntitySet *set, ZeroComicoEngine *engine);
	void setPropertyXY(int mode, float x, float y);
	void getPositionInto(int mode, Vec3 *out);
	void setPositionFlagFirst(int mode, float x, float y, float z);
	void release();
	char *getName();
	void getVector(Vec3 *out, int mode);
	int setBodyParams(int what, float x0, float y0, float x1, float y1);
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
	int setPosition(float x, float y, float z);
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
	static char *nameOf(Entity *entity);
	int testFlag(int flag);
	int queryState(char which);
	int setVisibility(char which, int visible);
	int isLinkedTo(Entity *other);
	LookAt *createLookAt(int mask, const char *childName, const char *options);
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

private:
	ZeroComicoEngine *_engine;
};

class EntitySetNode {
public:
	Entity *_entity = nullptr;
	EntitySetNode *_prev = nullptr;
	EntitySetNode *_next = nullptr;
};

class EntitySet {
public:
	int32 _count;
	EntitySetNode *_head;
	EntitySetNode *_tail;
	char _name[32];
	int32 _liveCount;
	char _filterText[512];
	int _fillMode;
	int _iterateMode;
	const char *_patternText;
	char _token[32];
	EntitySetNode *_cursor;
	TextStream *_patternStream;

	EntitySet(const char *setName, ZeroComicoEngine *engine);
	EntitySet(ZeroComicoEngine *engine);
	~EntitySet();
	int add(Entity *entity);
	int addNoCheck(Entity *entity);
	int removeEntity(Entity *entity);
	int removeByName(const char *entityName);
	int clear();
	Entity *find(const char *entityName);
	int beginIterate(int mode, const char *pattern);
	static int hasChar(const char *text, int character);
	Entity *next();
	int appendNode(Entity *entity);
};

typedef E3d::NodeList ObjectList;

class BodyHandle {
public:
	E3d::Scene *_e3dScene;
	E3d::Mesh *_body;
	Entity *_entity;
	int32 _initialVertexCount;
	int32 _initialFaceCount;
	int32 _initialGroupCount;
	char *_name;
	int32 _vertexCount;
	int32 _faceCount;
	int32 _groupCount;
	float *_vertices;
	float *_lightAccumulators;
	uint16 *_faceVertexIndices;
	float *_faceUvs;
	E3d::Matrix3 *_rotation;
	E3d::Vec3 *_position;

	BodyHandle(E3d::Scene *scene, E3d::Mesh *mesh, Entity *owner, ZeroComicoEngine *engine);
	Entity *getEntity();
	E3d::MeshGroup *getSubMesh(int index, uint32 *firstFace, int *faceCountOut);
	uint32 setSubMesh(int index, const char *materialName, int firstFace, int faceCountIn);
	int addToScene();

private:
	ZeroComicoEngine *_engine;
};

class FlcPlayer {
public:
	static E3d::FlcPlayer *create(E3d::E3dApi *api, int flags, const char *fileName, E3d::PixelFormat *format, int width, int height, int pitch, int delay);
	static E3d::FlcPlayer *rewind(E3d::FlcPlayer *player);
	static void destroy(E3d::FlcPlayer *player);
	static void freePalette(E3d::FlcPlayer *player);
	static int nextFrame(E3d::FlcPlayer *player, uint8 *buffer);
};

class Layer {
public:
	int _kind;
	void *_object;
	int32 _bytesPerPixel;
	int _width;
	int _height;
	int _pitch;
	int _frameDelay;
	int32 _frameCountdown;
	E3d::FlcPlayer *_player;
	E3d::Font *_font;

	Layer(void *layerObject, int layerKind, ZeroComicoEngine *engine);
	void refreshSize();
	void *lock();
	int unlock();
	int setColor(int color, int overlay);
	int setTexture(E3d::FlcPlayer *newPlayer, int delay);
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

private:
	ZeroComicoEngine *_engine;
};

class Scene {
public:
	E3d::Scene *_e3dScene;
	ObjectList _shownObjects;
	ObjectList _shownBodies;
	EntitySet _entities;

	Scene(const char *sceneName, ZeroComicoEngine *engine);
	~Scene();
	Entity *findEntity(const char *entityName);
	void setCameraByName(const char *name, int mode);
	void destroy();
	int load();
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
	bool runScript(const char *text);
	bool resetParticles();
	int makeCurrent();
	int setViewport(float x0, float y0, float x1, float y1);
	void setCamera(Entity *entity);
	E3d::ParticleSystem *findParticlesByName(const char *particleName);
	E3d::Vec3 *findPhysicsForce(const char *forceName);
	Entity *createObject(E3d::Body *source, const char *prefix, const char *newName);
	static int initLayerList();
	Layer *getLayer(const char *name, int kind, Layer **slot);
	BodyHandle *cloneBody(const char *meshName, const char *spriteName);
	BodyHandle *createSprite(const char *name, int vertices, int triangles, int groups);
	int getBodySizes(const char *meshName, int *vertices, int *triangles, int *groups);
	BodyHandle *wrapBody(const char *meshName);

private:
	ZeroComicoEngine *_engine;
};

struct LayerListNode {
	char name[32];
	LayerListNode *prev = nullptr;
	LayerListNode *next = nullptr;
	Layer *layer = nullptr;
	Layer **slot = nullptr;
};

class Lucifer {
public:
	char _scriptPath[1024];
	char _engineDllPath[256];
	float _targetFrameRate;
	E3d::E3dApi *_api;
	ZeroComicoEngine *_engine;
	int _luciferVerboseLogFlag;
	int _luciferLogsEnabled;
	LayerListNode *_layerListHead;
	LayerListNode *_layerListTail;
	int32 _layerListCount;
	const char *_startScriptText;
	char _engineVersionText[256];
	E3d::DeviceRecord *_displayDeviceList;
	int _displayDeviceCount;
	E3d::DisplayBase *_displayObject;
	E3d::RenderInterfaceBase *_renderContext;
	int _displayOpened;
	int _enabled3D;
	float _timeScale;
	float _lastRunningTimeScale;
	uint8 *_keyboardState;
	void (*_debugKeyCallback)();
	int32 _displayWidth;
	int32 _displayHeight;
	int32 _displayPitch;
	int32 _displayBytesPerPixel;
	E3d::PixelFormat _displayFormat;
	int _lastCharacter;
	int _showFps;
	int _showPressedKeys;
	int _showVersion;
	float _framesPerSecond;
	int32 _screenshotCounter;
	Scene *_currentScene;
	E3d::Camera *_currentSceneCameraBody;
	Entity *_currentSceneCameraEntity;
	int _pumpEventsFlag;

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
	int openDisplayFromList(int deviceIndex, int modeIndex);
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
