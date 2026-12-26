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

#include "common/debug.h"
#include "common/events.h"
#include "common/file.h"
#include "common/path.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "engines/engine.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/jfx_stream.h"

namespace ZeroComico {
namespace E3d {

FrameStats::FrameStats() {
	reset();
}

void FrameStats::reset() {
	field80 = 0;
	normalCount = 0;
	faceCount = 0;
	vertexCount = 0;
	meshCount = 0;

	for (int i = 0; i < 8; i++) {
		passCounters[i] = 0;
	}

	field84 = 0;
	postDrawCallback = nullStubCallback;
}

void FrameStats::resetPassCounters() {
	for (int i = 0; i < 8; i++) {
		passCounters[i] = 0;
	}
}

int FrameStats::addPreparedMesh(Mesh *mesh) {
	++meshCount;
	vertexCount += mesh->vertexCount;
	faceCount += mesh->faceCount;
	normalCount += mesh->normalCount;
	return mesh->normalCount;
}

void FrameStats::addDrawnMesh(Mesh *mesh) {
	++passCounters[0];
	passCounters[1] += mesh->vertexCount;
	passCounters[2] += mesh->faceCount;
	passCounters[3] += mesh->normalCount;
}

void FrameStats::addPass(int a, int b, int c, int d) {
	if (a) {
		++passCounters[4];
	}

	passCounters[6] += b;
	passCounters[5] += c;
	passCounters[7] += d;
}

void FrameStats::nullStubCallback() {
}

DebugLog::DebugLog(E3dApi *owner)
	: api(owner), errorLogEnabled(false), warningLogEnabled(false), debugLogEnabled(false), errorHandlerDefault(true),
	  debugCounterG(0), debugCounterI(0), sceneRenderTimer(0) {
}

int DebugLog::error(const char *format, ...) {
	va_list args;
	va_start(args, format);
	logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	if (errorLogEnabled) {
		logErrorBuffer = logMessageBuffer;
		::warning("e3d error: %s", logErrorBuffer.c_str());
	}

	return 0;
}

int DebugLog::warning(const char *format, ...) {
	va_list args;
	va_start(args, format);
	logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	if (warningLogEnabled) {
		logWarningBuffer = logMessageBuffer;
		::warning("e3d warning: %s", logWarningBuffer.c_str());
	}

	return 0;
}

int DebugLog::debug(const char *format, ...) {
	va_list args;
	va_start(args, format);
	logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	if (debugLogEnabled) {
		logWarningBuffer = logMessageBuffer;
		::debug("e3d: %s", logWarningBuffer.c_str());
	}

	return 0;
}

int DebugLog::enableDebug(int enable) {
	debugLogEnabled = (enable != 0);

	if (enable) {
		return debug("FIRST DEBUG LINE! %s // %s ................", "Sep 28 2001", "11:03:21");
	}

	return enable;
}

int DebugLog::enableError(int enable) {
	errorLogEnabled = (enable != 0);

	if (enable) {
		return error("FIRST ERROR LINE! %s // %s ................", "Sep 28 2001", "11:03:21");
	}

	return enable;
}

int DebugLog::enableWarning(int enable) {
	warningLogEnabled = (enable != 0);

	if (enable) {
		return warning("FIRST WARNING LINE! %s // %s ................", "Sep 28 2001", "11:03:21");
	}

	return enable;
}

void DebugLog::defaultErrorHandler() {
	error("osi: Default Error Handler");
	::error("e3d: default error handler");
}

void DebugLog::fatalError(const char *format, ...) {
	va_list args;
	va_start(args, format);
	logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	fatalErrorFormatBuffer = Common::String::format("FatalError: %s", logMessageBuffer.c_str());
	debug("osi:FatalError: Call to ShutDown Callback!");
	fatalErrorTextBuffer = Common::String::format("%s, %s, %s", fatalErrorFormatBuffer.c_str(), logErrorBuffer.c_str(), logWarningBuffer.c_str());
	api->quitRequested = true;
	GUIErrorMessage(fatalErrorTextBuffer);
	api->callShutdownHook();

	if (errorHandlerDefault) {
		defaultErrorHandler();
	}
}

int DebugLog::showMessage(const char *format, ...) {
	va_list args;
	va_start(args, format);
	logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	logErrorBuffer = Common::String::format("E3D: %s", logMessageBuffer.c_str());
	GUIErrorMessage(logErrorBuffer);
	warning("ShowMessage: %s", logErrorBuffer.c_str());
	return 0;
}

void DebugLog::resetCounters() {
	debugCounterG = 0;
	sceneRenderTimer = 0;
	debugCounterI = 0;
}

const char *DebugLog::formatCounters() {
	counterText = Common::String::format("e3d { g: %d | i: %d | r: %d }", debugCounterG, debugCounterI, sceneRenderTimer);
	return counterText.c_str();
}

Timing::Timing(DebugLog *debugLogger)
	: debugLog(debugLogger), cpuFrequency(0.0), lastCycleCount(-1.0), targetFps(70.0), cyclesPerFrame(1000000.0),
	  lastFrameSeconds(1.0) {
}

double Timing::readCycleCounter() {
	uint32 high = 0;
	uint32 low = 0;
	readTimeStampPair(&high, &low);
	return (double)(float)((double)high * 4294967296.0 + (double)low);
}

double Timing::measureCpuFrequency() {
	cpuFrequency = 1000.0;

	if (debugLog) {
		debugLog->debug("CPU Freq: %f mhz", cpuFrequency * 0.000001);
	}

	return cpuFrequency;
}

void Timing::resetClock() {
	lastCycleCount = readCycleCounter();
}

double Timing::elapsedSeconds() {
	double elapsedCycles = (double)(float)(readCycleCounter() - lastCycleCount);

	return (double)(float)(elapsedCycles / cpuFrequency);
}

double Timing::getFramesPerSecond() {
	return (double)(float)(1.0 / lastFrameSeconds);
}

void Timing::setTargetFps(double fps) {
	targetFps = fps;

	if (fps <= 1.0) {
		cyclesPerFrame = 0.0;
	} else {
		cyclesPerFrame = (double)(float)(cpuFrequency / fps);
	}

	lastCycleCount = -1.0;
}

double Timing::frameDelta() {
	double cycleCounter = readCycleCounter();

	if (lastCycleCount < 0.0 || cyclesPerFrame == 0.0) {
		lastFrameSeconds = 1.0;
		lastCycleCount = cycleCounter;
		return 1.0;
	}

	double delta = (double)(float)(cycleCounter - lastCycleCount);
	lastFrameSeconds = (double)(float)(delta / cpuFrequency);
	lastCycleCount = cycleCounter;
	return (double)(float)(delta / cyclesPerFrame);
}

uint32 Timing::readTimeStamp() {
	return g_system->getMillis();
}

void Timing::readTimeStampPair(uint32 *high, uint32 *low) {
	uint64 stamp = g_system->getMillis();
	*low = (uint32)stamp;
	*high = (uint32)(stamp >> 32);
}

InputState::InputState()
	: keyboardOpened(true), keyboardCreated(false), instance(nullptr), window(nullptr) {
	memset(keyState, 0, sizeof(keyState));
}

int InputState::openKeyboard(int mode, void *windowHandle, void *instanceHandle) {
	instance = instanceHandle;
	window = windowHandle;
	keyboardOpened = true;
	return createKeyboard(windowHandle, instanceHandle) >= 0;
}

int InputState::readKeyboard(int mode, uint8 *buffer) {
	return readKeyboardState(window, buffer) >= 0;
}

int InputState::shutdownInput() {
	releaseKeyboard();
	return 1;
}

int InputState::createKeyboard(void *windowHandle, void *instanceHandle) {
	memset(keyState, 0, sizeof(keyState));
	keyboardCreated = true;
	return 0;
}

int InputState::readKeyboardState(void *windowHandle, uint8 *buffer) {
	if (!keyboardCreated) {
		return 0;
	}

	if (!buffer) {
		::warning("InputState::readKeyboardState(): null destination buffer");
		return 0;
	}

	memcpy(buffer, keyState, sizeof(keyState));
	return 0;
}

int InputState::releaseKeyboard() {
	keyboardCreated = false;
	return 0;
}

void InputState::keyEvent(const Common::KeyState &key, bool down) {
	int scanCode = keyCodeToScanCode(key.keycode);
	if (scanCode > 0) {
		keyState[scanCode] = down ? 0x80 : 0;
	}
}

void InputState::actionEvent(int action, bool down) {
	static const uint8 actionScanCodes[kActionCount] = {
		200, 208, 203, 205, 42, 57, 28, 201, 209, 207, 1, 25, 59, 35, 68, 211, 23, 2, 3, 4, 79, 80, 75, 76, 29, 32, 31, 49, 157
	};

	if (action >= 0 && action < kActionCount) {
		keyState[actionScanCodes[action]] = down ? 0x80 : 0;
	}
}

int InputState::keyCodeToVirtualKey(Common::KeyCode code) {
	if (code >= Common::KEYCODE_a && code <= Common::KEYCODE_z) {
		return 'A' + (code - Common::KEYCODE_a);
	}

	if (code >= Common::KEYCODE_0 && code <= Common::KEYCODE_9) {
		return '0' + (code - Common::KEYCODE_0);
	}

	if (code >= Common::KEYCODE_F1 && code <= Common::KEYCODE_F15) {
		return 112 + (code - Common::KEYCODE_F1);
	}

	if (code >= Common::KEYCODE_KP0 && code <= Common::KEYCODE_KP9) {
		return 96 + (code - Common::KEYCODE_KP0);
	}

	switch (code) {
	case Common::KEYCODE_BACKSPACE:
		return 8;
	case Common::KEYCODE_TAB:
		return 9;
	case Common::KEYCODE_CLEAR:
		return 12;
	case Common::KEYCODE_RETURN:
	case Common::KEYCODE_KP_ENTER:
		return 13;
	case Common::KEYCODE_LSHIFT:
	case Common::KEYCODE_RSHIFT:
		return 16;
	case Common::KEYCODE_LCTRL:
	case Common::KEYCODE_RCTRL:
		return 17;
	case Common::KEYCODE_LALT:
	case Common::KEYCODE_RALT:
		return 18;
	case Common::KEYCODE_PAUSE:
		return 19;
	case Common::KEYCODE_CAPSLOCK:
		return 20;
	case Common::KEYCODE_ESCAPE:
		return 27;
	case Common::KEYCODE_SPACE:
		return 32;
	case Common::KEYCODE_PAGEUP:
		return 33;
	case Common::KEYCODE_PAGEDOWN:
		return 34;
	case Common::KEYCODE_END:
		return 35;
	case Common::KEYCODE_HOME:
		return 36;
	case Common::KEYCODE_LEFT:
		return 37;
	case Common::KEYCODE_UP:
		return 38;
	case Common::KEYCODE_RIGHT:
		return 39;
	case Common::KEYCODE_DOWN:
		return 40;
	case Common::KEYCODE_PRINT:
		return 44;
	case Common::KEYCODE_INSERT:
		return 45;
	case Common::KEYCODE_DELETE:
		return 46;
	case Common::KEYCODE_LSUPER:
		return 91;
	case Common::KEYCODE_RSUPER:
		return 92;
	case Common::KEYCODE_MENU:
		return 93;
	case Common::KEYCODE_KP_MULTIPLY:
		return 106;
	case Common::KEYCODE_KP_PLUS:
		return 107;
	case Common::KEYCODE_KP_MINUS:
		return 109;
	case Common::KEYCODE_KP_PERIOD:
		return 110;
	case Common::KEYCODE_KP_DIVIDE:
		return 111;
	case Common::KEYCODE_NUMLOCK:
		return 144;
	case Common::KEYCODE_SCROLLOCK:
		return 145;
	case Common::KEYCODE_SEMICOLON:
		return 186;
	case Common::KEYCODE_EQUALS:
		return 187;
	case Common::KEYCODE_COMMA:
		return 188;
	case Common::KEYCODE_MINUS:
		return 189;
	case Common::KEYCODE_PERIOD:
		return 190;
	case Common::KEYCODE_SLASH:
		return 191;
	case Common::KEYCODE_BACKQUOTE:
		return 192;
	case Common::KEYCODE_LEFTBRACKET:
		return 219;
	case Common::KEYCODE_BACKSLASH:
		return 220;
	case Common::KEYCODE_RIGHTBRACKET:
		return 221;
	case Common::KEYCODE_QUOTE:
		return 222;
	default:
		break;
	}

	return 0;
}

int InputState::keyCodeToScanCode(Common::KeyCode code) {
	static const uint8 letterScanCodes[26] = {
		0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
		0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C
	};

	if (code >= Common::KEYCODE_a && code <= Common::KEYCODE_z) {
		return letterScanCodes[code - Common::KEYCODE_a];
	}

	if (code >= Common::KEYCODE_1 && code <= Common::KEYCODE_9) {
		return 0x02 + (code - Common::KEYCODE_1);
	}

	if (code >= Common::KEYCODE_F1 && code <= Common::KEYCODE_F10) {
		return 0x3B + (code - Common::KEYCODE_F1);
	}

	switch (code) {
	case Common::KEYCODE_ESCAPE:
		return 0x01;
	case Common::KEYCODE_0:
		return 0x0B;
	case Common::KEYCODE_MINUS:
		return 0x0C;
	case Common::KEYCODE_EQUALS:
		return 0x0D;
	case Common::KEYCODE_BACKSPACE:
		return 0x0E;
	case Common::KEYCODE_TAB:
		return 0x0F;
	case Common::KEYCODE_LEFTBRACKET:
		return 0x1A;
	case Common::KEYCODE_RIGHTBRACKET:
		return 0x1B;
	case Common::KEYCODE_RETURN:
		return 0x1C;
	case Common::KEYCODE_LCTRL:
		return 0x1D;
	case Common::KEYCODE_SEMICOLON:
		return 0x27;
	case Common::KEYCODE_QUOTE:
		return 0x28;
	case Common::KEYCODE_BACKQUOTE:
		return 0x29;
	case Common::KEYCODE_LSHIFT:
		return 0x2A;
	case Common::KEYCODE_BACKSLASH:
		return 0x2B;
	case Common::KEYCODE_COMMA:
		return 0x33;
	case Common::KEYCODE_PERIOD:
		return 0x34;
	case Common::KEYCODE_SLASH:
		return 0x35;
	case Common::KEYCODE_RSHIFT:
		return 0x36;
	case Common::KEYCODE_KP_MULTIPLY:
		return 0x37;
	case Common::KEYCODE_LALT:
		return 0x38;
	case Common::KEYCODE_SPACE:
		return 0x39;
	case Common::KEYCODE_CAPSLOCK:
		return 0x3A;
	case Common::KEYCODE_NUMLOCK:
		return 0x45;
	case Common::KEYCODE_SCROLLOCK:
		return 0x46;
	case Common::KEYCODE_KP7:
		return 0x47;
	case Common::KEYCODE_KP8:
		return 0x48;
	case Common::KEYCODE_KP9:
		return 0x49;
	case Common::KEYCODE_KP_MINUS:
		return 0x4A;
	case Common::KEYCODE_KP4:
		return 0x4B;
	case Common::KEYCODE_KP5:
		return 0x4C;
	case Common::KEYCODE_KP6:
		return 0x4D;
	case Common::KEYCODE_KP_PLUS:
		return 0x4E;
	case Common::KEYCODE_KP1:
		return 0x4F;
	case Common::KEYCODE_KP2:
		return 0x50;
	case Common::KEYCODE_KP3:
		return 0x51;
	case Common::KEYCODE_KP0:
		return 0x52;
	case Common::KEYCODE_KP_PERIOD:
		return 0x53;
	case Common::KEYCODE_F11:
		return 0x57;
	case Common::KEYCODE_F12:
		return 0x58;
	case Common::KEYCODE_KP_ENTER:
		return 0x9C;
	case Common::KEYCODE_RCTRL:
		return 0x9D;
	case Common::KEYCODE_KP_DIVIDE:
		return 0xB5;
	case Common::KEYCODE_PRINT:
	case Common::KEYCODE_SYSREQ:
		return 0xB7;
	case Common::KEYCODE_RALT:
		return 0xB8;
	case Common::KEYCODE_PAUSE:
		return 0xC5;
	case Common::KEYCODE_HOME:
		return 0xC7;
	case Common::KEYCODE_UP:
		return 0xC8;
	case Common::KEYCODE_PAGEUP:
		return 0xC9;
	case Common::KEYCODE_LEFT:
		return 0xCB;
	case Common::KEYCODE_RIGHT:
		return 0xCD;
	case Common::KEYCODE_END:
		return 0xCF;
	case Common::KEYCODE_DOWN:
		return 0xD0;
	case Common::KEYCODE_PAGEDOWN:
		return 0xD1;
	case Common::KEYCODE_INSERT:
		return 0xD2;
	case Common::KEYCODE_DELETE:
		return 0xD3;
	case Common::KEYCODE_LSUPER:
		return 0xDB;
	case Common::KEYCODE_RSUPER:
		return 0xDC;
	case Common::KEYCODE_MENU:
		return 0xDD;
	default:
		break;
	}

	return 0;
}

E3dApi::E3dApi()
	: debugLog(this), timing(&debugLog), inputState(), listPools(), tokenizerMacros(), pixelFormats(), displayFramework(), deviceList(),
	  defaultDriverObject(this, nullptr), displayDevice(nullptr), display(nullptr), renderInterface(nullptr),
	  defaultRenderInterface(this, nullptr), defaultRenderInterfaceBase(), currentRenderContext(nullptr), deviceTable(nullptr),
	  sceneList(), fontList(), textureEffects(), textures(), textureMemoryUsed(0), shadowMapMaterial(nullptr),
	  destroyAllRunning(false), currentScene(nullptr),
	  currentCamera(nullptr), lastFoundMesh(nullptr), lastFoundLight(nullptr), lastFoundBody(nullptr),
	  lastFoundSensorSet(nullptr), lastFoundParticles(nullptr), currentRenderInterfaceMaterials(nullptr),
	  systemFont(nullptr), systemFontFailed(0), sceneNameBuffers(), vertexTransform(), staticCamera1(), staticCamera2(),
	  viewport(), savedViewport(), savedWindowWidth(0.0f), savedWindowHeight(0.0f),
	  windowWidth(320.0f), windowHeight(200.0f), currentClipFront(0.0f), neutralMasterColor(), sceneMasterColor(nullptr),
	  defaultProgressCounter(0), progressCounter(nullptr), progressHook(nullptr), verboseLogging(0), logFlags(0), systemStatus(0), goFlag(0),
	  windowShowMode(0), quitOnF12(1), quitRequested(false), uiScale(1), screenTracking(false), screenWidth(0), screenHeight(0), screenChangePending(false), screenChangeTime(0),
		  defaultShutdownHook(true), quitCallback(nullptr),
	  shutdownCallback(nullptr), charHook(nullptr), keyHook(nullptr), postDrawCallback(nullptr), moduleInstance(nullptr),
	  mouseButtonLeft(0), mouseButtonRight(0), mouseX(0), mouseY(0), lastChar(0), lastKey(0), altModifier(0),
	  keyboardState(nullptr), logBuffer(nullptr), logWritePointer(nullptr), flyStep(1.0f), flySpeed(50.0f),
	  flyMoveForward(0.0f), flyMoveSide(0.0f), flyMoveVertical(0.0f), flyYaw(0.0f), flyPitch(0.0f), walkForward(0.0f),
	  walkSide(0.0f), walkTurn(0.0f), walkVertical(0.0f), frameLimitEnabled(1), frameTimerReset(1), versionString(),
	  pixelFormatArgb32(), pixelFormatRgb24(), pixelFormatRgb32(), pixelFormatRgb32Depth5(), pixelFormatArgb32Depth5(),
	  pixelFormatRgb565(), pixelFormatRgb555(), pixelFormatIndexed8() {
	listPools.current = nullptr;
	displayFramework.api = this;
	deviceList.api = this;
	defaultRenderInterfaceBase.api = this;
	staticCamera1.api = this;
	staticCamera2.api = this;

	neutralMasterColor.r = 1.0f;
	neutralMasterColor.g = 1.0f;
	neutralMasterColor.b = 1.0f;
	neutralMasterColor.a = 1.0f;
	progressCounter = &defaultProgressCounter;

	PixelFormat::initDefaultFormats(this);
}

E3dApi::~E3dApi() {
	staticCamera2.destroyMembers();
	staticCamera1.destroyMembers();
}

void *E3dApi::begin(void *instance) {
	if (!display) {
		moduleInstance = instance;
		windowShowMode = 0;
		debugLog.error("e3dBegin Online!");
		return TextureEffect::registerEffect(this, "Film", FlcPlayer::filmTextureEffect);
	}

	return display;
}

DisplayBase *E3dApi::open(int width, int height, int bits, void *window) {
	DisplayBase *result;

	if (renderInterface) {
		if (bits > 0) {
			result = renderInterface->openFullscreen(window, width, height, bits, nullptr);
		} else {
			result = renderInterface->openWindow(window, 0, 0, width, height, nullptr);
		}
	} else if (bits > 0) {
		result = defaultDriverObject.openFullscreen(width, height, bits);
	} else {
		result = defaultDriverObject.openWindow(0, 0, width, height);
	}

	display = result;

	if (result) {
		void *windowHandle = display->getObject(4);
		if (inputState.openKeyboard(1, windowHandle, moduleInstance)) {
			return display;
		}

		return nullptr;
	}

	return result;
}

void *E3dApi::get(int selector, int argument, int *count) {
	switch (selector) {
	case 0:
	case 2:
	case 3:
	case 4:
		if (!display) {
			::warning("E3dApi::get(): no display open");
			return nullptr;
		}

		if (selector == 0) {
			return display->getObject(1);
		}

		return display->getObject(selector);

	case 1: {
		int recordCount = 0;
		deviceTable = deviceList.getRecords(&recordCount);
		int maxModeCount = -1;
		char **maxModeStrings = nullptr;

		if (recordCount <= 0) {
			return nullptr;
		}

		for (int i = 0; i < recordCount; i++) {
			if (deviceTable[i].modeCount > maxModeCount) {
				maxModeStrings = deviceTable[i].modeStrings;
				maxModeCount = deviceTable[i].modeCount;
			}
		}

		if (maxModeCount <= 0) {
			return nullptr;
		}

		for (int i = 0; i < recordCount; i++) {
			if (deviceTable[i].modeCount == 0) {
				deviceTable[i].modeCount = maxModeCount;
				deviceTable[i].modeStrings = maxModeStrings;
			}
		}

		*count = recordCount;
		return deviceTable;
	}

	default:
		break;
	}

	return nullptr;
}

Scene *E3dApi::create(int kind, const char *name) {
	float rect[4] = { 0.0f, 0.0f, 100.0f, 100.0f };

	if (kind != 0) {
		::warning("E3dApi::create(): kind %d calls an untyped virtual of its argument and is not supported", kind);
		return nullptr;
	}

	Scene *scene = Scene::create(this, name, nullptr);
	if (!scene) {
		::warning("E3dApi::create(): scene '%s' not created", name);
		return nullptr;
	}

	currentScene = scene;
	setViewport(scene, rect);
	scene->flags |= 0x100;
	return scene;
}

int E3dApi::shutdown() {
	shutdownCallback = nullptr;
	defaultShutdownHook = false;
	debugLog.debug("osi: ShutDown:");
	inputState.shutdownInput();
	debugLog.debug("SHUTDOWN DLL");
	inputState.shutdownInput();

	if (display) {
		DisplayBase *closing = display;
		display = nullptr;
		closing->close();
	}

	display = nullptr;
	Scene::destroyAll(this);
	return debugLog.debug("SHUTDOWN OK!");
}

bool E3dApi::scriptWordCallback(Scene *scene, Tokenizer *tokenizer, char *word) {
	if (!scumm_stricmp(word, "log")) {
		char text[1024];
		tokenizer->getToken(0, text);
		scene->api->logPrintf("log: %s\n", text);
		return true;
	}

	return false;
}

int E3dApi::frameCallbackTrampoline() {
	if (postDrawCallback && currentScene) {
		return postDrawCallback(&currentScene->stats);
	}

	return 0;
}

Camera *E3dApi::setCamera(const char *name) {
	if (!currentScene) {
		::warning("E3dApi::setCamera(): no current scene");
		return nullptr;
	}

	Camera *camera = currentScene->findCamera(name);
	currentCamera = camera;

	if (camera || (camera = currentScene->getCamera(0)) != nullptr) {
		camera->setProjection(windowWidth, windowHeight, 0.0f, 0.0f);
		camera->updateView();
		return camera;
	}

	return nullptr;
}

int E3dApi::loadFile(Scene *scene, const char *path) {
	const char *extension = paths.getExtension(path);
	if (extension == path) {
		static const char *const modelExtensions[2] = { ".p3d", ".anj" };
		static const char *const sceneExtensions[8] = { ".mat", ".spr", ".seq", ".col", ".scn", ".shd", ".lit", ".par" };

		for (int i = 0; i < 2; i++) {
			Common::String fileName = Common::String(path) + modelExtensions[i];
			if (!scene->loadBinary(fileName.c_str(), 0)) {
				return 0;
			}
		}

		for (int i = 0; i < 8; i++) {
			Common::String fileName = Common::String(path) + sceneExtensions[i];
			if (!scene->parseScript(fileName.c_str(), 0, nullptr)) {
				return 0;
			}

			scene->namePrefix[0] = 0;
		}

		return 1;
	}

	if (!scumm_stricmp(extension, ".p3d") || !scumm_stricmp(extension, ".anj")) {
		return scene->loadBinary(path, 0) != 0;
	}

	if (scumm_stricmp(extension, ".mat") && scumm_stricmp(extension, ".scr") && scumm_stricmp(extension, ".spr") &&
	    scumm_stricmp(extension, ".seq") && scumm_stricmp(extension, ".col") && scumm_stricmp(extension, ".lit") &&
	    scumm_stricmp(extension, ".scn") && scumm_stricmp(extension, ".pil") && scumm_stricmp(extension, ".shd") &&
	    scumm_stricmp(extension, ".par")) {
		return 1;
	}

	return scene->parseScript(path, 0, nullptr) != 0;
}

int E3dApi::processSceneCommand(Scene *scene, const char *command) {
	if (!scumm_stricmp(command, "post_stop")) {
		goFlag = 0;
		return 1;
	}

	if (!scumm_stricmp(command, "FakePrepare")) {
		if (!currentScene) {
			::warning("E3dApi::processSceneCommand(): no current scene");
			return 1;
		}

		currentScene->flags |= 1;
		return 1;
	}

	if (!scumm_stricmp(command, "prepare")) {
		if (!scene->prepare()) {
			debugLog.showMessage("error preparing process scene");
			return 0;
		}

		Camera *camera = scene->getCamera(0);
		currentCamera = camera;

		if (camera) {
			camera->setProjection(windowWidth, windowHeight, 0.0f, 0.0f);
			camera->updateView();
		}

		timing.resetClock();
		return 1;
	}

	if (!scumm_stricmp(command, "destroy")) {
		for (ObjectNode *node = sceneList.head; node; node = node->nextLink) {
			static_cast<Scene *>(node)->clear();
		}

		timing.resetClock();
		return 1;
	}

	if (!scumm_stricmp(command, "release")) {
		if (display) {
			DisplayBase *closing = display;
			display = nullptr;
			closing->close();
		}

		Scene::destroyAll(this);
		inputState.shutdownInput();
		systemStatus |= 1;
	}

	return 1;
}

bool E3dApi::fileExists(const char *path) {
	Common::String normalized(path);

	for (uint i = 0; i < normalized.size(); i++) {
		if (normalized[i] == '\\') {
			normalized.setChar('/', i);
		}
	}

	return Common::File::exists(JfxStream::withoutVirtualRoot(Common::Path(normalized)));
}

bool E3dApi::isFlagZero() {
	return true;
}

void E3dApi::setShutdownCallback(void (*callback)()) {
	debugLog.debug("osi: Set ShutDown Callback!");
	shutdownCallback = callback;
}

void E3dApi::callShutdownHook() {
	if (shutdownCallback) {
		shutdownCallback();
	} else if (defaultShutdownHook) {
		shutdown();
	}
}

int E3dApi::activateHook(void *window, uint32 parameter) {
	return 0;
}

int E3dApi::waitMessage() {
	Common::EventManager *eventManager = g_system->getEventManager();
	Common::Event event;

	if (quitRequested) {
		return 0;
	}

	while (!eventManager->pollEvent(event)) {
		g_system->delayMillis(10);
	}

	dispatchEvent(event);
	return quitRequested == false;
}

int E3dApi::pollMessage() {
	Common::Event event;

	if (g_system->getEventManager()->pollEvent(event)) {
		dispatchEvent(event);
	}

	return quitRequested == false;
}

void E3dApi::dispatchEvent(const Common::Event &event) {
	void *window = display ? display->window : nullptr;
	int32 originX = 0;
	int32 originY = 0;

	if (displayDevice && displayDevice->renderDevice) {
		displayDevice->renderDevice->getWindowOrigin(&originX, &originY);
	}

	int32 mouseColumn = event.mouse.x - originX;
	int32 mouseRow = event.mouse.y - originY;
	int32 viewWidth = 0;
	int32 viewHeight = 0;

	if (displayDevice && displayDevice->renderDevice) {
		displayDevice->renderDevice->getViewSize(&viewWidth, &viewHeight);
	}

	if (display && viewWidth > 0 && viewHeight > 0 && (viewWidth != display->width || viewHeight != display->height)) {
		mouseColumn = mouseColumn * display->width / viewWidth;
		mouseRow = mouseRow * display->height / viewHeight;
	}

	if (display) {
		mouseColumn = CLIP<int32>(mouseColumn, 0, display->width - 1);
		mouseRow = CLIP<int32>(mouseRow, 0, display->height - 1);
	}

	uint32 position = ((uint32)(uint16)mouseRow << 16) | (uint32)(uint16)mouseColumn;

	switch (event.type) {
	case Common::EVENT_MOUSEMOVE:
		displayFramework.windowProc(window, kMessageMouseMove, 0, position);
		break;

	case Common::EVENT_LBUTTONDOWN:
		displayFramework.windowProc(window, kMessageLeftDown, 0, position);
		break;

	case Common::EVENT_LBUTTONUP:
		displayFramework.windowProc(window, kMessageLeftUp, 0, position);
		break;

	case Common::EVENT_RBUTTONDOWN:
		displayFramework.windowProc(window, kMessageRightDown, 0, position);
		break;

	case Common::EVENT_RBUTTONUP:
		displayFramework.windowProc(window, kMessageRightUp, 0, position);
		break;

	case Common::EVENT_KEYDOWN:
		inputState.keyEvent(event.kbd, true);
		displayFramework.windowProc(window, kMessageKeyDown, InputState::keyCodeToVirtualKey(event.kbd.keycode), 0);

		if (event.kbd.ascii) {
			displayFramework.windowProc(window, kMessageChar, event.kbd.ascii, (event.kbd.flags & Common::KBD_ALT) ? 0x20000000 : 0);
		}

		break;

	case Common::EVENT_KEYUP:
		inputState.keyEvent(event.kbd, false);
		break;

	case Common::EVENT_CUSTOM_ENGINE_ACTION_START:
		inputState.actionEvent((int)event.customType, true);
		break;

	case Common::EVENT_CUSTOM_ENGINE_ACTION_END:
		inputState.actionEvent((int)event.customType, false);
		break;

	case Common::EVENT_SCREEN_CHANGED:
		updateWindowSize();
		break;

	case Common::EVENT_QUIT:
	case Common::EVENT_RETURN_TO_LAUNCHER:
		displayFramework.windowProc(window, kMessageClose, 0, 0);
		break;

	default:
		break;
	}
}

int E3dApi::isRunning() {
	return quitRequested == false;
}

int E3dApi::getSystemStatus() {
	return systemStatus;
}

void E3dApi::logPrintf(const char *format, ...) {
	if (logBuffer) {
		char *target = logWritePointer;
		if (!target || !*logBuffer) {
			target = logBuffer;
			logWritePointer = logBuffer;
		}

		va_list args;
		va_start(args, format);
		Common::String text = Common::String::vformat(format, args);
		va_end(args);

		memcpy(target, text.c_str(), text.size() + 1);
		logWritePointer += text.size();
	}
}

float *E3dApi::updateFlyKeyboard(Camera *camera) {
	Vec3 offset;
	Vec3 scratch;
	Vec3 delta;
	Vec3 side;
	Vec3 viewTarget;
	Vec3 viewSource;
	Vec3 up;
	Matrix3 rotation;

	flyMoveVertical = 0.0f;
	flyMoveSide = 0.0f;
	flyMoveForward = 0.0f;

	if (!keyboardState) {
		return nullptr;
	}

	if (keyboardState[16] & 0x80) {
		flyMoveForward = flyStep;
	}

	if (keyboardState[30] & 0x80) {
		flyMoveForward = -flyStep;
	}

	if (keyboardState[17] & 0x80) {
		flyMoveSide = flyStep;
	}

	if (keyboardState[18] & 0x80) {
		flyMoveSide = flyMoveSide - flyStep;
	}

	if (keyboardState[34] & 0x80) {
		flyYaw = (float)(flyYaw + 5.0);
	}

	if (keyboardState[35] & 0x80) {
		flyYaw = (float)(flyYaw - 5.0);
	}

	if (keyboardState[22] & 0x80) {
		flyPitch = (float)(flyPitch + 5.0);
	}

	if (keyboardState[36] & 0x80) {
		flyPitch = (float)(flyPitch - 5.0);
	}

	if (keyboardState[208] & 0x80) {
		flyPitch = (float)(flySpeed * 0.14285715f + flyPitch);
	}

	if (keyboardState[200] & 0x80) {
		flyPitch = (float)(flyPitch - flySpeed * 0.14285715f);
	}

	if (keyboardState[203] & 0x80) {
		flyYaw = (float)(flyYaw - flySpeed * 0.14285715f);
	}

	if (keyboardState[205] & 0x80) {
		flyYaw = (float)(flySpeed * 0.14285715f + flyYaw);
	}

	if (keyboardState[201] & 0x80) {
		flySpeed = (float)(flySpeed + 0.2);
	}

	if (keyboardState[209] & 0x80) {
		flySpeed = (float)(flySpeed - 0.2);
	}

	if (flyPitch <= 80.0f) {
		if (flyPitch < -80.0f) {
			flyPitch = -80.0f;
		}
	} else {
		flyPitch = 80.0f;
	}

	float yawRadians = (float)((double)(float)(flyYaw * 3.141592653589793) * 0.005555555555555556);
	float pitchRadians = (float)((double)(float)(flyPitch * 3.141592653589793) * 0.005555555555555556);

	offset.x = 0.0f;
	offset.y = 0.0f;
	offset.z = -1000.0f;
	up.x = 0.0f;
	up.y = -1000.0f;
	up.z = 0.0f;

	rotation.fromEuler(pitchRadians, yawRadians, 0.0f);
	offset.mulMat3(&rotation);
	camera->target = *camera->source.add(&scratch, &offset);

	float forwardStep = flySpeed * flyMoveForward;
	viewSource = camera->source;
	viewTarget = camera->target;

	memset(&delta, 0, sizeof(delta));
	memset(&side, 0, sizeof(side));
	side = *viewTarget.sub(&scratch, &viewSource);
	delta = *side.normalizeTo(&scratch);
	delta = *delta.scale(&scratch, forwardStep);
	camera->source.addAssign(&delta);
	camera->target.addAssign(&delta);

	delta = *camera->target.sub(&scratch, &camera->source);
	side = *delta.cross(&scratch, &up);
	delta = *side.normalizeTo(&scratch);
	float sideStep = -(flySpeed * flyMoveSide);
	delta = *delta.scale(&scratch, sideStep);
	camera->source.addAssign(&delta);
	return reinterpret_cast<float *>(camera->target.addAssign(&delta));
}

float *E3dApi::updateWalkKeyboard(Camera *camera, float reset) {
	Vec3 forward;
	Vec3 scratch;
	Vec3 scratchB;
	Vec3 offset;
	Vec3 direction;
	Matrix3 rotation;
	float turn = 0.0f;

	if (reset != 0.0f) {
		walkSide = 0.0f;
		walkForward = 0.0f;
	}

	if (!keyboardState) {
		return nullptr;
	}

	walkForward = 0.0f;
	walkSide = 0.0f;

	if (keyboardState[16] & 0x80) {
		walkForward = flyStep;
	}

	if (keyboardState[30] & 0x80) {
		walkForward = -flyStep;
	}

	if (keyboardState[17] & 0x80) {
		walkSide = flyStep;
	}

	if (keyboardState[18] & 0x80) {
		walkSide = walkSide - flyStep;
	}

	if (keyboardState[34] & 0x80) {
		turn = flySpeed * 0.1f;
	}

	if (keyboardState[35] & 0x80) {
		turn = turn - flySpeed * 0.1f;
	}

	if (keyboardState[22] & 0x80) {
		camera->source.y = camera->target.y;
		walkTurn = 0.0f;
	}

	walkVertical = 0.0f;

	if (keyboardState[208] & 0x80) {
		walkVertical = flyStep;
	}

	if (keyboardState[200] & 0x80) {
		walkVertical = walkVertical - flyStep;
	}

	if (keyboardState[203] & 0x80) {
		turn = 1.0f;
	}

	if (keyboardState[205] & 0x80) {
		turn = -1.0f;
	}

	if (keyboardState[201] & 0x80) {
		flySpeed = (float)(flySpeed + 0.2);
	}

	if (keyboardState[209] & 0x80) {
		flySpeed = (float)(flySpeed - 0.2);
	}

	walkTurn = turn;
	float speed = flySpeed;

	forward.x = 0.0f;
	forward.y = 1.0f;
	forward.z = 0.0f;

	Vec3 *step = forward.scale(&scratch, walkForward);
	step = step->scale(&scratchB, speed);
	camera->source.addAssign(step);

	speed = flySpeed;
	step = forward.scale(&scratchB, walkSide);
	step = step->scale(&scratch, speed);
	camera->target.addAssign(step);

	memset(&direction, 0, sizeof(direction));
	offset = *camera->source.sub(&scratch, &camera->target);
	float turnRadians = (float)((double)(float)(walkTurn * 3.141592653589793) * 0.005555555555555556);
	rotation.fromEuler(0.0f, turnRadians, 0.0f);
	offset.mulMat3(&rotation);
	camera->source = *camera->target.add(&scratch, &offset);

	float verticalStep = walkVertical * flySpeed;
	direction = *camera->source.sub(&scratch, &camera->target);
	offset = *direction.normalizeTo(&scratch);
	step = offset.scale(&scratch, verticalStep);
	return reinterpret_cast<float *>(camera->source.addAssign(step));
}

int E3dApi::openPack(const char *path) {
	return 1;
}

int E3dApi::setDataRoot(const char *path) {
	paths.setBasePath(path);
	return 1;
}

const char *E3dApi::init(void *moduleHandle) {
	debugLog.enableDebug(logFlags);
	debugLog.enableError(logFlags);
	debugLog.enableWarning(logFlags);
	deviceList.registerDevices(&defaultRenderInterface);
	quitOnF12 = 0;
	versionString = Common::String::format("{release}%s {%s, %s}", "0.9(pil,seg)[0000]", "Sep 28 2001", "11:05:22");
	return versionString.c_str();
}

RenderInterfaceBase *E3dApi::selectDevice(int index) {
	if (!deviceTable) {
		::warning("E3dApi::selectDevice(): device table not queried");
		return nullptr;
	}

	renderInterface = deviceList.selectByName(deviceTable[index].name, -1);
	return renderInterface;
}

int E3dApi::moveWindow(float x, float y) {
	if (!display) {
		return 1;
	}

	display->setPosition((int)x, (int)y);
	return 1;
}

int E3dApi::closeDisplay() {
	if (display) {
		DisplayBase *closing = display;
		display = nullptr;
		closing->close();
		quitRequested = true;
	}

	return 1;
}

bool E3dApi::resizeDisplay(int newWidth, int newHeight) {
	if (!display || !displayDevice || !renderInterface) {
		::warning("E3dApi::resizeDisplay(): no display is open");

		return false;
	}

	if (displayDevice->resize(newWidth, newHeight) < 0) {
		::warning("E3dApi::resizeDisplay(): the display cannot be resized to %d x %d", newWidth, newHeight);

		return false;
	}

	displayFramework.getSurfaceInfoEx(displayDevice->backSurface, &display->format, &display->width, &display->height, &display->pitch);
	display->originOffset = 0;
	renderInterface->attachDisplay(display);
	resizePixmaps(display->width, display->height, display->pitch);
	return true;
}

bool E3dApi::resizePixmaps(int newWidth, int newHeight, int newPitch) {
	bool result = true;

	for (ObjectNode *node = renderInterface->pixmaps.head; node; node = node->nextLink) {
		if (!static_cast<Pixmap *>(node)->resizeToDisplay(newWidth, newHeight, newPitch)) {
			result = false;
		}
	}

	return result;
}

void E3dApi::setWindowSize(int newWidth, int newHeight) {
	if (displayDevice && displayDevice->renderDevice) {
		displayDevice->renderDevice->setWindowSize(newWidth, newHeight);
	}
}

void E3dApi::startWindowTracking(int newWidth, int newHeight) {
	screenTracking = true;
	screenWidth = newWidth;
	screenHeight = newHeight;
	screenChangePending = true;
	screenChangeTime = g_system->getMillis();
	setWindowSize(newWidth, newHeight);
}

void E3dApi::updateWindowSize() {
	if (!screenTracking) {
		return;
	}

	int32 measuredWidth = g_system->getWidth();
	int32 measuredHeight = g_system->getHeight();

	if (measuredWidth == screenWidth && measuredHeight == screenHeight) {
		return;
	}

	screenWidth = measuredWidth;
	screenHeight = measuredHeight;
	setWindowSize(measuredWidth, measuredHeight);
	screenChangeTime = g_system->getMillis();
	screenChangePending = true;
}

void E3dApi::updateUiScale(int32 displayHeight) {
	uiScale = 1;

	while (displayHeight >= 600 * uiScale * 2) {
		uiScale *= 2;
	}
}

bool E3dApi::pollInput(int *lastCharacter, int *lastKeyCode) {
	if (lastCharacter) {
		*lastCharacter = lastChar;
	}

	if (lastKeyCode) {
		*lastKeyCode = lastKey;
	}

	return isRunning() != 0;
}

bool E3dApi::readKeyboard(uint8 *buffer) {
	keyboardState = buffer;
	return inputState.readKeyboard(1, buffer) != 0;
}

int E3dApi::presentDisplay() {
	if (!display) {
		return 1;
	}

	display->present(0);
	return 1;
}

int E3dApi::shutdownScenes() {
	Scene::destroyAll(this);
	inputState.shutdownInput();
	quitRequested = true;
	return 1;
}

int E3dApi::getMouseButtons(int *left, int *right) {
	if (left) {
		*left = mouseButtonLeft;
	}

	if (!right) {
		return 1;
	}

	*right = mouseButtonRight;
	return 1;
}

int E3dApi::getMousePosition(int *x, int *y) {
	if (x) {
		*x = mouseX;
	}

	if (!y) {
		return 1;
	}

	*y = mouseY;
	return 1;
}

int E3dApi::getLastCharAndKey(int *character, int *key) {
	if (character) {
		*character = lastChar;
	}

	if (key) {
		*key = lastKey;
	}

	return 1;
}

int E3dApi::setQuitCallback(void (*callback)()) {
	quitCallback = callback;
	return 1;
}

int E3dApi::endFrame(RenderInterfaceBase *renderer) {
	renderer->present(0);
	return 1;
}

int E3dApi::endScene(RenderInterfaceBase *renderer) {
	renderer->slot19();
	return 1;
}

int E3dApi::beginFrame(RenderInterfaceBase *renderer) {
	renderer->beginFrame();
	return 1;
}

int E3dApi::refreshMaterial(Material *material) {
	if (!material->flagsC) {
		return 1;
	}

	material->refresh();
	return 1;
}

Material *E3dApi::findMaterial(Scene *scene, const char *name) {
	return scene->findMaterial(name);
}

Texture *E3dApi::getMaterialTexture(Material *material) {
	return material->texture;
}

int E3dApi::renderFrame(Scene *scene) {
	scene->prepareView(currentCamera, 0);
	scene->renderPass(nullptr, 0);
	return 1;
}

int E3dApi::prepareView(Scene *scene) {
	scene->prepareView(currentCamera, 0);
	return 1;
}

int E3dApi::drawScene(Scene *scene) {
	scene->renderPass(nullptr, 0);
	return 1;
}

int E3dApi::rebuildDrawLists(Scene *scene) {
	scene->prepareRenderInterfaceByIndex(0);
	scene->prepareRenderInterfaceByIndex(1);
	return 1;
}

int E3dApi::stepScene(Scene *scene) {
	scene->step(1.0f, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0);
	return 1;
}

int E3dApi::stepSceneTimed(Scene *scene, const StepCallbacks *callbacks, float time) {
	if (!callbacks) {
		::warning("E3dApi::stepSceneTimed(): null callback table");
		return 1;
	}

	scene->step(time, callbacks->function[1], callbacks->argument[1], callbacks->function[3], callbacks->argument[3],
	            callbacks->function[0], callbacks->argument[0], callbacks->function[2], callbacks->argument[2]);
	return 1;
}

bool E3dApi::prepareScene(Scene *scene) {
	scene->parseScript("material e3d_geom_default { gouraud diffuse 1 1 1 texture *e3d_geom_texture { size 128 128 additive } }", 1, nullptr);
	return scene->prepare() != 0;
}

bool E3dApi::runScript(Scene *scene, const char *text, char *logBufferPointer) {
	logBuffer = logBufferPointer;
	return scene->parseScript(text, 1, scriptWordCallback) != 0;
}

bool E3dApi::loadBinary(Scene *scene, const char *path) {
	int result = scene->loadBinary(path, 0);
	scene->namePrefix[0] = 0;
	return result != 0;
}

bool E3dApi::loadScriptFile(Scene *scene, const char *path) {
	int result = scene->parseScript(path, 0, nullptr);
	scene->namePrefix[0] = 0;
	return result != 0;
}

int E3dApi::setViewport(Scene *scene, const float *rect) {
	if (!display) {
		return 0;
	}

	windowWidth = (float)display->width;
	windowHeight = (float)display->height;
	float bottom = (float)((double)(float)(windowHeight * rect[3]) * 0.01);
	float right = (float)((double)(float)(windowWidth * rect[2]) * 0.01);
	float top = (float)((double)(float)(windowHeight * rect[1]) * 0.01);
	float left = (float)((double)(float)(windowWidth * rect[0]) * 0.01);
	scene->setViewport(windowWidth, windowHeight, left, top, right, bottom);
	return 1;
}

int E3dApi::selectCamera(Scene *scene, const char *name) {
	Camera *camera = scene->findCamera(name);
	currentCamera = camera;

	if (!camera) {
		camera = scene->getCamera(0);
		if (!camera) {
			return 1;
		}
	}

	camera->setProjection(windowWidth, windowHeight, 0.0f, 0.0f);
	camera->updateView();
	return 1;
}

int E3dApi::stepPhysics(Scene *scene, int mask) {
	if (!scene->physicsEnv) {
		::warning("E3dApi::stepPhysics(): scene has no physics environment");
		return 1;
	}

	scene->physicsEnv->update(scene, 1.0f, (char)mask);
	return 1;
}

Mesh *E3dApi::pickMesh(Scene *scene, float x, float y, int mode, int *result) {
	return scene->pick(x, y, mode, result);
}

Mesh *E3dApi::pickMeshPercent(Scene *scene, float x, float y, int mode, int *result) {
	if (!display) {
		::warning("E3dApi::pickMeshPercent(): no display open");
		return nullptr;
	}

	float pickY = (float)((double)(float)((float)display->height * y) * 0.01);
	float pickX = (float)((double)(float)((float)display->width * x) * 0.01);
	return scene->pick(pickX, pickY, mode, result);
}

uint32 *E3dApi::setFlags(Body *body, uint32 mask) {
	body->setFlags(static_cast<int>(mask), 1);
	return &body->flags;
}

uint32 *E3dApi::clearFlags(Body *body, uint32 mask) {
	body->setFlags(static_cast<int>(mask), 0);
	return &body->flags;
}

int E3dApi::playAnimation(Body *body, const char *name, int index) {
	if (name) {
		body->playByName(const_cast<char *>(name), -1.0f);
	} else {
		body->playByIndex(index, -1.0f);
	}

	return 1;
}

int E3dApi::queueSequence(Body *body, const char *name, int index, float *blend) {
	if (name) {
		body->queueSequenceByName(const_cast<char *>(name), blend);
	} else {
		body->queueSequence(index, blend);
	}

	return 1;
}

Body *E3dApi::createBody(Scene *scene, Mesh *mesh) {
	char objectName[] = "NULL";
	Body *body = scene->createBody(mesh->name);
	if (!body) {
		::warning("E3dApi::createBody(): body '%s' not created", mesh->name);
		return nullptr;
	}

	if (!body->createPart(scene, 0, &mesh->pivot.x, &mesh->position.x, mesh->name, objectName)) {
		return nullptr;
	}

	scene->bodies.append(body);
	scene->bodiesAll.fillFromSet(&scene->bodies, kTagBody);
	return body;
}

Body *E3dApi::cloneBody(Scene *scene, Body *source, char *newName, char *prefix) {
	char *cloneName = newName;
	if (!cloneName) {
		cloneName = Scene::makeCloneName(this, source->name, prefix);
	}

	return scene->cloneBody(source, cloneName, prefix, nullptr);
}

RenderInterfaceBase *E3dApi::openDisplayByMode(int windowed, int deviceIndex, int modeIndex, void *window) {
	if (!deviceTable) {
		::warning("E3dApi::openDisplayByMode(): device table not queried");
		return nullptr;
	}

	timing.measureCpuFrequency();
	timing.setTargetFps(70.0);

	DeviceRecord *record = &deviceTable[deviceIndex];
	renderInterface = deviceList.selectByName(record->name, -1);
	if (!renderInterface) {
		return nullptr;
	}

	int width = 0;
	int height = 0;
	int bits = 0;
	sscanf(record->modeStrings[modeIndex], "%d %d %d", &width, &height, &bits);
	debugLog.error("Lucifer: opening %dx%dx%d display", width, height, bits);

	if (windowed) {
		bits = 0;
	}

	display = open(width, height, bits, window);
	if (!display) {
		return nullptr;
	}

	display->clear();
	display->present(0);
	display->clear();
	display->present(0);
	renderInterface->setState(6, 0, 0, 0, 0);
	return renderInterface;
}

RenderInterfaceBase *E3dApi::openDisplayWindowed(int deviceIndex, int width, int height, void *window) {
	if (!deviceTable) {
		::warning("E3dApi::openDisplayWindowed(): device table not queried");
		return nullptr;
	}

	debugLog.error("e3dDO_HIL_INITWIN a: %d b: %d c: %d integer: %d", deviceIndex, width, height, (int)(intptr)window);
	timing.measureCpuFrequency();
	timing.setTargetFps(70.0);

	renderInterface = deviceList.selectByName(deviceTable[deviceIndex].name, -1);
	if (!renderInterface) {
		return nullptr;
	}

	if (window) {
		debugLog.error("HIL_INITWIN integer=%x", (int)(intptr)window);
	}

	display = open(width, height, 0, window);
	if (!display) {
		return nullptr;
	}

	display->clear();
	display->present(0);
	display->clear();
	display->present(0);
	renderInterface->setState(6, 0, 0, 0, 0);
	return renderInterface;
}

int E3dApi::stepFrames(Scene *scene, void (*hook)()) {
	int frames = (int)timing.frameDelta();

	if (!frameLimitEnabled) {
		frames = 1;
	}

	if (frames > 0) {
		int done = 0;

		do {
			if (frameTimerReset) {
				break;
			}

			if (hook) {
				hook();
			}

			scene->step(1.0f, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0);
			++done;
		} while (done < frames);
	}

	frameTimerReset = 0;
	return 1;
}

int E3dApi::setTargetFps(double fps) {
	frameLimitEnabled = (fps != 0.0);
	timing.setTargetFps(fps);
	frameTimerReset = 1;
	return 1;
}

int E3dApi::setRendererState(Scene *scene, int rendererIndex, int state, int a, float b, float c, float d) {
	RenderInterfaceBase *renderer = scene->getRenderInterface(rendererIndex);
	renderer->setState(state, a, (int)b, (int)c, (int)d);
	return 1;
}

int E3dApi::callUserEffect(Texture *texture, int argument) {
	if (!(texture->flags & 0x4000)) {
		return 0;
	}

	TextureEffect *effect = nullptr;

	if (textureEffects.count) {
		int index = texture->userEffectIndex % textureEffects.count;

		if (textureEffects.indexTable) {
			effect = static_cast<TextureEffect *>(textureEffects.indexTable[index]);
		} else if (textureEffects.head) {
			ObjectNode *node = textureEffects.head;
			int walked = 0;
			while (index != walked) {
				node = node->nextLink;
				++walked;

				if (!node) {
					break;
				}
			}

			effect = static_cast<TextureEffect *>(node);
		}
	}

	if (!effect) {
		::warning("E3dApi::callUserEffect(): no texture effect registered at the requested index");
		return 1;
	}

	effect->callback(texture, argument);
	return 1;
}

int E3dApi::recomputeNormals(Mesh *mesh) {
	mesh->computeNormals();
	return 1;
}

int E3dApi::rebuildSortLists(Scene *scene) {
	scene->meshesSorted.fillFromSet(&scene->meshes, kTagMesh);
	scene->meshesSorted.reset();

	for (ObjectNode *node = scene->meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);
		if (mesh->flags & 0x200000) {
			scene->meshesSorted.addUnique(mesh);
		}
	}

