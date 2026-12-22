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

#ifndef GK3_H
#define GK3_H

#include "common/scummsys.h"
#include "common/array.h"
#include "common/util.h"
#include "common/system.h"
#include "common/error.h"
#include "common/random.h"
#include "common/str.h"
#include "engines/engine.h"

#include "gk3/detection.h"
#include "gk3/base/rect.h"
#include "gk3/graphics/display_config.h"

namespace Gk3 {

class App;
class BarnFileMgr;
class BlitFx;
class ClassInfo;
class FileMgr;
class GAnim;
class GBitmap8;
class GModel;
class GMouse;
class GRenderOptions;
class GResource;
class GResourceTable;
class GScene;
class GSprite;
class GSurface;
class GTexture;
class InterfaceMgr;
class Notify;
class PathFileMgr;
class Persist;
class PersistProgress;
class Point;
class Rect;
class SoftLightTables;
class SoftMultiplyTables;
class Vec2;
class Vec3;
class Vec4;
class BoundingBox;
struct GVertex;
struct ModelDrawState;
struct Plane;
struct PixelFormatInfo;

enum ExecutableMode {
	kExecutableModeProduction = 1,
	kExecutableModeDebug = 2,
	kExecutableModeRelease = 3
};

class Gk3Engine : public Engine {
private:
	static uint32 parseInteger(const char *text, uint32 base, bool isUnsigned);
	static double parseDouble(const char *text);

	const ADGameDescription *_gameDescription;

	FileMgr *_fileMgr;
	PathFileMgr *_customPathMgr;
	BarnFileMgr *_barnFileMgr;
	PathFileMgr *_defaultPathMgr;

	App *_app = nullptr;

	ClassInfo *_firstClassInfo;
	ClassInfo *_lastClassInfo;
	int32 _classInfoCount;
	int32 _nextClassInfoSerial;

	friend class ClassInfo;

	int _inFatalError;
	int _pauseCount;
	uint32 _win32TimeOffset;
	uint32 _lastLocalUpdateTime;
	int32 _timeOffset;
	int32 _timeFreezeTime;
	uint32 _baseSystemTime;
	double _timeMultiplier;
	Common::Array<Common::Pair<int, int> > _notifyQueue;
	Rect _screenRect;
	uint32 _persistSessionSerialCounter;
	int32 _surfaceMemoryUsed = 0;

	Common::RandomSource _randomSource;
	uint32 _engineFlags = 0x40004;
	uint32 _frameCounter = 1;
	uint32 _lastIdleFrameCounter = 0xFFFFFFFF;
	bool _softwareRenderer = true;
	bool _hardwareRenderer = false;
	bool _usedDefaultRes = false;
	uint32 _allocatedBytes = 0;
	uint32 _cacheMemoryLimit = 0;
	uint32 _surfaceMemoryLimit = 0;

	GResourceTable *_spriteTable = nullptr;
	GResourceTable *_textureTable = nullptr;
	GResourceTable *_bitmap8Table = nullptr;
	GResourceTable *_modelTable = nullptr;
	GResourceTable *_animTable = nullptr;
	GResourceTable *_effectTable = nullptr;
	GResourceTable *_sceneTable = nullptr;

