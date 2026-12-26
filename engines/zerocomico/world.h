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

#include "zerocomico/interface.h"
#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"
#include "zerocomico/sound/sfx.h"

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
class ZeroComicoEngine;

typedef PathGraph WalkMap;

struct PathEdge {
	int target = 0;
	double cost = 0.0;
};

typedef Common::List<PathEdge> PathEdgeList;

class Polygon : public NamedNode {
public:
	Vec3 *_points;
	int32 _pointCount;

	Polygon(ZeroComicoEngine *engine, const char *name);
	~Polygon() override;
	int parse(TextStream *stream);
	int containsXZ(float x, float y, float z);

private:
	ZeroComicoEngine *_engine;
};

class Shape : public NamedNode {
public:
	enum {
		kTypePosition = 0,
		kTypePortal = 1,
		kTypeRange = 2,
		kTypeEntity = 3
	};

	Vec3 _pointA;
	Vec3 _pointB;
	int _type;

	Shape(ZeroComicoEngine *engine, const char *name);
	int parse(void *source, int fromMemory);
	static Shape *createReversedPortal(Shape *shape);

private:
	ZeroComicoEngine *_engine;
};

class RoomShape {
public:
	Polygon2 _outline;
	Polygon2List _holes;

	RoomShape();
	~RoomShape();
	void clear();
	static Common::SeekableReadStream *readText(Common::SeekableReadStream *stream, RoomShape *shape);
};

class BspNode {
public:
	int _edge;
	int *_indices;
	int32 _indexCount;
	int _region;
	BspNode *_front;
	BspNode *_back;
	BspNode *_parent;

	BspNode(int edgeIndex);
	~BspNode();
	int appendIndex(int index);
	void freeIndexList();
};

class BspEdge {
public:
	int _first;
	int _second;
	int _third;
	int _fourth;

	BspEdge();
};

class BspPolygon {
public:
	int _id;
	int *_indices;
	int32 _indexCount;

	BspPolygon();
	~BspPolygon();
	void reset();
};

class BspGeometry {
public:
	Point2 *_points;
	int32 _pointCount;
	BspEdge *_edges;
	int32 _edgeCount;
	BspPolygon *_polygons;
	int32 _polygonCount;

	BspGeometry();
	void freeArrays();
	void destroy();
};

class Bsp;

class BspNodeRef {
public:
	BspNode *_node;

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
	BspNode *_root;
	RoomShape _outline;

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
	int _node;
	double _fraction;

	VisibleNode();
};

class PathNode {
public:
	PathEdgeList _edges;
	Point2 _position;
	double _cost;
	int _parent;
	int _closed;
	double _heuristic;
	double _total;

	PathNode();
	~PathNode();
};

class RegionNodes {
public:
	int *_indices;
	int32 _indexCount;
	VisibleNode *_visible;
	int32 _visibleCount;

	RegionNodes();
	~RegionNodes();
};

class PathGraph {
public:
	Bsp _bsp;
	PathNode *_nodes;
	int32 _nodeCount;
	RegionNodes *_support;
	int32 _supportCount;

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
	Point2List *findPath(Point2 *from, Point2 *to);
	static Common::SeekableReadStream *load(Common::SeekableReadStream *stream, PathGraph *graph);
};

class SpotCamera {
public:
	Vec3 _position;
	PathGraph _pathGraph;

	SpotCamera(ZeroComicoEngine *engine);
	int loadMap(const char *fileName, float x, float y, float z);
	int setPositions(float x, float y, float z);
	Vec3 *computeClippedMove(Vec3 *result, float endX, float endY, float endZ, float startX, float startY, float startZ);

private:
	ZeroComicoEngine *_engine;
};

struct CandleFxRecord {
	int mode;
	Vec3 position;
	Vec3 lightColor;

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

	Entity *_entity;
	Entity *_entity2;
	uint32 _flags;
	uint32 _flagsInitial;
	int _takeKind;
	float _operateRange;
	Polygon *_polygon;
	float _range;
	Shape *_rangeShape;
	Vec3 _size;
	GameObject *_nextActive;
	ScriptCode _examineCode;
	ScriptCode _operateCode;
	ScriptCode _inCode;
	ScriptCode _outCode;
	ScriptCode _runCode;
	Vec3 _entityPosition;
	Character *_owner;
	TextTable _examineText;
	FighterAux *_fighterAux;
	int _examineAnim;
	int _state;
	char _roomScope[64];

	GameObject(ZeroComicoEngine *engine, const char *name);
	~GameObject() override;
	int parseText(Character *character, const char *text);
	int parse(Character *character, void *source, int fromMemory);
	void centerRadius(Vec3 *center, float *radius);
	int flagsMatch(const char *keywords);
	int setInside(int inside);
	int testPoint(float x, float y, float z);

private:
	ZeroComicoEngine *_engine;
};

class Portal : public NamedNode {
public:
	EntitySet *_set;
	char _targetRoomName[32];
	Room *_targetRoom;
	char _shapeName[32];
	int _crossed;
	int _visible;
	Vec3 _pointA;
	Vec3 _pointB;

	Portal(const char *name);
	~Portal() override;
	int isVisibleFrom(float eyeX, float eyeY, float eyeZ, float targetX, float targetY, float targetZ, float fieldOfView);
};

class Door : public NamedNode {
public:
	EntitySet *_entitiesA;
	EntitySet *_entitiesB;
	char _text[32];

	Door(const char *name);
	~Door() override;
	static void createDoorSet();
	static void destroyDoorSet();
	static void alignDoorOpen(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);
	static void alignDoorSwing(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);
	static ScriptInstruction *runOpenDoor(ScriptInstruction *instr, int reverse, int variant, int crossing);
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

