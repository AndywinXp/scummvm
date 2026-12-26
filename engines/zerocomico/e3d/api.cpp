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
	_normalCount = 0;
	_faceCount = 0;
	_vertexCount = 0;
	_meshCount = 0;

	for (int i = 0; i < 8; i++) {
		_passCounters[i] = 0;
	}

	_postDrawCallback = nullStubCallback;
}

void FrameStats::resetPassCounters() {
	for (int i = 0; i < 8; i++) {
		_passCounters[i] = 0;
	}
}

int FrameStats::addPreparedMesh(Mesh *mesh) {
	++_meshCount;
	_vertexCount += mesh->_vertexCount;
	_faceCount += mesh->_faceCount;
	_normalCount += mesh->_normalCount;
	return mesh->_normalCount;
}

void FrameStats::addDrawnMesh(Mesh *mesh) {
	++_passCounters[0];
	_passCounters[1] += mesh->_vertexCount;
	_passCounters[2] += mesh->_faceCount;
	_passCounters[3] += mesh->_normalCount;
}

void FrameStats::addPass(int countsAsPass, int counter6Delta, int counter5Delta, int counter7Delta) {
	if (countsAsPass) {
		++_passCounters[4];
	}

	_passCounters[6] += counter6Delta;
	_passCounters[5] += counter5Delta;
	_passCounters[7] += counter7Delta;
}

void FrameStats::nullStubCallback() {
}

DebugLog::DebugLog(E3dApi *owner)
	: _api(owner), _errorLogEnabled(false), _warningLogEnabled(false), _debugLogEnabled(false), _errorHandlerDefault(true),
	  _debugCounterG(0), _debugCounterI(0), _sceneRenderTimer(0) {
}

int DebugLog::error(const char *format, ...) {
	va_list args;
	va_start(args, format);
	_logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	if (_errorLogEnabled) {
		_logErrorBuffer = _logMessageBuffer;
		::warning("e3d error: %s", _logErrorBuffer.c_str());
	}

	return 0;
}

int DebugLog::warning(const char *format, ...) {
	va_list args;
	va_start(args, format);
	_logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	if (_warningLogEnabled) {
		_logWarningBuffer = _logMessageBuffer;
		::warning("e3d warning: %s", _logWarningBuffer.c_str());
	}

	return 0;
}

int DebugLog::debug(const char *format, ...) {
	va_list args;
	va_start(args, format);
	_logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	if (_debugLogEnabled) {
		_logWarningBuffer = _logMessageBuffer;
		::debug("e3d: %s", _logWarningBuffer.c_str());
	}

	return 0;
}

int DebugLog::enableDebug(int enable) {
	_debugLogEnabled = (enable != 0);

	if (enable) {
		return debug("FIRST DEBUG LINE! %s // %s ................", "Sep 28 2001", "11:03:21");
	}

	return enable;
}

int DebugLog::enableError(int enable) {
	_errorLogEnabled = (enable != 0);

	if (enable) {
		return error("FIRST ERROR LINE! %s // %s ................", "Sep 28 2001", "11:03:21");
	}

	return enable;
}

int DebugLog::enableWarning(int enable) {
	_warningLogEnabled = (enable != 0);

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
	_logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	_fatalErrorFormatBuffer = Common::String::format("FatalError: %s", _logMessageBuffer.c_str());
	debug("osi:FatalError: Call to ShutDown Callback!");
	_fatalErrorTextBuffer = Common::String::format("%s, %s, %s", _fatalErrorFormatBuffer.c_str(), _logErrorBuffer.c_str(), _logWarningBuffer.c_str());
	_api->_quitRequested = true;
	GUIErrorMessage(_fatalErrorTextBuffer);
	_api->callShutdownHook();

	if (_errorHandlerDefault) {
		defaultErrorHandler();
	}
}

int DebugLog::showMessage(const char *format, ...) {
	va_list args;
	va_start(args, format);
	_logMessageBuffer = Common::String::vformat(format, args);
	va_end(args);

	_logErrorBuffer = Common::String::format("E3D: %s", _logMessageBuffer.c_str());
	GUIErrorMessage(_logErrorBuffer);
	warning("ShowMessage: %s", _logErrorBuffer.c_str());
	return 0;
}

void DebugLog::resetCounters() {
	_debugCounterG = 0;
	_sceneRenderTimer = 0;
	_debugCounterI = 0;
}

const char *DebugLog::formatCounters() {
	_counterText = Common::String::format("e3d { g: %d | i: %d | r: %d }", _debugCounterG, _debugCounterI, _sceneRenderTimer);
	return _counterText.c_str();
}

Timing::Timing(DebugLog *debugLogger)
	: _debugLog(debugLogger), _cpuFrequency(0.0), _lastCycleCount(-1.0), _targetFps(70.0), _cyclesPerFrame(1000000.0),
	  _lastFrameSeconds(1.0) {
}

double Timing::readCycleCounter() {
	uint32 high = 0;
	uint32 low = 0;
	readTimeStampPair(&high, &low);
	return (double)(float)((double)high * 4294967296.0 + (double)low);
}

double Timing::measureCpuFrequency() {
	_cpuFrequency = 1000.0;

	if (_debugLog) {
		_debugLog->debug("CPU Freq: %f mhz", _cpuFrequency * 0.000001);
	}

	return _cpuFrequency;
}

void Timing::resetClock() {
	_lastCycleCount = readCycleCounter();
}

double Timing::elapsedSeconds() {
	double elapsedCycles = (double)(float)(readCycleCounter() - _lastCycleCount);

	return (double)(float)(elapsedCycles / _cpuFrequency);
}

double Timing::getFramesPerSecond() {
	return (double)(float)(1.0 / _lastFrameSeconds);
}

void Timing::setTargetFps(double fps) {
	_targetFps = fps;

	if (fps <= 1.0) {
		_cyclesPerFrame = 0.0;
	} else {
		_cyclesPerFrame = (double)(float)(_cpuFrequency / fps);
	}

	_lastCycleCount = -1.0;
}

