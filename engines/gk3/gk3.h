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
#include "common/list.h"
#include "common/util.h"
#include "common/system.h"
#include "common/error.h"
#include "common/random.h"
#include "common/str.h"
#include "engines/engine.h"

#include "gk3/detection.h"
#include "gk3/base/rect.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/display_config.h"

namespace Gk3 {

class AnimTypeRegistry;
class App;
class BarnFileMgr;
class BlitFx;
class ClassInfo;
class FileMgr;
class Font;
class GAnim;
class GBitmap8;
class GModel;
class GMouse;
class GRenderOptions;
class GResource;
class GResourceTable;
class GScene;
class GSoundMgr;
class SoundResource;
class GSprite;
class GStream;
class GSurface;
class GTexture;
class InterfaceMgr;
class InventoryLayer;
class Notify;
class PathFileMgr;
class Persist;
class PtrArray;
class PersistProgress;
class Point;
class Rect;
class Registry;
class Scene;
class Stage;
class SoftLightTables;
class SoftMultiplyTables;
class Vec2;
class Vec3;
class Vec4;
class BoundingBox;
class BoundaryMesh;
class GCamera;
class GameLayer;
class Matrix4x3;
class ModelTypeRegistry;
class RectList;
struct GSceneSWCacheLevel;
struct GSceneSWState;
class GMousePainter;
class GPauseCookie;
class GNotifyTargetList;
struct GSceneSWSurfaceRecord;
struct SoftPolygon;
struct SoftEdge;
struct SoftSpan;
struct GVertex;
struct ModelDrawState;
struct Plane;
struct SoftRasterState;
struct PixelFormatInfo;

enum ExecutableMode {
	kExecutableModeProduction = 1,
	kExecutableModeDebug = 2,
	kExecutableModeRelease = 3
};

class Gk3Engine : public Engine {
public:
	enum {
		kLineTokenCount = 20,
		kLineTokenSize = 1000
	};

	static const uint32 kNoStringLimit = 0xFFFFFFFF;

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
	SoftRasterState *_rasterState = nullptr;
	GCamera *_camera = nullptr;
	ModelTypeRegistry *_modelTypeRegistry = nullptr;
	AnimTypeRegistry *_animTypeRegistry = nullptr;
	GSoundMgr *_soundMgr = nullptr;
	int _lastSoundId = 0;
	Common::List<SoundResource *> *_soundResourceCache = nullptr;
	float _decodeSizeSafetyFactor = 1.0f;
	Common::Array<int> _reportedAnimNotifyIds;
	Vec3 _lightPosition = { 10.0f, 10.0f, 10.0f };
	Vec3 _shadowLightPosition = { 10.0f, 10.0f, 10.0f };
	int _shadowType = 0;
	int _shadowTexture = 0;
	bool _shadowsEnabled = true;
	byte *_savedViewportColor = nullptr;
	byte *_savedViewportDepth = nullptr;
	int32 _savedViewportWidth = 0;
	int32 _savedViewportHeight = 0;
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
	char _lineTokens[kLineTokenCount][kLineTokenSize];
	char *_commaTokenCursor = nullptr;
	char *_splitCursor = nullptr;
	Common::String _lineFileName;
	int32 _lineNumber = 0;
	Scene *_currentScene = nullptr;
	bool _ignoreSceneChanged = false;
	bool _incrementalRendering = false;
	int32 _redrawFramesLeft = 0;
	bool _sheepDebugFlagStandInWarned = false;
	int _nounGroupIterKey = 0;
	int _nounGroupIterIndex = 0;
	int _nounGroupMemberIterKey = 0;
	int _nounGroupMemberIterIndex = 0;
	uint16 _stageTimerNextSerial = 0;
	Stage *_stageInstance = nullptr;
	bool _animInterpolationEnabled = true;
	const char *_animDefaultExtension = ".anm";
	uint32 _animEventSequence = 0;
	uint16 _notifyTargetSerialCounter = 1;
	int _autoBitmap8Counter = 0;
	int _autoSpriteCounter = 0;
	int _autoTextureCounter = 0;
	uint16 _resourceSerialCounter = 1;
	uint16 _barnViewIdCounter = 1;
	uint16 _barnResourceIdCounter = 1;
	uint16 _fileHandleSerialCounter = 0;
	uint16 _notifyLinkMagicCounter = 0;
	uint16 _sheepObjectMagicCounter = 0;
	uint16 _sheepMachineMagicCounter = 0;
	int _sheepCommandCounter = 0;
	GMousePainter *_mousePainter = nullptr;
	GMousePainter *_defaultMousePainter = nullptr;
	GNotifyTargetList *_notifyTargetList = nullptr;
	GSceneSWState *_sceneSWState = nullptr;

