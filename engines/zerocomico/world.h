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

#ifndef ZEROCOMICO_WORLD_H
#define ZEROCOMICO_WORLD_H

#include "common/list.h"
#include "common/scummsys.h"
#include "common/stream.h"

#include "zerocomico/audio_film.h"
#include "zerocomico/interface.h"
#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace ZeroComico {

class AnimSet;
class Character;
class FightArbiter;
class FighterAux;
class PathGraph;
class Room;
class TextStream;
class VisibleNode;
class World;

typedef PathGraph WalkMap;

struct PathEdge {
	int target;
	double cost;
};

typedef Common::List<PathEdge> PathEdgeList;

class Polygon : public NamedNode {
public:
	float *points;
	int32 pointCount;

	Polygon(const char *);
	int parse(TextStream *);
	int containsXZ(float, float, float);
};

class Shape : public NamedNode {
public:
	Vec3 a;
	Vec3 b;
	int type;
	int unk48;
	uint8 unk4C[64];

	Shape(const char *);
	int parse(const char *, int);
	static Shape *createReversedPortal(Shape *);
};

class RoomShape {
public:
	Polygon2 outline;
	Polygon2List holes;

	RoomShape();
	~RoomShape();
	void clear();
	static Common::SeekableReadStream *readText(Common::SeekableReadStream *, RoomShape *);
};

class BspNode {
public:
	int id;
	int *indices;
	int32 indexCount;
	int edgeIndex;
	BspNode *front;
	BspNode *back;
	BspNode *parent;

	BspNode(int);
	~BspNode();
	int appendIndex(int);
	void freeIndexList();
};

class BspGeometry {
public:
	void *points;
	int32 pointCount;
	void *edges;
	int32 edgeCount;
	void *polygons;
	int32 polygonCount;
	BspNode *root;

	BspGeometry();
	void freeArrays();
	int destroy();
};

class BspEdge {
public:
	int first;
	int second;

	BspEdge();
};

class BspPolygon {
public:
	int id;
	int unk4;
	int unk8;

	~BspPolygon();
	void reset();
};

class BspNodeRef {
public:
	BspNode *node;

	BspNodeRef(BspNode *);
	uint32 *copyFrom(uint32 *);
	int getEdge();
	int getIndices(uint32 *);
	int getFront(int);
	int getBack(int);
	int isNull();
	int isNotNull();
	void *setToParent(BspNode *);
	int getRegion();
	void *moveToFront();
	void *moveToBack();
};

class Bsp {
public:
	void *points;
	int32 pointCount;
	void *edges;
	int32 edgeCount;
	void *polygons;
	int32 polygonCount;
	BspNode *root;
	RoomShape outline;
	uint8 unk2C[48];

	Bsp();
	~Bsp();
	int pointStateAtNode(BspNode *, Point2 *, double);
	static int copyLastWallEdge(Segment2 *);
	static void setLastWallEdge(float, float, float, float);
	int classifySegmentAtNode(BspNode *, Segment2 *, double);
	void *clear();
	int containsPoint(Point2 *point, double eps);
	int classify(Segment2 *, double);
	int findRegion(Point2 *, double);
	static Common::SeekableReadStream *load(Common::SeekableReadStream *, Bsp *);
	static BspNode *loadNode(Common::SeekableReadStream *);
	int isInsideOrOn(Segment2 *);
};

class PathNode {
public:
	PathEdgeList edges;
	Point2 position;
	double cost;
	int parent;
	int unk36;
	double heuristic;
	double total;

	PathNode();
	~PathNode();
};

class RegionNodes {
public:
	int *indices;
	int32 indexCount;
	VisibleNode *visible;
	int32 visibleCount;

	RegionNodes();
	~RegionNodes();
};

class VisibleNode {
public:
	int node;
	double fraction;

	VisibleNode();
};

class PathGraph {
public:
	Bsp bsp;
	int32 nodeCount;
	int32 supportCount;
	PathNode *nodes;
	RegionNodes *support;