	int _primarySprite = 0;
	int _screen2Sprite = 0;
	int _secondarySprite = 0;
	int _zBufferSprite = 0;
	Rect _clipRect = Rect(0, 0, 640, 480);
	Point _windowOrigin = Point(0, 0);
	int _suspended = 0;
	bool _initialized = false;
	bool _usePageFlip = false;
	int _flipBackBufferCount = 0;
	uint32 _displayFlags = 0;
	int32 _startupWidth = 640;
	int32 _startupHeight = 480;
	Point _screenSize = Point(640, 480);
	Point _screenCenter = Point(320, 240);
	float _screenAspect = 640.0f / 480.0f;
	float _screenInvAspect = 480.0f / 640.0f;
	Rect _screenRectCopy = Rect(0, 0, 640, 480);
	Rect _screenRectCopy2 = Rect(0, 0, 640, 480);
	Rect _screenRectCopy3 = Rect(0, 0, 640, 480);
	Rect _screenRectCopy4 = Rect(0, 0, 640, 480);
	Rect _bottomBandRect = Rect(0, 0, 0, 0);
	int32 _softwareBufferLockDepth = 0;
	uint16 *_softBackBufferBits = nullptr;
	uint16 *_softDepthBufferBits = nullptr;
	GMouse *_mouse = nullptr;
	GRenderOptions *_renderOptions = nullptr;
	ModelDrawState *_modelDrawState = nullptr;
	DisplayConfig _displayConfig;
	byte *_backBufferPixels = nullptr;
	byte *_zBufferPixels = nullptr;
	byte *_presentBuffer = nullptr;
	int32 _displayPitch = 0;
	int32 *_softRowOffsets = nullptr;
	GSurface *_backBufferSurface = nullptr;
	Point _viewportOrigin = Point(0, 0);
	uint32 _displayFallbackFlags = 0;
	bool _frameLoopStarted = false;
	bool _gammaRampActive = false;
	uint16 _gammaRed[32];
	uint16 _gammaGreen[64];
	uint16 _gammaBlue[32];
	int32 _frameRate = 67;
	int _paintIndicatorPhase = 1;
	SoftLightTables *_softLightTables = nullptr;
	SoftMultiplyTables *_softMultiplyTables = nullptr;

	int32 getEngineTime() const;

	void createResourceTables();
	void freeResourceTables();
	static int makeResourceHandle(const GResource *resource, int32 index);
	void *getHandleObject(GResourceTable *table, int handle, const char *function);
	GResource *findLeastRecentlyUsed(GResourceTable **tables, int32 count);
	GResource *findOldestUnlocked(GResourceTable *sprites, GResourceTable *textures);

	void initResourceManagers();
	bool showInvalidPathsError(const Common::String &paths);
protected:
	// Engine APIs
	Common::Error run() override;
public:
	Gk3Engine(OSystem *syst, const ADGameDescription *gameDesc);
	~Gk3Engine() override;

	/**
	 * Returns the game Id
	 */
	Common::String getGameId() const;

	static bool hasApp();
	static InterfaceMgr *getInterfaceMgr();
	static bool hasInterfaceMgr();
	int32 getLayerTime();
	int32 getBaseLayerTime();

	bool hasFeature(EngineFeature f) const override {
		return f == kSupportsReturnToLauncher;
	}

	int32 getTime() const;
	uint32 getSystemTime() const;
	void advanceTime(int32 milliseconds);
	void setLastUpdateTime(uint32 updateTime);
	void pauseTime();
	void resumeTime();
	void onTimePaused();
	void onTimeResumed();
	double getTimeMultiplier() const;
	void setTimeMultiplier(double multiplier);

	void postNotify(const Notify *notify);
	void dispatchNotifications();
	void cancelNotify(const Notify *notify);
	void freeNotifyQueue();
	Common::Array<Common::Pair<int, int> > &getNotifyQueue() { return _notifyQueue; }

	void serializeGEngineFields(Persist *persist, int version);
	void serializeGameEngineFields(Persist *persist, int version);

	int32 countSceneResources(Persist *persist);
	void serializeResources(Persist *persist, PersistProgress *progress);
	void broadcastToResources(Persist *persist);

	void errorBox(const Common::String &text);

	static int getExecutableMode();
	static const char *executableModeToString(int mode);
	static bool parseExecutableMode(const char *name, int *mode);
	static int32 getExecutableBuildNumber();
	static const char *getPersistHeaderDelimiterName();
	uint32 nextPersistSessionSerial();
	uint32 getPersistSessionSerial() const { return _persistSessionSerialCounter; }

	const Rect *getScreenRect() const { return &_screenRect; }

	FileMgr *getFileMgr() const { return _fileMgr; }
	BarnFileMgr *getBarnFileMgr() const { return _barnFileMgr; }

	static double truncateToFloatPrecision(double value);

	// Pixel helpers of the 2D graphics classes (graphics/pixel_utils.cpp)
	static const PixelFormatInfo *getPixelFormat(int format);
	static int32 halveImage16(uint16 *destination, const Point *destinationSize, int32 destinationPitch, const uint16 *source, const Point *sourceSize, int32 sourcePitch, int format);
	static void copySurfaceRect16(GSurface *destination, GSurface *source, const Rect *destinationRect, const Point *sourceOrigin);
	static void fillWords16(void *destination, uint32 value, uint32 count);
	static void copyWords16(void *destination, const void *source, uint32 count);

