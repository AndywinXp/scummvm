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
	Vec3 *points;
	int32 pointCount;

	Polygon(const char *name);
	~Polygon();
	int parse(TextStream *stream);
	int containsXZ(float x, float y, float z);
};

class Shape : public NamedNode {
public:
	enum {
		kTypePosition = 0,
		kTypePortal = 1,
		kTypeRange = 2,
		kTypeEntity = 3
	};

	Vec3 a;
	Vec3 b;
	int type;
	int unk48;
	uint8 unk4C[64];

	Shape(const char *name);
	int parse(void *source, int fromMemory);
	static Shape *createReversedPortal(Shape *shape);
};

class RoomShape {
public:
	Polygon2 outline;
	Polygon2List holes;

	RoomShape();
	~RoomShape();
	void clear();
	static Common::SeekableReadStream *readText(Common::SeekableReadStream *stream, RoomShape *shape);
};

class BspNode {
public:
	int edge;
	int *indices;
	int32 indexCount;
	int region;
	BspNode *front;
	BspNode *back;
	BspNode *parent;

	BspNode(int edgeIndex);
	~BspNode();
	int appendIndex(int index);
	void freeIndexList();
};

class BspEdge {
public:
	int first;
	int second;
	int third;
	int fourth;

	BspEdge();
};

class BspPolygon {
public:
	int id;
	int *indices;
	int32 indexCount;

	BspPolygon();
	~BspPolygon();
	void reset();
};

class BspGeometry {
public:
	Point2 *points;
	int32 pointCount;
	BspEdge *edges;
	int32 edgeCount;
	BspPolygon *polygons;
	int32 polygonCount;

	BspGeometry();
	void freeArrays();
	void destroy();
};

class Bsp;

class BspNodeRef {
public:
	BspNode *node;

	BspNodeRef(BspNode *source = nullptr);
	BspNodeRef *copyFrom(BspNodeRef *other);
	int getEdge();
	int getIndices(int **indices);
	BspNodeRef *getFront(BspNodeRef *result);
	BspNodeRef *getBack(BspNodeRef *result);
	int isNull();
	int isNotNull();
	void *setToParent(Bsp *bsp);
	int getRegion();
	void *moveToFront();
	void *moveToBack();
};

class Bsp : public BspGeometry {
public:
	BspNode *root;
	RoomShape outline;

	Bsp();
	~Bsp();
	int pointStateAtNode(BspNode *node, Point2 *point, double epsilon);
	static Segment2 *copyLastWallEdge(Segment2 *result);
	static void setLastWallEdge(float firstX, float firstY, float secondX, float secondY);
	int classifySegmentAtNode(BspNode *node, Segment2 *segment, double epsilon);
	void clear();
	int containsPoint(Point2 *point, double epsilon);
	int classify(Segment2 *segment, double epsilon);
	int findRegion(Point2 *point, double epsilon);
	static Common::SeekableReadStream *load(Common::SeekableReadStream *stream, Bsp *bsp);
	static BspNode *loadNode(Common::SeekableReadStream *stream);
	int isInsideOrOn(Segment2 *segment);
};

class VisibleNode {
public:
	int node;
	double fraction;

	VisibleNode();
};

class PathNode {
public:
	PathEdgeList edges;
	Point2 position;
	double cost;
	int parent;
	int closed;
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

class PathGraph {
public:
	Bsp bsp;
	PathNode *nodes;
	int32 nodeCount;
	RegionNodes *support;
	int32 supportCount;

	PathGraph();
	~PathGraph();
	static void nearestWallHit(WalkMap *walkMap, Segment2 segment, float limit);
	RoomShape *getOutline();
	static int containsPoint(WalkMap *map, Vec3 point);
	void clear();
	double heuristic(int first, int second);
	int initSearch(int start, int goal);
	int pickOpenNode();
	void relax(int from, int to);
	int search(int start, int goal);
	int buildPath(int start, int goal, Point2List *result);
	int clipToOutline(Segment2 *segment);
	Point2List *findPath(Point2 *from, Point2 *to, void *flag);
	static Common::SeekableReadStream *load(Common::SeekableReadStream *stream, PathGraph *graph);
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
	int loadMap(const char *fileName, float x, float y, float z);
	int setPositions(float x, float y, float z);
	Vec3 *computeClippedMove(Vec3 *result, float endX, float endY, float endZ, float startX, float startY, float startZ);
};

struct CandleFxRecord {
	int mode;
	Vec3 position;
	Vec3 unk10;

	CandleFxRecord();
};

class GameObject : public NamedNode {
public:
	enum {
		kFlagPickable = 0x1,
		kFlagExaminable = 0x2,
		kFlagOperated = 0x4,
		kFlagExaminated = 0x8,
		kFlagAutoCamera = 0x10,
		kFlagRandomPos = 0x20,
		kFlagCombined = 0x40,
		kFlagAssigned = 0x80,
		kFlagEnabled = 0x100,
		kFlagInside = 0x200,
		kFlagCollision = 0x400,
		kFlagSoundState = 0x800,
		kFlagDoor = 0x1000
	};

	enum {
		kTakeNone = 0,
		kTakeLow = 85,
		kTakeMid = 86,
		kTakeHigh = 87
	};

	Entity *entity;
	Entity *entity2;
	uint32 flags;
	uint32 flagsInitial;
	int takeKind;
	float operateRange;
	Polygon *polygon;
	float range;
	Shape *rangeShape;
	Vec3 size;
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
	Vec3 unk228;
	int unk234;
	char roomScope[64];