	PathGraph();
	~PathGraph();
	static void nearestWallHit(WalkMap *walkMap, Segment2 segment, float limit);
	void *getOutline();
	static int containsPoint(WalkMap *map, Vec3 point);
	void *clear();
	double heuristic(int, int);
	int initSearch(int, int);
	int pickOpenNode();
	void relax(int, int);
	int search(int, int);
	int buildPath(int, int, int);
	int clipToOutline(Segment2 *);
	int findPath(Point2 *, Point2 *, void *);
	static Common::SeekableReadStream *load(Common::SeekableReadStream *, PathGraph *);
};

class SpotCamera {
public:
	int unk00;
	Vec3 unk04;
	Vec3 unk10;
	Vec3 unk1C;
	Vec3 unk28;
	int unk34;
	int unk38;
	PathGraph pathGraph;
	uint8 unkA8[16];
	uint8 unk00B8[6000];
	int unk1828;
	Vec3 unk182C;
	int unk1838;
	int unk183C;

	SpotCamera();
	int loadMap(const char *, int, int, int);
	int setPositions(int, int, int);
	void *computeClippedMove(void *, int, int, int, int, int, int);
};

struct CandleFxRecord {
	int mode;
	Vec3 position;
	Vec3 unk10;

	CandleFxRecord();
};

class GameObject : public NamedNode {
public:
	Entity *entity;
	Entity *entity2;
	uint32 flags;
	uint32 flagsInitial;
	int takeKind;
	float operateRange;
	Polygon *polygon;
	float range;
	Shape *rangeShape;
	Vec3 unk50;
	GameObject *nextActive;
	ScriptCode examineCode;
	ScriptCode operateCode;
	ScriptCode inCode;
	ScriptCode outCode;
	ScriptCode runCode;
	Vec3 unk128;
	Character *owner;
	TextTable examineText;
	int unk1EC;
	FighterAux *fighterAux;
	int examineAnim;
	int state;
	uint8 unk01FC[44];
	Vec3 size;
	int unk234;
	char roomScope[64];

	GameObject(char *);
	~GameObject();
	int parseText(Character *, const char *);
	int parse(Character *, const char *, int);
	void centerRadius(float *, float *);
	int flagsMatch(const char *);
	int setInside(int);
	int testPoint(float, float, float);
};

class Portal : public NamedNode {
public:
	EntitySet *set;
	char targetRoomName[32];
	Room *targetRoom;
	char shapeName[32];
	int crossed;
	int unk78;
	Vec3 pointA;
	Vec3 pointB;

	Portal(char *);
	~Portal();
	int isVisibleFrom(float, float, float, float, float, float, float);
};

class Door : public NamedNode {
public:
	EntitySet *entitiesA;
	EntitySet *entitiesB;
	char text[32];

	Door(const char *name);
	~Door();
	static void createDoorSet();
	static void destroyDoorSet();
	static float *alignDoorOpen(int, int, int, int, int);
	static float *alignDoorSwing(int, int, int, int, int);
	static ScriptInstruction *runOpenDoor(ScriptInstruction *instr, int, int, int);
	static void constructTarget();
	static int toLowerAscii(int);
};

struct DoorParameters {
	float actAngle[4];
	float changeAngle[4];
	float ddx[4];
	float ddz[4];
	float dda[4];
	float asa;
	float ddaa[4];
	float dds01[4];
	float dds02[4];

	DoorParameters();
};

struct DoorSequenceState {
	DoorParameters parameters;
	int state;
	int isDouble;
	int side;
	int sideLetter;
	int32 baseNameLength;
	int timeFrozen;
	float openSign;
	Entity *entity1;
	Entity *entity2;
	Entity *backdoorA;
	Entity *backdoorB;
	Entity *positionEntity;
	AnimSet *animSet;
	EntitySet *createdSet;
	Vec3 targetVector;
	Matrix3 rotation;
	Matrix3 rotation2;
	char name[256];
	char dirEntityName[256];
	char backdoorNameBuffer[256];
};

class Room : public NamedNode {
public:
	int unk2C;
	NamedList portals;
	NamedList unk44;
	EntitySet *backgroundSet;
	EntitySet *objectSet;
	Entity *cameraEntity;
	Entity *spotCameraEntity;
	EntitySet *dynamicLightSet;
	EnvSoundSet soundSet;
	char hint[1024];
	ScriptCode code;
	char prefix[32];
	char cameraMapName[32];
	char mapNames[8][32];
	int32 mapCount;
	PathGraph maps[8];
	PathGraph *currentMap;
	RoomShape unk1020;
	SpotCamera spotCamera;

