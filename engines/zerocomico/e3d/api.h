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

#ifndef ZEROCOMICO_E3D_API_H
#define ZEROCOMICO_E3D_API_H

#include "common/events.h"
#include "common/path.h"
#include "common/scummsys.h"

#include "zerocomico/e3d/body.h"
#include "zerocomico/e3d/camera_light.h"
#include "zerocomico/e3d/display.h"
#include "zerocomico/e3d/material.h"
#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/mesh.h"
#include "zerocomico/e3d/physics.h"
#include "zerocomico/e3d/render.h"
#include "zerocomico/e3d/scene.h"
#include "zerocomico/e3d/system.h"
#include "zerocomico/e3d/tokenizer.h"

namespace ZeroComico {
namespace E3d {

struct StepCallbacks {
	StepCallback function[4] = {};
	int argument[4] = {};
};

struct ViewportState {
	float x0 = 0.0f;
	float y0 = 0.0f;
	float x1 = 0.0f;
	float y1 = 0.0f;
	float centerX = 0.0f;
	float centerY = 0.0f;
};

struct MeshVisitor {
	void (*callback)(Mesh *mesh, MeshVisitor *visitor, int first, int count) = nullptr;
};

class E3dApi {
public:
	DebugLog _debugLog;
	Timing _timing;
	InputState _inputState;
	PathTools _paths;
	ListPoolRegistry _listPools;
	TokenizerMacros _tokenizerMacros;
	PixelFormatList _pixelFormats;
	DisplayFramework _displayFramework;
	DeviceList _deviceList;
	DisplayDriver _defaultDriverObject;
	DisplayDevice *_displayDevice;
	DisplayBase *_display;
	RenderInterfaceBase *_renderInterface;
	RenderInterface _defaultRenderInterface;
	RenderInterfaceBase _defaultRenderInterfaceBase;
	RenderContext *_currentRenderContext;
	DeviceRecord *_deviceTable;

	ObjectList _sceneList;
	ObjectList _fontList;
	ObjectList _textureEffects;
	ObjectList _textures;
	int32 _textureMemoryUsed;
	Material *_shadowMapMaterial;
	bool _destroyAllRunning;

	Scene *_currentScene;
	Camera *_currentCamera;
	Mesh *_lastFoundMesh;
	Light *_lastFoundLight;
	Body *_lastFoundBody;
	SensorSet *_lastFoundSensorSet;
	ParticleSystem *_lastFoundParticles;
	ObjectList *_currentRenderInterfaceMaterials;
	Font *_systemFont;
	int _systemFontFailed;
	SceneNameBuffers _sceneNameBuffers;
	VertexTransform _vertexTransform;
	Camera _staticCamera1;
	Camera _staticCamera2;
	ViewportState _viewport;
	ViewportState _savedViewport;
	float _savedWindowWidth;
	float _savedWindowHeight;
	float _windowWidth;
	float _windowHeight;
	float _currentClipFront;
	Color4 _neutralMasterColor;
	Color4 *_sceneMasterColor;
	int _defaultProgressCounter;
	int *_progressCounter;
	void (*_progressHook)();
	int _verboseLogging;
	int _logFlags;
	int _systemStatus;
	int _goFlag;
	int _windowShowMode;
	int _quitOnF12;
	bool _quitRequested;
	bool _closeDeferred;
	bool _closePending;
	int32 _uiScale;
	bool _screenTracking;
	int32 _screenWidth;
	int32 _screenHeight;
	bool _screenChangePending;
	uint32 _screenChangeTime;
	bool _defaultShutdownHook;
	void (*_quitCallback)();
	void (*_shutdownCallback)();
	void (*_charHook)(int *character);
	void (*_keyHook)(int *key);
	int (*_postDrawCallback)(FrameStats *stats);
	void *_moduleInstance;
	int _mouseButtonLeft;
	int _mouseButtonRight;
	int _mouseX;
	int _mouseY;
	int _lastChar;
	int _lastKey;
	int _altModifier;
	uint8 *_keyboardState;
	char *_logBuffer;
	char *_logWritePointer;
	float _flyStep;
	float _flySpeed;
	float _flyMoveForward;
	float _flyMoveSide;
	float _flyMoveVertical;
	float _flyYaw;
	float _flyPitch;
	float _walkForward;
	float _walkSide;
	float _walkTurn;
	float _walkVertical;
	int _frameLimitEnabled;
	int _frameTimerReset;
	Common::String _versionString;
	PixelFormat _pixelFormatArgb32;
	PixelFormat _pixelFormatRgb24;
	PixelFormat _pixelFormatRgb32;
	PixelFormat _pixelFormatRgb32Depth5;
	PixelFormat _pixelFormatArgb32Depth5;
	PixelFormat _pixelFormatRgb565;
	PixelFormat _pixelFormatRgb555;
	PixelFormat _pixelFormatIndexed8;

