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

#include "gk3/gk3.h"
#include "gk3/console.h"
#include "gk3/anim/anim_type_registry.h"
#include "gk3/base/g_notify_target_list.h"
#include "gk3/base/notify.h"
#include "gk3/engine/engine_notify_target.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/game/actor_face.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/model_type_registry.h"
#include "gk3/graphics/rect_blinker.h"
#include "gk3/host/file_system_tracker.h"
#include "gk3/host/g_mouse.h"
#include "gk3/persist/class_info.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/path_file_mgr.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/gd_sound_mgr.h"
#include "common/archive.h"
#include "common/config-manager.h"
#include "common/events.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "engines/util.h"
#include "graphics/framelimiter.h"
#include "graphics/pixelformat.h"

namespace Gk3 {

Gk3Engine *g_engine;

Gk3Engine::Gk3Engine(OSystem *syst, const ADGameDescription *gameDesc) : Engine(syst),
	_gameDescription(gameDesc), _customPathMgr(nullptr), _barnFileMgr(nullptr), _defaultPathMgr(nullptr),
	_firstClassInfo(nullptr), _lastClassInfo(nullptr), _classInfoCount(0), _nextClassInfoSerial(1),
	_inFatalError(0), _pauseCount(0), _win32TimeOffset(syst->getMillis()), _lastLocalUpdateTime(0),
	_timeOffset(43200000), _timeFreezeTime(0), _baseSystemTime(0), _timeMultiplier(1.0),
	_screenRect(0, 0, 640, 480), _persistSessionSerialCounter(0xFFFFFFFF), _randomSource("gk3") {
	g_engine = this;

	switch (gameDesc->language) {
	case Common::FR_FRA:
	case Common::DE_DEU:
	case Common::IT_ITA:
	case Common::ES_ESP:
		_exeBuild = kExeBuildNov1999;
		break;
	case Common::KO_KOR:
		_exeBuild = kExeBuildKorean;
		break;
	case Common::ZH_CHN:
		_exeBuild = kExeBuildChinese;
		break;
	case Common::PT_BRA:
		_exeBuild = kExeBuildPortuguese;
		break;
	default:
		break;
	}

	registerClasses();
	ActorFace::registerFacesInit();
	ActorFace::registerFacesFree();
	ClassInfo::findByName("GEngine")->registerInstance(this);
	ClassInfo::findByName("GameEngine")->registerHeapInstance(this, kInstanceKindCore);
	syst->getTimeAndDate(_startTime);
	_notifyTargetList = new GNotifyTargetList();
	GNotifyTargetList::registerGlobalInstance();
	_sceneSWState = new GSceneSWState();
	_fileMgr = new FileMgr();
	createResourceTables();
	_modelDrawState = new ModelDrawState();
	GMousePainter::createDefaultPainter();
}

Gk3Engine::~Gk3Engine() {
	ClassInfo::findByName("GameEngine")->unregisterInstance(this);
	ClassInfo::findByName("GEngine")->unregisterInstance(this);

	for (int i = 0; i < 4; i++)
		delete _blinkyLights[i];

	for (uint32 i = 0; i < _openedFiles.size(); i++)
		delete _openedFiles[i];

	delete _fileSystemTracker;
	releaseGraphics();
	releaseHwRenderState();
	GMousePainter::destroyDefaultPainter();
	freeResourceTables();
	delete _soundMgr;
	delete _animTypeRegistry;
	delete _modelDrawState;
	delete _modelTypeRegistry;
	delete[] _savedViewportColor;
	delete[] _savedViewportDepth;
	releaseDisplay();
	delete _mouse;
	delete _renderOptions;
	delete _defaultPathMgr;
	delete _barnFileMgr;
	delete _customPathMgr;
	delete _fileMgr;
	delete _sceneSWState;
	if (_notifyTarget)
		_notifyTarget->~EngineNotifyTarget();

	GNotifyTargetList::unregisterGlobalInstance();
	delete _notifyTargetList;
	ClassInfo::destroyAll();
}

Common::String Gk3Engine::getGameId() const {
	return _gameDescription->gameId;
}

int Gk3Engine::getExecutableMode() {
	if (ConfMan.hasKey("developer_mode") && ConfMan.getBool("developer_mode"))
		return kExecutableModeRelease;

	return kExecutableModeProduction;
}

const char *Gk3Engine::executableModeToString(int mode) {
	static const char *const kExecutableModeNames[4] = {
		"PersistHeaderDelimiter", "Production", "Debug", "Release"
	};

	if (mode < 0 || mode > kExecutableModeRelease) {
		warning("Gk3Engine::executableModeToString(): mode %d out of range", mode);
		return "";
	}

	return kExecutableModeNames[mode];
}

bool Gk3Engine::parseExecutableMode(const char *name, int *mode) {
	*mode = kExecutableModeProduction;

	for (int candidate = kExecutableModeProduction; candidate <= kExecutableModeRelease; candidate++) {
		if (scumm_stricmp(name, executableModeToString(candidate)) == 0) {
			*mode = candidate;
			return true;
		}
	}

	return false;
}

int32 Gk3Engine::getExecutableBuildNumber() {
	return g_engine->_exeBuild;
}

const char *Gk3Engine::getPersistHeaderDelimiterName() {
	return executableModeToString(0);
}

uint32 Gk3Engine::nextPersistSessionSerial() {
	return ++_persistSessionSerialCounter;
}

uint32 Gk3Engine::getSystemTime() const {
	return 43200000 - _win32TimeOffset + g_system->getMillis();
}

int32 Gk3Engine::getEngineTime() const {
	if (_pauseCount <= 0)
		return getSystemTime() - _timeOffset;

	return _timeFreezeTime;
}

// The original runs its x87 unit with a 24 bit mantissa and rounding toward zero.
// A double keeps 52 bits after the leading one, so clearing the lowest 29 of them
// leaves the 23 that a float has, which is the same as rounding toward zero.
double Gk3Engine::truncateToFloatPrecision(double value) {
	uint64 bits;

	memcpy(&bits, &value, sizeof(bits));
	bits &= ~(uint64)0x1FFFFFFF;
	memcpy(&value, &bits, sizeof(value));
	return value;
}

int32 Gk3Engine::getTime() const {
	int32 engineTime = getEngineTime();

	if (_pauseCount <= 0 && (_timeMultiplier < 1.0 || _timeMultiplier > 1.0)) {
		double scaled = truncateToFloatPrecision((double)(engineTime - _baseSystemTime) * _timeMultiplier);
		int64 scaledTime = 0;

		if (scaled > -9.2e18 && scaled < 9.2e18)
			scaledTime = (int64)scaled;
		else
			warning("Gk3Engine::getTime(): scaled time %f out of range", scaled);

		return _baseSystemTime + (int32)scaledTime;
	}

	return engineTime;
}

void Gk3Engine::advanceTime(int32 milliseconds) {
	uint32 reference = _pauseCount > 0 ? _timeFreezeTime : _timeOffset;
	if (reference - milliseconds > (uint32)_timeOffset) {
		_win32TimeOffset -= milliseconds;
	} else {
		_timeOffset -= milliseconds;
		_timeFreezeTime -= milliseconds;
	}
}

void Gk3Engine::setLastUpdateTime(uint32 updateTime) {
	_lastLocalUpdateTime = updateTime;
}

void Gk3Engine::pauseTime() {
	if (!_pauseCount)
		_timeFreezeTime = getEngineTime();

	_pauseCount++;
	if (_pauseCount == 1 && !_inFatalError)
		onTimePaused();
}

void Gk3Engine::resumeTime() {
	_pauseCount--;
	if (!_pauseCount) {
		uint32 elapsed = (uint32)getEngineTime() - _timeFreezeTime;

		_timeOffset = _timeOffset + elapsed;

		if (!_inFatalError)
			onTimeResumed();
	}
}

void Gk3Engine::onTimePaused() {
}

void Gk3Engine::onTimeResumed() {
}

double Gk3Engine::getTimeMultiplier() const {
	return _timeMultiplier;
}

void Gk3Engine::setTimeMultiplier(double multiplier) {
	_baseSystemTime = getTime();
	advanceTime(_baseSystemTime - getEngineTime());
	_timeMultiplier = multiplier;
}

void Gk3Engine::postNotify(const Notify *notify) {
	if (Notify::isValid(notify))
		_notifyQueue.push_back(Common::Pair<int, int>(notify->getTarget(), notify->getCode()));
}

void Gk3Engine::dispatchNotifications() {
	for (int32 pass = 0; !_notifyQueue.empty() && pass < 200; pass++) {
		uint32 count = _notifyQueue.size();
		for (uint32 i = 0; i < count; i++) {
			if (i >= _notifyQueue.size()) {
				warning("Gk3Engine::dispatchNotifications(): the queue shrank during delivery");
				count = _notifyQueue.size();
				break;
			}

			Notify notify(_notifyQueue[i].first, _notifyQueue[i].second);
			if (notify.isValid())
				notify.deliver();
		}

		if (count > _notifyQueue.size()) {
			warning("Gk3Engine::dispatchNotifications(): the queue shrank during delivery");
			count = _notifyQueue.size();
		}

		_notifyQueue.erase(_notifyQueue.begin(), _notifyQueue.begin() + count);
	}
}

void Gk3Engine::cancelNotify(const Notify *notify) {
	if (Notify::isValid(notify)) {
		for (uint32 i = 0; i < _notifyQueue.size(); i++) {
			if (_notifyQueue[i].first == notify->getTarget() && _notifyQueue[i].second == notify->getCode()) {
				_notifyQueue[i].first = 0;
				_notifyQueue[i].second = 0;
			}
		}
	}
}

void Gk3Engine::freeNotifyQueue() {
	_notifyQueue.clear();
}

void Gk3Engine::appendToSemicolonList(Common::String *list, const Common::String &item) {
	if (!item.empty()) {
		if (!list->empty())
			*list += prependCharToString(';', item);
		else
			*list = item;
	}
}

void Gk3Engine::prependToSemicolonList(Common::String *list, const Common::String &item) {
	if (!item.empty()) {
		if (!list->empty())
			*list = item + ";" + *list;
		else
			*list = item;
	}
}

Common::String Gk3Engine::prependCharToString(char character, const Common::String &text) {
	Common::String result;
	result += character;
	result += text;
	return result;
}

bool Gk3Engine::copyStringTruncating(char *destination, const char *source, int32 size, int32 length) {
	if (size <= 0) {
		warning("Gk3Engine::copyStringTruncating(): invalid buffer size %d", size);
		return false;
	}

	if (length == -1)
		length = (int32)strlen(source);

	if (length + 1 <= size) {
		memcpy(destination, source, length + 1);
		return true;
	}

	memcpy(destination, source, size - 1);
	destination[size - 1] = 0;
	return false;
}

bool Gk3Engine::copyStringToBuffer(char *destination, const Common::String &text, int32 size) {
	return copyStringTruncating(destination, text.c_str(), size, text.size());
}

bool Gk3Engine::stringToFourCC(const char *text, uint32 *value, bool exactLength) {
	uint32 length = (uint32)strlen(text);
	if (length == 0 || length > 4 || (exactLength && length != 4))
		return false;

	for (uint i = 0; i < length; i++) {
		uint shift = 8 * (length - 1 - i);
		*value = (*value & ~(0xFFu << shift)) | ((uint32)(byte)text[i] << shift);
	}

	return true;
}

void Gk3Engine::errorBox(const Common::String &text) {
	warning("%s", text.c_str());
	GUIErrorMessage(text);
}

bool Gk3Engine::showInvalidPathsError(const Common::String &paths) {
	if (paths.empty())
		return false;

	Common::String list = paths;
	for (uint i = 0; i < list.size(); i++) {
		if (list[i] == ';')
			list.setChar('\n', i);
	}

	errorBox("The following resource paths are invalid:\n\n" + list + "\n");
	return true;
}

void Gk3Engine::initResourceManagers() {
	Common::FSNode gameDirectory(ConfMan.getPath("path"));
	Common::String gameDirectoryPath = gameDirectory.getPath().toString();
	if (gameDirectoryPath.size() > 1 && gameDirectoryPath.lastChar() == '/')
		gameDirectoryPath.deleteLastChar();

	Common::String invalidPaths;
	Common::String customPaths;
	appendToSemicolonList(&customPaths, "#" + gameDirectoryPath);
	appendToSemicolonList(&customPaths, "#" + gameDirectoryPath);

	if (ConfMan.hasKey("extrapath")) {
		Common::FSNode extraDirectory(ConfMan.getPath("extrapath"));
		Common::String extraPath = extraDirectory.getPath().toString();
		if (extraPath.size() > 1 && extraPath.lastChar() == '/')
			extraPath.deleteLastChar();

		appendToSemicolonList(&customPaths, "#" + extraPath);
	}

	_customPathMgr = new PathFileMgr();
	_fileMgr->appendManager(_customPathMgr);
	appendToSemicolonList(&invalidPaths, _customPathMgr->addCustomPaths(customPaths));
	_customPathMgr->reset();

	bool fastSpinDown = false;
	_barnFileMgr = new BarnFileMgr(fastSpinDown);
	_fileMgr->appendManager(_barnFileMgr);

	Common::String barnPaths = gameDirectoryPath + "\\*;" + gameDirectoryPath;
	appendToSemicolonList(&invalidPaths, _barnFileMgr->addDirectoryFiles(barnPaths, -1));
	_barnFileMgr->rescanBarns();

	const Common::String missingResourcesText = toUtf8(getExeString(0x1389));
	bool barnError = false;
	Common::String missingBarn;
	if (!_barnFileMgr->verifyAllBarns(&missingBarn)) {
		if (isDeveloperMode())
			errorBox(missingResourcesText + "\n\nCopy this barn to hard drive: " + missingBarn);
		else
			errorBox(missingResourcesText);

		barnError = true;
	}

	uint32 coreId = 0;
	stringToFourCC("CORE", &coreId, false);
	if (isDeveloperMode()) {
		bool allowNetPath = !_barnFileMgr->hasBarnFiles();
		if (!_barnFileMgr->isSectionSetUsable(coreId) && !allowNetPath && !barnError)
			errorBox(missingResourcesText + "\n\n(Cannot connect to CORE barn)");
	} else if (!_barnFileMgr->isSectionSetUsable(coreId)) {
		errorBox(missingResourcesText);
	}

	Common::String defaultPaths = gameDirectoryPath;
	appendToSemicolonList(&defaultPaths, gameDirectoryPath);
	appendToSemicolonList(&defaultPaths, barnPaths);

	_defaultPathMgr = new PathFileMgr();
	_fileMgr->appendManager(_defaultPathMgr);
	appendToSemicolonList(&invalidPaths, _defaultPathMgr->addDefaultPaths(defaultPaths));
	_defaultPathMgr->reset();

	showInvalidPathsError(invalidPaths);

	if (!_fileMgr->fileExists("c_point.cur") && !_fileMgr->fileExists("c_point.bmp")) {
		if (isDeveloperMode())
			errorBox(missingResourcesText + "\n\nCannot find startup resources!");
		else
			errorBox(missingResourcesText);
	}

	SearchMan.addSubDirectoryMatching(gameDirectory, "Data");
}

} // End of namespace Gk3