	Room(const char *);
	~Room();
	void release();
	int parse(World *, TextStream *);
	int finishLoad();
	void freePortalList();
	static void clipToOutlineNearest(void *, Segment2 *);
};

class World {
public:
	char mainPlaceName[32];
	char sceneName[32];
	Scene *scene;
	NamedList rooms;
	NamedList characters;
	NamedList variables;
	NamedList arrays;
	NamedList polygons;
	NamedList shapes;
	NamedList unkBC;
	NamedList genericArrays;
	int32 labialInfoCount;
	uint8 labialInfo[2944];
	int32 morphInfoCount;
	uint8 morphInfo[2816];
	void *defaultLabialSequence[16];
	void *defaultMorphSequence[16];
	uint8 overrideSubObjects[3072];
	Character *mainCharacter;
	Room *currentRoom;
	EntitySet *candleLightSet;
	EntitySet *candleSpriteSet;
	EntitySet *savedStateEntities;
	EntitySet *unk2400;
	EntitySet *unk2404;
	EntitySet *specialEntitySet;
	char startPlaceName[32];
	char startPlaceEntityName[32];
	Shape *startPlaceShape;
	int currentCameraMode;
	int currentCameraModeArg;
	Entity *currentCameraEntity;
	int cameraModeBeforeDialog;
	Entity *firstPersonCamera;
	Entity *spotCamera;
	Entity *navigatorCamera;
	Entity *aroundCamera;
	Entity *topCamera;
	Entity *flyCamera;
	Entity *dialogCameraEntity;
	Entity *pendingCameraBody;
	EntitySet *otherEntities;
	FightArbiter *fightArbiter;
	int attractTimeout;
	float shadowMaxIntensity;
	float shadowMinIntensity;
	float portalRange;
	int showInfo;
	NamedList doors;
	NamedList images;
	void *shownFixedImage;
	int unk24C8;
	int unk24CC;
	char unk24D0[32];
	ScriptCode startupCode;
	ScriptCode runtimeCode;
	ScriptCode beginTimeCode;
	ScriptCode unk2568;
	ScriptCode shortcutCode[5];
	int unk2658[5];
	int unk266C[5];
	float navigatorSpeed;
	float aroundDistance;
	float navigatorStep;
	float navigatorYaw;
	float navigatorPitch;
	Entity *dialogCameraFirst;
	Entity *dialogCameraSecond;
	GameImage *showImage;
	GameImage *cdWarningImage;
	GameImage *progressBarImage;
	MenuInterface *menuInterface;
	int cameraChangedFlag;
	TextTable textTable;
	int disableChangeOfWeapon;
	int disableCollision;
	int appliedShadowQuality;
	int appliedShadowType;
	int appliedShadowFlags;
	int appliedMaxShadows;
	int32 shadowTableCount;
	int lightsOnTopArg5;
	int lightsOnTopArg6;

	World();
	~World();
	int setupShadowMaterials();
	int setShadowQuality(int, int);
	int reapplyShadowQuality();
	int applyShadowQuality(int, int, int *, int *);
	int setShadowType(int, int);
	int prepareShadowMapping();
	void *updateLightsOnTop(int, int, int, int, int, int);
	int addPortalLightsToRoomSets();
	int clearAnimSetEntityFlags();
	void stopAllSay();
	static void updateCandleFx(Entity *entity, CandleFxRecord *record);
	int parseUniversal(const char *, int);
	int clear();
	Room *findRoom(const char *);
	int enterRoomByName(const char *, int);
	int enterRoom(Room *, int);
	void *updateNavigatorCamera(int);
	void *updateAroundCamera(int);
	int applyCameraMode(int);
	int updateCamera(Character *, int);
	int runFrameScripts();
	int runInitialScripts();
	int loadImageData(const char *, char *);
	int selectInterface(char *);
	int clearInterfaceSelection();
	int loadSceneFile(const char *, const char *);
	int createLabialMaterials();
	int bindInterfaceSpans();
	Character *findCharacter(const char *);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_WORLD_H