	E3dApi();
	~E3dApi();

	void *begin(void *instance);
	DisplayBase *open(int width, int height, int bits, void *window);
	void *get(int selector, int argument, int *count);
	Scene *create(int kind, const char *name);
	int shutdown();
	static bool scriptWordCallback(Scene *scene, Tokenizer *tokenizer, char *word);
	int frameCallbackTrampoline();
	Camera *setCamera(const char *name);
	int loadFile(Scene *scene, const char *path);
	int processSceneCommand(Scene *scene, const char *command);
	bool fileExists(const char *path);
	Common::Path makeGamePath(const char *name);
	TextureEffect *findTextureEffect(int index);
	void callTextureEffect(Texture *texture, int argument);
	bool isFlagZero();
	void setShutdownCallback(void (*callback)());
	void callShutdownHook();
	int activateHook(void *window, uint32 parameter);
	int waitMessage();
	int pollMessage();
	void dispatchEvent(const Common::Event &event);
	int isRunning();
	void setCloseDeferred(bool deferred);
	int getSystemStatus();
	void logPrintf(const char *format, ...);
	float *updateFlyKeyboard(Camera *camera);
	float *updateWalkKeyboard(Camera *camera, float reset);

	int openPack(const char *path);
	int setDataRoot(const char *path);
	const char *init(void *moduleHandle);
	RenderInterfaceBase *selectDevice(int index);
	int moveWindow(float x, float y);
	int closeDisplay();
	bool resizeDisplay(int newWidth, int newHeight);
	bool resizePixmaps(int newWidth, int newHeight, int newPitch);
	void setWindowSize(int newWidth, int newHeight);
	void startWindowTracking(int newWidth, int newHeight);
	void updateWindowSize();
	void updateUiScale(int32 displayHeight);
	bool pollInput(int *lastCharacter, int *lastKeyCode);
	bool readKeyboard(uint8 *buffer);
	int presentDisplay();
	int shutdownScenes();
	int getMouseButtons(int *left, int *right);
	int getMousePosition(int *x, int *y);
	int getLastCharAndKey(int *character, int *key);
	int setQuitCallback(void (*callback)());
	int endFrame(RenderInterfaceBase *renderer);
	int endScene(RenderInterfaceBase *renderer);
	int beginFrame(RenderInterfaceBase *renderer);
	int refreshMaterial(Material *material);
	Material *findMaterial(Scene *scene, const char *name);
	Texture *getMaterialTexture(Material *material);
	int renderFrame(Scene *scene);
	int prepareView(Scene *scene);
	int drawScene(Scene *scene);
	int rebuildDrawLists(Scene *scene);
	int stepScene(Scene *scene);
	int stepSceneTimed(Scene *scene, const StepCallbacks *callbacks, float time);
	bool prepareScene(Scene *scene);
	bool runScript(Scene *scene, const char *text, char *logBufferPointer);
	bool loadBinary(Scene *scene, const char *path);
	bool loadScriptFile(Scene *scene, const char *path);
	int setViewport(Scene *scene, const float *rect);
	int selectCamera(Scene *scene, const char *name);
	int stepPhysics(Scene *scene, int mask);
	Mesh *pickMesh(Scene *scene, float x, float y, int mode, int *result);
	Mesh *pickMeshPercent(Scene *scene, float x, float y, int mode, int *result);
	uint32 *setFlags(Body *body, uint32 mask);
	uint32 *clearFlags(Body *body, uint32 mask);
	int playAnimation(Body *body, const char *name, int index);
	int queueSequence(Body *body, const char *name, int index, float *blend);
	Body *createBody(Scene *scene, Mesh *mesh);
	Body *cloneBody(Scene *scene, Body *source, char *newName, char *prefix);
	RenderInterfaceBase *openDisplayByMode(int windowed, int deviceIndex, int modeIndex, void *window);
	RenderInterfaceBase *openDisplayWindowed(int deviceIndex, int width, int height, void *window);
	int stepFrames(Scene *scene, void (*hook)());
	int setTargetFps(double fps);
	int setRendererState(Scene *scene, int rendererIndex, int state, int value, float red, float green, float blue);
	int callUserEffect(Texture *texture, int argument);
	int recomputeNormals(Mesh *mesh);
	int rebuildSortLists(Scene *scene);
	Mesh *createMesh(Scene *scene, const char *name, int vertices, int triangles, int groups);
	int prepareMesh(Scene *scene, Mesh *mesh);
	int updateMeshForCamera(Mesh *mesh, Camera *camera, Scene *scene);
	int visitMeshTriangles(Mesh *mesh, MeshVisitor *visitor);
	int visitMeshIndices(Mesh *mesh, MeshVisitor *visitor);
	int useStaticCamera1(int copyCurrent, float speed, float step);
	int useStaticCamera2(float copyCurrent, float speed, float step);
	int writeTexturePixels(Texture *texture, uint8 *source, int sourceWidth, int sourceHeight, PixelFormat *format, int sourcePitch);
	int readTexturePixels(Texture *texture, char *destination, int destinationWidth, int destinationHeight, PixelFormat *format, int destinationPitch);
	int releaseObject(Scene *scene, int tag, void *object);
	int freeObject(int tag, void *object);
	int destroyScene(Scene *scene);
	int setBackupPath(const char *path);
	int setVerbose(int flag);
	int buildBodyTables(Body *body);
	bool runPathAnimation(Body *body, int index, float *points, int count);
	int setBodyPosition(Body *body, float *position);
	int setMeshFlags(Mesh *mesh, uint32 mask);
	int clearMeshFlags(Mesh *mesh, uint32 mask);
	bool setMeshMorph(Mesh *mesh, Mesh *partnerA, Mesh *partnerB, float weight);
	int advanceAnimation(Body *body, int ticks);
	int drawBackPixmaps(Scene *scene);
	int drawFrontPixmaps(Scene *scene);
	int drawText(Pixmap *pixmap, const char *text, Font *font, float x, float y, float flag);
	Font *findFont(const char *name);
	Pixmap *findPixmap(Scene *scene, const char *name);
	int initTextContext(Pixmap *pixmap, Font *font);
	int setProgressCounter(int *counter);
	void advanceProgress();
	int setTextureFrame(Texture *texture, int frame);
	bool savePixmap(Pixmap *pixmap, const char *path);
	bool loadPixmap(Pixmap *pixmap, const char *path);
	int drawPixmap(Pixmap *pixmap, Scene *scene);
	void setKeyHook(void (*hook)(int *key));
	void setCharHook(void (*hook)(int *character));
	int setLogFlags(int flags);
	int clearPixmapRect(Pixmap *pixmap, const float *rect);
	int copyPixmapRect(Pixmap *destination, Pixmap *source, const float *rect);
	int stretchPixmap(Pixmap *destination, Pixmap *source, const float *rect);
	DeviceRecord *getDeviceList(int *count);
	void *getPrimarySurface();
	void *getBackSurface();
	void *getWindowHandle();
	void projectVerticesFromTriples(float *scale, int32 count, float *source, void *output);
	void projectVerticesFromQuads(float *scale, int32 count, float *source, void *output);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