double Timing::frameDelta() {
	double cycleCounter = readCycleCounter();

	if (_lastCycleCount < 0.0 || _cyclesPerFrame == 0.0) {
		_lastFrameSeconds = 1.0;
		_lastCycleCount = cycleCounter;
		return 1.0;
	}

	double delta = (double)(float)(cycleCounter - _lastCycleCount);
	_lastFrameSeconds = (double)(float)(delta / _cpuFrequency);
	_lastCycleCount = cycleCounter;
	return (double)(float)(delta / _cyclesPerFrame);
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
	: _keyboardOpened(true), _keyboardCreated(false), _instance(nullptr), _window(nullptr) {
	memset(_keyState, 0, sizeof(_keyState));
}

int InputState::openKeyboard(int mode, void *windowHandle, void *instanceHandle) {
	_instance = instanceHandle;
	_window = windowHandle;
	_keyboardOpened = true;
	return createKeyboard(windowHandle, instanceHandle) >= 0;
}

int InputState::readKeyboard(int mode, uint8 *buffer) {
	return readKeyboardState(_window, buffer) >= 0;
}

int InputState::shutdownInput() {
	releaseKeyboard();
	return 1;
}

int InputState::createKeyboard(void *windowHandle, void *instanceHandle) {
	memset(_keyState, 0, sizeof(_keyState));
	_keyboardCreated = true;
	return 0;
}

int InputState::readKeyboardState(void *windowHandle, uint8 *buffer) {
	if (!_keyboardCreated) {
		return 0;
	}

	if (!buffer) {
		warning("InputState::readKeyboardState(): null destination buffer");
		return 0;
	}

	memcpy(buffer, _keyState, sizeof(_keyState));
	return 0;
}

int InputState::releaseKeyboard() {
	_keyboardCreated = false;
	return 0;
}

void InputState::keyEvent(const Common::KeyState &key, bool down) {
	int scanCode = keyCodeToScanCode(key.keycode);
	if (scanCode > 0) {
		_keyState[scanCode] = down ? 0x80 : 0;
	}
}

void InputState::actionEvent(int action, bool down) {
	static const uint8 actionScanCodes[kActionCount] = {
		200, 208, 203, 205, 42, 57, 28, 201, 209, 207, 1, 25, 59, 35, 68, 211, 23, 2, 3, 4, 79, 80, 75, 76, 29, 32, 31, 49, 157
	};

	if (action >= 0 && action < kActionCount) {
		_keyState[actionScanCodes[action]] = down ? 0x80 : 0;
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
	: _debugLog(this), _timing(&_debugLog), _inputState(), _listPools(), _tokenizerMacros(), _pixelFormats(), _displayFramework(), _deviceList(),
	  _defaultDriverObject(this, nullptr), _displayDevice(nullptr), _display(nullptr), _renderInterface(nullptr),
	  _defaultRenderInterface(this, nullptr), _defaultRenderInterfaceBase(), _currentRenderContext(nullptr), _deviceTable(nullptr),
	  _sceneList(), _fontList(), _textureEffects(), _textures(), _textureMemoryUsed(0), _shadowMapMaterial(nullptr),
	  _destroyAllRunning(false), _currentScene(nullptr),
	  _currentCamera(nullptr), _lastFoundMesh(nullptr), _lastFoundLight(nullptr), _lastFoundBody(nullptr),
	  _lastFoundSensorSet(nullptr), _lastFoundParticles(nullptr), _currentRenderInterfaceMaterials(nullptr),
	  _systemFont(nullptr), _systemFontFailed(0), _sceneNameBuffers(), _vertexTransform(), _staticCamera1(), _staticCamera2(),
	  _viewport(), _savedViewport(), _savedWindowWidth(0.0f), _savedWindowHeight(0.0f),
	  _windowWidth(320.0f), _windowHeight(200.0f), _currentClipFront(0.0f), _neutralMasterColor(), _sceneMasterColor(nullptr),
	  _defaultProgressCounter(0), _progressCounter(nullptr), _progressHook(nullptr), _verboseLogging(0), _logFlags(0), _systemStatus(0), _goFlag(0),
	  _windowShowMode(0), _quitOnF12(1), _quitRequested(false), _closeDeferred(false), _closePending(false), _uiScale(1), _screenTracking(false), _screenWidth(0), _screenHeight(0), _screenChangePending(false), _screenChangeTime(0),
		  _defaultShutdownHook(true), _quitCallback(nullptr),
	  _shutdownCallback(nullptr), _charHook(nullptr), _keyHook(nullptr), _postDrawCallback(nullptr), _moduleInstance(nullptr),
	  _mouseButtonLeft(0), _mouseButtonRight(0), _mouseX(0), _mouseY(0), _lastChar(0), _lastKey(0), _altModifier(0),
	  _keyboardState(nullptr), _logBuffer(nullptr), _logWritePointer(nullptr), _flyStep(1.0f), _flySpeed(50.0f),
	  _flyMoveForward(0.0f), _flyMoveSide(0.0f), _flyMoveVertical(0.0f), _flyYaw(0.0f), _flyPitch(0.0f), _walkForward(0.0f),
	  _walkSide(0.0f), _walkTurn(0.0f), _walkVertical(0.0f), _frameLimitEnabled(1), _frameTimerReset(1), _versionString(),
	  _pixelFormatArgb32(), _pixelFormatRgb24(), _pixelFormatRgb32(), _pixelFormatRgb32Depth5(), _pixelFormatArgb32Depth5(),
	  _pixelFormatRgb565(), _pixelFormatRgb555(), _pixelFormatIndexed8() {
	_listPools._current = nullptr;
	_displayFramework._api = this;
	_deviceList._api = this;
	_defaultRenderInterfaceBase._api = this;
	_staticCamera1._api = this;
	_staticCamera2._api = this;

	_viewport.x1 = 320.0f;
	_viewport.y1 = 200.0f;
	_viewport.centerX = 160.0f;
	_viewport.centerY = 100.0f;

	_neutralMasterColor._r = 1.0f;
	_neutralMasterColor._g = 1.0f;
	_neutralMasterColor._b = 1.0f;
	_neutralMasterColor._a = 1.0f;
	_progressCounter = &_defaultProgressCounter;

	PixelFormat::initDefaultFormats(this);
}

E3dApi::~E3dApi() {
	_staticCamera2.destroyMembers();
	_staticCamera1.destroyMembers();
}

void *E3dApi::begin(void *instance) {
	if (!_display) {
		_moduleInstance = instance;
		_windowShowMode = 0;
		_debugLog.error("e3dBegin Online!");
		return TextureEffect::registerEffect(this, "Film", FlcPlayer::filmTextureEffect);
	}

	return _display;
}

DisplayBase *E3dApi::open(int width, int height, int bits, void *window) {
	DisplayBase *result;

	if (_renderInterface) {
		if (bits > 0) {
			result = _renderInterface->openFullscreen(window, width, height, bits, nullptr);
		} else {
			result = _renderInterface->openWindow(window, 0, 0, width, height, nullptr);
		}
	} else if (bits > 0) {
		result = _defaultDriverObject.openFullscreen(width, height, bits);
	} else {
		result = _defaultDriverObject.openWindow(0, 0, width, height);
	}

	_display = result;

	if (result) {
		void *windowHandle = _display->getObject(4);
		if (_inputState.openKeyboard(1, windowHandle, _moduleInstance)) {
			return _display;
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
		if (!_display) {
			warning("E3dApi::get(): no display open");
			return nullptr;
		}

		if (selector == 0) {
			return _display->getObject(1);
		}

		return _display->getObject(selector);

	case 1: {
		int recordCount = 0;
		_deviceTable = _deviceList.getRecords(&recordCount);
		int maxModeCount = -1;
		char **maxModeStrings = nullptr;

		if (recordCount <= 0) {
			return nullptr;
		}

		for (int i = 0; i < recordCount; i++) {
			if (_deviceTable[i].modeCount > maxModeCount) {
				maxModeStrings = _deviceTable[i].modeStrings;
				maxModeCount = _deviceTable[i].modeCount;
			}
		}

		if (maxModeCount <= 0) {
			return nullptr;
		}

		for (int i = 0; i < recordCount; i++) {
			if (_deviceTable[i].modeCount == 0) {
				_deviceTable[i].modeCount = maxModeCount;
				_deviceTable[i].modeStrings = maxModeStrings;
			}
		}

		*count = recordCount;
		return _deviceTable;
	}

	default:
		break;
	}

	return nullptr;
}

Scene *E3dApi::create(int kind, const char *name) {
	float rect[4] = { 0.0f, 0.0f, 100.0f, 100.0f };

	if (kind != 0) {
		warning("E3dApi::create(): kind %d calls an untyped virtual of its argument and is not supported", kind);
		return nullptr;
	}

	Scene *scene = Scene::create(this, name, nullptr);
	if (!scene) {
		warning("E3dApi::create(): scene '%s' not created", name);
		return nullptr;
	}

	_currentScene = scene;
	setViewport(scene, rect);
	scene->_flags |= 0x100;
	return scene;
}

int E3dApi::shutdown() {
	_shutdownCallback = nullptr;
	_defaultShutdownHook = false;
	_debugLog.debug("osi: ShutDown:");
	_inputState.shutdownInput();
	_debugLog.debug("SHUTDOWN DLL");
	_inputState.shutdownInput();

	if (_display) {
		DisplayBase *closing = _display;
		_display = nullptr;
		closing->close();
	}

	_display = nullptr;
	Scene::destroyAll(this);
	return _debugLog.debug("SHUTDOWN OK!");
}

bool E3dApi::scriptWordCallback(Scene *scene, Tokenizer *tokenizer, char *word) {
	if (!scumm_stricmp(word, "log")) {
		char text[1024];
		tokenizer->getToken(0, text);
		scene->_api->logPrintf("log: %s\n", text);
		return true;
	}

	return false;
}

int E3dApi::frameCallbackTrampoline() {
	if (_postDrawCallback && _currentScene) {
		return _postDrawCallback(&_currentScene->_stats);
	}

	return 0;
}

Camera *E3dApi::setCamera(const char *name) {
	if (!_currentScene) {
		warning("E3dApi::setCamera(): no current scene");
		return nullptr;
	}

	Camera *camera = _currentScene->findCamera(name);
	_currentCamera = camera;

	if (camera || (camera = _currentScene->getCamera(0)) != nullptr) {
		camera->setProjection(_windowWidth, _windowHeight, 0.0f, 0.0f);
		camera->updateView();
		return camera;
	}

	return nullptr;
}

int E3dApi::loadFile(Scene *scene, const char *path) {
	const char *extension = _paths.getExtension(path);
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

			scene->_namePrefix[0] = 0;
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
		_goFlag = 0;
		return 1;
	}

	if (!scumm_stricmp(command, "FakePrepare")) {
		if (!_currentScene) {
			warning("E3dApi::processSceneCommand(): no current scene");
			return 1;
		}

		_currentScene->_flags |= 1;
		return 1;
	}

	if (!scumm_stricmp(command, "prepare")) {
		if (!scene->prepare()) {
			_debugLog.showMessage("error preparing process scene");
			return 0;
		}

		Camera *camera = scene->getCamera(0);
		_currentCamera = camera;

		if (camera) {
			camera->setProjection(_windowWidth, _windowHeight, 0.0f, 0.0f);
			camera->updateView();
		}

		_timing.resetClock();
		return 1;
	}

	if (!scumm_stricmp(command, "destroy")) {
		for (ObjectNode *node = _sceneList.head; node; node = node->_nextLink) {
			((Scene *)node)->clear();
		}

		_timing.resetClock();
		return 1;
	}

	if (!scumm_stricmp(command, "release")) {
		if (_display) {
			DisplayBase *closing = _display;
			_display = nullptr;
			closing->close();
		}

		Scene::destroyAll(this);
		_inputState.shutdownInput();
		_systemStatus |= 1;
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
	_debugLog.debug("osi: Set ShutDown Callback!");
	_shutdownCallback = callback;
}

void E3dApi::callShutdownHook() {
	if (_shutdownCallback) {
		_shutdownCallback();
	} else if (_defaultShutdownHook) {
		shutdown();
	}
}

int E3dApi::activateHook(void *window, uint32 parameter) {
	return 0;
}

int E3dApi::waitMessage() {
	Common::EventManager *eventManager = g_system->getEventManager();
	Common::Event event;

	if (_quitRequested) {
		return 0;
	}

	while (!eventManager->pollEvent(event)) {
		g_system->delayMillis(10);
	}

	dispatchEvent(event);
	return _quitRequested == false;
}

int E3dApi::pollMessage() {
	Common::Event event;

	if (g_system->getEventManager()->pollEvent(event)) {
		dispatchEvent(event);
	}

	return _quitRequested == false;
}

void E3dApi::dispatchEvent(const Common::Event &event) {
	void *window = _display ? _display->_window : nullptr;
	int32 originX = 0;
	int32 originY = 0;

	if (_displayDevice && _displayDevice->_renderDevice) {
		_displayDevice->_renderDevice->getWindowOrigin(&originX, &originY);
	}

	int32 mouseColumn = event.mouse.x - originX;
	int32 mouseRow = event.mouse.y - originY;
	int32 viewWidth = 0;
	int32 viewHeight = 0;

	if (_displayDevice && _displayDevice->_renderDevice) {
		_displayDevice->_renderDevice->getViewSize(&viewWidth, &viewHeight);
	}

	if (_display && viewWidth > 0 && viewHeight > 0 && (viewWidth != _display->_width || viewHeight != _display->_height)) {
		mouseColumn = mouseColumn * _display->_width / viewWidth;
		mouseRow = mouseRow * _display->_height / viewHeight;
	}

	if (_display) {
		mouseColumn = CLIP<int32>(mouseColumn, 0, _display->_width - 1);
		mouseRow = CLIP<int32>(mouseRow, 0, _display->_height - 1);
	}

	uint32 position = ((uint32)(uint16)mouseRow << 16) | (uint32)(uint16)mouseColumn;

	switch (event.type) {
	case Common::EVENT_MOUSEMOVE:
		_displayFramework.windowProc(window, kMessageMouseMove, 0, position);
		break;

	case Common::EVENT_LBUTTONDOWN:
		_displayFramework.windowProc(window, kMessageLeftDown, 0, position);
		break;

	case Common::EVENT_LBUTTONUP:
		_displayFramework.windowProc(window, kMessageLeftUp, 0, position);
		break;

	case Common::EVENT_RBUTTONDOWN:
		_displayFramework.windowProc(window, kMessageRightDown, 0, position);
		break;

	case Common::EVENT_RBUTTONUP:
		_displayFramework.windowProc(window, kMessageRightUp, 0, position);
		break;

	case Common::EVENT_KEYDOWN:
		_inputState.keyEvent(event.kbd, true);
		_displayFramework.windowProc(window, kMessageKeyDown, InputState::keyCodeToVirtualKey(event.kbd.keycode), 0);

		if (event.kbd.ascii) {
			_displayFramework.windowProc(window, kMessageChar, event.kbd.ascii, (event.kbd.flags & Common::KBD_ALT) ? 0x20000000 : 0);
		}

		break;

	case Common::EVENT_KEYUP:
		_inputState.keyEvent(event.kbd, false);
		break;

	case Common::EVENT_CUSTOM_ENGINE_ACTION_START:
		_inputState.actionEvent((int)event.customType, true);
		break;

	case Common::EVENT_CUSTOM_ENGINE_ACTION_END:
		_inputState.actionEvent((int)event.customType, false);
		break;

	case Common::EVENT_SCREEN_CHANGED:
		updateWindowSize();
		break;

	case Common::EVENT_QUIT:
	case Common::EVENT_RETURN_TO_LAUNCHER:
		_displayFramework.windowProc(window, kMessageClose, 0, 0);
		break;

	default:
		break;
	}
}

int E3dApi::isRunning() {
	return _quitRequested == false;
}

void E3dApi::setCloseDeferred(bool deferred) {
	_closeDeferred = deferred;

	if (!deferred && _closePending) {
		_closePending = false;
		_displayFramework.windowProc(_display ? _display->_window : nullptr, kMessageClose, 0, 0);
	}
}

int E3dApi::getSystemStatus() {
	return _systemStatus;
}

void E3dApi::logPrintf(const char *format, ...) {
	if (_logBuffer) {
		char *target = _logWritePointer;
		if (!target || !*_logBuffer) {
			target = _logBuffer;
			_logWritePointer = _logBuffer;
		}

		va_list args;
		va_start(args, format);
		Common::String text = Common::String::vformat(format, args);
		va_end(args);

		memcpy(target, text.c_str(), text.size() + 1);
		_logWritePointer += text.size();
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

	_flyMoveVertical = 0.0f;
	_flyMoveSide = 0.0f;
	_flyMoveForward = 0.0f;

	if (!_keyboardState) {
		return nullptr;
	}

	if (_keyboardState[16] & 0x80) {
		_flyMoveForward = _flyStep;
	}

	if (_keyboardState[30] & 0x80) {
		_flyMoveForward = -_flyStep;
	}

	if (_keyboardState[17] & 0x80) {
		_flyMoveSide = _flyStep;
	}

	if (_keyboardState[18] & 0x80) {
		_flyMoveSide = _flyMoveSide - _flyStep;
	}

	if (_keyboardState[34] & 0x80) {
		_flyYaw = (float)(_flyYaw + 5.0);
	}

	if (_keyboardState[35] & 0x80) {
		_flyYaw = (float)(_flyYaw - 5.0);
	}

	if (_keyboardState[22] & 0x80) {
		_flyPitch = (float)(_flyPitch + 5.0);
	}

	if (_keyboardState[36] & 0x80) {
		_flyPitch = (float)(_flyPitch - 5.0);
	}

	if (_keyboardState[208] & 0x80) {
		_flyPitch = (float)(_flySpeed * 0.14285715f + _flyPitch);
	}

	if (_keyboardState[200] & 0x80) {
		_flyPitch = (float)(_flyPitch - _flySpeed * 0.14285715f);
	}

	if (_keyboardState[203] & 0x80) {
		_flyYaw = (float)(_flyYaw - _flySpeed * 0.14285715f);
	}

	if (_keyboardState[205] & 0x80) {
		_flyYaw = (float)(_flySpeed * 0.14285715f + _flyYaw);
	}

	if (_keyboardState[201] & 0x80) {
		_flySpeed = (float)(_flySpeed + 0.2);
	}

	if (_keyboardState[209] & 0x80) {
		_flySpeed = (float)(_flySpeed - 0.2);
	}

	if (_flyPitch <= 80.0f) {
		if (_flyPitch < -80.0f) {
			_flyPitch = -80.0f;
		}
	} else {
		_flyPitch = 80.0f;
	}

	float yawRadians = (float)((double)(float)(_flyYaw * 3.141592653589793) * 0.005555555555555556);
	float pitchRadians = (float)((double)(float)(_flyPitch * 3.141592653589793) * 0.005555555555555556);

	offset._x = 0.0f;
	offset._y = 0.0f;
	offset._z = -1000.0f;
	up._x = 0.0f;
	up._y = -1000.0f;
	up._z = 0.0f;

	rotation.fromEuler(pitchRadians, yawRadians, 0.0f);
	offset.mulMat3(&rotation);
	camera->_target = *camera->_source.add(&scratch, &offset);

	float forwardStep = _flySpeed * _flyMoveForward;
	viewSource = camera->_source;
	viewTarget = camera->_target;

	memset((void *)&delta, 0, sizeof(delta));
	memset((void *)&side, 0, sizeof(side));
	side = *viewTarget.sub(&scratch, &viewSource);
	delta = *side.normalizeTo(&scratch);
	delta = *delta.scale(&scratch, forwardStep);
	camera->_source.addAssign(&delta);
	camera->_target.addAssign(&delta);

	delta = *camera->_target.sub(&scratch, &camera->_source);
	side = *delta.cross(&scratch, &up);
	delta = *side.normalizeTo(&scratch);
	float sideStep = -(_flySpeed * _flyMoveSide);
	delta = *delta.scale(&scratch, sideStep);
	camera->_source.addAssign(&delta);
	return reinterpret_cast<float *>(camera->_target.addAssign(&delta));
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
		_walkSide = 0.0f;
		_walkForward = 0.0f;
	}

	if (!_keyboardState) {
		return nullptr;
	}

	_walkForward = 0.0f;
	_walkSide = 0.0f;

	if (_keyboardState[16] & 0x80) {
		_walkForward = _flyStep;
	}

	if (_keyboardState[30] & 0x80) {
		_walkForward = -_flyStep;
	}

	if (_keyboardState[17] & 0x80) {
		_walkSide = _flyStep;
	}

	if (_keyboardState[18] & 0x80) {
		_walkSide = _walkSide - _flyStep;
	}

	if (_keyboardState[34] & 0x80) {
		turn = _flySpeed * 0.1f;
	}

	if (_keyboardState[35] & 0x80) {
		turn = turn - _flySpeed * 0.1f;
	}

	if (_keyboardState[22] & 0x80) {
		camera->_source._y = camera->_target._y;
		_walkTurn = 0.0f;
	}

	_walkVertical = 0.0f;

	if (_keyboardState[208] & 0x80) {
		_walkVertical = _flyStep;
	}

	if (_keyboardState[200] & 0x80) {
		_walkVertical = _walkVertical - _flyStep;
	}

	if (_keyboardState[203] & 0x80) {
		turn = 1.0f;
	}

	if (_keyboardState[205] & 0x80) {
		turn = -1.0f;
	}

	if (_keyboardState[201] & 0x80) {
		_flySpeed = (float)(_flySpeed + 0.2);
	}

	if (_keyboardState[209] & 0x80) {
		_flySpeed = (float)(_flySpeed - 0.2);
	}

	_walkTurn = turn;
	float speed = _flySpeed;

	forward._x = 0.0f;
	forward._y = 1.0f;
	forward._z = 0.0f;

	Vec3 *step = forward.scale(&scratch, _walkForward);
	step = step->scale(&scratchB, speed);
	camera->_source.addAssign(step);

	speed = _flySpeed;
	step = forward.scale(&scratchB, _walkSide);
	step = step->scale(&scratch, speed);
	camera->_target.addAssign(step);

	memset((void *)&direction, 0, sizeof(direction));
	offset = *camera->_source.sub(&scratch, &camera->_target);
	float turnRadians = (float)((double)(float)(_walkTurn * 3.141592653589793) * 0.005555555555555556);
	rotation.fromEuler(0.0f, turnRadians, 0.0f);
	offset.mulMat3(&rotation);
	camera->_source = *camera->_target.add(&scratch, &offset);

	float verticalStep = _walkVertical * _flySpeed;
	direction = *camera->_source.sub(&scratch, &camera->_target);
	offset = *direction.normalizeTo(&scratch);
	step = offset.scale(&scratch, verticalStep);
	return reinterpret_cast<float *>(camera->_source.addAssign(step));
}

int E3dApi::openPack(const char *path) {
	return 1;
}

int E3dApi::setDataRoot(const char *path) {
	_paths.setBasePath(path);
	return 1;
}

const char *E3dApi::init(void *moduleHandle) {
	_debugLog.enableDebug(_logFlags);
	_debugLog.enableError(_logFlags);
	_debugLog.enableWarning(_logFlags);
	_deviceList.registerDevices(&_defaultRenderInterface);
	_quitOnF12 = 0;
	_versionString = Common::String::format("{release}%s {%s, %s}", "0.9(pil,seg)[0000]", "Sep 28 2001", "11:05:22");
	return _versionString.c_str();
}

RenderInterfaceBase *E3dApi::selectDevice(int index) {
	if (!_deviceTable) {
		warning("E3dApi::selectDevice(): device table not queried");
		return nullptr;
	}

	_renderInterface = _deviceList.selectByName(_deviceTable[index].name, -1);
	return _renderInterface;
}

int E3dApi::moveWindow(float x, float y) {
	if (!_display) {
		return 1;
	}

	_display->setPosition((int)x, (int)y);
	return 1;
}

int E3dApi::closeDisplay() {
	if (_display) {
		DisplayBase *closing = _display;
		_display = nullptr;
		closing->close();
		_quitRequested = true;
	}

	return 1;
}

bool E3dApi::resizeDisplay(int newWidth, int newHeight) {
	if (!_display || !_displayDevice || !_renderInterface) {
		warning("E3dApi::resizeDisplay(): no display is open");

		return false;
	}

	if (_displayDevice->resize(newWidth, newHeight) < 0) {
		warning("E3dApi::resizeDisplay(): the display cannot be resized to %d x %d", newWidth, newHeight);

		return false;
	}

	_displayFramework.getSurfaceInfoEx(_displayDevice->_backSurface, &_display->_format, &_display->_width, &_display->_height, &_display->_pitch);
	_display->_originOffset = 0;
	_renderInterface->attachDisplay(_display);
	resizePixmaps(_display->_width, _display->_height, _display->_pitch);
	return true;
}

bool E3dApi::resizePixmaps(int newWidth, int newHeight, int newPitch) {
	bool result = true;

	for (ObjectNode *node = _renderInterface->_pixmaps.head; node; node = node->_nextLink) {
		if (!((Pixmap *)node)->resizeToDisplay(newWidth, newHeight, newPitch)) {
			result = false;
		}
	}

	return result;
}

void E3dApi::setWindowSize(int newWidth, int newHeight) {
	if (_displayDevice && _displayDevice->_renderDevice) {
		_displayDevice->_renderDevice->setWindowSize(newWidth, newHeight);
	}
}

void E3dApi::startWindowTracking(int newWidth, int newHeight) {
	_screenTracking = true;
	_screenWidth = newWidth;
	_screenHeight = newHeight;
	_screenChangePending = true;
	_screenChangeTime = g_system->getMillis();
	setWindowSize(newWidth, newHeight);
}

void E3dApi::updateWindowSize() {
	if (!_screenTracking) {
		return;
	}

	int32 measuredWidth = g_system->getWidth();
	int32 measuredHeight = g_system->getHeight();

	if (measuredWidth == _screenWidth && measuredHeight == _screenHeight) {
		return;
	}

	_screenWidth = measuredWidth;
	_screenHeight = measuredHeight;
	setWindowSize(measuredWidth, measuredHeight);
	_screenChangeTime = g_system->getMillis();
	_screenChangePending = true;
}

void E3dApi::updateUiScale(int32 displayHeight) {
	_uiScale = 1;

	while (displayHeight >= 600 * _uiScale * 2) {
		_uiScale *= 2;
	}
}

bool E3dApi::pollInput(int *lastCharacter, int *lastKeyCode) {
	if (lastCharacter) {
		*lastCharacter = _lastChar;
	}

	if (lastKeyCode) {
		*lastKeyCode = _lastKey;
	}

	return isRunning() != 0;
}

bool E3dApi::readKeyboard(uint8 *buffer) {
	_keyboardState = buffer;
	return _inputState.readKeyboard(1, buffer) != 0;
}

int E3dApi::presentDisplay() {
	if (!_display) {
		return 1;
	}

	_display->present(0);
	return 1;
}

int E3dApi::shutdownScenes() {
	Scene::destroyAll(this);
	_inputState.shutdownInput();
	_quitRequested = true;
	return 1;
}

int E3dApi::getMouseButtons(int *left, int *right) {
	if (left) {
		*left = _mouseButtonLeft;
	}

	if (!right) {
		return 1;
	}

	*right = _mouseButtonRight;
	return 1;
}

int E3dApi::getMousePosition(int *x, int *y) {
	if (x) {
		*x = _mouseX;
	}

	if (!y) {
		return 1;
	}

	*y = _mouseY;
	return 1;
}

int E3dApi::getLastCharAndKey(int *character, int *key) {
	if (character) {
		*character = _lastChar;
	}

	if (key) {
		*key = _lastKey;
	}

	return 1;
}

int E3dApi::setQuitCallback(void (*callback)()) {
	_quitCallback = callback;
	return 1;
}

int E3dApi::endFrame(RenderInterfaceBase *renderer) {
	renderer->present(0);
	return 1;
}

int E3dApi::endScene(RenderInterfaceBase *renderer) {
	return 1;
}

int E3dApi::beginFrame(RenderInterfaceBase *renderer) {
	renderer->beginFrame();
	return 1;
}

int E3dApi::refreshMaterial(Material *material) {
	if (!material->_flagsC) {
		return 1;
	}

	material->refresh();
	return 1;
}

Material *E3dApi::findMaterial(Scene *scene, const char *name) {
	return scene->findMaterial(name);
}

Texture *E3dApi::getMaterialTexture(Material *material) {
	return material->_texture;
}

int E3dApi::renderFrame(Scene *scene) {
	scene->prepareView(_currentCamera, 0);
	scene->renderPass(nullptr, 0);
	return 1;
}

int E3dApi::prepareView(Scene *scene) {
	scene->prepareView(_currentCamera, 0);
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
		warning("E3dApi::stepSceneTimed(): null callback table");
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
	_logBuffer = logBufferPointer;
	return scene->parseScript(text, 1, scriptWordCallback) != 0;
}

bool E3dApi::loadBinary(Scene *scene, const char *path) {
	int result = scene->loadBinary(path, 0);
	scene->_namePrefix[0] = 0;
	return result != 0;
}

bool E3dApi::loadScriptFile(Scene *scene, const char *path) {
	int result = scene->parseScript(path, 0, nullptr);
	scene->_namePrefix[0] = 0;
	return result != 0;
}

int E3dApi::setViewport(Scene *scene, const float *rect) {
	if (!_display) {
		return 0;
	}

	_windowWidth = (float)_display->_width;
	_windowHeight = (float)_display->_height;
	float bottom = (float)((double)(float)(_windowHeight * rect[3]) * 0.01);
	float right = (float)((double)(float)(_windowWidth * rect[2]) * 0.01);
	float top = (float)((double)(float)(_windowHeight * rect[1]) * 0.01);
	float left = (float)((double)(float)(_windowWidth * rect[0]) * 0.01);
	scene->setViewport(_windowWidth, _windowHeight, left, top, right, bottom);
	return 1;
}

int E3dApi::selectCamera(Scene *scene, const char *name) {
	Camera *camera = scene->findCamera(name);
	_currentCamera = camera;

	if (!camera) {
		camera = scene->getCamera(0);
		if (!camera) {
			return 1;
		}
	}

	camera->setProjection(_windowWidth, _windowHeight, 0.0f, 0.0f);
	camera->updateView();
	return 1;
}

int E3dApi::stepPhysics(Scene *scene, int mask) {
	if (!scene->_physicsEnv) {
		warning("E3dApi::stepPhysics(): scene has no physics environment");
		return 1;
	}

	scene->_physicsEnv->update(scene, 1.0f, (char)mask);
	return 1;
}

Mesh *E3dApi::pickMesh(Scene *scene, float x, float y, int mode, int *result) {
	return scene->pick(x, y, mode, result);
}

Mesh *E3dApi::pickMeshPercent(Scene *scene, float x, float y, int mode, int *result) {
	if (!_display) {
		warning("E3dApi::pickMeshPercent(): no display open");
		return nullptr;
	}

	float pickY = (float)((double)(float)((float)_display->_height * y) * 0.01);
	float pickX = (float)((double)(float)((float)_display->_width * x) * 0.01);
	return scene->pick(pickX, pickY, mode, result);
}

uint32 *E3dApi::setFlags(Body *body, uint32 mask) {
	body->setFlags((int)mask, 1);
	return &body->_flags;
}

uint32 *E3dApi::clearFlags(Body *body, uint32 mask) {
	body->setFlags((int)mask, 0);
	return &body->_flags;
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
	Body *body = scene->createBody(mesh->_name);
	if (!body) {
		warning("E3dApi::createBody(): body '%s' not created", mesh->_name);
		return nullptr;
	}

	if (!body->createPart(scene, 0, &mesh->_pivot._x, &mesh->_position._x, mesh->_name, objectName)) {
		return nullptr;
	}

	scene->_bodies.append(body);
	scene->_bodiesAll.fillFromSet(&scene->_bodies, kTagBody);
	return body;
}

Body *E3dApi::cloneBody(Scene *scene, Body *source, char *newName, char *prefix) {
	char *cloneName = newName;
	if (!cloneName) {
		cloneName = Scene::makeCloneName(this, source->_name, prefix);
	}

	return scene->cloneBody(source, cloneName, prefix, nullptr);
}

RenderInterfaceBase *E3dApi::openDisplayByMode(int windowed, int deviceIndex, int modeIndex, void *window) {
	if (!_deviceTable) {
		warning("E3dApi::openDisplayByMode(): device table not queried");
		return nullptr;
	}

	_timing.measureCpuFrequency();
	_timing.setTargetFps(70.0);

	DeviceRecord *record = &_deviceTable[deviceIndex];
	_renderInterface = _deviceList.selectByName(record->name, -1);
	if (!_renderInterface) {
		return nullptr;
	}

	int width = 0;
	int height = 0;
	int bits = 0;
	sscanf(record->modeStrings[modeIndex], "%d %d %d", &width, &height, &bits);
	_debugLog.error("Lucifer: opening %dx%dx%d display", width, height, bits);

	if (windowed) {
		bits = 0;
	}

	_display = open(width, height, bits, window);
	if (!_display) {
		return nullptr;
	}

	_display->clear();
	_display->present(0);
	_display->clear();
	_display->present(0);
	_renderInterface->setState(6, 0, 0, 0, 0);
	return _renderInterface;
}

RenderInterfaceBase *E3dApi::openDisplayWindowed(int deviceIndex, int width, int height, void *window) {
	if (!_deviceTable) {
		warning("E3dApi::openDisplayWindowed(): device table not queried");
		return nullptr;
	}

	_debugLog.error("e3dDO_HIL_INITWIN a: %d b: %d c: %d integer: %d", deviceIndex, width, height, (int)(intptr)window);
	_timing.measureCpuFrequency();
	_timing.setTargetFps(70.0);

	_renderInterface = _deviceList.selectByName(_deviceTable[deviceIndex].name, -1);
	if (!_renderInterface) {
		return nullptr;
	}

	if (window) {
		_debugLog.error("HIL_INITWIN integer=%x", (int)(intptr)window);
	}

	_display = open(width, height, 0, window);
	if (!_display) {
		return nullptr;
	}

	_display->clear();
	_display->present(0);
	_display->clear();
	_display->present(0);
	_renderInterface->setState(6, 0, 0, 0, 0);
	return _renderInterface;
}

int E3dApi::stepFrames(Scene *scene, void (*hook)()) {
	int frames = (int)_timing.frameDelta();

	if (!_frameLimitEnabled) {
		frames = 1;
	}

	if (frames > 0) {
		int done = 0;

		do {
			if (_frameTimerReset) {
				break;
			}

			if (hook) {
				hook();
			}

			scene->step(1.0f, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0);
			++done;
		} while (done < frames);
	}

	_frameTimerReset = 0;
	return 1;
}

int E3dApi::setTargetFps(double fps) {
	_frameLimitEnabled = (fps != 0.0);
	_timing.setTargetFps(fps);
	_frameTimerReset = 1;
	return 1;
}

int E3dApi::setRendererState(Scene *scene, int rendererIndex, int state, int value, float red, float green, float blue) {
	RenderInterfaceBase *renderer = scene->getRenderInterface(rendererIndex);
	renderer->setState(state, value, (int)red, (int)green, (int)blue);
	return 1;
}

int E3dApi::callUserEffect(Texture *texture, int argument) {
	if (!(texture->_flags & 0x4000)) {
		return 0;
	}

	TextureEffect *effect = nullptr;

	if (_textureEffects.count) {
		int index = texture->_userEffectIndex % _textureEffects.count;

		if (_textureEffects.indexTable) {
			effect = (TextureEffect *)_textureEffects.indexTable[index];
		} else if (_textureEffects.head) {
			ObjectNode *node = _textureEffects.head;
			int walked = 0;
			while (index != walked) {
				node = node->_nextLink;
				++walked;

				if (!node) {
					break;
				}
			}

			effect = (TextureEffect *)node;
		}
	}

	if (!effect) {
		warning("E3dApi::callUserEffect(): no texture effect registered at the requested index");
		return 1;
	}

	effect->_callback(texture, argument);
	return 1;
}

int E3dApi::recomputeNormals(Mesh *mesh) {
	mesh->computeNormals();
	return 1;
}

int E3dApi::rebuildSortLists(Scene *scene) {
	scene->_meshesSorted.fillFromSet(&scene->_meshes, kTagMesh);
	scene->_meshesSorted.reset();

	for (ObjectNode *node = scene->_meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = (Mesh *)node;
		if (mesh->_flags & 0x200000) {
			scene->_meshesSorted.addUnique(mesh);
		}
	}

	for (ObjectNode *node = scene->_meshes.head; node; node = node->_nextLink) {
		Mesh *mesh = (Mesh *)node;
		if (!(mesh->_flags & 0x200000)) {
			scene->_meshesSorted.addUnique(mesh);
		}
	}

	scene->_meshesAll.fillFromSet(&scene->_meshes, kTagMesh);
	scene->_meshesDrawCopy.copyFrom(&scene->_meshesSorted);
	scene->_bodiesAll.fillFromSet(&scene->_bodies, kTagBody);
	return 1;
}

Mesh *E3dApi::createMesh(Scene *scene, const char *name, int vertices, int triangles, int groups) {
	char *prefixedName = scene->prefixName(const_cast<char *>(name));
	if (scene->findMesh(prefixedName)) {
		return nullptr;
	}

	Mesh *mesh = scene->createMesh(name);
	if (!mesh) {
		warning("E3dApi::createMesh(): mesh '%s' not created", name);
		return nullptr;
	}

	if (scene->_flags & 2) {
		mesh->_flags |= 0x800;
	}

	if (scene->_flags & 4) {
		mesh->_flags |= 0x1000;
	}

	scene->_meshes.append(mesh);
	scene->_meshesSorted.addUnique(mesh);
	mesh->_rotation.setIdentity();
	mesh->_workMatrix.setIdentity();
	mesh->_position._x = 0.0f;
	mesh->_position._y = 0.0f;
	mesh->_position._z = 0.0f;
	mesh->_pivot._x = 0.0f;
	mesh->_pivot._y = 0.0f;
	mesh->_pivot._z = 0.0f;
	mesh->_scale._x = 1.0f;
	mesh->_scale._y = 1.0f;
	mesh->_scale._z = 1.0f;
	mesh->_flags |= 0x20;
	mesh->_flags2 |= 0x20;
	mesh->allocate(vertices, triangles, groups);

	MeshGroup *group = (MeshGroup *)mesh->_groups;
	if (!group) {
		warning("E3dApi::createMesh(): mesh '%s' has no group records", name);
		return mesh;
	}

	Material *material = scene->getMaterial(0);
	if (!material) {
		warning("E3dApi::createMesh(): scene has no default material");
		return mesh;
	}

	Common::strlcpy(group->materialName, material->_name, sizeof(group->materialName));
	group->firstIndexOffset = 0;
	group->faceCount = mesh->_faceCount;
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
	uint32 savedFlags = mesh->_flags;
	mesh->_currentPass = 0;
	mesh->_currentProjectedVertices = mesh->_projectedVertices[0];

	if ((savedFlags & 1) || (mesh->_passFlags[0] & 0x400)) {
		return 1;
	}

	mesh->_flags = savedFlags & 0xFFBFFFFF;
	visitor->callback(mesh, visitor, 0, mesh->_faceCount);
	mesh->_flags = savedFlags;
	return 1;
}

int E3dApi::visitMeshIndices(Mesh *mesh, MeshVisitor *visitor) {
	uint32 savedFlags = mesh->_flags;
	mesh->_currentPass = 0;
	mesh->_currentProjectedVertices = mesh->_projectedVertices[0];

	if ((savedFlags & 1) || (mesh->_passFlags[0] & 0x400)) {
		return 1;
	}

	mesh->_flags = savedFlags & 0xFFBFFFFF;
	visitor->callback(mesh, visitor, 6 * mesh->_faceCount, 12);
	mesh->_flags = savedFlags;
	return 1;
}

int E3dApi::useStaticCamera1(int copyCurrent, float speed, float step) {
	_flySpeed = speed;
	_flyStep = step;
	updateFlyKeyboard(&_staticCamera1);

	if (!copyCurrent) {
		return 1;
	}

	if (_currentCamera) {
		memcpy(_staticCamera1._name, _currentCamera->_name, sizeof(_staticCamera1._name));
		_staticCamera1._tag = _currentCamera->_tag;
		_staticCamera1._prevLink = _currentCamera->_prevLink;
		_staticCamera1._nextLink = _currentCamera->_nextLink;
		_staticCamera1._flags = _currentCamera->_flags;
		_staticCamera1._source = _currentCamera->_source;
		_staticCamera1._target = _currentCamera->_target;
		_staticCamera1._roll = _currentCamera->_roll;
		_staticCamera1._fov = _currentCamera->_fov;
		_staticCamera1._viewMatrix = _currentCamera->_viewMatrix;
		_staticCamera1._focal = _currentCamera->_focal;
		_staticCamera1._focalAspect = _currentCamera->_focalAspect;
		_staticCamera1._aspect = _currentCamera->_aspect;
		_staticCamera1._farDepth = _currentCamera->_farDepth;
		_staticCamera1._invFarDepth = _currentCamera->_invFarDepth;
		_staticCamera1._rangesFar = _currentCamera->_rangesFar;
		_staticCamera1._fogStart = _currentCamera->_fogStart;
		_staticCamera1._fogEnd = _currentCamera->_fogEnd;
		_staticCamera1._fogColor = _currentCamera->_fogColor;
		_staticCamera1._properties = _currentCamera->_properties;
		_staticCamera1._userData = _currentCamera->_userData;
	}

	_currentCamera = &_staticCamera1;
	_staticCamera1.setProjection(_windowWidth, _windowHeight, 0.0f, 0.0f);
	return 1;
}

int E3dApi::useStaticCamera2(float copyCurrent, float speed, float step) {
	_flySpeed = speed;
	_flyStep = step;
	updateWalkKeyboard(&_staticCamera2, copyCurrent);

	if (copyCurrent == 0.0f) {
		return 1;
	}

	if (_currentCamera) {
		memcpy(_staticCamera2._name, _currentCamera->_name, sizeof(_staticCamera2._name));
		_staticCamera2._tag = _currentCamera->_tag;
		_staticCamera2._prevLink = _currentCamera->_prevLink;
		_staticCamera2._nextLink = _currentCamera->_nextLink;
		_staticCamera2._flags = _currentCamera->_flags;
		_staticCamera2._source = _currentCamera->_source;
		_staticCamera2._target = _currentCamera->_target;
		_staticCamera2._roll = _currentCamera->_roll;
		_staticCamera2._fov = _currentCamera->_fov;
		_staticCamera2._viewMatrix = _currentCamera->_viewMatrix;
		_staticCamera2._focal = _currentCamera->_focal;
		_staticCamera2._focalAspect = _currentCamera->_focalAspect;
		_staticCamera2._aspect = _currentCamera->_aspect;
		_staticCamera2._farDepth = _currentCamera->_farDepth;
		_staticCamera2._invFarDepth = _currentCamera->_invFarDepth;
		_staticCamera2._rangesFar = _currentCamera->_rangesFar;
		_staticCamera2._fogStart = _currentCamera->_fogStart;
		_staticCamera2._fogEnd = _currentCamera->_fogEnd;
		_staticCamera2._fogColor = _currentCamera->_fogColor;
		_staticCamera2._properties = _currentCamera->_properties;
		_staticCamera2._userData = _currentCamera->_userData;
	}

	_currentCamera = &_staticCamera2;
	_staticCamera2.setProjection(_windowWidth, _windowHeight, 0.0f, 0.0f);
	return 1;
}

int E3dApi::writeTexturePixels(Texture *texture, uint8 *source, int sourceWidth, int sourceHeight, PixelFormat *format, int sourcePitch) {
	texture->writePixels(source, sourceWidth, sourceHeight, format, sourcePitch);
	return 1;
}

int E3dApi::readTexturePixels(Texture *texture, char *destination, int destinationWidth, int destinationHeight, PixelFormat *format, int destinationPitch) {
	texture->readPixels(destination, destinationWidth, destinationHeight, format, destinationPitch);
	return 1;
}

int E3dApi::releaseObject(Scene *scene, int tag, void *object) {
	switch (tag) {
	case kTagMesh:
		scene->removeMesh((Mesh *)object);
		return 1;

	case kTagDummyPart: {
		Mesh *mesh = (Mesh *)object;
		if (!mesh) {
			warning("E3dApi::releaseObject(): null mesh part object");
			return 1;
		}

		delete mesh;
		return 1;
	}

	case kTagLight:
		scene->removeLight((Light *)object);
		return 1;

	case kTagCamera:
		scene->removeCamera((Camera *)object);
		return 1;

	case kTagBody:
		scene->removeBody((Body *)object);
		return 1;

	default:
		break;
	}

	return 1;
}

int E3dApi::freeObject(int tag, void *object) {
	switch (tag) {
	case kTagMesh: {
		Mesh *mesh = (Mesh *)object;

		delete mesh;
		break;
	}

	case kTagLight: {
		Light *light = (Light *)object;
		if (light) {
			light->destroyMembers();
			delete light;
		}

		break;
	}

	case kTagCamera: {
		Camera *camera = (Camera *)object;
		if (camera) {
			camera->destroyMembers();
			delete camera;
		}

		break;
	}

	case kTagBody: {
		Body *body = (Body *)object;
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
	_paths.setMirrorDirectory(path);
	return 1;
}

int E3dApi::setVerbose(int flag) {
	_verboseLogging = flag;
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

bool E3dApi::setMeshMorph(Mesh *mesh, Mesh *partnerA, Mesh *partnerB, float weight) {
	return mesh->setBlend(partnerA, partnerB, weight);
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
	font->drawText(pixmap->_fontContext, const_cast<char *>(text), flag > 0.0f);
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
	_progressCounter = counter;
	return 1;
}

void E3dApi::advanceProgress() {
	if (_progressCounter)
		++*_progressCounter;

	if (_progressHook)
		_progressHook();
}

int E3dApi::setTextureFrame(Texture *texture, int frame) {
	SubTextures *subTextures = texture->_subTextures;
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
	_keyHook = hook;
}

void E3dApi::setCharHook(void (*hook)(int *character)) {
	_charHook = hook;
}

int E3dApi::setLogFlags(int flags) {
	_logFlags = flags;
	_debugLog.enableDebug(flags);
	_debugLog.enableError(_logFlags);
	_debugLog.enableWarning(_logFlags);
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
	return (DeviceRecord *)get(1, 0, count);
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