	GameObject(const char *name);
	~GameObject();
	int parseText(Character *character, const char *text);
	int parse(Character *character, void *source, int fromMemory);
	void centerRadius(Vec3 *center, float *radius);
	int flagsMatch(const char *keywords);
	int setInside(int inside);
	int testPoint(float x, float y, float z);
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

	Portal(const char *name);
	~Portal();
	int isVisibleFrom(float eyeX, float eyeY, float eyeZ, float targetX, float targetY, float targetZ, float fieldOfView);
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
	static void alignDoorOpen(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);
	static void alignDoorSwing(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);
	static ScriptInstruction *runOpenDoor(ScriptInstruction *instr, int reverse, int side, int crossing);
	static int toLowerAscii(int character);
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

struct DoorHook {
	Matrix3 rotation;
	Entity *entity;
	Entity *target;
	float sign;
	int side;

	DoorHook();
};

struct DoorSequenceState {
	DoorParameters parameters;
	int state;
	int isDouble;
	int side;
	int sideLetter;
	int32 baseNameLength;
	int timeFrozen;
	Entity *entity1;
	Entity *entity2;
	Entity *backdoorA;
	Entity *backdoorB;
	Entity *positionEntity;
	AnimSet *animSet;
	EntitySet *createdSet;
	Vec3 targetVector;
	DoorHook hookA;
	DoorHook hookB;
	char name[256];
	char dirEntityName[256];
	char backdoorNameBuffer[256];

	DoorSequenceState();
};

class Room : public NamedNode {
public:
	enum {
		kMaxMaps = 8,
		kSpotCameraPlaced = 1
	};

	int flags;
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
	char mapNames[kMaxMaps][32];
	int32 mapCount;
	PathGraph maps[kMaxMaps];
	PathGraph *currentMap;
	RoomShape unk1020;
	SpotCamera spotCamera;

	Room(const char *name);
	void release();
	int parse(World *world, TextStream *stream);
	int finishLoad();
	static void clipToOutlineNearest(WalkMap *walkMap, Segment2 *segment);
};

struct LabialInfo {
	char characterName[32];
	char animSetName[32];
	char materialName[64];
	char fileName[32];
	int params[5];
	int sequenceOffset;
};

struct MorphInfo {
	char characterName[32];
	char animSetName[32];
	char childName[32];
	E3d::Mesh *firstPayload;
	int32 payloadCount;
	E3d::Mesh *payloads[16];
	int duration;
	int cutSceneOnly;
};

struct OverrideSubObject {
	char names[6][32];
};

class World {
public:
	enum {
		kMaxLabialInfo = 16,
		kMaxMorphInfo = 16,
		kMaxOverrides = 16,
		kSequenceSlots = 16,
		kShortcutCount = 5,
		kHintBufferSize = 1024,
		kSpeakerNameSize = 64
	};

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
	LabialInfo labialInfo[kMaxLabialInfo];
	int32 morphInfoCount;
	MorphInfo morphInfo[kMaxMorphInfo];
	int labialParams[5];
	GenericArray *defaultLabialSequence[kSequenceSlots];
	GenericArray *defaultMorphSequence[kSequenceSlots];
	OverrideSubObject overrideSubObjects[kMaxOverrides];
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
	GameImage *shownFixedImage;
	int mpCodePending;
	int cutPlayPending;
	char cutPlayName[32];
	ScriptCode startupCode;
	ScriptCode runtimeCode;
	ScriptCode beginTimeCode;
	ScriptCode cutPlayCode;
	ScriptCode shortcutCode[kShortcutCount];
	int shortcutKeyDown[kShortcutCount];
	int shortcutKeys[kShortcutCount];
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
	char roomHintText[kHintBufferSize];
	char lastHintText[kHintBufferSize];
	char debugLine1[kHintBufferSize];
	char debugLine2[kHintBufferSize];
	char debugLine3[kHintBufferSize];
	float navigatorCameraMoveA;
	float navigatorCameraMoveB;
	float navigatorCameraMoveC;
	float aroundCameraMoveA;
	float aroundCameraMoveB;
	float aroundCameraYawDegrees;
	float aroundCameraRadialInput;
	float firstPersonPitchOffset;
	float spotCameraPitch;
	char defaultTextTableSpeaker[kSpeakerNameSize];
	CandleFxRecord *candleLightRecords;
	CandleFxRecord *candleSpriteRecords;

	World();
	int setupShadowMaterials();
	int setShadowQuality(int flags, int maxShadows);
	int reapplyShadowQuality();
	int applyShadowQuality(int flags, int maxShadows, int *previousFlags, int *previousMaxShadows);
	int setShadowType(int type, int quality);
	int prepareShadowMapping();
	void updateLightsOnTop(Room *room, Vec3 cameraPosition, int unused5, int unused6);
	int addPortalLightsToRoomSets();
	int clearAnimSetEntityFlags();
	void stopAllSay();
	static void updateCandleFx(Entity *entity, void *userData, int frame, int frameCount);
	int parseUniversal(const char *text, int fromMemory);
	int clear();
	Room *findRoom(const char *name);
	int enterRoomByName(const char *name, int showOnly);
	int enterRoom(Room *room, int showOnly);
	int updateNavigatorCamera(int reset);
	int updateAroundCamera(int reset);
	Entity *applyCameraMode(int mode);
	int updateCamera(Character *character, int mode);
	int runFrameScripts();
	int runInitialScripts();
	int loadImageData(const char *prefix, char *name);
	int selectInterface(char *name);
	int clearInterfaceSelection();
	int loadSceneFile(const char *directory, const char *fileName);
	int createLabialMaterials();
	int bindInterfaceSpans();
	Character *findCharacter(const char *name);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_WORLD_H