	int32 getSurfaceMemoryUsed() const { return _surfaceMemoryUsed; }
	void addSurfaceMemoryUsed(int32 bytes) { _surfaceMemoryUsed += bytes; }

	// Engine services: frame counter, flags, renderer kind, errors (engine/engine_resources.cpp, engine_errors.cpp)
	uint32 getFrameCounter() const;
	void advanceFrameCounter();
	uint32 getEngineFlags() const;
	void setEngineFlags(uint32 flags);
	uint32 getRenderOptionFlags() const;
	GRenderOptions *getRenderOptions() const { return _renderOptions; }
	bool isSoftwareRenderer() const;
	bool isHardwareRenderer() const;
	void setRendererKind(bool software, bool hardware);
	int32 getRandomValue();
	void reportMissingResource(const char *kind, const char *name);
	void fatalReadError(const char *name);
	void onOutOfMemory();

	// Names of the graphics option values (engine/engine_strings.cpp)
	static const char *blitFunctionToString(int value);
	static bool parseBlitFunction(const char *text, int *value);
	static const char *noneOldToString(int value);
	static bool parseNoneOld(const char *text, int *value);
	static const char *shadowTypeToString(int value);
	static bool parseShadowType(const char *text, int *value);
	static const char *sceneShadeModeToString(int value);
	static bool parseSceneShadeMode(const char *text, int *value);
	static const char *modelShadeModeToString(int value);
	static bool parseModelShadeMode(const char *text, int *value);
	static const char *surfaceQualityToString(int value);
	static bool parseSurfaceQuality(const char *text, int *value);

	// String table search and handle/name converters (engine/engine_names_search.cpp, engine_names_handles.cpp, engine_names_refs.cpp)
	static bool stringsEqualIgnoreCase(const char *first, const char *second);
	static int searchStringTable(const char *const *table, int32 count, const char *key, bool caseSensitive);
	static int searchSortedStringTable(const char *const *table, int32 count, const char *key, bool caseSensitive);

	static const char *objectNameOrEmpty(const GResource *object);
	static const char *textureToName(void *texture);
	static bool textureFromName(const char *name, void **texture);
	static const char *spriteHandleToName(int handle);
	static bool spriteHandleFromName(const char *name, int *handle);
	static const char *textureHandleToName(int handle);
	static bool textureHandleFromName(const char *name, int *handle);
	static const char *bitmap8HandleToName(int handle);
	static bool bitmap8HandleFromName(const char *name, int *handle);

	static Common::String formatModelRef(const GModel *model);
	static Common::String formatAnimRef(const GAnim *anim);
	static Common::String modelHandleToStringVia(int handle);
	static Common::String animHandleToStringVia(int handle);
	static bool parseModelRef(const char *text, int *handle);
	static bool parseAnimRef(const char *text, int *handle);
	static Common::String modelToString(void *model);
	static bool modelFromString(const char *text, void **model);
	static Common::String animToString(void *anim);
	static bool animFromString(const char *text, void **anim);
	static Common::String modelHandleToString(int handle);
	static bool modelHandleFromString(const char *text, int *handle);
	static Common::String animHandleToString(int handle);
	static bool animHandleFromString(const char *text, int *handle);
	static const char *sceneHandleToName(int handle);
	static bool sceneHandleFromName(const char *name, uint32 *handle);

