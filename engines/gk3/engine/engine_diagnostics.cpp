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

#include "common/config-manager.h"
#include "common/fs.h"
#include "common/memstream.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/rect.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/dev/debug_flag.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/report_scope.h"
#include "gk3/graphics/rect_blinker.h"
#include "gk3/host/file_system_tracker.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/path_file_mgr.h"

namespace Gk3 {

static const int32 kEngineDebugFlagCount = 29;

static const char *const kEngineDebugFlagNames[kEngineDebugFlagCount] = {
	"AlwaysActive", "AnimateBlits", "BuildAmbients", "CheckSceneTex", "DisableAsyncMouse", "DisableFileCaching",
	"DisableGammaHW", "DisableAsyncBlend", "DisableLocalBlend", "DisableVerifyAction", "DisableVSync", "EnableLogs",
	"ForceLocalBlend", "LockCounts", "MouseTicks", "NoGammaCalibration", "NoMipMap", "NoTripleBuffer", "Resources",
	"ShowBoundBoxes", "ShowLightmaps", "ShowStats", "ShowSurfaces", "ShowSurfSizes", "ShowTexSizes", "SwapScreen",
	"TrackLocks", "TrackNotifies", "TrackResources"
};

static const int32 kCrtDebugFlagCount = 5;

static const char *const kCrtDebugFlagNames[kCrtDebugFlagCount] = {
	"CrtAllocMem", "CrtDelayFreeMem", "CrtCheckAlways", "CrtCheckCrt", "CrtLeakCheck"
};

static const uint32 kAllEngineDebugFlags = 0xFFFF;
static const uint32 kSpecialEngineDebugFlags = 0x1D90000;

void Gk3Engine::reportMissingResource(const char *kind, const char *name) {
	if (!isDeveloperMode()) {
		warning("%s '%s' not found.", kind, name);
		return;
	}

	if (!_usedDefaultRes)
		errorBox(Common::String::format("%s '%s' not found. Other missing resources will be listed in the error log", kind, name));

	_usedDefaultRes = true;
	warning("%s '%s' not found.", kind, name);
}

void Gk3Engine::fatalReadError(const char *name) {
	char path[300];

	if (_fileMgr && _fileMgr->findResourcePath(name, path, 300) && path[0])
		error("Error reading %s", path);
	else
		error("Error reading %s", name);
}

void Gk3Engine::onOutOfMemory() {
	error("Out of memory.");
}

bool Gk3Engine::isValidDebugFlag(int flag) {
	return flag >= -1 && flag <= 32;
}

bool Gk3Engine::hasDebugMgr() {
	return hasApp() && g_engine->_app->getDebugMgr();
}

bool Gk3Engine::hasDevControl() {
	return hasApp() && g_engine->_app->getDevControl();
}

bool Gk3Engine::getDebugManagerFlag(int flag) const {
	return hasDebugMgr() && _app->getDebugMgr()->getFlag(flag);
}

Common::String Gk3Engine::debugFlagsToString(uint32 flags) {
	if (!flags)
		return "None";

	if (flags == kAllEngineDebugFlags)
		return "All";

	Common::String result;
	uint32 bit = flags & (0u - flags);
	while (bit) {
		if (!result.empty())
			result += '|';

		int index = highestSetBit(bit);
		if (index < kEngineDebugFlagCount)
			result += kEngineDebugFlagNames[index];
		else
			warning("Gk3Engine::debugFlagsToString(): bit %d is not a debug flag", index);

		uint32 rest = flags & ~(2 * bit - 1);
		bit = rest & (0u - rest);
	}

	return result;
}

bool Gk3Engine::parseDebugFlags(const char *text, uint32 *flags) {
	bool anyToken = false;
	bool allKnown = true;
	Common::String token;
	StringTokenizer tokenizer("|", text, false);

	*flags = 0;

	while (tokenizer.getToken(&token, true)) {
		anyToken = true;

		int index = 0;
		while (index < kEngineDebugFlagCount && !stringsEqualIgnoreCase(token.c_str(), kEngineDebugFlagNames[index]))
			index++;

		if (index < kEngineDebugFlagCount)
			*flags |= flagMask(index);
		else if (stringsEqualIgnoreCase(token.c_str(), "All"))
			*flags = kAllEngineDebugFlags;
		else if (stringsEqualIgnoreCase(token.c_str(), "None"))
			*flags = 0;
		else
			allKnown = false;
	}

	return anyToken && allKnown;
}

int Gk3Engine::flagMask(int index) {
	return 1 << (index & 31);
}

int Gk3Engine::getDebugFlagCount() {
	return kEngineDebugFlagCount;
}

bool Gk3Engine::parseCrtDebugFlag(const char *name, int *flag) {
	for (int32 i = 0; i < kCrtDebugFlagCount; i++) {
		if (stringsEqualIgnoreCase(name, kCrtDebugFlagNames[i])) {
			*flag = 1 << (i + 1);
			return true;
		}
	}

	if (stringsEqualIgnoreCase(name, "All")) {
		*flag = 255;
		return true;
	}

	*flag = 0;
	return false;
}

bool Gk3Engine::classifyGEngineDebugFlag(uint32 flags, bool *flag) {
	bool special = (flags & kSpecialEngineDebugFlags) != 0;

	if (flag) {
		bool value = true;

		if (!special)
			value = (flags & 0x80000) != 0;

		*flag = value;
	}

	return special;
}

bool Gk3Engine::classifyDebugMgrFlag(int index, bool *flag) {
	if (flag)
		*flag = !index || index == 16 || index == 20;

	return false;
}

bool Gk3Engine::parseDebugFlag(const char *name, int *debugMgrFlag, uint32 *engineFlag, int *crtFlag, bool *flushCache, bool *refresh) {
	bool valid = true;
	Common::String text = name;

	*engineFlag = 0;
	text.trim();
	*debugMgrFlag = -1;

	if (isDeveloperMode())
		parseDebugFlag(text.c_str(), debugMgrFlag);

	if (*debugMgrFlag != -1) {
		if (flushCache)
			*flushCache = classifyDebugMgrFlag(*debugMgrFlag, refresh);

		return valid;
	}

	parseDebugFlags(text.c_str(), engineFlag);

	if (*engineFlag) {
		if (flushCache)
			*flushCache = classifyGEngineDebugFlag(*engineFlag, refresh);

		return valid;
	}

	parseCrtDebugFlag(text.c_str(), crtFlag);
	if (!*crtFlag) {
		if (isDeveloperMode())
			warning("Error: '%s' is not a valid debug flag. Call DumpDebugFlags() to see valid flags.", text.c_str());

		valid = false;
	}

	return valid;
}

void Gk3Engine::pulseBlinkyLight(int lightIndex, int amount) {
	if (!isDeveloperMode())
		return;

	if (!_blinkyLights[0]) {
		Rect rect(6, 21, 21, 26);

		_blinkyLights[0] = new RectBlinker(0x3D1FD5, &rect, 50000);
	}

	if (!_blinkyLights[1]) {
		Rect rect(6, 29, 21, 34);

		_blinkyLights[1] = new RectBlinker(0x1195E9, &rect, 10);
	}

	if (!_blinkyLights[2]) {
		Rect rect(4, 21, 6, 26);

		_blinkyLights[2] = new RectBlinker(0xC000C0, &rect, 1);
	}

	if (!_blinkyLights[3]) {
		Rect rect(6, 37, 21, 42);

		_blinkyLights[3] = new RectBlinker(0xE9113A, &rect, 50);
	}

	if (hasDebugMgr()) {
		if (lightIndex < 0 || lightIndex > 3) {
			warning("Gk3Engine::pulseBlinkyLight(): light %d does not exist", lightIndex);
			return;
		}

		if (!getDebugManagerFlag(kDebugFlagDisableBlinkyLights))
			_blinkyLights[lightIndex]->update(amount);
	}
}

void Gk3Engine::dumpPathFiles(const ReportScope *parent) {
	if (_customPathMgr)
		_customPathMgr->dumpIndex(parent);

	_defaultPathMgr->dumpIndex(parent);
}

void Gk3Engine::dumpPaths(const ReportScope *parent) {
	if (_customPathMgr)
		_customPathMgr->dumpPaths(parent);

	_defaultPathMgr->dumpPaths(parent);
}

void Gk3Engine::dumpPathFilesNonEmpty(const ReportScope *parent) {
	if (_customPathMgr)
		_customPathMgr->dumpIndexNonEmpty(parent);

	_defaultPathMgr->dumpIndexNonEmpty(parent);
}

void Gk3Engine::dumpFileSystemTrackerCommand(const ReportScope *parent) {
	FileSystemTracker *tracker = g_engine->getFileSystemTracker();
	if (tracker) {
		tracker->dump(parent);
	} else {
		ReportScope scope(__FILE__, __LINE__, 7, parent);

		scope.print("There is no file sys tracker to dump!\n");
	}
}

void Gk3Engine::reportExecutableJournal(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	Common::MemoryWriteStreamDynamic stream(DisposeAfterUse::YES);

	g_engine->_executableJournal.write(&stream);
	scope.writeRaw((const char *)stream.getData(), stream.size());
}

Common::String Gk3Engine::findWritableDirectory(bool trailingSeparator) {
	Common::String directory;

	if (ConfMan.hasKey("savepath"))
		directory = ConfMan.getPath("savepath").toString();

	if (trailingSeparator && !directory.empty() && directory.lastChar() != '/')
		directory += '/';

	return directory;
}

Common::String Gk3Engine::makeUniqueFilePath(const char *prefix, const char *suffix, const char *directory, int32 maxCount) {
	Common::String base;

	if (directory && *directory) {
		base = directory;
		if (base.lastChar() != '\\' && base.lastChar() != '/')
			base += '/';
	} else {
		base = findWritableDirectory(true);
	}

	Common::String stem = prefix && *prefix ? prefix : "file_";

	for (int32 i = 0; i < maxCount; i++) {
		Common::String path = base + Common::String::format("%s%03d%s", stem.c_str(), i, suffix);
		if (!Common::FSNode(Common::Path(path)).exists())
			return path;
	}

	return Common::String();
}

Common::String Gk3Engine::makeScreenShotPath() {
	Common::String prefix = g_engine->getStringDefaultSection("ScreenShotBase", true) + "_";
	Common::String directory = g_engine->getRegistry()->getScreenShotPath();

	return makeUniqueFilePath(prefix.c_str(), ".png", directory.c_str(), 1000);
}

Common::String Gk3Engine::makeSaveGamePath() {
	return makeUniqueFilePath("save_", ".gk3", nullptr, 1000);
}

} // End of namespace Gk3