	int32 getEngineTime() const;

	void createResourceTables();
	void freeResourceTables();
	static int makeResourceHandle(const GResource *resource, int32 index);
	void *getHandleObject(GResourceTable *table, int handle, const char *function);
	GResource *findLeastRecentlyUsed(GResourceTable **tables, int32 count);
	GResource *findOldestUnlocked(GResourceTable *sprites, GResourceTable *textures);
	static void copyViewportRect(byte *destination, int32 destinationPitch, int32 destinationX, int32 destinationY, const byte *source, int32 sourcePitch, int32 sourceX, int32 sourceY, int32 width, int32 height);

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
	App *getApp() const { return _app; }
	Scene *getCurrentScene() const { return _currentScene; }
	void setCurrentScene(Scene *scene) { _currentScene = scene; }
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
	static bool isDeveloperMode() { return getExecutableMode() == kExecutableModeRelease; }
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
	static bool stringsEqual(const char *first, const char *second, uint32 maxCount);
	static bool stringsDiffer(const char *first, const char *second, uint32 maxCount);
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
	int loadAnimHandle(const char *name, int factoryId, int loadNow);
	AnimTypeRegistry *getAnimTypeRegistry();
	int loadSceneHandle(const char *name, int loadNow);

	// Hooks used by the animation classes; defined by the graphics, game engine and audio packages
	void setModelVisible(int model, bool visible);
	void setMeshVisible(int model, int mesh, bool visible);
	void setMeshGroupVisible(int model, int mesh, int group, bool visible);
	void setModelGroupTexture(int model, int mesh, int group, int texture);
	int32 getModelMeshCount(int model);
	int32 getModelMeshGroupCount(int model, int mesh);
	BoundingBox *getModelBoundingBox(int model);
	void setSceneModelTexture(int scene, const char *modelName, int texture);
	void setSceneModelVisible(int scene, const char *modelName, int visible);
	void startMorph(int anim, int32 targetFrame, int32 frameCount, const Notify *notify);
	void onIllegalAnimNotify(int anim, int32 frame, const char *text);
	int getNotifyHandle() const;
	GSoundMgr *getSoundMgr() const;
	int nextSoundId() { return ++_lastSoundId; }
	bool getAnimInterpolationEnabled() const { return _animInterpolationEnabled; }
	void setAnimInterpolationEnabled(bool enabled) { _animInterpolationEnabled = enabled; }
	const char *getAnimDefaultExtension() const { return _animDefaultExtension; }
	void setAnimDefaultExtension(const char *extension) { _animDefaultExtension = extension; }
	uint32 &getAnimEventSequence() { return _animEventSequence; }
	uint16 &getNotifyTargetSerialCounter() { return _notifyTargetSerialCounter; }
	int &getAutoBitmap8Counter() { return _autoBitmap8Counter; }
	int &getAutoSpriteCounter() { return _autoSpriteCounter; }
	int &getAutoTextureCounter() { return _autoTextureCounter; }
	uint16 &getResourceSerialCounter() { return _resourceSerialCounter; }
	uint16 &getBarnViewIdCounter() { return _barnViewIdCounter; }
	uint16 &getBarnResourceIdCounter() { return _barnResourceIdCounter; }
	uint16 &getFileHandleSerialCounter() { return _fileHandleSerialCounter; }
	uint16 &getNotifyLinkMagicCounter() { return _notifyLinkMagicCounter; }
	uint16 &getSheepObjectMagicCounter() { return _sheepObjectMagicCounter; }
	uint16 &getSheepMachineMagicCounter() { return _sheepMachineMagicCounter; }
	int &getSheepCommandCounter() { return _sheepCommandCounter; }
	GMousePainter *getMousePainter() const { return _mousePainter; }
	GMousePainter **getMousePainterSlot() { return &_mousePainter; }
	void setMousePainter(GMousePainter *painter) { _mousePainter = painter; }
	GMousePainter *getDefaultMousePainter() const { return _defaultMousePainter; }
	void setDefaultMousePainter(GMousePainter *painter) { _defaultMousePainter = painter; }
	GNotifyTargetList *getNotifyTargetList() const { return _notifyTargetList; }
	GSceneSWState *getSceneSWState() const { return _sceneSWState; }
	Common::List<SoundResource *> *getSoundResourceCache() const { return _soundResourceCache; }
	void setSoundResourceCache(Common::List<SoundResource *> *cache) { _soundResourceCache = cache; }
	float getDecodeSizeSafetyFactor() const { return _decodeSizeSafetyFactor; }
	void setDecodeSizeSafetyFactor(float factor) { _decodeSizeSafetyFactor = factor; }
	bool isInFatalError() const;

