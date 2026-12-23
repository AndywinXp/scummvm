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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/string_tokenizer.h"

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

} // End of namespace Gk3
