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

#ifndef ZEROCOMICO_E3D_SCENE_H
#define ZEROCOMICO_E3D_SCENE_H

#include "common/scummsys.h"

#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/system.h"
#include "zerocomico/e3d/tokenizer.h"

namespace ZeroComico {
namespace E3d {

class E3dApi;
class Scene;
class Mesh;
class Camera;
class Light;
class Body;
class BodyPart;
class SensorSet;
class ParticleSystem;
class PhysicsEnv;
class Material;
class Pixmap;
class Property;
class RenderInterfaceBase;
class ListIterator;
class ListPoolRegistry;

enum ObjectTag {
	kTagMaterial = (int)0xF000AABB,
	kTagCamera = (int)0xF001AABB,
	kTagLight = (int)0xF002AABB,
	kTagMesh = (int)0xF003AABB,
	kTagBody = (int)0xF044AABB,
	kTagSensorSet = (int)0xF008AABB,
	kTagPixmap = (int)0xF009AABB,
	kTagDummyPart = (int)0xF005AABB,
	kTagTargetPart = (int)0xF006AABB,
	kTagParticleSystem = (int)0xF503AABB
};

enum ListKind {
	kListString = 1,
	kListStringNoCase = 2,
	kListInt = 3,
	kListUInt = 4,
	kListFloat = 5,
	kListCallback = 6
};

typedef void (*StepCallback)(int arg);
typedef bool (*ScriptWordCallback)(Scene *scene, Tokenizer *tokenizer, char *word);
typedef bool (*WildcardCompareFn)(char *text, char *pattern);
typedef int (*ListCompareFn)(void *a, void *b);
typedef void (*ListSortFn)(void **table, int low, int high);
typedef void *(*ListFindFn)(void *node, void *key);

class ByteStack {
public:
	int32 limit;
	int32 capacity;
	uint8 *data;
	int32 top;
	int32 growStep;

	char push(uint8 value);
	char pop();
	char reserve(int32 count);
	void init();
	void free();
};

class ListNode {
public:
	void *key;
	void *value;
	ListNode *prev;
	ListNode *next;

	void init();
	static char *getName(void *item, int kind);

	int32 keyInt() const;
	uint32 keyUInt() const;
	float keyFloat() const;
	const char *keyString() const;
	ListCompareFn keyCallback() const;
	void setKeyInt(int32 number);
};

class ListPool {
public:
	ListNode node;
	ListNode *nodeBuffer;
	int32 nodeCapacity;
	ByteStack stack;

	void *takeNode();
	bool allocNodes(int32 count);
};

class List {
public:
	uint32 flags;
	int32 count;
	int32 indexCapacity;
	int32 searchIndex;
	ListNode *head;
	ListNode *tail;
	void **indexTable;
	ListPoolRegistry *pools;

	List(bool pooled = false, ListPoolRegistry *poolRegistry = nullptr);
	~List();

	void *newNode(void *key, void *value);
	void freeNode(void *node);
	void *append(void *data, int flag);
	void *getAt(int index);
	void insertAfter(void *anchor, void *inserted);
	void insertBefore(void *anchor, void *inserted);
	int unlinkNode(void *node);
	void *find(const void *key, int kind);
	bool sort(int kind);
	void relinkFromTable();
	void resetHeader();
	void clear(bool freeData);
	void *appendCopy(List *source, int sortKind, const char *pattern, bool caseSensitive, int direction);
	bool buildPointerTable();

	static void sortByInt(void **table, int low, int high);
	static void *searchByInt(void *key, void **table, int low, int high, int *foundIndex);
	static void *findByInt(void *node, void *key);
	static void sortByUInt(void **table, int low, int high);
	static void *searchByUInt(void *key, void **table, int low, int high, int *foundIndex);
	static void *findByUInt(void *node, void *key);
	static void sortByFloat(void **table, int low, int high);
	static void *searchByFloat(void *key, void **table, int low, int high, int *foundIndex);
	static void *findByFloat(void *node, void *key);
	static void sortByCallback(void **table, int low, int high);
	static void *searchByCallback(void *key, void **table, int low, int high, int *foundIndex);
	static void *findByCallback(void *node, void *key);
	static void sortByString(void **table, int low, int high);
	static void *searchByString(void *key, void **table, int low, int high, int *foundIndex);
	static void *findByString(void *node, void *key);
	static void sortByStringNoCase(void **table, int low, int high);
	static void *searchByStringNoCase(void *key, void **table, int low, int high, int *foundIndex);
	static void *findByStringNoCase(void *node, void *key);
};

typedef void **(ListIterator::*ListIteratorStepFn)();

class ListIterator {
public:
	List *list;
	ListNode *node;
	int32 index;
	int32 step;
	const char *pattern;
	bool valid;
	ListIteratorStepFn nextFunc;
	WildcardCompareFn compareFunc;