	// Hooks used by the 3D model classes; defined by the engine, camera, scene and renderer packages
	ModelDrawState *getModelDrawState() const { return _modelDrawState; }
	int32 getFrameRate() const;
	float getCameraHeading() const;
	const Vec3 *getLightPosition() const;
	const Vec3 *getCameraPosition();
	void setGlobalLight(const Vec3 *position);
	int getShadowType() const;
	bool getDebugManagerFlag(int flag) const;
	bool takeSheepDebugFlagStandInWarning() {
		bool first = !_sheepDebugFlagStandInWarned;
		_sheepDebugFlagStandInWarned = true;
		return first;
	}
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
	static bool pointInTriangle(const Vec3 *point, const Vec3 *triangle, const Plane *plane, const Vec2 *uvs, Vec2 *hitUv);
	static bool pushSphereOutOfTriangleFace(Vec3 *center, float radius, const Plane *plane, const Vec3 *triangle);
	static bool pushSphereOutOfTriangleEdges(Vec3 *center, float radius, const Plane *plane, const Vec3 *triangle);
	static int32 getClipFlags(const float *points, int32 count, int32 stride);
	static void drawWireBox(const Vec3 *corners, uint32 color);
	static void drawPerspectiveTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors, bool translucent);
	static void drawAffineTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors);
	static void drawFlatTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors);
	static void drawFacesHardware(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors, bool shadowPass);

	// Renderer state and engine hooks of the geometry, clipping and software rasterizer functions; the hooks are defined by the camera, scene and engine packages
	SoftRasterState *getRasterState();
	void releaseRasterState();
	GCamera *getCamera() const;
	float getCameraAspectScale() const;
	float getCameraFovScale() const;
	void getCameraViewToWorld(Matrix4x3 *out);
	const Vec3 *getShadowLightPosition() const;
	bool getShadowsEnabled() const;
	int getDefaultShadowTexture() const;
	static void beginSceneHardware();
	static void endSceneHardware();
	static void drawWireLineHardware(GVertex *vertices, int32 count);
	void setupView();
	int32 beginScene();
	void endScene();

	// Geometry helpers (engine/engine_geometry.cpp)
	static float angleDifference(float first, float second);
	static bool isAngleWithin(float first, float second, float tolerance);
	static float wrapAngleTwoPi(float angle);
	static Vec2 *pixelToWorld(Vec2 *out, const Point *size, const Vec2 *worldSize, const Point *pixel);
	static bool segmentPlaneIntersect(const Vec3 *start, const Vec3 *end, const Plane *plane, Vec3 *hit);
	static bool pointInPolygon2D(const Vec2 *point, const Vec2 *polygon, int32 vertexCount);
	static bool pointInTriangle2D(const Vec2 *point, const Vec2 *first, const Vec2 *second, const Vec2 *third);
	static Vec3 *projectPointOnPlane(Vec3 *out, const Vec3 *point, const Plane *plane);
	static Vec3 *closestPointOnSegment(Vec3 *out, const Vec3 *point, const Vec3 *first, const Vec3 *second);
	static bool segmentIntersectsSphere(const Vec3 *start, const Vec3 *end, const Vec3 *center, float radiusSquared);
	static void unprojectScreenPoint(const Point *screenPoint, Vec3 *outNear, Vec3 *outFar);
	static void projectVertices(GVertex *vertices, int32 count);

	// Clipping and drawn extents (engine/engine_clip.cpp)
	static int32 clipPolygon(GVertex *vertices, int32 count, uint32 clipFlags, int32 interpolate);
	static int32 clipPolygonToPlane(GVertex *destination, const GVertex *source, int32 count, const Plane *plane, int32 interpolate);
	static int32 getClipFlagsIndexed(const Vec3 *points, const uint16 *indices, int32 count);
	static bool isSphereInFrustum(const Vec3 *center, float radius);
	static uint32 getSphereClipFlags(const Vec3 *center, float radius, uint32 clipFlags);
	static void drawWireLine(const Vec3 *first, const Vec3 *second, uint32 color);
	static bool getDefaultIncrementalRendering();

	// Software rasterizer: flat triangles, lines, blend masks (engine/engine_raster_flat.cpp)
	static int32 floatToInt32(double value);
	static int32 floatBitsToInt(float value);
	static float intBitsToFloat(int32 value);
	static void drawFlatRows(int32 yStart, int32 yEnd);
	static void projectFlatVertices(GVertex *vertices, int32 count);
	static void drawFlatTriangle(GVertex *first, GVertex *second, GVertex *third);
	static void drawLines(GVertex *vertices, int32 count);
	static uint32 packRgbPixel(uint32 red, uint32 green, uint32 blue);
	static void initBlendMasks();
	static void endSceneSoftware();

	// Software rasterizer: perspective correct textured triangles (engine/engine_raster_textured.cpp)
	static void projectPerspectiveVertices(GVertex *vertices, int32 count);
	static void premultiplyTexCoords(GVertex *vertices, int32 count);
	static void selectTriangleMipLevel(const GVertex *first, const GVertex *second, const GVertex *third);
	static void drawTexturedTriangle(GVertex *first, GVertex *second, GVertex *third);
	static void drawScanlines(int32 yStart, int32 yEnd);
	static void drawTexturedRows(int32 yStart, int32 yEnd);
	static void drawBlendedRows(int32 yStart, int32 yEnd);
	static void drawSpanPixels(int32 count);
	static void buildSpanLoopLit(uint32 color);
	static void buildSpanLoopLitColorKey(uint32 color);
	static void buildSpanLoopOpaque();
	static void buildSpanLoopColorKey();
	static void buildSpanLoopShadow();

	// Software rasterizer: affine textured triangles (engine/engine_raster_affine.cpp)
	static void projectAffineVertices(GVertex *vertices, int32 count);
	static void setupAffineTexelAddressing();
	static void selectAffineTriangleMipLevel(const GVertex *first, const GVertex *second, const GVertex *third);
	static void scaleTexCoordsToTexels(GVertex *vertices, int32 count);
	static void drawAffineTriangle(GVertex *first, GVertex *second, GVertex *third);
	static void drawAffineRows(int32 yStart, int32 yEnd);
	static void prepareAffineRowsOpaque(uint32 color);
	static void prepareAffineRowsColorKey(uint32 color);
	static void drawAffineRowsOpaque(int32 yStart, int32 yEnd);
	static void drawAffineRowsColorKey(int32 yStart, int32 yEnd);

	// Software scene rasterizer: scan buffers and span sorter (engine/engine_raster_scan.cpp), span drawing (engine/engine_raster_span.cpp), surface cache baking (engine/engine_raster_bake.cpp)
	static void reserveScanBuffers(int32 maxSpans, int32 maxEdges, int32 maxVertices, int32 maxPolygons);
	static void resizeScanBuffers(int32 maxSpans, int32 maxEdges, int32 maxVertices, int32 maxPolygons);
	static void freeScanBuffers();
	static void beginScanFrame();
	static void resolveVisibleSpans();
	static GVertex *allocScanVertices(int32 count);
	static void addScanPolygon(int32 vertexCount, GSceneSWSurfaceRecord *record, uint32 sortKey);
	static void drawSurfacePolygons(SoftPolygon *polygon);
	static void bakeCacheLevelLightmapped(GSceneSWCacheLevel *entry, GSurface *lightMap, GTexture *texture, int level, const Vec2 *uvOrigin);
	static void bakeCacheLevelSolidLight(GSceneSWCacheLevel *entry, GTexture *texture, int level, const Vec2 *uvOrigin, uint32 color);
	static void bakeCacheLevelUnlit(GSceneSWCacheLevel *entry, GTexture *texture, int level, const Vec2 *uvOrigin);
	static void resampleTextureMipUnlit(GSceneSWCacheLevel *entry, GTexture *texture, int level);
	static void resampleSurfaceUnlit(GSceneSWCacheLevel *entry, GSurface *surface);
	static void activateEdgesAtScanline();
	static void emitSpan(SoftPolygon *polygon, int32 xStart, int32 xEnd);
	static void drawPolygonSpans(SoftPolygon *polygon);
	static void setupPolygonGradients(SoftPolygon *polygon);
	static void drawEdgeSpans(SoftEdge *edge);
	static void drawSpanPerspective(const SoftSpan *span);
	static void modulateTextureByLightmap(GSceneSWCacheLevel *dest, const uint16 *textureBits, const uint16 *lightBits, const Vec2 *uvOrigin);
	static void bakeLightmapCell(uint16 *destRow, int32 u, int32 v);
	static void bakeFlatLightRow(uint16 *destRow, int32 count);
	static void bakeGradientLightRow(uint16 *destRow);
	static void modulateTextureByLightmapBilinear(GSceneSWCacheLevel *dest, const uint16 *textureBits, const uint16 *lightBits, const Vec2 *uvOrigin);
	static void modulateTextureBySolidLight(GSceneSWCacheLevel *dest, const uint16 *textureBits, const Vec2 *uvOrigin, uint32 color);
	static void convertTextureUnlit(GSceneSWCacheLevel *dest, const uint16 *textureBits, const Vec2 *uvOrigin);
	static void resampleBitsUnlit(GSceneSWCacheLevel *dest, const uint16 *sourceBits);

	// Shadow helpers (engine/engine_shadow.cpp)
	static void drawShadowQuad(const Vec3 *corner0, const Vec3 *corner1);
	static void fillShadowTriangle(GVertex *first, GVertex *second, GVertex *third);
	static void fillShadowRows(int32 firstRow, int32 endRow);
	static Vec2 *minPoint2(Vec2 *out, const Vec2 *first, const Vec2 *second);
	static Vec2 *maxPoint2(Vec2 *out, const Vec2 *first, const Vec2 *second);

	// Models (engine/engine_models.cpp)
	typedef int (*ModelCallback)(GModel *model, void *argument);
	typedef int (*ModelHandleCallback)(int handle, void *argument);

	ModelTypeRegistry *getModelTypeRegistry();
	int findOrCreateModel(const char *name, int type, int loadNow);
	int cloneModel(int sourceHandle, const char *newName);
	int lockModel(int model);
	int unlockModel(int model);
	int unloadModel(int model);
	int isMeshVisible(int model, int mesh);
	int isMeshGroupVisible(int model, int mesh, int group);
	int isModelVisible(int model);
	void setModelTransform(int model, const Matrix4x3 *matrix, int mesh);
	void getModelTransform(int model, Matrix4x3 *destination, int mesh);
	void getModelMeshGroupVertices(int model, int mesh, int group, Vec3 *destination, int32 first, int32 count, bool transform);
	void getModelName(int model, char *destination, int32 size);
	BoundaryMesh *createBoundaryMesh(int model, int buildFlag);
	int pickModel(const int *models, int32 count, const Point *screenPoint, Vec3 *hit);
	int pickModelBySegment(const int *models, int32 count, const Vec3 *start, const Vec3 *end, Vec3 *hit);
	void setModelLodDistance(int model, float distance);
	float getModelLodDistance(int model);
	void buildModelLodKeys(int model, float distance, int32 count);
	int hasModelLodKeys(int model);
	void saveModel(int model, int useName);
	void setModelSWAmbientRange(int model, float range);
	void setModelShadowEnabled(int model, bool enabled);
	void setModelShadowTexture(int model, int texture);
	void unloadUnlockedModels();
	void refreshModelTexture(int model, int texture);
	int isModelBillboard(int model);
	void setModelAutoSmoothing(int model, bool enabled);
	int forEachModelHandle(ModelHandleCallback callback, void *argument);
	int forEachModel(ModelCallback callback, void *argument);
	void drawModels(const int *handles, int32 count, Rect *outRects, int unused);

	// Scenes (engine/engine_scenes.cpp)
	int loadScene(const char *name, const char *lightMapName, int loadNow);
	bool hasSceneModel(int scene, const char *name);
	int isSceneModelVisible(int scene, const char *name);
	int lockScene(int scene);
	int unlockScene(int scene);
	void unloadSceneIfUnlocked(int scene);
	void getSceneName(int scene, char *buffer, int32 size);
	int pickSceneScreenPoint(int scene, const Point *point, char *outModelName, char *outTextureName, int32 nameSize, Vec3 *outPoint);
	int traceSceneRay(int scene, const Vec3 *start, const Vec3 *end, char *outModelName, int32 nameSize, Vec3 *outPoint, const char *modelName, uint32 *outTexel, int32 *outLightColor, char *outTextureName);
	void setSceneLightMapName(int scene, const char *name);
	void reloadScene(int scene);
	void renderScene(int scene, int argument);
	void unloadUnlockedScenes();
	BoundingBox *getSceneModelBounds(BoundingBox *out, int scene, const char *name);
	void setAllSceneModelsVisible(int scene, int visible);
	void invalidateSceneTexture(int scene, int texture);
	void rebuildSceneSurfaces(int scene);
	void uploadSceneLightmaps(int scene);

	// Camera, viewport and shadow settings (engine/engine_camera.cpp)
	void setCameraHeading(float heading, int update);
	void setCameraPitch(float pitch, int update);
	void setCameraTarget(const Vec3 *target, int update);
	void setCameraFromPosition(const Vec3 *eye);
	void setCameraDistance(float distance, int update);
	float getCameraPitch() const;
	const Vec3 *getCameraTarget();
	static Vec3 *getCameraDirection(Vec3 *outDirection);
	float getCameraDistance() const;
	void updateCamera();
	void setShadowType(int type, int shadowSprite);
	void getViewport(Rect *out, float *nearDistance, float *farDistance, float *fov);
	void setViewport(const Rect *rect, float nearDistance, float farDistance, float fov, int rebuild);
	void clearViewport(uint32 color, int clearColor, int clearDepth);
	void saveViewport();
	void restoreViewportColor(const RectList *clipRects);
	void restoreViewportDepth(const RectList *clipRects);
	void recreateViewportSurfaces();

	// Game engine members used by the viewport classes; defined by the game engine package
	int getCurrentBuffer() const;
	int getPreviousBuffer() const;
	void addDirtyRect(const Rect *rect);
	void blitSpriteClipped(int destination, int sprite, const Point *position, const Rect *sourceRect, const RectList *clip, const BlitFx *fx);
	bool getIncrementalRendering() const;
	void setIncrementalRendering(bool enable, bool saveToIni);
	void updateAllModelLights();
	bool swapIgnoreSceneChanged(bool ignore);
	void setRedrawFrames(int32 frames);

	// Hooks used by the scene classes; defined by the game engine and animation packages
	Registry *getRegistry() const;
	void addDirectoryIfNetPathAllowed(const char *netPath);
	void initAnimModel(int anim, int model);
	void unloadAnimIfUnlocked(int anim);
	GameLayer *getSceneLayer() const;
	GameLayer *getInsetLayer() const;
	InventoryLayer *getInventoryLayer() const;

	// Hooks used by the camera classes; defined by the input, sound, graphics and conversation packages
	bool isKeyDown(int keyCode) const;
	int getCameraKeyFlags();
	int getAsyncModifierFlags();
	bool hasCurrentConversation();
	void setListener(const Vec3 *position, float yaw, float pitch);
	static void constrainToBoundaries(float *position, const float *target, float radius, PtrArray *meshes, PtrArray *models);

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

	// Graphics start-up and shutdown (engine/engine_graphics_init.cpp)
	void initGraphics();
	void releaseGraphics();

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

	// Text file parsing helpers of the animation and data file readers; defined by the text parsing package
	static bool readConfigLine(GStream *stream, char *destination, int32 size, int32 *lineNumber, bool stripComments = true);
	static char *getNextToken(char *destination, int32 size, char *source);
	static char *parseNextInt(int32 *value, char *source);
	static char *parseNextFloat(float *value, char *source);
	static char *parseNextVec3(Vec3 *value, char *source);
	static bool readInt(GStream *stream, int32 *value, int32 *lineNumber);
	static char *skipWhitespace(char *text);

	// Line tokenizer and value parsers of the SIF and NVC readers (engine/engine_line_tokens.cpp)
	static bool isBlankLine(const char *text);
	static bool isCommentLine(const char *text);
	static int parseNoun(const char *name);
	static bool isValidTimeblock(int timeblock);
	static bool isDay1Timeblock(int timeblock);
	static bool isDay2Timeblock(int timeblock);
	static bool isDay3Timeblock(int timeblock);
	char *splitTokens(char *text, const char *delimiters);
	char *nextCommaToken(char *line);
	char *getLineToken(int32 index) { return _lineTokens[index]; }
	void setLineSource(const char *fileName, int32 lineNumber);
	void setLineNumber(int32 lineNumber) { _lineNumber = lineNumber; }
	const char *getLineFileName() const { return _lineFileName.c_str(); }
	int32 getLineNumber() const { return _lineNumber; }
	bool parseFirstToken(char *token, char *destination);
	bool parseNextToken(char *destination);
	bool parseFloat(float *value);
	bool parseAngle(float *value);
	bool parseVec2(Vec2 *value);
	bool parseAngle2(Vec2 *value);
	bool parseVec3(Vec3 *value);
	bool parseRect4(Vec4 *value);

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

	// Game tables and services of the flag, stage and action classes (engine/engine_game_tables.cpp)
	static bool isValidNoun(int noun);
	static bool isValidFlag(int flag);
	static bool isValidIntVar(int var);
	static bool isValidActorIndex(int actor);
	static bool isValidInvItem(int item);
	static bool isValidLocation(int location);
	static bool isValidScoreIndex(int index);
	static int getInvItemInitialStatus(int item);
	static int getCasePriority(int caseId);
	static int getScorePoints(int index);
	static bool isSectionLine(char *text);
	bool parseBracedToken(char *destination);
	int nextNounGroup(int noun);
	int nextNounGroupMember(int group);
	static bool hasGameState();
	static bool hasFlagMgr();
	static bool hasStageMgr();
	static bool hasScoreMgr();
	Stage *getStageInstance() const { return _stageInstance; }
	void setStageInstance(Stage *stage) { _stageInstance = stage; }
	uint16 takeStageTimerSerial() { return _stageTimerNextSerial++; }
	uint16 getStageTimerSerial() const { return _stageTimerNextSerial; }
	void setStageTimerSerial(uint16 serial) { _stageTimerNextSerial = serial; }

	// Game engine hooks used by the game state and stage classes; defined by the game engine package
	void setCurrentDisc(int disc, int unused);
	int getCurrentDisc() const;
	void redrawWithWaitCursor(int first, int second);
	void setSkipFrames(int frames);
	void flushInputMessages();
	void doFrame(int first, int second, int third);
	void invalidateScreen();
	const Point *getWindowOrigin() const { return &_windowOrigin; }
	void advanceGameTime(int32 milliseconds);
	void unloadUnlockedAnims();

	// Hooks and state of the interface classes (interface/, engine/engine_interface.cpp); the hooks are defined by the game engine and font packages
	void resetMouseState();
	int getButtonAndModifierState(int async);
	int onMouseMove(const Point *position);
	void pauseAnimsAndSounds(GPauseCookie *cookie);
	void resumeAnimsAndSounds(GPauseCookie *cookie);
	static bool collectPausedSound(int soundHandle, int userData);
	void resumeAnim(uint16 handle);
	Common::String getMappedString(const char *section, const char *key, bool reportMissing);
	static bool persistFont(Persist *persist, const char *name, Font **font);
	uint32 *getCursorSpecAllowFadingCookie() { return &_cursorSpecAllowFadingCookie; }
	int getHideCursorCount() const { return _hideCursorCount; }
	void setHideCursorCount(int count) { _hideCursorCount = count; }
	bool getHideCursorOldFading() const { return _hideCursorOldFading; }
	void setHideCursorOldFading(bool fading) { _hideCursorOldFading = fading; }

private:
	uint32 _cursorSpecAllowFadingCookie = 0;
	GPauseCookie *_pausingCookie = nullptr;
	int _hideCursorCount = 0;
	bool _hideCursorOldFading = false;
};

extern Gk3Engine *g_engine;
#define SHOULD_QUIT ::Gk3::g_engine->shouldQuit()

} // End of namespace Gk3

#endif // GK3_H