	// Names of enum values for the text saves (engine/engine_names_*.cpp); the index helpers return the table position of a value
	static const char *lookupName(const char *const *table, int32 count, int index, const char *function);
	static int highestSetBit(uint32 value);
	static int bitFlag(int index) { return 1 << index; }
	static int approachTypeToIndex(int value) { return value; }
	static int caseToIndex(int value) { return value; }
	static int nounToIndex(int value) { return value; }
	static int specTypeToIndex(int value) { return value; }
	static int verbToIndex(int value) { return value; }
	static int cameraAngleTypeToIndex(int value) { return value + 1; }
	static int swingTypeToIndex(int value) { return value; }
	static int gabeCircleStateToIndex(int value) { return value; }
	static int invItemToTableIndex(int value) { return value; }
	static int centerMethodToIndex(int value) { return value; }
	static int cycleModeToInt(int value) { return value; }
	static int debugFlagToIndex(int value) { return value + 1; }
	static int timeblockToIndex(int value) { return value; }
	static int inventoryStatusToIndex(int value) { return value + 1; }
	static int intVarToTableIndex(int value) { return value + 1; }
	static int actorToTableIndex(int value) { return value; }
	static int gameStateTypeToIndex(int value) { return value; }
	static int layerTypeToIndex(int value) { return value; }
	static int insetTypeToIndex(int value) { return value; }
	static int modelObjectTypeToIndex(int value) { return value; }
	static int uIKeyTypeToIndex(int value) { return value; }
	static int reportActionToIndex(int value) { return value; }
	static int sceneTypeToIndex(int value) { return value; }
	static int locationToIndex(int value) { return value; }
	static int flagToTableIndex(int value) { return value + 1; }
	static int compileModeToIndex(int value) { return value; }
	static int functionSetToIndex(int value) { return value; }

	static const char *approachTypeToString(int value);
	static bool stringToApproachType(const char *text, int *value);
	static const char *getCaseName(int value);
	static bool parseCaseName(const char *text, int *value);
	static Common::String nounToString(int noun);
	static bool stringToNoun(const char *text, int *noun);
	static const char *verbToString(int value);
	static bool stringToVerb(const char *text, int *value);
	static const char *cameraAngleTypeToString(int value);
	static bool stringToCameraAngleType(const char *text, int *value);
	static const char *swingTypeToString(int value);
	static bool stringToSwingType(const char *text, int *value);
	static const char *gabeCircleStateToString(int value);
	static bool stringToGabeCircleState(const char *text, int *value);
	static Common::String getInvItemName(int item);
	static bool findInvItemByName(const char *text, int *item);
	static bool findInvItemByNoun(int noun, int *item);
	static const char *centerMethodToString(int value);
	static bool stringToCenterMethod(const char *text, int *value);
	static const char *cycleModeToString(int value);
	static bool parseCycleMode(const char *text, int *value);
	static const char *debugFlagToString(int value);
	static bool parseDebugFlag(const char *text, int *value);
	static const char *timeblockToCode(int value);
	static bool parseTimeblockCode(const char *text, int *value);
	static const char *inventoryStatusToString(int value);
	static bool stringToInventoryStatus(const char *text, int *value);
	static const char *getIntVarName(int value);
	static bool findIntVarByName(const char *text, int *value);
	static Common::String getActorName(int actor);
	static bool findActorByName(const char *text, int *actor);
	static bool findActorByNoun(int noun, int *actor);
	static Common::String channelDisableFlagsToString(uint32 flags);
	static bool stringToChannelDisableFlags(const char *text, uint32 *flags);
	static const char *gameStateTypeToString(int value);
	static bool stringToGameStateType(const char *text, int *value);
	static const char *layerTypeToString(int value);
	static bool stringToLayerType(const char *text, int *value);
	static const char *boolToString(int value);
	static bool stringToBool(const char *text, int *value);
	static const char *insetTypeToString(int value);
	static bool stringToInsetType(const char *text, int *value);
	static const char *modelObjectTypeToString(int value);
	static bool stringToModelObjectType(const char *text, int *value);
	static const char *getSpecTypeName(int value);
	static bool findSpecTypeByName(const char *text, int *value);
	static const char *uIKeyTypeToString(int value);
	static bool stringToUIKeyType(const char *text, int *value);
	static const char *reportActionToString(int value);
	static bool parseReportAction(const char *text, int *value);
	static Common::String reportOutputToString(uint32 output);
	static bool parseReportOutput(const char *text, uint32 *output);
	static Common::String reportContentToString(uint32 content);
	static bool parseReportContent(const char *text, uint32 *content);
	static const char *getScoreName(int value);
	static bool lookupScoreName(const char *text, int *value);
	static const char *sceneTypeToString(int value);
	static bool stringToSceneType(const char *text, int *value);
	static const char *locationToCode(int value);
	static bool parseLocationCode(const char *text, int *value);
	static const char *getFlagName(int value);
	static bool findFlagByName(const char *text, int *value);
	static const char *getCompileModeName(int value);
	static bool parseCompileMode(const char *text, int *value);
	static const char *getFunctionSetName(int value);
	static bool parseFunctionSet(const char *text, int *value);