	int init(int sortKind, const char *patternText, bool caseSensitive, int direction);
	void initFrom(ListNode *start, const char *patternText, bool caseSensitive, int direction);
	void **nextLinked();
	void **nextIndexed();
	void **prevLinked();
	void **prevIndexed();
};

class ListPoolRegistry {
public:
	List pools;
	ListPool *current;
};

class ObjectNode {
public:
	char name[32];
	int tag;
	ObjectNode *prevLink;
	ObjectNode *nextLink;
	E3dApi *api;

	virtual ~ObjectNode() {}
};

struct SceneNameBuffers {
	char prefixed[256];
	char prefix[256];
	char clone[256];
};

struct ObjectList {
	int32 count;
	int32 indexCapacity;
	ObjectNode *head;
	ObjectNode *tail;
	ObjectNode **indexTable;

	void init();
	void append(ObjectNode *node);
	void unlinkNode(ObjectNode *node);
	ObjectNode *getAt(int index);
	ObjectNode *findByName(const char *objectName);
	int buildIndex();
	void release();
};

struct NodeListEntry {
	void *item;
	NodeListEntry *next;
};

class NodeList {
public:
	int32 count;
	int32 capacity;
	int32 used;
	NodeListEntry *head;
	NodeListEntry *tail;
	NodeListEntry *storage;
	Tokenizer tokenizer;
	const char *matchWildcard;
	NodeListEntry *matchEntry;
	char matchPattern[256];

	NodeList();
	~NodeList();

	void clear();
	int reserve(int32 entryCount);
	int linkNode(NodeListEntry *entry);
	void addAll(NodeList *other);
	int addUnique(void *item);
	void *find(void *item);
	int reset();
	int sort(int mode, int (*compare)(const void *, const void *));
	static int compareByName(int mode, void **a, void **b);
	static void sortPointers(void **base, int32 count, int mode, int (*compare)(const void *, const void *));
	int fillFromSet(void *set, int mode);
	int copyFrom(NodeList *source);
	void *findByName(const char *name, int mode);
	int fillByPattern(NodeList *source, const char *pattern, int mode);
	int beginMatch(const char *pattern, int mode);
	void *nextMatch(int mode);
};

class DynArray {
public:
	int32 size;
	int32 capacity;
	void *data;

	void free();
};

class DynArrayB {
public:
	int32 size;
	int32 capacity;
	void *data;

	void free();
};

class ScenePath : public ObjectNode {
public:
	char path[256];
	int index;

	ScenePath(const char *pathText, int pathIndex);
};

class Scene : public ObjectNode {
public:
	uint32 flags;
	int currentPass;
	ObjectList meshes;
	ObjectList cameras;
	ObjectList lights;
	ObjectList bodies;
	ObjectList sensorSets;
	ObjectList particleSystems;
	ScenePath *currentPath;
	ObjectList paths;
	ObjectList objectList196;
	ObjectList renderInterfaces;
	NodeList meshesSorted;
	NodeList meshesDrawCopy;
	NodeList meshesAll;
	NodeList bodiesAll;
	NodeList nodeList636;
	NodeList *activeMeshList;
	NodeList *activeBodyList;
	FrameStats stats;
	float fpsEstimate;
	int32 unk0348[5];
	RenderInterfaceBase *selectedRenderInterface;
	RenderInterfaceBase *mainRenderInterface;
	RenderInterfaceBase *shadowRenderInterface;
	RenderInterfaceBase *extraRenderInterface;
	uint32 defaultMeshFlags;
	uint32 defaultBodyFlags;
	uint32 defaultMaterialFlags;
	uint32 materialFlagsOr;
	uint32 defaultSensorSetFlags;
	uint32 materialFlagsMask;
	uint32 defaultCameraFlags;
	uint32 defaultLightFlags;
	uint32 defaultParticleFlags;
	int defaultBodyValue;
	int32 unk0394[2];
	char namePrefix[16];
	char nameSubPrefix[16];
	float tickAccumulator;
	int32 sortedTriangleCount;
	int32 totalFaceCount;
	int32 deferredGroupCount;
	void *triangleBuffer;
	void *sortedTriangleBuffer;
	void *deferredGroupBuffer;
	Material *shadowMaterial;
	int shadowMaterialIndex;
	PhysicsEnv *physicsEnv;
	Color4 masterColor;
	Color4 masterColorFrom;
	Color4 masterColorTo;
	float fadeFactor;
	float fadeStep;
	List links;
	List backPixmaps;
	List frontPixmaps;
	List blockList1136;
	int32 unk048C;