	int _flags;
	NamedList _portals;
	NamedList _incomingPortals;
	EntitySet *_backgroundSet;
	EntitySet *_objectSet;
	Entity *_cameraEntity;
	Entity *_spotCameraEntity;
	EntitySet *_dynamicLightSet;
	EnvSoundSet _soundSet;
	char _hint[1024];
	ScriptCode _code;
	char _prefix[32];
	char _cameraMapName[32];
	char _mapNames[kMaxMaps][32];
	int32 _mapCount;
	PathGraph _maps[kMaxMaps];
	PathGraph *_currentMap;
	SpotCamera _spotCamera;

	Room(ZeroComicoEngine *engine, const char *name);
	void release();
	int parse(World *world, TextStream *stream);
	int finishLoad();
	static void clipToOutlineNearest(WalkMap *walkMap, Segment2 *segment);

private:
	ZeroComicoEngine *_engine;
};

struct LabialInfo {
	char characterName[32] = {};
	char animSetName[32] = {};
	char materialName[64] = {};
	char fileName[32] = {};
	int params[5] = {};
	int sequenceOffset = 0;
};

struct MorphInfo {
	char characterName[32] = {};
	char animSetName[32] = {};
	char childName[32] = {};
	E3d::Mesh *firstPayload = nullptr;
	int32 payloadCount = 0;
	E3d::Mesh *payloads[16] = {};
	int duration = 0;
	int cutSceneOnly = 0;
};

struct OverrideSubObject {
	char names[6][32] = {};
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

	char _mainPlaceName[32];
	char _sceneName[32];
	Scene *_scene;
	NamedList _rooms;
	NamedList _characters;
	NamedList _variables;
	NamedList _arrays;
	NamedList _polygons;
	NamedList _shapes;
	NamedList _genericArrays;
	int32 _labialInfoCount;
	LabialInfo _labialInfo[kMaxLabialInfo];
	int32 _morphInfoCount;
	MorphInfo _morphInfo[kMaxMorphInfo];
	int _labialParams[5];
	GenericArray *_defaultLabialSequence[kSequenceSlots];
	GenericArray *_defaultMorphSequence[kSequenceSlots];
	OverrideSubObject _overrideSubObjects[kMaxOverrides];
	Character *_mainCharacter;
	Room *_currentRoom;
	EntitySet *_candleLightSet;
	EntitySet *_candleSpriteSet;
	EntitySet *_savedStateEntities;
	EntitySet *_markerEntities;
	EntitySet *_tempActiveEntities;
	EntitySet *_specialEntitySet;
	char _startPlaceName[32];
	char _startPlaceEntityName[32];
	Shape *_startPlaceShape;
	int _currentCameraMode;
	int _currentCameraModeArg;
	Entity *_currentCameraEntity;
	int _cameraModeBeforeDialog;
	Entity *_firstPersonCamera;
	Entity *_spotCamera;
	Entity *_navigatorCamera;
	Entity *_aroundCamera;
	Entity *_topCamera;
	Entity *_flyCamera;
	Entity *_dialogCameraEntity;
	Entity *_pendingCameraBody;
	EntitySet *_otherEntities;
	FightArbiter *_fightArbiter;
	int _attractTimeout;
	float _shadowMaxIntensity;
	float _shadowMinIntensity;
	float _portalRange;
	int _showInfo;
	NamedList _doors;
	NamedList _images;
	GameImage *_shownFixedImage;
	int _mpCodePending;
	int _cutPlayPending;
	char _cutPlayName[32];
	ScriptCode _startupCode;
	ScriptCode _runtimeCode;
	ScriptCode _beginTimeCode;
	ScriptCode _cutPlayCode;
	ScriptCode _shortcutCode[kShortcutCount];
	int _shortcutKeyDown[kShortcutCount];
	int _shortcutKeys[kShortcutCount];
	float _navigatorSpeed;
	float _aroundDistance;
	float _navigatorStep;
	float _navigatorYaw;
	float _navigatorPitch;
	Entity *_dialogCameraFirst;
	Entity *_dialogCameraSecond;
	GameImage *_showImage;
	GameImage *_cdWarningImage;
	GameImage *_progressBarImage;
	MenuInterface *_menuInterface;
	int _cameraChangedFlag;
	TextTable _textTable;
	int _disableChangeOfWeapon;
	int _disableCollision;
	int _appliedShadowQuality;
	int _appliedShadowType;
	int _appliedShadowFlags;
	int _appliedMaxShadows;
	int32 _shadowTableCount;
	char _roomHintText[kHintBufferSize];
	char _lastHintText[kHintBufferSize];
	char _debugLine1[kHintBufferSize];
	char _debugLine2[kHintBufferSize];
	char _debugLine3[kHintBufferSize];
	float _navigatorCameraMoveA;
	float _navigatorCameraMoveB;
	float _navigatorCameraMoveC;
	float _aroundCameraMoveA;
	float _aroundCameraMoveB;
	float _aroundCameraYawDegrees;
	float _aroundCameraRadialInput;
	float _firstPersonPitchOffset;
	float _spotCameraPitch;
	char _defaultTextTableSpeaker[kSpeakerNameSize];
	CandleFxRecord *_candleLightRecords;
	CandleFxRecord *_candleSpriteRecords;

	World(ZeroComicoEngine *engine);
	int setupShadowMaterials();
	int setShadowQuality(int flags, int maxShadows);
	int reapplyShadowQuality();
	int applyShadowQuality(int flags, int maxShadows, int *previousFlags, int *previousMaxShadows);
	int setShadowType(int type, int quality);
	int prepareShadowMapping();
	void updateLightsOnTop(Room *room, Vec3 cameraPosition);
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
	void refreshCharacterPositions();

private:
	ZeroComicoEngine *_engine;
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_WORLD_H