	// Lookups of the model, animation and scene tables; defined by the graphics packages that own those classes
	GModel *getModel(int handle);
	GAnim *getAnim(int handle);
	GScene *getScene(int handle);
	int findOrCreateModelHandle(const char *name, int type, int loadNow);
	int loadAnimHandle(const char *name, int factoryId, int lock);
	int loadSceneHandle(const char *name, int lock);

	// Hooks used by the 3D model classes; defined by the engine, camera, scene and renderer packages
	ModelDrawState *getModelDrawState() const { return _modelDrawState; }
	int32 getFrameRate() const;
	float getCameraHorizontalAngle() const;
	const Vec3 *getLightPosition() const;
	const Vec3 *getCameraPosition();
	void setGlobalLight(const Vec3 *position);
	int getShadowType() const;
	bool getDebugManagerFlag(int flag) const;
	bool snapPointToFloor(Vec3 *point, uint32 *colorBytes);
	void preloadGenericsFile(const char *name, const char *context);
	void resetDrawnExtents();
	void zeroSoftExtents();
	Rect getDrawnExtents();
	GTexture *getTexMgrDebugTexture(int32 width, int32 height);
	static uint32 packColor(const Vec3 *rgb);
	static Plane *planeFromTriangle(Plane *out, const Vec3 *first, const Vec3 *second, const Vec3 *third);
	static Vec3 *triangleNormal(Vec3 *out, const Vec3 *first, const Vec3 *second, const Vec3 *third);
	static bool segmentPolygonIntersect(const Vec3 *start, const Vec3 *end, const Vec3 *vertices, int32 vertexCount, const Plane *plane, Vec3 *hit, const Vec2 *uvs, Vec2 *hitUv);
	static bool segmentBoxIntersect(const Vec3 *start, const Vec3 *end, const BoundingBox *box, Vec3 *hit);
	static bool pointInTriangle(const Vec3 *point, const Vec3 *triangle, const Plane *plane, int first, int second);
	static bool pushSphereOutOfTriangleFace(Vec3 *center, float radius, const Plane *plane, const Vec3 *triangle);
	static bool pushSphereOutOfTriangleEdges(Vec3 *center, float radius, const Plane *plane, const Vec3 *triangle);
	static int32 getClipFlags(const Vec3 *points, int32 count);
	static void drawWireBox(const Vec3 *corners, uint32 color);
	static void drawPerspectiveTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors, bool translucent);
	static void drawAffineTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors);
	static void drawFlatTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors);
	static void drawFacesHardware(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors, bool shadowPass);

	// Resource tables and handles (engine/engine_resources.cpp)
	GResourceTable *getSpriteTable() const;
	GResourceTable *getTextureTable() const;
	GResourceTable *getBitmap8Table() const;
	GSprite *getSpriteObject(int handle);
	GTexture *getTexture(int handle);
	GBitmap8 *getBitmap8Object(int handle);

	// Sprites (engine/engine_sprites.cpp)
	int getSprite(const char *name, int loadNow, int flags);
	int loadSprite(const char *name, int flags);
	int createSprite(const char *name, int32 width, int32 height, int flags);
	void blitSprite(int destination, int source, const Point *position, const Rect *sourceRect, const BlitFx *fx);
	void blitTextureToSprite(int spriteHandle, int textureHandle, const Point *position, const Rect *clipRect, const BlitFx *fx);
	void addSpriteRef(int handle);
	void releaseSpriteRef(int handle);
	void reloadSpriteByName(const char *name);
	const Point *getSpriteSize(int handle);
	void setSpriteTransparent(int handle, uint8 transparent);
	void setSpritePixelHitTest(int handle, bool enabled);
	void unloadSpriteIfUnused(int handle);
	bool isSpritePixelOpaque(int handle, const Point *point);
	void *lockSpritePixels(int handle, int32 *pitch);
	bool saveSprite(int handle, const char *name, int unused);
	void resizeSprite(int handle, const Point *size, bool force);
	void unlockSpritePixels(int handle);
	bool copySpriteName(int handle, char *destination, int32 size);
	uint32 getSpritePixel(int handle, int32 x, int32 y);
	void unloadUnreferencedSprites();
	void reloadSprites();
	void fillSpriteRectFactor(int handle, uint32 color, const Rect *rect, float factor);
	void fillSpriteRect(int handle, uint32 color, const Rect *rect, const BlitFx *fx);
	int getSpriteHandle(const char *name, int loadNow, int flags);

	// Textures (engine/engine_textures.cpp)
	int loadTexture(const char *name, int loadNow, int format, int quality);
	int createTexture(const char *name, int32 width, int32 height, int format);
	void unloadTexture(int handle);
	int lockTexture(int handle);
	int unlockTexture(int handle);
	Point getTextureSize(int handle);
	void unloadAllTextures();
	void reloadTextures();
	void copyTexture(int destination, int source, const Point *position, const Rect *clipRect, const BlitFx *fx);
	int loadTextureHandle(const char *name, int loadNow, int format);

	// 8 bit bitmaps (engine/engine_bitmaps.cpp)
	int getBitmap8(const char *name, int loadNow);
	int loadBitmap8(const char *name);
	int createBitmap8(const char *name, int32 width, int32 height);
	byte *lockBitmap8Pixels(int handle, int32 *pitch);
	void unlockBitmap8Pixels(int handle);
	Point getBitmap8Size(int handle);
	void unloadBitmap8IfUnused(int handle);
	bool getBitmap8Name(int handle, char *destination, int32 size);
	byte getBitmap8Pixel(int handle, int32 x, int32 y);
	void unloadUnusedBitmap8s();
	int getBitmap8Handle(const char *name, int loadNow);

	// Memory limits and resource eviction (engine/engine_memory.cpp, engine_memory_limits.cpp)
	void setMemoryLimits(uint32 totalBytes, int percentSurface, int percentSceneCache);
	void setCacheMemoryLimit(uint32 limit);
	bool enforceMemoryLimit();
	void unloadResourcesByAge(uint32 firstStamp, uint32 lastStamp);
	bool reclaimMemory(int32 bytes);
	bool evictResourcesUntil(uint32 targetBytes);
	bool setSurfaceMemoryLimit(uint32 limit);
	bool enforceSurfaceMemoryLimit();
	void unloadObjectsUsedBetween(uint32 firstStamp, uint32 lastStamp);
	bool unloadOldestUntil(uint32 targetBytes);
	void dumpLoadedObjects();
	void addAllocatedBytes(int32 bytes);
	void removeAllocatedBytes(int32 bytes);
	uint32 getAllocatedBytes() const { return _allocatedBytes; }
	static void *allocateCounted(size_t size);
	static void freeCounted(void *block);

	// Physical memory and machine names (engine/engine_system_info.cpp)
	static uint32 getTotalPhysicalMemory();
	static const char *getComputerName();
	static const char *getUserName();

	// Screen metrics, display surfaces and mouse position (engine/engine_screen.cpp, engine_display.cpp)
	void initScreenMetrics();
	int32 getScreenWidth() const { return _startupWidth; }
	int32 getScreenHeight() const { return _startupHeight; }
	const Point *getScreenSize() const { return &_screenSize; }
	const Point *getScreenCenter() const { return &_screenCenter; }
	float getScreenAspect() const { return _screenAspect; }
	float getScreenInvAspect() const { return _screenInvAspect; }
	const Rect *getScreenRectCopy() const { return &_screenRectCopy; }
	const Rect *getScreenRectCopy2() const { return &_screenRectCopy2; }
	const Rect *getScreenRectCopy3() const { return &_screenRectCopy3; }
	const Rect *getScreenRectCopy4() const { return &_screenRectCopy4; }
	const Rect *getBottomBandRect() const { return &_bottomBandRect; }
	int getPrimarySprite() const { return _primarySprite; }
	int getScreen2Sprite() const { return _screen2Sprite; }
	int getSecondarySprite() const { return _secondarySprite; }
	int getZBufferSprite() const { return _zBufferSprite; }
	GMouse *getMouse() const { return _mouse; }
	int getBufferCount() const;
	Rect clientToScreenRect(const Rect *clientRect) const;
	Point *getMousePosition(Point *position);
	void setMousePosition(const Point *position);
	void fillRects(uint32 color, const Rect *rects, int32 count);
	void flip();
	void lockSoftwareBuffers();
	void unlockSoftwareBuffers();
	bool drawPaintIndicator(bool second, int red, int green, int blue);
	void createDisplaySprites();
	void releaseDisplaySprites();
	void setMouse(GMouse *mouse) { _mouse = mouse; }

	// Display surfaces, gamma and presentation (engine/engine_presentation.cpp)
	void setupDisplay();
	void releaseDisplay();
	void presentBackBuffer(const Rect *clientRect);
	void applyGammaRamp(float gamma);
	static Point resolveStartupResolution(bool hasWidth, int32 width, bool hasHeight, int32 height);
	static bool parseRasterizerName(const char *name, int *type);
	static Common::String getRasterizerTypeName(int type);
	const DisplayConfig &getDisplayConfig() const { return _displayConfig; }
	GSurface *getBackBufferSurface() const { return _backBufferSurface; }
	const int32 *getSoftRowOffsets() const { return _softRowOffsets; }
	bool hasGammaControl() const { return _backBufferPixels != nullptr; }
	SoftLightTables *getSoftLightTables() const { return _softLightTables; }
	SoftMultiplyTables *getSoftMultiplyTables() const { return _softMultiplyTables; }
	uint32 getDisplayFlags() const { return _displayFlags; }
	uint32 getDisplayFallbackFlags() const { return _displayFallbackFlags; }
	const Point *getViewportOrigin() const { return &_viewportOrigin; }

	// Frame loop (engine/engine_loop.cpp); renderFullFrame, updateResources and onSceneChanged are defined by the game engine members
	bool pumpMessages();
	void runFrame();
	void renderFullFrame(int32 time);
	void updateResources(uint32 elapsed);
	void onSceneChanged(int redraw);

	static void appendToSemicolonList(Common::String *list, const Common::String &item);
	static void prependToSemicolonList(Common::String *list, const Common::String &item);
	static Common::String prependCharToString(char character, const Common::String &text);
	static bool copyStringTruncating(char *destination, const char *source, int32 size, int32 length);
	static bool copyStringToBuffer(char *destination, const Common::String &text, int32 size);
	static bool stringToFourCC(const char *text, uint32 *value, bool exactLength);

	static bool skipPastChar(const char **text, char delimiter);
	static const char *toString(bool value);
	static Common::String toString(char value);
	static Common::String toString(uint8 value);
	static Common::String toString(int16 value);
	static Common::String toString(uint16 value);
	static Common::String toString(int32 value);
	static Common::String toString(unsigned long value);
	static Common::String toString(uint32 value);
	static Common::String toString(float value);
	static Common::String toString(double value);
	static Common::String toString(const Vec3 *value);
	static Common::String toString(const Vec2 *value);
	static Common::String toString(const Rect *value);
	static Common::String toString(const Vec4 *value);
	static Common::String toString(const Point *value);
	static Common::String handleToString(uint32 handle);
	static bool handleFromString(const char *text, int *handle);

	static bool fromString(const char *text, bool *value);
	static bool fromString(const char *text, char *value);
	static bool fromString(const char *text, uint8 *value);
	static bool fromString(const char *text, int16 *value);
	static bool fromString(const char *text, uint16 *value);
	static bool fromString(const char *text, int32 *value);
	static bool fromString(const char *text, unsigned long *value);
	static bool fromString(const char *text, uint32 *value);
	static bool fromString(const char *text, float *value);
	static bool fromString(const char *text, double *value);
	static bool fromString(const char *text, Vec3 *value);
	static bool fromString(const char *text, Vec2 *value);
	static bool fromString(const char *text, Rect *value);
	static bool fromString(const char *text, Vec4 *value);
	static bool fromString(const char *text, Point *value);

	static int32 base64Encode(const byte *data, int32 size, char *out);
	static int32 base64Decode(const char *text, byte *out, int32 maxBytes);
};

extern Gk3Engine *g_engine;
#define SHOULD_QUIT ::Gk3::g_engine->shouldQuit()

} // End of namespace Gk3

#endif // GK3_H