	Scene(E3dApi *owner);
	Scene(E3dApi *owner, RenderInterfaceBase *renderInterface);
	~Scene();

	int initStruct(RenderInterfaceBase *renderInterface);
	Mesh *getMesh(int index);
	Mesh *findMesh(const char *objectName);
	void removeMesh(Mesh *mesh);
	Camera *getCamera(int index);
	Camera *findCamera(const char *objectName);
	void removeCamera(Camera *camera);
	Light *getLight(int index);
	Light *findLight(const char *objectName);
	void removeLight(Light *light);
	Body *getBody(int index);
	Body *findBody(const char *objectName);
	void removeBody(Body *body);
	SensorSet *getSensorSet(int index);
	SensorSet *findSensorSet(const char *objectName);
	ParticleSystem *getParticles(int index);
	ParticleSystem *findParticles(const char *objectName);
	Mesh *pick(float x, float y, int mode, int *result);
	static int compareMeshDepth(const void *a, const void *b);
	RenderInterfaceBase *getRenderInterface(int index);
	void *setRenderInterface(uint32 slot, RenderInterfaceBase *renderInterface);
	static int namePrefixTag(const char *text);
	Mesh *createMesh(const char *objectName);
	Camera *createCamera(const char *objectName);
	Light *createLight(const char *objectName);
	Body *createBody(const char *objectName);
	SensorSet *createSensorSet(const char *objectName);
	ParticleSystem *createParticles(const char *objectName);
	Material *createMaterial(const char *objectName);
	Material *findMaterial(const char *objectName);
	Material *getMaterial(int index);
	int *addMaterial(Material *material);
	Pixmap *createPixmap(const char *objectName, int type);
	Pixmap *findPixmap(const char *objectName);
	Pixmap *getPixmap(int index);
	int *addPixmap(Pixmap *pixmap);
	ScenePath *addPath(char *directory);
	ScenePath *findPath(char *directory);
	int getCurrentPath(char *buffer, int pathIndex);
	int preparePaths();
	int loadBinary(const char *fileName, int magic);
	char *prefixName(char *objectName);
	static const char *afterUnderscore(const char *text);
	static const char *getNamePrefix(E3dApi *owner, const char *text);
	static char *makeCloneName(E3dApi *owner, const char *text, const char *clonePrefix);
	static int parseFormatted(Scene *scene, const char *format, ...);
	int parseScript(const char *text, int fromText, ScriptWordCallback callback);
	char *loadChunks(void *data, const char *fileName);
	int prepareRenderInterfaceByIndex(int index);
	int prepareRenderInterface(RenderInterfaceBase *renderInterface);
	int animate(float time, int tick);
	int step(float time, StepCallback callback0, int arg0, StepCallback callback1, int arg1, StepCallback callback2, int arg2, StepCallback callback3, int arg3);
	int prepareView(Camera *camera, int pass);
	int renderPass(RenderInterfaceBase *renderInterface, int pass);
	int drawBackPixmaps();
	int drawFrontPixmaps();
	int setViewport(float width, float height, float x0, float y0, float x1, float y1);
	static void pushViewport(E3dApi *owner, float width, float height, float x0, float y0, float x1, float y1);
	static void popViewport(E3dApi *owner);
	BodyPart *bindObject(Body *owner, char *objectName, char *partName);
	int prepareObjects(RenderInterfaceBase *renderInterface);
	int setupRenderInterface(RenderInterfaceBase *renderInterface);
	int prepare();
	void setMeshDrawList(NodeList *list);
	static void destroy(Scene *scene);
	static Scene *create(E3dApi *owner, const char *sceneName, RenderInterfaceBase *renderInterface);
	static int destroyAll(E3dApi *owner);
	int clear();
	void destroyRenderObjects();
	void destroyObjectLists();
	int rebuildMeshLists();
	int rebuildBodyList();
	Body *cloneBody(Body *source, char *newName, char *clonePrefix, Body *target);
	Property *findProperty(const char *propertyName);
	void initProperties();
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