	for (ObjectNode *node = scene->meshes.head; node; node = node->nextLink) {
		Mesh *mesh = static_cast<Mesh *>(node);
		if (!(mesh->flags & 0x200000)) {
			scene->meshesSorted.addUnique(mesh);
		}
	}

	scene->meshesAll.fillFromSet(&scene->meshes, kTagMesh);
	scene->meshesDrawCopy.copyFrom(&scene->meshesSorted);
	scene->bodiesAll.fillFromSet(&scene->bodies, kTagBody);
	return 1;
}

Mesh *E3dApi::createMesh(Scene *scene, const char *name, int vertices, int triangles, int groups) {
	char *prefixedName = scene->prefixName(const_cast<char *>(name));
	if (scene->findMesh(prefixedName)) {
		return nullptr;
	}

	Mesh *mesh = scene->createMesh(name);
	if (!mesh) {
		::warning("E3dApi::createMesh(): mesh '%s' not created", name);
		return nullptr;
	}

	if (scene->flags & 2) {
		mesh->flags |= 0x800;
	}

	if (scene->flags & 4) {
		mesh->flags |= 0x1000;
	}

	scene->meshes.append(mesh);
	scene->meshesSorted.addUnique(mesh);
	mesh->rotation.setIdentity();
	mesh->workMatrix.setIdentity();
	mesh->position.x = 0.0f;
	mesh->position.y = 0.0f;
	mesh->position.z = 0.0f;
	mesh->pivot.x = 0.0f;
	mesh->pivot.y = 0.0f;
	mesh->pivot.z = 0.0f;
	mesh->scale.x = 1.0f;
	mesh->scale.y = 1.0f;
	mesh->scale.z = 1.0f;
	mesh->flags |= 0x20;
	mesh->flags2 |= 0x20;
	mesh->allocate(vertices, triangles, groups);

	MeshGroup *group = static_cast<MeshGroup *>(mesh->groups);
	if (!group) {
		::warning("E3dApi::createMesh(): mesh '%s' has no group records", name);
		return mesh;
	}

	Material *material = scene->getMaterial(0);
	if (!material) {
		::warning("E3dApi::createMesh(): scene has no default material");
		return mesh;
	}

	Common::strlcpy(group->materialName, material->name, sizeof(group->materialName));
	group->firstIndexOffset = 0;
	group->faceCount = mesh->faceCount;
	return mesh;
}

int E3dApi::prepareMesh(Scene *scene, Mesh *mesh) {
	mesh->computeBounds();
	mesh->prepare(scene);
	return 1;
}

int E3dApi::updateMeshForCamera(Mesh *mesh, Camera *camera, Scene *scene) {
	mesh->updateTransform(scene, camera);
	return 1;
}

int E3dApi::visitMeshTriangles(Mesh *mesh, MeshVisitor *visitor) {
	uint32 savedFlags = mesh->flags;
	mesh->currentPass = 0;
	mesh->currentProjectedVertices = mesh->projectedVertices[0];

	if ((savedFlags & 1) || (mesh->passFlags[0] & 0x400)) {
		return 1;
	}

	mesh->flags = savedFlags & 0xFFBFFFFF;
	visitor->callback(mesh, visitor, 0, mesh->faceCount);
	mesh->flags = savedFlags;
	return 1;
}

int E3dApi::visitMeshIndices(Mesh *mesh, MeshVisitor *visitor) {
	uint32 savedFlags = mesh->flags;
	mesh->currentPass = 0;
	mesh->currentProjectedVertices = mesh->projectedVertices[0];

	if ((savedFlags & 1) || (mesh->passFlags[0] & 0x400)) {
		return 1;
	}

	mesh->flags = savedFlags & 0xFFBFFFFF;
	visitor->callback(mesh, visitor, 6 * mesh->faceCount, 12);
	mesh->flags = savedFlags;
	return 1;
}

int E3dApi::useStaticCamera1(int copyCurrent, float speed, float step) {
	flySpeed = speed;
	flyStep = step;
	updateFlyKeyboard(&staticCamera1);

	if (!copyCurrent) {
		return 1;
	}

	if (currentCamera) {
		memcpy(staticCamera1.name, currentCamera->name, sizeof(staticCamera1.name));
		staticCamera1.tag = currentCamera->tag;
		staticCamera1.prevLink = currentCamera->prevLink;
		staticCamera1.nextLink = currentCamera->nextLink;
		staticCamera1.flags = currentCamera->flags;
		staticCamera1.source = currentCamera->source;
		staticCamera1.target = currentCamera->target;
		staticCamera1.field4C = currentCamera->field4C;
		staticCamera1.field50 = currentCamera->field50;
		staticCamera1.field54 = currentCamera->field54;
		staticCamera1.field58 = currentCamera->field58;
		staticCamera1.field5C = currentCamera->field5C;
		staticCamera1.field60 = currentCamera->field60;
		staticCamera1.field64 = currentCamera->field64;
		staticCamera1.field68 = currentCamera->field68;
		staticCamera1.roll = currentCamera->roll;
		staticCamera1.fov = currentCamera->fov;
		staticCamera1.viewMatrix = currentCamera->viewMatrix;
		staticCamera1.focal = currentCamera->focal;
		staticCamera1.focalAspect = currentCamera->focalAspect;
		staticCamera1.aspect = currentCamera->aspect;
		staticCamera1.farDepth = currentCamera->farDepth;
		staticCamera1.invFarDepth = currentCamera->invFarDepth;
		staticCamera1.rangesFar = currentCamera->rangesFar;
		staticCamera1.fogStart = currentCamera->fogStart;
		staticCamera1.fogEnd = currentCamera->fogEnd;
		staticCamera1.fogColor = currentCamera->fogColor;
		staticCamera1.properties = currentCamera->properties;
		staticCamera1.userData = currentCamera->userData;
	}

	currentCamera = &staticCamera1;
	staticCamera1.setProjection(windowWidth, windowHeight, 0.0f, 0.0f);
	return 1;
}

int E3dApi::useStaticCamera2(float copyCurrent, float speed, float step) {
	flySpeed = speed;
	flyStep = step;
	updateWalkKeyboard(&staticCamera2, copyCurrent);

	if (copyCurrent == 0.0f) {
		return 1;
	}

	if (currentCamera) {
		memcpy(staticCamera2.name, currentCamera->name, sizeof(staticCamera2.name));
		staticCamera2.tag = currentCamera->tag;
		staticCamera2.prevLink = currentCamera->prevLink;
		staticCamera2.nextLink = currentCamera->nextLink;
		staticCamera2.flags = currentCamera->flags;
		staticCamera2.source = currentCamera->source;
		staticCamera2.target = currentCamera->target;
		staticCamera2.field4C = currentCamera->field4C;
		staticCamera2.field50 = currentCamera->field50;
		staticCamera2.field54 = currentCamera->field54;
		staticCamera2.field58 = currentCamera->field58;
		staticCamera2.field5C = currentCamera->field5C;
		staticCamera2.field60 = currentCamera->field60;
		staticCamera2.field64 = currentCamera->field64;
		staticCamera2.field68 = currentCamera->field68;
		staticCamera2.roll = currentCamera->roll;
		staticCamera2.fov = currentCamera->fov;
		staticCamera2.viewMatrix = currentCamera->viewMatrix;
		staticCamera2.focal = currentCamera->focal;
		staticCamera2.focalAspect = currentCamera->focalAspect;
		staticCamera2.aspect = currentCamera->aspect;
		staticCamera2.farDepth = currentCamera->farDepth;
		staticCamera2.invFarDepth = currentCamera->invFarDepth;
		staticCamera2.rangesFar = currentCamera->rangesFar;
		staticCamera2.fogStart = currentCamera->fogStart;
		staticCamera2.fogEnd = currentCamera->fogEnd;
		staticCamera2.fogColor = currentCamera->fogColor;
		staticCamera2.properties = currentCamera->properties;
		staticCamera2.userData = currentCamera->userData;
	}

	currentCamera = &staticCamera2;
	staticCamera2.setProjection(windowWidth, windowHeight, 0.0f, 0.0f);
	return 1;
}

int E3dApi::writeTexturePixels(Texture *texture, uint8 *source, int a, int b, PixelFormat *format, int c) {
	texture->writePixels(source, a, b, format, c);
	return 1;
}

int E3dApi::readTexturePixels(Texture *texture, char *destination, int a, int b, PixelFormat *format, int c) {
	texture->readPixels(destination, a, b, format, c);
	return 1;
}

int E3dApi::releaseObject(Scene *scene, int tag, void *object) {
	switch (tag) {
	case kTagMesh:
		scene->removeMesh(static_cast<Mesh *>(object));
		return 1;

	case kTagDummyPart: {
		Mesh *mesh = static_cast<Mesh *>(object);
		if (!mesh) {
			::warning("E3dApi::releaseObject(): null mesh part object");
			return 1;
		}

		delete mesh;
		return 1;
	}

	case kTagLight:
		scene->removeLight(static_cast<Light *>(object));
		return 1;

	case kTagCamera:
		scene->removeCamera(static_cast<Camera *>(object));
		return 1;

	case kTagBody:
		scene->removeBody(static_cast<Body *>(object));
		return 1;

	default:
		break;
	}

	return 1;
}

int E3dApi::freeObject(int tag, void *object) {
	switch (tag) {
	case kTagMesh: {
		Mesh *mesh = static_cast<Mesh *>(object);

		delete mesh;
		break;
	}

	case kTagLight: {
		Light *light = static_cast<Light *>(object);
		if (light) {
			light->destroyMembers();
			delete light;
		}

		break;
	}

	case kTagCamera: {
		Camera *camera = static_cast<Camera *>(object);
		if (camera) {
			camera->destroyMembers();
			delete camera;
		}

		break;
	}

	case kTagBody: {
		Body *body = static_cast<Body *>(object);
		delete body;
		break;
	}

	default:
		break;
	}

	return 1;
}

int E3dApi::destroyScene(Scene *scene) {
	scene->clear();
	Scene::destroy(scene);
	return 1;
}

int E3dApi::setBackupPath(const char *path) {
	paths.setMirrorDirectory(path);
	return 1;
}

int E3dApi::setVerbose(int flag) {
	verboseLogging = flag;
	return 1;
}

int E3dApi::buildBodyTables(Body *body) {
	Body::rebuildTables(body);
	return 1;
}

bool E3dApi::runPathAnimation(Body *body, int index, float *points, int count) {
	return body->runPathSequence(index, points, count) != 0;
}

int E3dApi::setBodyPosition(Body *body, float *position) {
	body->computeAnimationInfo(position);
	return 1;
}

int E3dApi::setMeshFlags(Mesh *mesh, uint32 mask) {
	mesh->setFlags(mask);
	return 1;
}

int E3dApi::clearMeshFlags(Mesh *mesh, uint32 mask) {
	mesh->clearFlags(mask);
	return 1;
}

bool E3dApi::setMeshMorph(Mesh *mesh, Mesh *a, Mesh *b, float weight) {
	return mesh->setBlend(a, b, weight);
}

int E3dApi::advanceAnimation(Body *body, int ticks) {
	for (int i = ticks; i > 0; i--) {
		body->step(1.0f, 1);
	}

	return 1;
}

int E3dApi::drawBackPixmaps(Scene *scene) {
	scene->drawBackPixmaps();
	return 1;
}

int E3dApi::drawFrontPixmaps(Scene *scene) {
	scene->drawFrontPixmaps();
	return 1;
}

int E3dApi::drawText(Pixmap *pixmap, const char *text, Font *font, float x, float y, float flag) {
	int32 xBits;
	int32 yBits;
	memcpy(&xBits, &x, sizeof(xBits));
	memcpy(&yBits, &y, sizeof(yBits));
	pixmap->setTextState(font, xBits, yBits, -1.0f, -1.0f, nullptr, -1, -1);
	font->drawText(pixmap->fontContext, const_cast<char *>(text), flag > 0.0f);
	return 1;
}

Font *E3dApi::findFont(const char *name) {
	return Font::find(this, name);
}

Pixmap *E3dApi::findPixmap(Scene *scene, const char *name) {
	return scene->findPixmap(name);
}

int E3dApi::initTextContext(Pixmap *pixmap, Font *font) {
	pixmap->setTextState(font, 0, 0, -1.0f, -1.0f, nullptr, -1, -1);
	return 1;
}

int E3dApi::setProgressCounter(int *counter) {
	progressCounter = counter;
	return 1;
}

void E3dApi::advanceProgress() {
	if (progressCounter)
		++*progressCounter;

	if (progressHook)
		progressHook();
}

int E3dApi::setTextureFrame(Texture *texture, int frame) {
	SubTextures *subTextures = texture->subTextures;
	if (!subTextures) {
		return 1;
	}

	subTextures->setFrame(frame);
	return 1;
}

bool E3dApi::savePixmap(Pixmap *pixmap, const char *path) {
	return pixmap->saveImage(const_cast<char *>(path)) != 0;
}

bool E3dApi::loadPixmap(Pixmap *pixmap, const char *path) {
	return pixmap->loadImage(const_cast<char *>(path), -1) != 0;
}

int E3dApi::drawPixmap(Pixmap *pixmap, Scene *scene) {
	pixmap->run(scene);
	return 1;
}

void E3dApi::setKeyHook(void (*hook)(int *key)) {
	keyHook = hook;
}

void E3dApi::setCharHook(void (*hook)(int *character)) {
	charHook = hook;
}

int E3dApi::setLogFlags(int flags) {
	logFlags = flags;
	debugLog.enableDebug(flags);
	debugLog.enableError(logFlags);
	debugLog.enableWarning(logFlags);
	return 1;
}

int E3dApi::clearPixmapRect(Pixmap *pixmap, const float *rect) {
	pixmap->fillRect(nullptr, rect[0], rect[1], rect[2], rect[3]);
	return 0;
}

int E3dApi::copyPixmapRect(Pixmap *destination, Pixmap *source, const float *rect) {
	destination->blitNaturalSize(source, rect[0], rect[1], rect[2], rect[3]);
	return 0;
}

int E3dApi::stretchPixmap(Pixmap *destination, Pixmap *source, const float *rect) {
	destination->blitFitted(source, rect[0], rect[1], rect[2], rect[3], 0.0f, 0.0f, 1.0f, 1.0f);
	return 0;
}

DeviceRecord *E3dApi::getDeviceList(int *count) {
	return static_cast<DeviceRecord *>(get(1, 0, count));
}

void *E3dApi::getPrimarySurface() {
	return get(2, 0, nullptr);
}

void *E3dApi::getBackSurface() {
	return get(3, 0, nullptr);
}

void *E3dApi::getWindowHandle() {
	return get(4, 0, nullptr);
}

} // End of namespace E3d
} // End of namespace ZeroComico
