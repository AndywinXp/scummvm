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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

const char *Gk3Engine::lookupName(const char *const *table, int32 count, int index, const char *function) {
	if (index < 0 || index >= count) {
		warning("Gk3Engine::%s(): index %d out of range", function, index);
		return "";
	}

	return table[index];
}

bool Gk3Engine::stringsEqualIgnoreCase(const char *first, const char *second) {
	return scumm_stricmp(first, second) == 0;
}

int Gk3Engine::searchStringTable(const char *const *table, int32 count, const char *key, bool caseSensitive) {
	for (int32 i = 0; i < count; i++) {
		int difference = caseSensitive ? strcmp(key, table[i]) : scumm_stricmp(key, table[i]);
		if (difference == 0)
			return i;
	}

	return -1;
}

int Gk3Engine::searchSortedStringTable(const char *const *table, int32 count, const char *key, bool caseSensitive) {
	int32 remaining = count;
	int32 low = 0;
	int32 high = count - 1;
	if (high < 0)
		return -1;

	while (true) {
		int32 half = remaining / 2;
		if (half == 0)
			break;

		int32 middle = half;

		if ((remaining & 1) == 0)
			middle = half - 1;

		middle += low;

		int difference = caseSensitive ? strcmp(key, table[middle]) : scumm_stricmp(key, table[middle]);
		if (difference == 0)
			return middle;

		if (difference >= 0) {
			low = middle + 1;
			remaining = half;
		} else {
			high = middle - 1;
			remaining = middle - low;
		}

		if (low > high)
			return -1;
	}

	if (remaining != 0) {
		int difference = caseSensitive ? strcmp(key, table[low]) : scumm_stricmp(key, table[low]);
		if (difference == 0)
			return low;
	}

	return -1;
}

static const char *const kApproachTypeNames[10] = {
	"NoApproach", "WalkTo", "WalkToAnim", "WalkNear", "WalkNearModel",
	"WalkToRegion", "TurnTo", "TurnToModel", "WalkToSee", "UserWalk"
};

static const char *const kCameraAngleTypeNames[5] = {
	"Unknown", "Inspect", "Room", "Cinematic", "Dialogue"
};

static const char *const kCenterMethodNames[5] = {
	"Baseline", "Center", "AbsoluteCenter", "AbsoluteBottom", "AbsoluteTop"
};

static const char *const kSwingTypeNames[3] = {
	"MidSwing", "UpSwing", "DownSwing"
};

static const char *const kGabeCircleStateNames[11] = {
	"GabeOut", "GabeRing", "GabePend", "GabeAltar", "GabeDying", "GabeDyingRing",
	"GabeDeadRing", "GabeJumpingToRing", "GabeFinishingJumpToRing", "GabeRingAnim", "GabePendAnim"
};

static const char *const kUIKeyTypeNames[32] = {
	"UIKeyType_Back", "UIKeyType_Top", "UIKeyType_Inventory", "UIKeyType_Pause",
	"UIKeyType_Pause2", "UIKeyType_QuickSave", "UIKeyType_QuickLoad", "UIKeyType_GammaUp",
	"UIKeyType_GammaDown", "UIKeyType_Help", "UIKeyType_Help2", "UIKeyType_Console",
	"UIKeyType_SkipAction", "UIKeyType_SkipGlide", "UIKeyType_SkipEgoWalk", "UIKeyType_SkipDialogueLine",
	"UIKeyType_SkipMovie", "UIKeyType_ForwardCamera", "UIKeyType_BackwardCamera", "UIKeyType_LeftCamera",
	"UIKeyType_RightCamera", "UIKeyType_ForwardCamera2", "UIKeyType_BackwardCamera2", "UIKeyType_LeftCamera2",
	"UIKeyType_RightCamera2", "UIKeyType_LevelCamera", "UIKeyType_WalkCameraMod", "UIKeyType_FlyCameraMod",
	"UIKeyType_StrafeCameraMod", "UIKeyType_PitchCameraMod", "UIKeyType_LevelCameraMod", "UIKeyType_FastCameraMod"
};

static const char *const kCycleModeNames[3] = {
	"Forward", "Backward", "PingPong"
};

static const char *const kDebugFlagNames[34] = {
	"Unknown", "CameraFlashlight", "CDEnforcer", "ConsoleAutoHelp", "ConsoleAutoPopup",
	"DisableActorBlink", "DisableBlinkyLights", "DisableCaptions", "DisableCompressedSaves",
	"DisableDirtyZBuffer", "DisableNonBarnResCheck", "DisableScreenShotStamp", "DisableSheepPreloading",
	"DumpRawSheepOnCompile", "EnablePageFileMaps", "FakeQA", "FastQuitGame", "ShowCameraBounds",
	"ShowDebugToolTips", "ShowDirtyRects", "ShowFontDirtyRects", "ShowHitTests", "SkipIntroMovie",
	"SkipTimeblockScreens", "TraceCamera", "TraceCollision", "TraceFrameTicks", "TraceLookitFailures",
	"TraceSceneClicks", "TraceSheepActivity", "TraceSheepOpCodes", "TraceSheepStack", "TraceSheepStats",
	"TraceSheepSysCalls"
};

static const char *const kInventoryStatusNames[7] = {
	"Unknown", "NotPlaced", "Placed", "GraceHas", "GabeHas", "BothHave", "Used"
};

static const char *const kSceneTypeNames[11] = {
	"Normal", "Bridge", "Chess", "Circle", "CoordinateDev", "Demon", "Hex", "Laser", "Angels", "Holy", "Langolier"
};

static const char *const kInsetTypeNames[1] = {
	"Normal"
};

static const char *const kModelObjectTypeNames[7] = {
	"Ego", "Actor", "Prop", "GasProp", "Scene", "HitTest", "NoClick"
};

static const char *const kGameStateTypeNames[5] = {
	"IdleState", "PlayingActionState", "SkippingActionState", "PlayingMovieState", "SidneyHandsOffState"
};

static const char *const kLayerTypeNames[21] = {
	"Binocs", "CloseUp", "ConfigControls", "ConfirmQuit", "Driving", "Fingerprint", "GameHelp",
	"Inset", "Inventory", "Load", "LSR", "ModalMessage", "Movie", "Pause", "Save", "Scene",
	"Sidney", "TimeBlock", "Title", "Death", "Finished"
};

static const char *const kSpecTypeNames[4] = {
	"StaticSprite", "StripSequence", "SeriesSequence", "HotSpot"
};

static const char *const kChannelDisableFlagNames[5] = {
	"DisableGlobal", "DisableAmbient", "DisableSoundTrack", "DisableSFX", "DisableDialogue"
};

static const char *const kReportActionNames[6] = {
	"Log", "Warning", "Error", "Fatal", "ResTrack", "Prompt"
};

static const char *const kReportOutputNames[5] = {
	"File", "Win32Dialog", "Debugger", "SharedMemory", "Console"
};

static const char *const kReportContentNames[11] = {
	"Begin", "Content", "End", "Category", "Date", "Time", "User", "Machine", "Timeblock", "Location", "DebugInfo"
};

static const char *const kCompileModeNames[3] = {
	"Debug", "Release", "Bare"
};

static const char *const kFunctionSetNames[3] = {
	"production", "development", "debug"
};

int Gk3Engine::highestSetBit(uint32 value) {
	int result = 0;

	if (value == 0) {
		warning("Gk3Engine::highestSetBit(): no bit is set");
		return 0;
	}

	while (value >>= 1)
		result++;

	return result;
}

const char *Gk3Engine::approachTypeToString(int value) {
	return lookupName(kApproachTypeNames, 10, approachTypeToIndex(value), "approachTypeToString");
}

bool Gk3Engine::stringToApproachType(const char *text, int *value) {
	int index = searchStringTable(kApproachTypeNames, 10, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::cameraAngleTypeToString(int value) {
	return lookupName(kCameraAngleTypeNames, 5, cameraAngleTypeToIndex(value), "cameraAngleTypeToString");
}

bool Gk3Engine::stringToCameraAngleType(const char *text, int *value) {
	int index = searchStringTable(&kCameraAngleTypeNames[1], 4, text, false);

	*value = index == -1 ? -1 : index;
	return index != -1;
}

const char *Gk3Engine::centerMethodToString(int value) {
	return lookupName(kCenterMethodNames, 5, centerMethodToIndex(value), "centerMethodToString");
}

bool Gk3Engine::stringToCenterMethod(const char *text, int *value) {
	int index = searchStringTable(kCenterMethodNames, 5, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::swingTypeToString(int value) {
	return lookupName(kSwingTypeNames, 3, swingTypeToIndex(value), "swingTypeToString");
}

bool Gk3Engine::stringToSwingType(const char *text, int *value) {
	int index = searchStringTable(kSwingTypeNames, 3, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::gabeCircleStateToString(int value) {
	return lookupName(kGabeCircleStateNames, 11, gabeCircleStateToIndex(value), "gabeCircleStateToString");
}

bool Gk3Engine::stringToGabeCircleState(const char *text, int *value) {
	int index = searchStringTable(kGabeCircleStateNames, 11, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::uIKeyTypeToString(int value) {
	return lookupName(kUIKeyTypeNames, 32, uIKeyTypeToIndex(value), "uIKeyTypeToString");
}

bool Gk3Engine::stringToUIKeyType(const char *text, int *value) {
	int index = searchStringTable(kUIKeyTypeNames, 32, text, false);

	*value = index == -1 ? -1 : index;
	return index != -1;
}

const char *Gk3Engine::cycleModeToString(int value) {
	return lookupName(kCycleModeNames, 3, cycleModeToInt(value), "cycleModeToString");
}

bool Gk3Engine::parseCycleMode(const char *text, int *value) {
	int index = searchStringTable(kCycleModeNames, 3, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::debugFlagToString(int value) {
	return lookupName(kDebugFlagNames, 34, debugFlagToIndex(value), "debugFlagToString");
}

bool Gk3Engine::parseDebugFlag(const char *text, int *value) {
	int index = searchSortedStringTable(&kDebugFlagNames[1], 33, text, false);

	*value = index == -1 ? -1 : index;
	return index != -1;
}

const char *Gk3Engine::inventoryStatusToString(int value) {
	return lookupName(kInventoryStatusNames, 7, inventoryStatusToIndex(value), "inventoryStatusToString");
}

bool Gk3Engine::stringToInventoryStatus(const char *text, int *value) {
	int index = searchStringTable(&kInventoryStatusNames[1], 6, text, false);

	*value = index;
	return index != -1;
}

const char *Gk3Engine::sceneTypeToString(int value) {
	return lookupName(kSceneTypeNames, 11, sceneTypeToIndex(value), "sceneTypeToString");
}

bool Gk3Engine::stringToSceneType(const char *text, int *value) {
	int index = searchStringTable(kSceneTypeNames, 11, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::insetTypeToString(int value) {
	return lookupName(kInsetTypeNames, 1, insetTypeToIndex(value), "insetTypeToString");
}

bool Gk3Engine::stringToInsetType(const char *text, int *value) {
	int index = searchStringTable(kInsetTypeNames, 1, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::modelObjectTypeToString(int value) {
	return lookupName(kModelObjectTypeNames, 7, modelObjectTypeToIndex(value), "modelObjectTypeToString");
}

bool Gk3Engine::stringToModelObjectType(const char *text, int *value) {
	int index = searchStringTable(kModelObjectTypeNames, 7, text, false);
	if (index == -1)
		return false;

	*value = index;
	return true;
}

const char *Gk3Engine::gameStateTypeToString(int value) {
	return lookupName(kGameStateTypeNames, 5, gameStateTypeToIndex(value), "gameStateTypeToString");
}

bool Gk3Engine::stringToGameStateType(const char *text, int *value) {
	int index = searchStringTable(kGameStateTypeNames, 5, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::layerTypeToString(int value) {
	return lookupName(kLayerTypeNames, 21, layerTypeToIndex(value), "layerTypeToString");
}

bool Gk3Engine::stringToLayerType(const char *text, int *value) {
	int index = searchStringTable(&kLayerTypeNames[1], 20, text, false);

	*value = index == -1 ? -1 : index + 1;
	return index != -1;
}

const char *Gk3Engine::getSpecTypeName(int value) {
	return lookupName(kSpecTypeNames, 4, specTypeToIndex(value), "getSpecTypeName");
}

bool Gk3Engine::findSpecTypeByName(const char *text, int *value) {
	int index = searchStringTable(kSpecTypeNames, 4, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::boolToString(int value) {
	return toString(value == 1);
}

bool Gk3Engine::stringToBool(const char *text, int *value) {
	bool flag = false;
	bool result = fromString(text, &flag);

	*value = flag;
	return result;
}

const char *Gk3Engine::reportActionToString(int value) {
	return lookupName(kReportActionNames, 6, reportActionToIndex(value), "reportActionToString");
}

bool Gk3Engine::parseReportAction(const char *text, int *value) {
	int index = searchStringTable(kReportActionNames, 6, text, false);

	*value = index == -1 ? -1 : index;
	return index != -1;
}

const char *Gk3Engine::getCompileModeName(int value) {
	return lookupName(kCompileModeNames, 3, compileModeToIndex(value), "getCompileModeName");
}

bool Gk3Engine::parseCompileMode(const char *text, int *value) {
	int index = searchStringTable(kCompileModeNames, 3, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::getFunctionSetName(int value) {
	return lookupName(kFunctionSetNames, 3, functionSetToIndex(value), "getFunctionSetName");
}

bool Gk3Engine::parseFunctionSet(const char *text, int *value) {
	int index = searchStringTable(kFunctionSetNames, 3, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

Common::String Gk3Engine::channelDisableFlagsToString(uint32 flags) {
	Common::String result;

	if (flags == 0) {
		result = "None";
		return result;
	}

	uint32 bit = 1;
	while ((flags & bit) == 0)
		bit <<= 1;

	while (bit != 0) {
		int index = highestSetBit(bit);
		if (index >= 5) {
			warning("Gk3Engine::channelDisableFlagsToString(): bit %d has no name", index);
		} else {
			if (!result.empty())
				result += '|';

			result += kChannelDisableFlagNames[index];
		}

		uint32 rest = flags & ~(2 * bit - 1);
		if (rest != 0) {
			bit = 1;
			while ((rest & bit) == 0)
				bit <<= 1;
		} else {
			bit = 0;
		}
	}

	return result;
}

bool Gk3Engine::stringToChannelDisableFlags(const char *text, uint32 *flags) {
	bool anyToken = false;
	bool allKnown = true;
	Common::String token;
	StringTokenizer tokenizer("|", text, false);

	*flags = 0;

	if (tokenizer.getToken(&token, true)) {
		anyToken = true;

		do {
			bool matched = false;

			for (int32 i = 0; i < 5; i++) {
				if (stringsEqualIgnoreCase(token.c_str(), kChannelDisableFlagNames[i])) {
					*flags |= bitFlag(i);
					matched = true;
					break;
				}
			}

			if (!matched) {
				if (stringsEqualIgnoreCase(token.c_str(), "None"))
					*flags = 0;
				else
					allKnown = false;
			}
		} while (tokenizer.getToken(&token, true));
	}

	return anyToken && allKnown;
}

Common::String Gk3Engine::reportOutputToString(uint32 output) {
	Common::String result;

	if (output == 0) {
		result = "None";
		return result;
	}

	if (output == 0xFFFF) {
		result = "All";
		return result;
	}

	uint32 bit = 1;
	while ((output & bit) == 0)
		bit <<= 1;

	while (bit != 0) {
		int index = highestSetBit(bit);
		if (index >= 5) {
			warning("Gk3Engine::reportOutputToString(): bit %d has no name", index);
		} else {
			if (!result.empty())
				result += '|';

			result += kReportOutputNames[index];
		}

		uint32 rest = output & ~(2 * bit - 1);
		if (rest != 0) {
			bit = 1;
			while ((rest & bit) == 0)
				bit <<= 1;
		} else {
			bit = 0;
		}
	}

	return result;
}

bool Gk3Engine::parseReportOutput(const char *text, uint32 *output) {
	bool anyToken = false;
	bool allKnown = true;
	Common::String token;
	StringTokenizer tokenizer("|", text, false);

	*output = 0;

	if (tokenizer.getToken(&token, true)) {
		anyToken = true;

		do {
			bool matched = false;

			for (int32 i = 0; i < 5; i++) {
				if (stringsEqualIgnoreCase(token.c_str(), kReportOutputNames[i])) {
					*output |= 1 << i;
					matched = true;
					break;
				}
			}

			if (!matched) {
				if (stringsEqualIgnoreCase(token.c_str(), "None"))
					*output = 0;
				else if (stringsEqualIgnoreCase(token.c_str(), "All"))
					*output = 0xFFFF;
				else
					allKnown = false;
			}
		} while (tokenizer.getToken(&token, true));
	}

	return anyToken && allKnown;
}

Common::String Gk3Engine::reportContentToString(uint32 content) {
	Common::String result;

	if (content == 0) {
		result = "None";
		return result;
	}

	if (content == 0xFFFF) {
		result = "All";
		return result;
	}

	uint32 bit = 1;
	while ((content & bit) == 0)
		bit <<= 1;

	while (bit != 0) {
		int index = highestSetBit(bit);
		if (index >= 11) {
			warning("Gk3Engine::reportContentToString(): bit %d has no name", index);
		} else {
			if (!result.empty())
				result += '|';

			result += kReportContentNames[index];
		}

		uint32 rest = content & ~(2 * bit - 1);
		if (rest != 0) {
			bit = 1;
			while ((rest & bit) == 0)
				bit <<= 1;
		} else {
			bit = 0;
		}
	}

	return result;
}

bool Gk3Engine::parseReportContent(const char *text, uint32 *content) {
	bool anyToken = false;
	bool allKnown = true;
	Common::String token;
	StringTokenizer tokenizer("|", text, false);

	*content = 0;

	if (tokenizer.getToken(&token, true)) {
		anyToken = true;

		do {
			bool matched = false;

			for (int32 i = 0; i < 11; i++) {
				if (stringsEqualIgnoreCase(token.c_str(), kReportContentNames[i])) {
					*content |= 1 << i;
					matched = true;
					break;
				}
			}

			if (!matched) {
				if (stringsEqualIgnoreCase(token.c_str(), "None"))
					*content = 0;
				else if (stringsEqualIgnoreCase(token.c_str(), "All"))
					*content = 0xFFFF;
				else
					allKnown = false;
			}
		} while (tokenizer.getToken(&token, true));
	}

	return anyToken && allKnown;
}

struct KeyNameEntry {
	const char *name;
	int code;
};

static const int32 kKeyNameCount = 49;

static const KeyNameEntry kKeyNames[kKeyNameCount] = {
	{ "alt", 18 }, { "backspace", 8 }, { "capslock", 20 }, { "control", 17 }, { "delete", 46 },
	{ "down", 40 }, { "end", 35 }, { "enter", 13 }, { "escape", 27 }, { "f1", 112 },
	{ "f10", 121 }, { "f11", 122 }, { "f12", 123 }, { "f2", 113 }, { "f3", 114 },
	{ "f4", 115 }, { "f5", 116 }, { "f6", 117 }, { "f7", 118 }, { "f8", 119 },
	{ "f9", 120 }, { "home", 36 }, { "insert", 45 }, { "left", 37 }, { "numlock", 144 },
	{ "numpad*", 106 }, { "numpad+", 107 }, { "numpad-", 109 }, { "numpad.", 110 }, { "numpad/", 111 },
	{ "numpad0", 96 }, { "numpad1", 97 }, { "numpad2", 98 }, { "numpad3", 99 }, { "numpad4", 100 },
	{ "numpad5", 101 }, { "numpad6", 102 }, { "numpad7", 103 }, { "numpad8", 104 }, { "numpad9", 105 },
	{ "pagedown", 34 }, { "pageup", 33 }, { "pause", 19 }, { "right", 39 }, { "scrolllock", 145 },
	{ "shift", 16 }, { "space", 32 }, { "tab", 9 }, { "up", 38 }
};

int Gk3Engine::lookupKeyCode(const char *name) {
	int32 count = kKeyNameCount;
	int32 base = 0;

	do {
		int32 half = count / 2;
		if (scumm_stricmp(kKeyNames[base + half].name, name) >= 0) {
			count = half;
		} else {
			base += half + 1;
			count -= half + 1;
		}
	} while (count > 0);

	if (base == kKeyNameCount)
		return 0;

	return kKeyNames[base].code;
}

const char *Gk3Engine::keyCodeToName(int code) {
	for (int32 i = 0; i < kKeyNameCount; i++) {
		if (kKeyNames[i].code == code)
			return kKeyNames[i].name;
	}

	return nullptr;
}

const char *Gk3Engine::objectNameOrEmpty(const GResource *object) {
	if (object)
		return object->getName();

	return "";
}

const char *Gk3Engine::textureToName(void *texture) {
	return objectNameOrEmpty(static_cast<GTexture *>(texture));
}

bool Gk3Engine::textureFromName(const char *name, void **texture) {
	if (*name == '\0') {
		*texture = nullptr;
		return true;
	}

	int handle = g_engine->loadTextureHandle(name, 0, 1);

	*texture = g_engine->getTexture(handle);
	return *texture != nullptr;
}

const char *Gk3Engine::spriteHandleToName(int handle) {
	if (handle == 0)
		return "";

	GSprite *sprite = g_engine->getSpriteObject(handle);
	if (!sprite) {
		warning("Gk3Engine::spriteHandleToName(): handle %d has no sprite", handle);
		return "";
	}

	return sprite->getName();
}

bool Gk3Engine::spriteHandleFromName(const char *name, int *handle) {
	if (*name == '\0') {
		*handle = 0;
		return true;
	}

	*handle = g_engine->getSpriteHandle(name, 0, 0);
	return *handle != 0;
}

const char *Gk3Engine::textureHandleToName(int handle) {
	if (handle == 0)
		return "";

	GTexture *texture = g_engine->getTexture(handle);
	if (!texture) {
		warning("Gk3Engine::textureHandleToName(): handle %d has no texture", handle);
		return "";
	}

	return texture->getName();
}

bool Gk3Engine::textureHandleFromName(const char *name, int *handle) {
	if (*name == '\0') {
		*handle = 0;
		return true;
	}

	*handle = g_engine->loadTextureHandle(name, 0, 1);
	return *handle != 0;
}

const char *Gk3Engine::bitmap8HandleToName(int handle) {
	if (handle == 0)
		return "";

	GBitmap8 *bitmap = g_engine->getBitmap8Object(handle);
	if (!bitmap) {
		warning("Gk3Engine::bitmap8HandleToName(): handle %d has no bitmap", handle);
		return "";
	}

	return bitmap->getName();
}

bool Gk3Engine::bitmap8HandleFromName(const char *name, int *handle) {
	if (*name == '\0') {
		*handle = 0;
		return true;
	}

	*handle = g_engine->getBitmap8Handle(name, 0);
	return *handle != 0;
}

Common::String Gk3Engine::formatModelRef(const GModel *model) {
	Common::String result;

	if (model)
		result = Common::String(model->getName()) + "/" + toString(model->getType());

	return result;
}

Common::String Gk3Engine::formatAnimRef(const GAnim *anim) {
	Common::String result;

	if (anim)
		result = Common::String(anim->getName()) + "/" + toString(anim->getFactoryId());

	return result;
}

Common::String Gk3Engine::modelHandleToStringVia(int handle) {
	GModel *model = nullptr;

	if (handle != 0)
		model = g_engine->getModel(handle);

	return formatModelRef(model);
}

Common::String Gk3Engine::animHandleToStringVia(int handle) {
	GAnim *anim = nullptr;

	if (handle != 0)
		anim = g_engine->getAnim(handle);

	return formatAnimRef(anim);
}

bool Gk3Engine::parseModelRef(const char *text, int *handle) {
	*handle = 0;

	if (*text == '\0')
		return true;

	const char *start = text;

	if (skipPastChar(&text, '/')) {
		int32 type = -1;
		const char *nameEnd = text - 1;

		if (text > start && fromString(text, &type)) {
			Common::String name(start, nameEnd);

			*handle = g_engine->findOrCreateModelHandle(name.c_str(), type, 0);
		}
	}

	return *handle != 0;
}

bool Gk3Engine::parseAnimRef(const char *text, int *handle) {
	*handle = 0;

	if (*text == '\0')
		return true;

	const char *start = text;

	if (skipPastChar(&text, '/')) {
		int32 type = -1;
		const char *nameEnd = text - 1;

		if (text > start && fromString(text, &type)) {
			Common::String name(start, nameEnd);

			*handle = g_engine->loadAnimHandle(name.c_str(), type, 0);
		}
	}

	return *handle != 0;
}

Common::String Gk3Engine::modelToString(void *model) {
	return formatModelRef(static_cast<GModel *>(model));
}

bool Gk3Engine::modelFromString(const char *text, void **model) {
	int handle = 0;

	*model = nullptr;

	if (!parseModelRef(text, &handle))
		return false;

	if (handle != 0)
		*model = g_engine->getModel(handle);

	return true;
}

Common::String Gk3Engine::animToString(void *anim) {
	return formatAnimRef(static_cast<GAnim *>(anim));
}

bool Gk3Engine::animFromString(const char *text, void **anim) {
	int handle = 0;

	*anim = nullptr;

	if (!parseAnimRef(text, &handle))
		return false;

	if (handle != 0)
		*anim = g_engine->getAnim(handle);

	return true;
}

Common::String Gk3Engine::modelHandleToString(int handle) {
	return modelHandleToStringVia(handle);
}

bool Gk3Engine::modelHandleFromString(const char *text, int *handle) {
	return parseModelRef(text, handle);
}

Common::String Gk3Engine::animHandleToString(int handle) {
	return animHandleToStringVia(handle);
}

bool Gk3Engine::animHandleFromString(const char *text, int *handle) {
	return parseAnimRef(text, handle);
}

const char *Gk3Engine::sceneHandleToName(int handle) {
	if (handle == 0)
		return "";

	GScene *scene = g_engine->getScene(handle);
	if (!scene) {
		warning("Gk3Engine::sceneHandleToName(): handle %d has no scene", handle);
		return "";
	}

	return scene->getName();
}

bool Gk3Engine::sceneHandleFromName(const char *name, uint32 *handle) {
	if (*name == '\0') {
		*handle = 0;
		return true;
	}

	*handle = g_engine->loadSceneHandle(name, 0);
	return *handle != 0;
}

static const char *const kVerbNames[346] = {
	"NONE", "ABBE_FINGERPRINT", "ABBE_TAPE", "AIM", "ANY_INV_ITEM", "BASEBALL_CAP", "BINOCULARS",
	"BLACK_FIBERS", "BLACK_MARKER", "BLACK_MOUSTACHE", "BLOODLINE_MANUSCRIPT", "BLUE_APPLES_RIDDLE",
	"BREAK_IN", "BUCHELLI_TAPE", "BUCHELLIS_FINGERPRINT", "BUCHELLIS_FINGERPRINT_LABELED_WILKES",
	"BUCHELLIS_LICENSE", "BUCHELLIS_TICKET", "BUTHANES_FINGERPRINT", "CANCEL", "CANDY", "CAP_N_MOUSTACHE",
	"CHURCH_PAMPHLET", "CHURCH_PAMPHLET_P1", "CHURCH_PAMPHLET_P2", "CHURCH_PAMPHLET_P3", "CLEAN", "CLICK",
	"CLIMB", "CLIMB_IN", "CLIMB_OUT", "CLOSE", "CLUE_NOTE_1", "CLUE_NOTE_2", "CLUE_NOTE_3", "CLUE_NOTE_4",
	"COAT_N_CAP", "COAT_N_MOUSTACHE", "COIL", "COMBINED", "COMPLETE", "COORDINATE_FIXING_DEVICE", "DAGGER",
	"DAGGER_TE6", "DIAL", "DRIVE", "EAT", "EGG", "EGYPTIAN_PHOTO", "EMILIO_TIMER", "EMILIOS_LICENSE", "ENTER",
	"ERASE", "ESTELLE_TIMER", "ESTELLES_FINGERPRINT", "ESTELLES_FINGERPRINT_G", "ESTELLES_FINGERPRINT_LSR",
	"EXAMINE", "EXIT", "EXIT_ARROW", "EXIT_DOWN", "EXIT_LEFT", "EXIT_RIGHT", "EXIT_UP", "FAKE_ID_BLOODBANK",
	"FAKE_ID_CAR", "FAKE_ID_DIAPERS", "FAKE_ID_NYT_REP", "FAKE_ID_REPORTER", "FINGERPRINT_KIT", "FIST",
	"FOLLOW", "GABES_PASSPORT", "GILT_GLOVE", "GLASS", "GO_DOWN", "GO_UP", "GOLD_COAT", "GRAB", "GRACE",
	"GRACE_COORDINATE_PAPER_1", "GRACE_COORDINATE_PAPER_2", "GRACE_COORDINATE_PAPER_3", "GRACE_HIDE",
	"GRACE_ID_BLOODBANK", "GRACE_ID_CAR", "GRACE_ID_DIAPERS", "GRACE_ID_NYT_REP", "GRACE_ID_REPORTER",
	"GRACE_PRINT_LSR", "GRACE_WALLET", "GRACES_PASSPORT", "GUN", "HANDSHAKE", "HANGER", "HBHG_BOOK",
	"HERM_SYMBOLS", "HIDE", "HOSE", "HOSE_AND_SPRAY_GUN", "HOWARDS_FINGERPRINT", "HOWARDS_LICENSE",
	"I_AM_WORDS", "IMMORTAL_1", "IMMORTAL_2", "IMMORTAL_3", "IMMORTAL_4", "IMMORTAL_5", "INSPECT",
	"INSPECT_UNDO", "JEAN_TIMER", "JUMP", "KNIFE", "KNOCK", "KNOCK_OVER_HEAD", "LARRYS_FINGERPRINT",
	"LEATHER_GLOVE", "LISTEN", "LOOK", "LSR", "LSR_ENVELOPE_INV", "LSR_PG1", "LSR_PG2", "LSR_PG3", "LSR_PG4",
	"LSR_PG5", "MAG_GLASS", "MAID_TIMER", "MAP", "MASKING_TAPE", "MESMI", "MON_EYE", "MONTREAUX_FINGERPRINT",
	"MOPED_KEYS", "MOSELY", "MOSELY_DISGUISE", "MOSELY_TIMER", "MOSELYS_LICENSE", "MOSELYS_PASSPORT",
	"MOSELYS_PASSPORT_MARKED", "MOSELYS_ROOM_KEY", "MOVE", "MS3I_PANEL1", "MS3I_PANEL10", "MS3I_PANEL11",
	"MS3I_PANEL12", "MS3I_PANEL13", "MS3I_PANEL14", "MS3I_PANEL15", "MS3I_PANEL16", "MS3I_PANEL17",
	"MS3I_PANEL18", "MS3I_PANEL19", "MS3I_PANEL2", "MS3I_PANEL20", "MS3I_PANEL3", "MS3I_PANEL4",
	"MS3I_PANEL5", "MS3I_PANEL6", "MS3I_PANEL7", "MS3I_PANEL8", "MS3I_PANEL9", "NAPKIN", "NOTEPAD", "OPEN",
	"OPERATE", "PAMPHLET", "PARCHMENT_1", "PARCHMENT_2", "PET", "PICKUP", "PLAY", "POEM", "POINT_UP", "POUR",
	"POUSSIN_POSTCARD", "PREPARATION_H", "PRESS", "PRESS_BUTTON", "PRIESTS_COLLAR", "PRINCE_JAMES_CARD",
	"PULL", "PUSH", "QUESTION", "R25_ROOM_KEY", "R25_ROOM_KEY_GRACE", "RADIO", "READ", "RING", "ROCK",
	"SCALE", "SCALE_EGG", "SCALE_FOR", "SCALE_INF", "SCALE_POM", "SCALE_PYR", "SCALE_ZIG", "SCANNER",
	"SEARCH", "SELECT", "SET_TIME", "SHOVEL", "SIT", "SKETCHPAD", "SMELL", "SNEAK", "SPRAY_GUN", "STEP",
	"STOMP", "STONE", "SYRUP_PACKAGE", "T_ABBE", "T_ABBE_ARM", "T_BABY", "T_BLK_SEDAN", "T_BLOODBANK",
	"T_BLOODLINE", "T_BOOK", "T_BUCHELLI", "T_BURNING", "T_BURYING", "T_BUS_CARD", "T_BUTHANE", "T_CANCEL",
	"T_CASE", "T_CHECK_IN", "T_CHURCH", "T_DAGGER", "T_DEAD_GUYS", "T_DEAD_GUYS_X", "T_EGYPTIAN_ARTIFACTS",
	"T_EMILIO", "T_ENVELOPE", "T_EXCAVATIONS", "T_FLIRT", "T_FOOD", "T_FREEMASON_TREASURE", "T_FREEMASONS",
	"T_GABE_GRACE", "T_GABRIEL", "T_GRACE", "T_GRACE_310a", "T_GUEST_ROOMS", "T_HANDSHAKE", "T_HANDSHAKE_A",
	"T_HANDSHAKE_B", "T_HANDSHAKE_C", "T_HANDSHAKE_D", "T_HANDSHAKE_E", "T_HIMSELF", "T_HOLY_GRAIL",
	"T_HOTEL_STAFF", "T_INTRODUCE", "T_LADY_HOWARD", "T_LARRYS_BOOK", "T_LE_SERPENT_ROUGE", "T_LSR",
	"T_MACHINE", "T_MAG_STATUES", "T_MAGDALEN", "T_MANUSCRIPT", "T_MONTREAUX", "T_MOPED", "T_MOSELY",
	"T_MURDER", "T_NEGOTIATIONS", "T_OTR_ARRIVALS", "T_PAMPERS", "T_PASSPORT", "T_PRINCE_JAMES_MEN",
	"T_PRIORY", "T_PRIORY_TREASURE", "T_QUESTION", "T_QUESTION_ARM", "T_RENNES_L_C", "T_RENT",
	"T_ROOM_CHANGE", "T_ROQUE_NEGRE", "T_SAND_WORM", "T_SAUNIERE", "T_SCHATTENJAGER", "T_SELLING",
	"T_SIDNEY", "T_SITE", "T_SUNRISE_LINE", "T_TEMPLARS", "T_THRONE", "T_TOUR_GROUP", "T_TOUR_GROUP_ARM",
	"T_TRAIN_FROM_NAPLES", "T_TRAIN_FROM_PARIS", "T_TREASURE", "T_TREASURE_MA3", "T_TWO_MEN_TRUNK",
	"T_TWO_MEN_TRUNK_ARM", "T_UNICORN", "T_VAMPIRES", "T_VAMPIRES_ARM", "T_VITICULTURE", "T_WAKEUPCALL",
	"T_WILKES", "TALISMAN", "TALISMAN_TE6", "TALK", "TAPE_RECORDER", "TASTE", "TENIERS_POSTCARD_NO_TEMP",
	"TENIERS_POSTCARD_TEMP", "THINK", "THOUGHT", "TIE_UP", "TIMER_EXP", "TOUCH", "TRACE", "TREAD_PATTERN",
	"TURN", "TURN_LEFT", "TURN_LOCK", "TURN_ON", "TURN_RIGHT", "TYPE", "UNCOIL", "UNKNOWN_PRINT_1",
	"UNKNOWN_PRINT_2", "UNKNOWN_PRINT_3", "UNKNOWN_PRINT_4", "UNKNOWN_PRINT_5", "UNKNOWN_PRINT_6",
	"UNKNOWN_PRINT_7", "UNKNOWN_PRINT_8", "UNKNOWN_PRINT_9", "USE", "WAKEUP", "WALK", "WALK_DOWN", "WALLET",
	"WEAR", "WILKES_FINGERPRINT", "WILKES_FINGERPRINT_LABELED_BUCHELLI", "WILKES_HANDKERCHIEF", "WILKES_LETTER",
	"WILKES_LETTER_PUB", "WILKES_LICENSE", "WRITE", "Z_CHAT", "ZOOM"
};

const char *Gk3Engine::verbToString(int value) {
	return lookupName(kVerbNames, 346, verbToIndex(value), "verbToString");
}

bool Gk3Engine::stringToVerb(const char *text, int *value) {
	*value = 0;

	if (stringsEqualIgnoreCase(text, kVerbNames[0]))
		return true;

	int index = searchSortedStringTable(&kVerbNames[1], 345, text, false);
	if (index != -1) {
		*value = index + 1;
		return true;
	}

	return false;
}

static const char *const kTimeblockCodes[18] = {
	"", "110a", "112p", "102p", "104p", "106p", "207a", "210a", "212p", "202p", "205p", "202a", "307a", "310a",
	"312p", "303p", "306p", "309p"
};

static const char *const kLocationCodes[85] = {
	"non", "off", "bal", "b21", "bmb", "pl3", "r21", "b29", "r29", "cdb", "cd1", "cs3", "cs8", "cs5", "cse",
	"pl6", "gri", "cs2", "cs6", "tr1", "tr2", "csd", "pl2", "du1", "du2", "b27", "r27", "din", "rc1", "b25",
	"r25", "hal", "kit", "lby", "pho", "b31", "r31", "lhe", "lmb", "lhi", "ler", "pl4", "vg1", "arm", "vgr",
	"lhm", "pl1", "map", "mop", "r33", "mcf", "ms2", "ms3", "mcb", "plo", "pou", "rl2", "rl1", "cem", "chu",
	"rc2", "rc3", "rc4", "roq", "clo", "bec", "te3", "te4", "t4a", "te6", "te1", "te2", "te5", "xxx", "ma1",
	"mag", "ma2", "ma3", "vr1", "bet", "b23", "wdb", "r23", "wod", "pl5"
};

static const char *const kIntVarNames[48] = {
	"Unknown", "MoselyOnCandyPath102p", "TwoMenState", "MaidCleaningPath210a", "MaidCaught210a",
	"MontreauxPathUpStairs212p", "FiveMinTimer202p", "WhereIsCharacter", "Te3Pend", "LSRState", "Te3ScaleState",
	"SidScanner", "SidAnalyzed", "HandshakeSteps", "HandshakeStep1", "HandshakeStep2", "HandshakeStep3",
	"HandshakeStep4", "HandshakeStep5", "DonutQuest1", "DonutQuest2", "DonutQuest3", "DonutQuest4",
	"DonutCurrentQuestion", "Donut", "Te1SwordCount", "Te1TileRow", "Te1TileColumn", "Te1GabeRow",
	"Te1GabeColumn", "Te1MoveType", "Te1MoveCode", "Te1TileState", "Cs2Head1", "Cs2Head2", "Cs2Head3",
	"Cs2Head4", "Cs2Head5", "InitHeads", "Following", "MoselyLocation", "ValidToTape", "BikeLocation",
	"DirtyGlassPrint", "numPrintsCard", "EnterLer307a", "EmilioPath", "TwoMenCar"
};

static const char *const kFlagNames[187] = {
	"Unknown", "EmilioLeaving", "GraceListening", "SeenButhaneDig307a", "StepLeftMirror", "MoselyDlgComplete",
	"FingerPrint", "TalkedToButhane", "IntroWilkes24", "WilkesLer", "TalkButh106p", "R33Sneak",
	"EmilioUpStairs", "EmilioInLbyForScott", "StartEmilioToCem", "Te3GabeAtAltar", "Te3FirstPendGrab",
	"Te3FirstPendDrop", "MaidCartInWay", "StaircaseOpen", "ChatMosAboutButhane", "OverhearEgyptian",
	"GoToEstelle", "KnockMosTour", "TalkedMosLHM202a", "KnowTiltedSquare", "InPhoneConversation",
	"MaidJeanLeavingR23", "MaidLetIntoWilkes", "End307a", "PickedUpMasking", "bridgescene", "LHETurning",
	"FiveMinTimerPhone", "CaughtByMontreaux", "BuchelliLeavingChurch", "InConversation",
	"InConversationAboutWilkes", "JeanWalkingStairs", "Te6ClickedOnFloor", "Te6GabeWalk", "Te6Talisman",
	"Te6DemonWalk", "Te6Topics", "Te6ClickedOnSARCOPHAGUS", "PlayerKnowsAll", "ToldGraceDugManu", "112pMidTB",
	"106pMidTB", "UsingScanner", "solomon_dlg", "magi_dlg", "soul_dlg", "templefloorplan_dlg", "GotClueNote1",
	"GotClueNote2", "GotClueNote3", "GotClueNote4", "UseCoordBEC", "UseCoordMCF", "UseCoordLER",
	"SeenEmilioMop", "SeenBuchelliMop", "SeenLadyHMop", "SeenMoselyMop", "SeenLHRoomSwitch",
	"KnowEmiliosMuslim", "ShownMoseHandshake", "SeenRegister", "R25DoorUnlocked", "HalLbyLeft", "RC1RC2Left",
	"Vampire", "RA", "Asmodeus", "Quaternity", "StMichael", "Pythagoras", "Chessboard", "Duality", "Solomon",
	"StVincent", "SolomonTemple", "Soul", "Hexagram", "Seal", "AlchemyTiltedSquare", "TempleFloorplan",
	"Chessboard_dlg", "AlchemySquaringCircle_dlg", "AlchemyTiltedSquare_dlg", "OsirisEntry_dlg",
	"StVincentEncycl_dlg", "Aquarius", "Pisces", "Aries", "Taurus", "Gemini", "Cancer", "Leo", "Virgo", "Libra",
	"Scorpio", "Ophiuchus", "Sagittarius", "Capricorn", "Egg", "PlacedSunriseLine", "LockedCircle",
	"SizedSquare", "PlacedMeridianLine", "LockedSquare", "PlacedGrid", "PlacedTombLine", "PlacedWalls",
	"LockedHexagram", "PlacedTempleDivisions", "MarkedTheSite", "PlacedSerpent", "ArcadiaComplete",
	"ArcadiaTranslated", "StartArcadiaAnagram", "AnalyzedGeomParchment1", "AnalyzedGeomParchment2",
	"AnalyzedGeomPainting1", "AnalyzedGeomPainting3", "AnalyzedBasePainting3", "GotThemApples",
	"PlayedParch1FrenchMsg", "SavedHexagram", "SavedArcadiaText", "PlayedEmptyFilelistDialog", "GabeBeenInEMail",
	"GabeSawSuspects", "GraceSawSuspects", "PlayedEstelleFPDialog", "MatchedMosely", "MatchedButhane",
	"MatchedBuchelli", "MatchedEstelle", "IDedBuchelliVehicle", "IDedEmilioVehicle", "IDedAbbeVehicle",
	"IDedHowardVehicle", "IDedEstelleVehicle", "IDedWilkesVehicle", "IDedMoselyVehicle", "OpenedTempleDiagram",
	"OpenedHermeticDiagram", "TranslatedAbbeTape", "TranslatedBuchTape", "TranslatedSUM", "GabeLinkedMap",
	"GabeLinkedParchment1", "GabeLinkedParchment2", "CopyBuchelliVehicle", "CopyEmilioVehicle",
	"CopyAbbeVehicle", "CopyHowardVehicle", "CopyWilkesVehicle", "CopyMoselyVehicle", "AnsweringWho",
	"GraceOnChair", "GotPMoselyPrint", "GotMLarryPrint", "GotMGabePrint", "GotMButhanePrint",
	"GotMBuchelliPrint", "GotMMoselyPrint", "GotMGracePrint", "GotLGracePrint", "GotLEstellePrint",
	"GotGunButhanePrint", "GotMirrorHowardPrint", "GotSuitcaseBuchelliPrint", "GotCigPackAbbePrint",
	"GotImmortalsMontreauxPrint", "GotWaterBottleEstellePrint", "GotWaterBottleEstellePrintGrace",
	"GotWineBuchelliPrint", "FountPrint0", "FountPrint1", "FountPrint2", "GPSOn", "NoGPSTurnOff", "AllSwords",
	"CrossedBridge"
};

static const char *const kScoreNames[385] = {
	"e_110a_r25_tape", "e_110a_r25_hanger", "e_110a_din_enter", "e_110a_lby_read_register",
	"e_110a_lby_talk_jean_tour", "e_110a_lby_talk_jean_two_men", "e_110a_lby_talk_emilio_introduce",
	"e_110a_lby_talk_emilio_checkin", "e_110a_pho_phone_prince_james", "e_110a_rc1_talk_madeline_checkin",
	"e_110a_rc1_talk_madeline_tour", "e_110a_rc1_look_at_grail_book", "e_110a_ms2_talk_girard_introduce",
	"e_110a_ms2_talk_girard_treasure_2nd_time", "e_110a_ms2_talk_girard_grail",
	"e_110a_ms3_hoverhear_howard_estelle", "e_110a_ms3_talk_howard_estelle_introduce",
	"e_110a_ms3_talk_howard_estelle_treasure", "e_112p_lby_overhear_butane_wilkes",
	"e_112p_din_talk_wilkes_introduce", "e_112p_hal_watch_room_change", "e_112p_chu_watch_abbe_buchelli",
	"e_112p_chu_talk_abbe_introduce", "e_112p_chu_talk_abbe_templars", "e_112p_chu_talk_abbe_church_2nd_time",
	"e_112p_chu_talk_abbe_holy_grail", "e_112p_chu_talk_abbe_magdalen_2nd_time",
	"e_112p_chu_talk_buchelli_introduce", "e_112p_chu_talk_buchelli_checkin", "e_112p_chu_talk_buchelli_treasure",
	"e_112p_r33_talk_mosley_case", "e_112p_r33_talk_mosley_grace", "e_112p_r33_talk_mosley_shattenjager",
	"e_112p_r33_sneak_catch_emilio", "e_112p_hal_pickup_emilio_glass", "e_102p_mop_talk_rent_bike",
	"e_102p_mop_disguise_gabe", "e_102p_ms2_pickup_cap", "e_102p_cem_pickup_spray_bottle",
	"e_102p_rc3_masking_tape_cat", "e_102p_rc3_spray_bottle_cat", "e_102p_rc3_pickup_tape",
	"e_102p_lby_pickup_candy", "e_102p_lby_talk_howard_estelle_room_change", "e_102p_lby_push_buzzer_r33",
	"e_102p_lby_pickup_pen", "e_102p_hal_candy_table", "e_102p_hal_pickup_mosely_steal_passport",
	"e_102p_r33_pickup_gold_coat", "e_102p_din_pickup_syrup", "e_102p_inventory_pen_draw_moustache",
	"e_102p_inventory_complete_mosley_disguise", "e_102p_map_follow_wilkes", "e_102p_map_follow_buthane",
	"e_talk_wilkes_introduce", "e_talk_wilkes_grail", "e_talk_wilkes_treasure", "e_talk_wilkes_machine",
	"e_notebook_wilkes_license", "e_102p_cd1_zoom_in_madeline", "e_102p_tr1_wallet_taxi_driver_2nd_time",
	"e_102p_tr2_talk_marci_train_from_naples", "e_102p_tr2_talk_marci_otr_arrivals",
	"e_102p_tr2_think_about_arrivals", "e_104p_lhm_talk_mosely_chat_2nd_time", "e_notebook_mosely_license",
	"e_104p_cd1_zoom_in_mosely_buthane_collide", "e_notebook_emilio_license", "e_104p_cem_overhear_abbe_buthane",
	"e_104p_lhe_knock", "e_104p_lhi_talk_larry_grail", "e_104p_lhi_talk_larry_rlc",
	"e_104p_lhi_talk_larry_templars_1st_time", "e_104p_lhi_talk_larry_templars_2nd_time",
	"e_104p_lhi_talk_larry_treasure_2nd_time", "e_106p_cem_hide_behind_tomb", "e_106p_cem_overhear_abbe_phone",
	"e_105p_cem_tape_recorde_abbe_phone", "e_106p_din_overhear_buchelli_wilkes", "e_106p_lby_talk_simone_checkin",
	"e_106p_lby_talk_simone_two_men_trunk", "e_106p_map_follow_two_men", "e_106p_lhe_hide_behind_tree",
	"e_notebook_buchelli_license", "e_notebook_howard_estelle_license",
	"e_106p_r25_talk_grace_about_prince_james_men", "e_106p_r25_talk_grace_about_abbe",
	"e_106p_r25_handshake_correct", "e_207a_r25_pickup_fingerprint_kit", "e_sidney_search_vampires",
	"e_sidney_search_grail", "e_207a_hal_pickup_book", "e_207a_din_talk_buthan_tour_group",
	"e_207a_ma3_talk_abbe_introduce", "e_207a_pou_madeline_pulls_postcard",
	"e_207a_pou_madeline_mentions_et_in_arcadia_ego", "e_207a_pou_sketchpad_emilio_doodle",
	"e_207a_cd1_madeline_mentions_chateau_templar", "e_207a_cd1_overhear_buthane_wilkes",
	"e_207a_cd1_overhear_howard_estelle", "e_207a_cd1_talk_buthane_serpent_rouge",
	"e_207a_cd1_talk_buthane_t_flirt", "e_207a_cd1_talk_mosely_gabriel", "e_207a_cd1_talk_mosely_treasure",
	"e_210a_r25_pickup_fingerprint_kit", "e_210a_r29_exit_balcony", "e_210a_r29_enter_from_balcony",
	"e_210a_r29_turn_lock", "e_210a_r29_pickup_map", "e_210a_r29_move_up_case",
	"e_210a_r29_fingerprint_kit_on_gun", "e_210a_r29_map_drawer", "e_210a_r31_exit_balcony",
	"e_210a_r31_enter_from_balcony", "e_210a_r31_turn_lock", "e_210a_r31_search_bed",
	"e_210a_r31_pickup_parchments", "e_210a_r31_parchments_folder", "e_210a_r31_pickup_suppuration_h",
	"e_210a_r31_fingerprint_kit_mirror", "e_210a_r27_unlock_dumb_waiter", "e_210a_r27_enter_from_dumb_waiter",
	"e_210a_r27_search_bed", "e_210a_r21_unlock_dumb_waiter", "e_210a_r21_enter_from_dumb_waiter",
	"e_210a_r21_open_dresser", "e_210a_r21_search_pants", "e_210a_r21_fingerprint_kit_suitcase",
	"e_210a_r23_unlock_dumb_waiter", "e_210a_r23_enter_from_dumb_waiter", "e_210a_r23_inspect_letter",
	"e_210a_lby_talk_jean_food", "e_210a_kit_climb_into_dumb_waiter", "e_210a_suppuration_h_on_window_eeew",
	"e_210a_open_window", "e_210a_pickup_magazine", "e_210a_fingerprint_kit_cigarette_pack",
	"e_sidney_add_parch1", "e_sidney_add_parch2", "e_sidney_add_map", "e_sidney_add_tape_abbe",
	"e_sidney_add_fingerprint_howard", "e_sidney_add_fingerprint_buthane", "e_sidney_add_fingerprint_abbe",
	"e_sidney_add_fingerprint_buchelli", "e_sidney_add_license_howard", "e_sidney_add_license_emilio",
	"e_sidney_add_license_wilkes", "e_sidney_add_license_buchelli", "e_sidney_add_license_mosely",
	"e_sidney_translate_tape_abbe", "e_sidney_suspect_link_fingerprint_howard",
	"e_sidney_suspect_link_fingerprint_buthane", "e_sidney_suspect_link_fingerprint_abbe",
	"e_sidney_suspect_link_fingerprint_buchelli", "e_sidney_suspect_link_license_wilkes",
	"e_sidney_suspect_link_license_emilio", "e_sidney_suspect_link_license_mosely",
	"e_sidney_suspect_link_license_buchelli", "e_sidney_suspect_link_license_howard", "e_212p_cs8_chat_abbe",
	"e_212p_cse_climb_back_wall", "e_212p_cse_climb_vines", "e_212p_cse_open_cellar_doors",
	"e_212p_cs3_open_trunk", "e_212p_cs3_hide_wardrobe", "e_212p_cs3_move_blanket",
	"e_212p_cs3_skethcpad_symbols", "e_212p_cs2_fingerprint_kit_immortals_book", "e_212p_cs2_read_immortals_book",
	"e_212p_cs2_move_chair_under_protrait", "e_212p_cs2_cu_montreaux_eyes", "e_212p_cs2_flip_hidden_switch",
	"e_212p_cs2_five_heads_into_pentagram", "e_212p_cs6_enter", "e_212p_cs6_talk_old_lady",
	"e_202p_hal_glass_madelines_door", "e_202p_hal_glass_howards_door", "e_202p_lby_chat_wilkes",
	"e_202p_lby_emilio_estelle_collide", "e_202p_lby_fingerprint_kit_wilke_glass",
	"e_202p_lby_fingerprint_kit_buchelli_glass", "e_202p_lby_jean_wakeup_call", "e_202p_pho_overhear_buchelli",
	"e_202p_pho_tape_recorder_buchelli", "e_202p_pho_call_prince_james", "e_202p_r25_talk_grace_abbe",
	"e_202p_r25_talk_grace_priory", "e_202p_r25_talk_grace_bloodline_2nd_time", "e_202p_r25_talk_grace_treasure",
	"e_202p_r25_talk_grace_grail", "e_202p_r25_fingerprint_kit_soda_bottle", "e_sidney_add_fingerprint_wilkes",
	"e_sidney_add_tape_buchelli", "e_sidney_translate_tape_buchelli", "e_sidney_suspect_link_fingerprint_wilkes",
	"e_sidney_makeid_print", "e_202p_ma3_talk_abbe_dead_guys", "e_202p_arm_talk_mosely",
	"e_202p_arm_vampire_answer", "e_202p_arm_think_dead_faces", "e_202p_arm_find_pool_o_blood",
	"e_202p_arm_vision_vampires_1", "e_202p_arm_vision_vampires_2", "e_202p_vgr_look_tire_tracks",
	"e_202p_vg1_enter", "e_202p_vg1_notepad_copy_tires", "e_202p_lhi_talk_larry_dead_guys_2nd_time",
	"e_202p_lhi_talk_larry_dead_guys_3rd_time", "e_202p_lhi_talk_larry_freemason", "e_202p_lhe_hanger_window",
	"e_202p_map_follow_howard", "e_202p_wod_talk_estelle_howard", "e_202p_wod_talk_estelle_site_2nd_time",
	"e_202p_cse_tire_tread_match", "e_202p_cse_reporter_montreaux", "e_202p_cse_talk_montreaux_grail",
	"e_202p_cse_talk_montreaux_murder", "e_202p_cse_talk_montreaux_viticulture_2nd_time",
	"e_202p_cse_talk_montreaux_viticulture_3rd_time", "e_205p_hal_pickup_howard_glass",
	"e_205p_lby_enter_gabe_moseley_leave", "e_205p_lby_enter_bridge_start_scene",
	"e_205p_din_overhear_gabe_mosely", "e_205p_rc2_pickup_envelope", "e_205p_inventory_fingerprint_kit_envelope",
	"e_205p_chu_pickup_pamphlet", "e_205p_chu_trace_statue", "e_205p_off_talk_abbe_sunrise_line",
	"e_205p_off_talk_abbe_magdalen", "e_sidney_add_fingerprint_montreaux", "e_sidney_add_fingerprint_lsr_unknown",
	"e_sidney_add_hermetical_symbols_from_serres", "e_sidney_suspect_link_fingerprint_montreaux",
	"e_sidney_analysis_symbols_from_serres", "e_sidney_map_aquarius", "e_sidney_analysis_anomalies_parch1",
	"e_sidney_analysis_anomalies_parch2", "e_sidney_analysis_gemoetry_parch2", "e_sidney_analysis_gemoetry_parch1",
	"e_sidney_analysis_view_rotation_parch2", "e_sidney_map_circle", "e_sidney_search_quaternity",
	"e_sidney_search_st_michael", "e_sidney_search_pythagoras", "e_sidney_map_aries", "e_sidney_map_serres",
	"e_sidney_map_taurus", "e_sidney_search_asmodeus", "e_sidney_search_chessboard", "e_sidney_search_duality",
	"e_sidney_map_gemini", "e_302a_lhe_hide_behind_tree", "e_302a_lhb_shovel_dirt",
	"e_302a_plo_harley_black_sedan", "e_302a_inventory_fingerprint_kit_manuscript", "e_302a_lhm_talk_mosely",
	"e_307a_read_manuscript", "e_307a_pickup_keys", "e_307a_rmosely_room_key_r33", "e_307a_r33_move_clothes",
	"e_307a_din_chat_buchelli", "e_307a_lhm_chat_buthane", "e_307a_ms2_wallet_postcard1",
	"e_307a_ms2_wallet_postcard2", "e_307a_ms2_wallet_postcard3", "e_307a_mop_pickup_binocs",
	"e_307a_ler_pickup_note_in_cave", "e_307a_ler_coordinate_device_mark_x", "e_307a_ler_shovel_dig_x",
	"e_307a_ler_use_tenier", "e_307a_ler_click_point_up", "e_sidney_add_postcard_1", "e_sidney_add_postcard_2",
	"e_sidney_add_postcard_3", "e_sidney_search_solomon", "e_sidney_analysis_view_words_poussin",
	"e_sidney_analysis_view_words_tenier", "e_sidney_analysis_gemoetry_poussin", "e_sidney_map_poussin",
	"e_sidney_search_st_vincent", "e_sidney_search_temple_solomon", "e_sidney_analysis_send_email_for_floor_plan",
	"e_sidney_map_virgo", "e_sidney_search_soul", "e_sidney_search_hexagram", "e_sidney_search_seal",
	"e_sidney_map_libra", "e_310a_hal_overhear_jean_roxanne", "e_310a_hal_enter_r23_see_jean_roxanne",
	"e_310a_hal_see_mosely_sneak_from_r25", "e_310a_hal_see_madeline_exit_r33", "e_310a_clo_roxanne_open_r23",
	"e_310a_r33_talk_mosely_grace", "e_310a_lby_talk_jean_wilkes", "e_310a_lhm_look_footprint",
	"e_310a_wdb_enter", "e_310a_wdb_pickup_letter", "e_310a_wdb_look_blood_pool", "e_310a_wdb_look_knee_indents",
	"e_310a_pou_talk_emilio", "e_sidney_add_fingerprint_larry", "e_sidney_suspect_link_fingerprint_larry",
	"e_310a_lhi_talk_montreaux", "e_310a_lhi_talk_throne", "e_310a_lhi_talk_rlc", "e_310a_r25_talk_grace_grail",
	"e_310a_r25_talk_grace_prince_james", "e_310a_r25_talk_grace_throne", "e_310a_r25_talk_grace_bloodline",
	"e_312p_hal_see_buchelli_sneak", "e_sidney_email_open_temple_diagram", "e_sidney_map_temple",
	"e_sidney_map_scorpio", "e_312p_lby_overhear_prince_james_jean", "e_312p_din_overhear_howard_estelle",
	"e_312p_mcb_pickup_note", "e_312p_bec_pickup_handkerchief", "e_312p_bec_pickup_note_from_cave",
	"e_312p_bec_coordinate_device_find_cave", "e_312p_bec_shovel_cave", "e_312p_mcf_coordinate_device_mark_x",
	"e_312p_mcf_shovel_dig", "e_312p_mcf_pickup_note", "e_312p_cd1_binoc_see_buchelli_bike",
	"e_312p_bmb_shovel_dig", "e_312p_bmb_fingerprint_kit_manuscript1", "e_312p_bmb_fingerprint_kit_manuscript2",
	"e_312p_bmb_fingerprint_kit_manuscript3", "e_312p_bmb_pickup_manuscript", "e_312p_wod_talk_howard_treasure",
	"e_sidney_add_sum_note", "e_sidney_translate_sum", "e_sidney_translate_arcadia",
	"e_sidney_analysis_complete_anagram", "e_sidney_map_saggittarius", "e_sidney_add_manuscript_prints_buthane",
	"e_sidney_add_manuscript_prints_mosley", "e_sidney_add_manuscript_prints_buchelli",
	"e_sidney_analysis_link_manuscript_prints_buthane", "e_sidney_analysis_link_manuscript_prints_mosley",
	"e_sidney_analysis_link_manuscript_prints_buchelli", "e_303p_din_answer_1st_theif_mosely",
	"e_303p_din_answer_1st_theif_buthane", "e_303p_din_answer_1st_theif_buchelli", "e_303p_din_answer_buried",
	"e_303p_din_manuscript_no_prints", "e_303p_din_manuscript_prints", "e_303p_din_seen_buchellis_collar_and_stub",
	"e_303p_bet_enter", "e_303p_bet_talk_prince_james_bloodline", "e_303p_bet_talk_prince_james_negociations",
	"e_303p_bet_talk_prince_james_viticulture", "e_303p_ma3_talk_abbe_treasure", "e_303p_ma3_talk_abbe_montreaux",
	"e_303p_ma3_talk_abbe_excavations", "e_303p_ma3_talk_abbe_throne", "e_303p_wod_fingerprint_kit_water_bottle",
	"e_sidney_suspect_link_fingerprint_estelle", "e_sidney_add_fingerprint_estelle", "e_303p_cse_climb_gate",
	"e_303p_cse_open_garage_door", "e_303p_gri_inspect_bats", "e_sidney_suspect_link_fingerprint_lsr_unknown",
	"e_sidney_email_open_symbols_from_serres", "e_303p_lby_talk_estelle_serpent_rouge",
	"e_303p_lby_talk_estelle_egyption_artifacts", "e_303p_r31_take_vampire_cup_photo",
	"e_303p_cem_hide_watch_emilio_mesmi", "e_303p_hal_knock_r27", "e_temple_chessboard", "e_temple_grab_pendulum",
	"e_temple_drop_platform", "e_temple_correct_symbols_scale", "e_temple_radio_grace_about_solomon",
	"e_temple_pickup_glove", "e_temple_glove_fire_bowl", "e_temple_place_stone_on_demon",
	"e_temple_select_mirror", "e_temple_select_yinyang", "e_temple_veil_chamber_door_opens",
	"e_temple_solve_bridge", "e_temple_radio_grace_about_demon", "e_temple_get_on_sarcophagus",
	"e_temple_kill_demon"
};

const char *Gk3Engine::timeblockToCode(int value) {
	return lookupName(kTimeblockCodes, 18, timeblockToIndex(value), "timeblockToCode");
}

bool Gk3Engine::parseTimeblockCode(const char *text, int *value) {
	int index = searchStringTable(kTimeblockCodes, 18, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::locationToCode(int value) {
	return lookupName(kLocationCodes, 85, locationToIndex(value), "locationToCode");
}

bool Gk3Engine::parseLocationCode(const char *text, int *value) {
	int index = searchStringTable(kLocationCodes, 85, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::getIntVarName(int value) {
	return lookupName(kIntVarNames, 48, intVarToTableIndex(value), "getIntVarName");
}

bool Gk3Engine::findIntVarByName(const char *text, int *value) {
	int index = searchStringTable(kIntVarNames, 48, text, false);
	if (index != -1)
		index--;

	*value = index;
	return index != -1;
}

const char *Gk3Engine::getFlagName(int value) {
	return lookupName(kFlagNames, 187, flagToTableIndex(value), "getFlagName");
}

bool Gk3Engine::findFlagByName(const char *text, int *value) {
	int index = searchStringTable(kFlagNames, 187, text, false);

	*value = index == -1 ? -1 : index - 1;
	return index != -1;
}

const char *Gk3Engine::getScoreName(int value) {
	return lookupName(kScoreNames, 385, value, "getScoreName");
}

bool Gk3Engine::lookupScoreName(const char *text, int *value) {
	int index = searchStringTable(kScoreNames, 385, text, false);
	if (index == -1)
		return false;

	*value = index;
	return true;
}

static const int kCaseCount = 1573;

static const char *const kCaseNames[kCaseCount] = {
	"NONE", "1ST_AFTER_DUG_MANUSCRIPT", "1ST_ALERT_JEAN", "1ST_CALL_PRINCE_JAMES", "1ST_ELEMENT",
	"1ST_HOLY_GRAIL", "1ST_NOT_OPENED_SUITCASE", "1ST_OPENED_SUITCASE", "1ST_SEEN_MOSELY", "1ST_TIME",
	"1ST_TIME_BLOCK", "1ST_TIME_BOOK", "1ST_TIME_BUTHANE", "1ST_TIME_BUTTON", "1ST_TIME_CHAT",
	"1ST_TIME_CLOTHES", "1ST_TIME_CORRECT", "1ST_TIME_ENTER", "1ST_TIME_FOOT", "1ST_TIME_GABE",
	"1ST_TIME_GOT_WILKES_INCORRECT", "1ST_TIME_GRAIL", "1ST_TIME_HIMSELF", "1ST_TIME_HOLY_PRINT",
	"1ST_TIME_IN_HEX", "1ST_TIME_KNEES", "1ST_TIME_LETTER", "1ST_TIME_LLAMA", "1ST_TIME_LOOK_BLOOD",
	"1ST_TIME_MAG", "1ST_TIME_MANUSCRIPT", "1ST_TIME_MONTREAUX", "1ST_TIME_MURDER", "1ST_TIME_NOT_CHATTED",
	"1ST_TIME_NOT_TALKED", "1ST_TIME_PRESS", "1ST_TIME_PULLEY", "1ST_TIME_RADIO_TE3", "1ST_TIME_RENNES",
	"1ST_TIME_SEARCH", "1ST_TIME_TALK", "1ST_TIME_TEMPLARS", "1ST_TIME_TEMPLE_PORCH", "1ST_TIME_THINK_BLOOD",
	"1ST_TIME_THROATS", "1ST_TIME_TREASURE", "1ST_TIME_TRUNK", "1ST_TIME_TURN", "1ST_TIME_VITI",
	"1ST_TIME_VITICULTRE", "2CD_TIME", "2CD_TIME_CALL", "2CD_TIME_CHAT", "2CD_TIME_GRAIL", "2CD_TIME_HIMSELF",
	"2CD_TIME_TEMPLARS", "2CD_TIME_VITI", "2ND_TIME", "3RD_TIME", "3RD_TIME_VITI", "ABBE_ENTERS_OFFICE",
	"ABBE_HERE", "ABBE_HERE_1ST", "ABBE_HERE_MET_ABBE", "ABBE_HERE_NOT_MET_ABBE", "ABBE_IN_OFFICE",
	"ABBE_IN_OFFICE_DIALOGUE_LEFT", "ABBE_NOT_HERE", "ABBE_ON_OFFICE", "ABBE_PATH_CHURCH_TOURM",
	"ADDED_SUM_TO_ARCADIA", "ADDED_SUM_TO_ARCADIA_OPH", "AFTER_ABBES_CALL_NOT_OPEN", "AFTER_COUIZA",
	"AFTER_CUT_SCENE_BEFORE_VAMPIRES", "AFTER_D2_10AM_TO_NOON", "AFTER_D2_7AM", "AFTER_DAY2_NOON",
	"AFTER_JEAN_MAID_LEFT", "AFTER_MONTREAUX_DIALOGUE", "AFTER_MONTREAUX_DIALOGUE_1", "AFTER_TRIED_OPEN_ICON",
	"AIR_TIMER_EXPIRES", "ALL", "ALL_BOOK_DISCUSSION_DONE", "ALL_DIALOGUE_DONE", "ALL_INV", "ALL_TOPICS",
	"ALLGOT", "ALREADY_DID_ACTION", "ANAGRAM_NO_SUM", "ANAGRAM_NOT_SOLVED", "ANALYZED_PAINTINGS",
	"ANALYZED_PAINTINGS_NOT_VISIT_CENTER", "ANALYZED_PAINTINGS_VISITED_CENTER",
	"ANALYZED_PARCHS_NOT_CIRCLE_ON_MAP", "ANSWERING_WHO_DIDIT", "ANSWERING_WHO_DIDIT2", "ANTHONY_CORRECT",
	"ANY_GRACE", "ANY_SUSPECT", "ASK_BUCHELLI_CHECKIN", "ASK_BUCHELLI_CHECKIN_1", "ASK_BUCHELLI_CHECKIN_DONE",
	"ASK_BUCHELLI_CHECKIN_OTR_ND", "ASK_PORCH_1", "ASK_PORCH_2", "ASK_PORCH_3", "ASKED_ALL",
	"ASKED_ALL_DIALOGUE", "ASKED_BUTHANE_TOUR", "ASKED_CHURCH_TWICE", "ASKED_DEADGUYS_THRICE",
	"ASKED_DEADGUYS_TWICE", "ASKED_EGYP_NOT_HEARD_LSR", "ASKED_EGYPTIONS_LSR", "ASKED_FREEMASONRY",
	"ASKED_FREEMASONRY_MOVED_BIKE", "ASKED_FREEMASONRY_MOVED_BIKE_1", "ASKED_FREEMASONRY_NOT_MOVED",
	"ASKED_FREEMASONRY_NOT_MOVED_BIKE", "ASKED_FREEMASONS", "ASKED_GIRARD_HG", "ASKED_GRACE",
	"ASKED_GRACE_BLOODLINE", "ASKED_GRACE_ID_MIND", "ASKED_GRACE_MANUSCRIPT", "ASKED_GRACE_PORCH_1",
	"ASKED_LARRY_BABY", "ASKED_LARRY_MANUSCRIPT", "ASKED_LSR", "ASKED_LSR_NOT_HEARD_EGYPTIAN",
	"ASKED_MESMI_PILLARS", "ASKED_MESMI_WORDS", "ASKED_NEGOCIATIONS", "ASKED_PRIORY",
	"ASKED_PRIORY_NOT_DONE_DIAL", "ASKED_TREAS1_GRAIL", "ASKED_TREAS1_GRAIL2", "ASKED_WILKES_SERPENT_ROUGE",
	"ASKED_WILKES_TREASURE", "AT_CARDOU_MARKED_SPOT", "AT_CARDOU_NOT_MARKED_SPOT", "AT_DOORS",
	"AT_LERM_NOT_FOUND_CENTER", "AT_LERMITAGE_PARKING", "AT_MCB", "AT_NE_ARM_HEXAGRAM", "AT_SARCOPHAGUS",
	"AT_SW_ARM_HEX", "BABY_CRY", "BABY_CRY_FX", "BACK_FROM_SNEAK", "BAD_DEFENSE", "BAD_FILE_NAME",
	"BATHROOM_EMPTY", "BATHROOM_NOT_EMPTY", "BEEN_EMILIOS_ROOM", "BEEN_EROOM_LIGHT_ON", "BEEN_IN_BARN",
	"BEEN_IN_CHURCH", "BEEN_IN_MUSEUM", "BEEN_IN_PLO_OR_CD1", "BEEN_IN_ROOMS", "BEEN_TO_TOUR_MAGDALA",
	"BEFORE_SARCOPHAGUS", "BEG_DAY2_2PM", "BEG_DAY2_5PM", "BEG_DAY3_6PM", "BEGIN_TB_FROM_LERM",
	"BEGIN_TB_FROM_SIDNEY", "BEGIN_TIME_BLOCK", "BEGINNING_DAY1", "BEGINNING_DAY_1", "BERGERS_CORRECT",
	"BIKE_HERE", "BINOCS_NOT_VALID_LOCATION", "BINOCS_NOT_VALID_LOCATION_GRACE", "BIRD_MOVED_IT",
	"BLACK_FUR_ON_TAPE", "BOUGHT_POSTCARDS", "BRIDGE_SCENE_CONTD", "BUCH_ASKS_ANGELS",
	"BUCH_ASKS_ANGELS_MET_BUCHELLI", "BUCH_ASKS_ANGELS_NOT_MET_BUCHELLI", "BUCH_GOT_ALL_OTHERS",
	"BUCHELLI_ABBE_FIDGETS", "BUCHELLI_HEADS_TO_DINING_ROOM", "BUCHELLI_LICENSE_IN_SIDNEY",
	"BUCHELLI_PATH_CHURCH_DR", "BUTHANE_ASK_GR_MOSELY_1", "BUTHANE_ASK_GR_MOSELY_OTR", "BUTHANE_ASKED_MOSE",
	"BUTHANE_FIDGET", "BUTHANE_WILKES_TALKING", "CALLED_PJ_AND_NOT_EXITED", "CANDY_WAS_HERE",
	"CANT_TALK_TO_JEAN", "CAP_GONE", "CASE_ON_BED", "CASE_OPENED", "CASE_UNDER_BED", "CAT_ON_LEDGE",
	"CAUGHT_BY_MONTREAUX", "CAUGHT_BY_MONTREAUX_1", "CENTER_HOLY_OF_HOLIES", "CENTER_OF_MAZE_FIRE_ON",
	"CHAT_BUTHANE", "CHAT_D1_EVENING", "CHATTED_LAST_TIME_BLOCK", "CHATTED_MOSE", "CHATTED_MOSE_WHODIDIT_LEFT",
	"CHATTED_MOSELY_NOT_SEEN_BMS", "CHATTED_MOSELY_SEEN_BMS", "CHATTED_ONCE", "CIRCLE_NOT_ON_MAP",
	"CIRCLE_ON_MAP", "CIRCLE_ON_MAP_1", "CIRCLE_ON_MAP_INV", "CIRCLE_ON_MAP_LBY", "CIRCLE_ON_MAP_NOT_SQUARE",
	"CIRCLE_ON_MAP_NOT_SQUARE_1", "CIRCLE_ON_MAP_NOT_SQUARE_OTR", "CLICK_ON_PHOTO", "CLICK_ON_PROFESSION",
	"CLIMBING_WALL_INTERFACE", "CLOCK_NOT_LARRY_GONE", "CLOSE_UP", "CLOSER_WINE_PRESS_VIEW", "CLOSET_CLOSED",
	"CLOSET_OPEN", "COMING_UP_WITH_ESTELLE", "COMPARED_TRACKS_CS_EXT", "COMPARED_TRACKS_LERM",
	"COMPLETE_SQUARE", "CONNECTED_ESTELLE_LSR", "CONNECTED_ESTELLE_LSR_INV", "CONTENT_PAGE", "COORD_OFF",
	"COORD_ON", "CORRECT_STONE", "COVER_OF_BOOK", "CRUSHER_MOVING", "CRUSHER_NOT_MOVING", "D1_EVENING_OTR",
	"D210AM_TRANSITION", "DAY12_ALL", "DAY1_10A", "DAY1_10A_MOSE_HERE", "DAY1_6_10_P", "DAY1_ALL", "DAY1_END",
	"DAY1_NOON", "DAY1_NOON_MOSE_HERE", "DAY2_12NOON_TRANSITION", "DAY2_2AM_BEGIN", "DAY2_2PM_TRANSITION",
	"DAY2_BEGIN", "DAY3_ALL", "DAY_2_3", "DEFENSE_GENERAL", "DEMO_3D_SOUND", "DEMO_MILESTONE_ONLY",
	"DENOUEMENT_PART_A", "DENOUEMENT_PART_B", "DENOUEMENT_PART_C", "DENOUEMENT_PART_D",
	"DENOUEMENT_PART_D_CORRECT", "DENOUEMENT_PART_D_INCORRECT", "DENOUEMENT_PART_E_NO_MANUSCRIPT",
	"DENOUEMENT_PART_E_NO_PRINTS", "DENOUEMENT_PART_E_PRINTS", "DENOUEMENT_PART_F", "DENOUEMENT_PART_F_B",
	"DENOUEMENT_PART_F_PARTIAL", "DENOUEMENT_PART_G_MANUSCRIPT", "DENOUEMENT_PART_G_NO_MAN_NKA",
	"DENOUEMENT_PART_G_NO_MANUSCRIPT", "DENOUEMENT_PROMPT_123", "DENOUEMENT_PROMPT_4", "DESTINY_CATCHES_UP",
	"DIALOGUE_TOPICS_INTRO", "DIALOGUE_TOPICS_LEFT", "DIALOGUE_TOPICS_NOT_INTRO", "DID_ALL_TOPICS_LAST_TB",
	"DID_CRIME_NOT_ALARM", "DID_CRIME_SCENE_1", "DID_CRIME_SCENE_2", "DID_CRIME_SCENE_3", "DID_CRIME_SCENE_4",
	"DID_CRIME_SCENE_5", "DID_CRIME_SCENE_GOT_ALARM_TIME", "DID_CRIME_SCENE_GOT_ALARM_TIME_1",
	"DID_CRIME_SCENE_NOT_ALARM", "DID_CRIME_SCENE_NOT_ALARM_1", "DID_CRIME_SCENE_NOT_ALARM_2",
	"DID_CUT_SCENE_IN_CELLAR", "DID_ESTELLE_CHAT", "DID_ESTELLE_CHAT_1", "DID_ESTELLE_CHAT_2",
	"DID_ESTELLE_CHAT_3", "DID_GUN_NOT_RENTED_BIKE", "DID_GUN_NOT_RENTED_BIKE_DEFUALT", "DID_HANDSHAKE",
	"DID_LSR_ESTELLE_OR_TIMER_EXP", "DISCUSSED_ROYAL_BLOOD", "DISCUSSED_VITICULTRE_GRACE_33P",
	"DISGUISED_AS_MOSELY", "DONE_ALL_DIALOGUE", "DONE_CANCER_NOT_LEO", "DONE_IN_VILLA_BETHANIA",
	"DONE_INSPECT", "DONE_LEO", "DONE_LEO_NOT_VIRGO", "DONE_LEO_NOT_VIRGO_INV", "DONE_OPHIUCHUS_NOT_SAGITTARIUS",
	"DONE_TALKING", "DONE_TAURUS_NOT_KNOW_CHESSBOARD", "DONE_TRACING", "DONE_VIRGO", "DONE_VIRGO_INV",
	"DONE_WITH_TOPIC", "DONE_WITH_TOPIC_GABE", "DOOR_CLOSED", "DOOR_LOCKED", "DOOR_LOCKED_DONE",
	"DOOR_UNLOCKED", "DR_TO_TOMB_CONTD", "DR_TO_TOMB_TRANS", "DRAWER_CLOSED", "DRAWER_OPEN",
	"DRAWN_MOUSTACHE", "DRESSER_CLOSED", "DRESSER_CLOSED_GRACE", "DRESSER_OPEN", "DRESSER_OPEN_GRACE",
	"DRIVE_BY", "DUG_MANUSCRIPT", "DURING_ABBES_CALL", "DURING_ABBES_CALL_NOT_OPEN", "DW_LOCKED",
	"DW_LOCKED_GRACE", "DW_OPEN", "DW_OPEN_GRACE", "DW_UNLOCKED", "DW_UNLOCKED_GRACE", "E_F2_BUC_DW_UNLOCKED",
	"E_F2_WIL_DW_UNLOCKED", "E_FLOOR1", "E_FLOOR1_", "E_FLOOR2", "E_FLOOR2_DOOR_UNLOCKED", "E_OR_W_FLOOR1",
	"EGG", "EGG_GABE", "EGG_GRACE", "EMILIO_AND_MESMIS_MEEETING", "EMILIO_FINISHES_HIS_STORY",
	"EMILIO_FOLLOWS_GABE", "EMILIO_FOLLOWS_GABE_EXT", "EMILIO_GOT_ALL_OTHERS", "EMILIO_HERE", "EMILIO_IN_BOOTH",
	"EMILIO_ON_PATH_FROM_MESMI", "EMILIO_ON_PATH_TO_MESMI", "EMILIOS_STORY", "EMILIOS_STORY_B",
	"END_DAY2_12NOON", "END_DAY2_5PM", "END_DAY2_5PM_B", "END_DAY3_3PM", "END_GAME_MOVIE_HOTEL",
	"END_GAME_MOVIE_TEMPLE", "END_GAME_MOVIE_TEMPLE_B", "END_TIME_BLOCK", "ENDING_CREDITS",
	"ERASE_LOCKED_SHAPE", "ESTELLE_AT_WOODS_SITE", "ESTELLE_PATH_RLC_WOODS", "ET_IN_ARCADIA_EGO_LOADED",
	"ET_IN_ARCADIA_EGO_SUM_LOADED", "ET_IN_ARCADIA_NOT_OPHIUCHUS", "FIDGETING", "FINGERPRINT_MANU",
	"FINISH_OPHIUCHUS", "FINISHED_CRIME_SCENE", "FIRE_IN_MAZE", "FIRST_ELEMENT_1ST_TIME",
	"FIRST_ELEMENT_OTR_TIMES", "FIRST_TIME", "FIVE_MIN_TIMER", "FIVE_MIN_TIMER_1", "FIVE_MIN_TIMER_2",
	"FIVE_MIN_TIMER_C_1", "FIVE_MIN_TIMER_C_2", "FIVE_MIN_TIMER_C_3", "FIVE_MIN_TIMER_C_O",
	"FOLLOWED_OK_TO_LARRYS", "FOLLOWING_FROM", "FOLLOWING_TO", "FOUND_BLOOD_POOLS",
	"FOUND_CIRCLE_NOT_HEXAGRAM", "FOUND_FILE_FOLDER", "FOUND_WILKES_AND_LARRY_MANU_1", "FOUND_WILKES_BODY",
	"FOUND_WILKES_OR_LARRY_MANU", "FOUND_WILKES_OR_LARRY_MANU_1", "FROM_ATTIC", "FROM_BALCONY", "FROM_CHURCH",
	"FROM_CUT_SCENE", "FROM_ESTELLES_ROOM", "FROM_EXTERIOR", "FROM_GABES_WINDOW", "FROM_LARRYS_HOUSE",
	"FROM_LIBRARY", "FROM_LOBBY", "FROM_MADELINE_CRIME_SCENE", "FROM_MOSELYS_ROOM", "FROM_OUTSIDE",
	"FROM_POMMES_BLUES_SCENE", "FROM_REAR_CELLAR_DOORS", "FROM_STAIRCASE", "FROM_TRUNK_MOVIE",
	"FROM_UPSTAIRS_SEEN_LARRY_TWO_MEN", "FROM_WILKES_WITH_JEAN", "FROM_WINDOW", "G_ABBE_IN_OFFICE_NO_DIALOGUE",
	"G_ABBE_NOT_HERE", "G_ABBE_NOT_IN_OFFICE", "G_ACTIVE_INV_PAMP", "G_AFTER_DAY2_2PM", "G_ALREADY_DID_ACTION",
	"G_ALREADY_HAVE", "G_ASKED_ABBE_LORRAINE", "G_ASKED_BUTHANE_TOUR", "G_BATHROOM_EMPTY",
	"G_BATHROOM_NOT_EMPTY", "G_BEEN_IN_CHURCH", "G_BEEN_IN_MUSEUM", "G_BEEN_TO_TOUR_MAGDALA",
	"G_BUCH_LICENSE_IN_SIDNEY", "G_CAP_GONE", "G_CIRCLE_ON_MAP", "G_DID_ABBE_CHAT_IN_BARN",
	"G_DID_CHAT_WITH_MOSE", "G_DONE_AQUARIUS_NOT_PISCES", "G_DONE_ARIES", "G_DONE_CANCER_NOT_LEO",
	"G_DONE_GEMINI", "G_DONE_LEO", "G_DONE_LIBRA_NOT_SCORPIO", "G_DONE_PISCES_NOT_ARIES",
	"G_DONE_PISCES_NOT_CANCER", "G_DONE_SCORPIO", "G_DONE_TAURUS", "G_DONE_TAURUS_NOT_GEMINI",
	"G_DONE_TAURUS_NOT_GEMINI_INV", "G_DUG_HOLE", "G_EMILIO_LICENSE_IN_SIDNEY", "G_FOUND_SW_ARM_CAVE",
	"G_GOT_BROCHURE", "G_GOT_ESTELLE_PRINT", "G_GOT_LSR", "G_GOT_LSR_IN_INVENTORY", "G_GOT_PAMPHLET",
	"G_GOT_PAMPHLET_NOT_SEARCH_ASMODEUS", "G_GOT_PGR", "G_GOTTEN_BINOCS", "G_JEAN_HERE_1ST", "G_JEAN_HERE_OTR",
	"G_JEAN_HERE_RAND_1", "G_JEAN_HERE_RAND_2", "G_JEAN_HERE_RAND_3", "G_KNOW_MARIES_GRAVE",
	"G_KNOW_SAUNIERES_GRAVE", "G_KNOW_SERPENT_ROUGE", "G_LHE_LICENSE_IN_SIDNEY", "G_LSR_IN_INVENTORY",
	"G_MARKED_SITE_ON_MAP", "G_MET_ABBE", "G_MET_BUTHANE", "G_MOSE_LICENSE_IN_SIDNEY", "G_NOT_ASKED_BUTHANE_TOUR",
	"G_NOT_BEEN_IN_CHURCH", "G_NOT_BEEN_IN_MUSEUM", "G_NOT_BEEN_TO_TOUR_MAGDALA", "G_NOT_BIKE_HERE",
	"G_NOT_BUCH_LICENSE_IN_SIDNEY", "G_NOT_DONE_LIBRA", "G_NOT_EMILIO_LICENSE_IN_SIDNEY", "G_NOT_GOT_LSR",
	"G_NOT_GOT_PAMPHLET", "G_NOT_GOTTEN_BINOCS", "G_NOT_KNOW_SERPENT_ROUGE", "G_NOT_LHE_LICENSE_IN_SIDNEY",
	"G_NOT_LSR_IN_INVENTORY", "G_NOT_MET_ABBE", "G_NOT_MET_BUTHANE", "G_NOT_MOSE_LICENSE_IN_SIDNEY",
	"G_NOT_READ_VB_SIGN", "G_NOT_SEEN_MAGDALA_BLANCHEFORT", "G_NOT_TIME_TO_GO_LE_BEC",
	"G_NOT_WILKES_LICENSE_IN_SIDNEY", "G_ON_TOP_OF_WALL", "G_OTHER", "G_PRE_DAY3_NOON", "G_READ_HBHG_BOOK",
	"G_READ_VB_SIGN", "G_SAW_FREEMASONS_CAR", "G_SEARCHED_ASMODEUS", "G_SEEN_IMAGE_IN_MONT_PAINTING",
	"G_SEEN_MAGDALA_BLANCHEFORT", "G_SIMONE_RAND_1", "G_SIMONE_RAND_2", "G_SQUARE_ON_MAP",
	"G_WILKES_MOPED_IN_SIDNEY", "GABE_1ST", "GABE_AFTER_HGHB_DISCUSSION", "GABE_ALL", "GABE_ALL_INV",
	"GABE_ALL_OVERRIDE_INV", "GABE_AT_ALTAR", "GABE_CAUGHT", "GABE_DECLINE", "GABE_DECLINE2",
	"GABE_GOT_MANU_1ST", "GABE_KNOWS_LERMITAGE", "GABE_LOCK_OFF", "GABE_LOCK_ON", "GABE_MAID_FROM_SUPPLY_RM",
	"GABE_NO_GRACE", "GABE_NOT_ENGLISH", "GABE_NOT_GKM", "GABE_NOT_GOT_MANUSCRIPT", "GABE_NOT_SEEN_SBOARD",
	"GABE_ON_BALCONY", "GABE_ON_BUT_BALCONY", "GABE_ON_HOW_BALCONY", "GABE_OTR", "GABE_SEEN_SBOARD",
	"GABE_TALKED_MONTREAUX", "GABE_THINKS_TWO_MEN_VAMPIRES_1", "GABE_THINKS_TWO_MEN_VAMPIRES_2",
	"GABRIEL_RETURNS_TO_SERRAS", "GAME_RESET", "GENERAL", "GENERAL_FUNCTION", "GET_CLOSE",
	"GET_CLOSE_MONT_NOT_LEFT", "GET_CLOSE_TO_OVERHEAR", "GET_EXACT_MATCH", "GOOD_CARD_GKM",
	"GOOD_PROF_BAD_CO_NAME", "GOT_A_GLOVE_ALREADY", "GOT_A_GLOVE_KNOW_CHOOSE_ONE", "GOT_ABBES_PRINTS",
	"GOT_ALARM_TIME", "GOT_ANY_CLUE_NOTE", "GOT_BLACK_FIBERS", "GOT_BLACK_FIBERS_1", "GOT_BLACK_FIBERS_OTR",
	"GOT_BLOODBANK", "GOT_BUCHELLIS_LICENSE", "GOT_BUCHELLIS_PRINT", "GOT_CLUE_NOTE_1_1ST",
	"GOT_CLUE_NOTE_1_OTR", "GOT_CLUE_NOTE_3", "GOT_CLUE_NOTE_3_1ST", "GOT_CLUE_NOTE_3_NOT_SEEN_BUCH_BIKE",
	"GOT_CLUE_NOTE_3_OTR", "GOT_COORDINATE_DEVICE", "GOT_COORDINATE_DEVICE_INV", "GOT_EMILIOS_LICENSE",
	"GOT_ESTELLES_PRINT", "GOT_GILT", "GOT_GOLD_COAT_PASSPORT", "GOT_HBHG_BOOK", "GOT_LADY_H_LICENSE",
	"GOT_LEATHER", "GOT_LSR", "GOT_LSR_1", "GOT_LSR_DONE_ARIES_NOT_TAURUS", "GOT_LSR_DONE_PISCES_NOT_ARIES",
	"GOT_LSR_NOT_CIRCLE_ON_MAP", "GOT_LSR_NOT_CIRCLE_ON_MAP_INV", "GOT_LSR_NOT_SQUARE_ON_MAP",
	"GOT_LSR_NOT_TENIERS", "GOT_LSR_READ_RA", "GOT_MANUSCRIPT", "GOT_MANUSCRIPT_1",
	"GOT_MANUSCRIPT_NOT_TOLD_GRACE", "GOT_MAZE_HINT_NOT_SEEN_4_STATIONS", "GOT_MOSELYS_LICENSE",
	"GOT_NEST_DOWN", "GOT_PAMP_ANALYZED_MAP", "GOT_PAMP_NOT_ANALYZED_MAP", "GOT_PAMPERS", "GOT_PAMPHLET_LSR",
	"GOT_PERM_ENTER_KITCH", "GOT_SEDAN", "GOT_STONE_FROM_FIRE", "GOT_SYRUP", "GOT_TENIERS_PAINTING",
	"GOT_TENIERS_PAINTING_1", "GOT_TENIERS_PAINTING_OTR", "GOT_TREAD_PATTERN", "GOT_TREAD_PATTERN_1",
	"GOT_TREAD_PATTERN_2", "GOT_TREAD_PATTERN_3", "GOT_VESSEL_PHOTO", "GOT_WILKES_LIC_NOT_SEEN_BUC",
	"GOT_WILKES_LIC_SEEN_BUC", "GOT_WILKES_LICENSE", "GOT_WILKES_PRINT", "GRACE_1ST_TIME", "GRACE_ALL",
	"GRACE_ALL_INV", "GRACE_ALL_OVERRIDE_INV", "GRACE_AT_THIRD_LEVEL", "GRACE_BRINGS_IN_BOOK",
	"GRACE_CAUGHT_BY_MONTREAUX", "GRACE_DAY_3", "GRACE_DECLINE", "GRACE_DECLINE2", "GRACE_DW_LOCKED",
	"GRACE_HAD_MANUSCRIPT", "GRACE_HAS_MOPED_KEYS", "GRACE_IN_TOWN", "GRACE_MANU_DIALOGUE",
	"GRACE_MUS_CLOSED_DAY3", "GRACE_MUS_NOT_CLOSED", "GRACE_NO_GABE", "GRACE_NOT_HAD_MANUSCRIPT",
	"GRACE_NOT_READ_BROCHURE", "GRACE_NOT_TALK_MALE", "GRACE_ON_CARD", "GRACE_ON_GROUND", "GRACE_OTR_TIME",
	"GRACE_PRE_DAY_3", "GRACE_READ_BROCHURE", "GRACE_TRUNK_SCARE", "GRACE_TRUNK_SCARE_P1",
	"GRACE_TRUNK_SCARE_P2", "GRID_ON_MAP", "GRID_ON_MAP_GRACE_EGO", "GRID_SIZE_IS_8_BY_8", "GRID_WRONG_PLACE",
	"GRID_WRONG_SIZE", "GUN_ON_HOSE", "HANDSHAKE_GOOD", "HANDSHAKE_RIGHT", "HANDSHAKE_WRONG",
	"HAVE_BUTHANE_BUCH_MOS_LARRY", "HAVE_EMILIOS_LICENSE", "HAVE_ESTELLE_SCANNED_IN", "HAVE_HBHG_BOOK_GABE",
	"HAVE_LSR_NOT_CIRCLE", "HAVE_MOSELYS_LICENSE", "HAVE_WILKES_LICENSE", "HAVENT_GOT_BUCH_LICENSE",
	"HEADS_ON", "HEADS_ON_AND_ALIGNED", "HEADS_ON_NOT_ALIGNED", "HEARD_ABBE_BUTHANE",
	"HEARD_MOSE_GABE_NOT_CIRCLE", "HEARD_WILKES_BUT_OR_TREASURE", "HEXAGRAM_ON_MAP", "HINT_1", "HINT_1_TO_N",
	"HIT_SET_TIME_BUTTON", "HIT_SNOOZE_BUTTON", "IN_BACK", "IN_BOOK_DIS_ASKED_GRAIL",
	"IN_BOOK_DIS_ASKED_GRAIL_1", "IN_BOOK_DIS_ASKED_GRAIL_2", "IN_BOOK_DIS_ASKED_PRIORY",
	"IN_BOOK_DIS_ASKED_PRIORY_1", "IN_BOOK_DIS_OTR_NOT_ASKED_GRAIL", "IN_BOOK_DIS_PRIORY",
	"IN_BOOK_DIS_PRIORY_ABBE_NOT_ROBES", "IN_BOOK_DIS_PRIORY_ABBE_ROBES", "IN_BOOK_DISCUSSION",
	"IN_BOOK_DISCUSSION_1", "IN_BOOK_DISCUSSION_2", "IN_BOOTH", "IN_COORD_DEV", "IN_INVENTORY",
	"IN_MAZE_NOT_DONE_ELEMENTS", "IN_SIDNEY_ADD_DATA", "INSPECTED_BLOOD_POOLS", "INTRO_EMILIO_SAW_REGISTER",
	"INTRO_EMILIO_SEEN_REGISTER", "INTRODUCED_EMILIO", "INV_ON_GABE", "INV_ON_GRACE", "JEAN_AND_MAID_HERE",
	"JEAN_GENERAL", "JEAN_HERE", "JEAN_HERE_1", "JEAN_HERE_GABE", "JEAN_HERE_GRACE", "JEAN_HERE_OTR",
	"JEAN_HERE_RAND_1", "JEAN_HERE_RAND_2", "JEAN_HERE_RAND_3", "JEAN_NOT_HERE", "JUST_GOT_BIKE",
	"KNIFE_STRIKE_GENERIC", "KNOW_ABBE_IN_OFFICE", "KNOW_ABBES_HOUSE", "KNOW_ABBES_OFFICE",
	"KNOW_ABOUT_3_ST_ANTHONYS", "KNOW_ABOUT_BIKES", "KNOW_ABOUT_BIKES_1", "KNOW_ABOUT_BIKES_1ST",
	"KNOW_ABOUT_BIKES_MOSE_HERE", "KNOW_ABOUT_BIKES_MOSE_NOT_HERE", "KNOW_ABOUT_BIKES_NOT_GOT_BIKE",
	"KNOW_ABOUT_BIKES_NOT_RETURNED_COAT", "KNOW_ABOUT_BIKES_SEEN_BLCK_FIBRS", "KNOW_ABOUT_OTR_ARRIVALS",
	"KNOW_ABOUT_SAUNIERE", "KNOW_ABOUT_SQUARE", "KNOW_BLUE_APPLES_SERRES_LINE_NOT_ON_MAP",
	"KNOW_CHESS_NOT_DONE_CANCER", "KNOW_CHESS_NOT_DONE_CANCER_CANCER", "KNOW_CHESS_NOT_DONE_CANCER_GEMINI",
	"KNOW_EMILIOS_MUSLIM", "KNOW_EMILIOS_STORY", "KNOW_MACHINE", "KNOW_MARIES_GRAVE", "KNOW_MOSELYS_MOPED",
	"KNOW_ROQUE_NEGRE", "KNOW_SAUNIERES_GRAVE", "KNOW_SERRES_THIRD_ROOK", "KNOW_SPRAY_HOSE_UNWOUND",
	"KNOW_SPRAY_HOSE_WOUND", "KNOW_ST_PAUL_NO_LINES_ON_MAP", "KNOW_ST_PAULS_GESTURE",
	"KNOW_ST_PAULS_GESTURE_VIRGO", "KNOW_TAXI_BRIBE_1", "KNOW_TAXI_BRIBE_2", "KNOW_WILKES_IS_MISSING",
	"LADY_H_ESTELLE_IN_LOUNGE", "LADYHOWARD_CHAT_1", "LADYHOWARD_CHAT_2", "LADYHOWARD_CHAT_3", "LARRY_DONE",
	"LARRY_GONE", "LARRY_GONE_NOT_GOT_TIME", "LARRY_HERE", "LARRY_ON_PATH_TO_CDB", "LARRY_PATH_BURIAL_HOUSE",
	"LARRY_PATH_HOUSE_BURIAL", "LARRY_TIMER_ON", "LEFT_RLC_ONE_MIN_TIMER", "LIGHT_ON",
	"LINE_ON_MAP_NOT_CORRECT", "LOCK_OFF", "LOCK_ON_1ST_TIME", "LOCK_ON_OTR_TIME", "LOCKED",
	"LOOKED_AT_BUTT_PILE", "LOOKED_AT_STICK", "LOOKED_CLOSET_BED", "LOOKED_ONCE_AT_INDENTS",
	"LOOKED_UP_ASMODEUS_ON_SIDNEY", "MAGDALEN_2CD", "MAGDALEN_2CD_BUCHELLI_HERE",
	"MAGDALEN_2CD_BUCHELLI_NOT_HERE", "MAID_ABOUT_TO_EXIT", "MAID_CLEAN_BATH", "MAID_CLEAN_BED_DID_KO",
	"MAID_CLEAN_BED_NOT_GABE_SPY", "MAID_CLEAN_BEDROOM", "MAID_CLEAN_BEDROOM_GABE_SPY",
	"MAID_CLEAN_BEDROOM_KNOCK", "MAID_CLEAN_BEDROOM_PICK", "MAID_CLEANING_BEDROOM", "MAID_DONE",
	"MAID_DONE_ALLOW_1", "MAID_DONE_ALLOW_2", "MAID_EXITS_BATH", "MAID_EXITS_BATH_GABE_CAUGHT_1",
	"MAID_EXITS_BATH_GABE_CAUGHT_2", "MAID_EXITS_BATH_GABE_IN_ROOM", "MAID_IN_R21", "MAID_IN_R21_5",
	"MAID_IN_R21_5_CART", "MAID_IN_R21_5_CAUGHT", "MAID_IN_R21_6", "MAID_IN_R23", "MAID_IN_R23_6",
	"MAID_IN_R23_6_CART", "MAID_IN_R23_6_CAUGHT", "MAID_IN_R23_7", "MAID_IN_R25", "MAID_IN_R25_1",
	"MAID_IN_R25_1_CART", "MAID_IN_R25_1_CAUGHT", "MAID_IN_R25_2", "MAID_IN_R27", "MAID_IN_R27_2",
	"MAID_IN_R27_2_CART", "MAID_IN_R27_2_CAUGHT", "MAID_IN_R27_3", "MAID_IN_R29", "MAID_IN_R29_3",
	"MAID_IN_R29_3_CART", "MAID_IN_R29_3_CAUGHT", "MAID_IN_R29_4", "MAID_IN_R31", "MAID_IN_R31_4",
	"MAID_IN_R31_4_CART", "MAID_IN_R31_4_CAUGHT", "MAID_IN_R31_5", "MAID_IN_ROOM_NOT_CAUGHT",
	"MAID_IN_ROOM_NOT_EXITING", "MAID_IN_THAT_ROOM", "MAID_IN_THERE", "MAID_IN_THIS_ROOM", "MAID_LET_GABE_IN",
	"MAID_LET_GABE_IN_AND_UNLOCKED", "MAID_NOT_IN_THIS_ROOM", "MAID_STRIPPING_BED", "MAIDS_PATH_CONTINUED",
	"MAIN_CHAMBER_HEX", "MAKE_A_MESS", "MAKING_A_PLAN", "MAP_BAD_POINTS", "MAP_LOADED", "MAP_PTS_CIRCLE_POINTS",
	"MAP_PTS_CIRCLE_POINTS_MER_MARK", "MAP_PTS_FOUR_TEMPLE_PTS", "MAP_PTS_MAKE_TEMP_WRONG_WAY",
	"MAP_PTS_POUSSIN_LERMITAGE", "MAP_PTS_RED_SERPENT", "MAP_PTS_SERRAS_MERIDIAN", "MAP_PTS_SUNRISE_LINE",
	"MAP_PTS_TWO_OPP_SQUARE", "MAP_PTS_TWO_OPP_SQUARE_2", "MAP_TEMPLE_DIVISION_PTS", "MAPS_PTS_FOUR_COMPASS",
	"MARK_SITE_ARCADIA_REBUS_DONE", "MARKED_DIVISIONS_NOT_SITE", "MARKED_SITE_ON_MAP", "MARKED_SPOT",
	"MARKED_SWARM_SPOT", "MARKED_TEMPLE_DIVISIONS", "MATCHED_TREAD_ARMCHAIR", "MAZE_GENERAL",
	"MEET_TWO_MEN_CONTD", "MEN_SAW_GABE", "MET_2_MEN_NOT_SEEN_2M_ABBE", "MET_2_MEN_NOT_SEEN_HANDSHAKE",
	"MET_2_MEN_NOT_SEEN_LARRY", "MET_2_MEN_SPY_WB_NOT_SEEN_HAND", "MET_2_MEN_SPY_WB_NOT_SEEN_L2M", "MET_ABBE",
	"MET_ABBE_1", "MET_ABBE_1ST", "MET_ABBE_2", "MET_ABBE_3", "MET_ABBE_ASKED_GIRARD_HG", "MET_ABBE_SAW_HBOARD",
	"MET_BUCHELLI", "MET_BUTHANE", "MET_BUTHANE_1", "MET_BUTHANE_AND_REGISTER_1", "MET_BUTHANE_AND_REGISTER_2",
	"MET_GIRARD", "MET_GIRARD_KNOW_HGRAIL", "MET_GIRARD_OTR", "MET_GIRARD_SAW_SBOARD", "MET_GIRARD_SEEN_MOSE_1",
	"MET_GIRARD_SEEN_SBOARD", "MET_JEAN", "MET_LARRY", "MET_LARRY_NOT_GOT_MANUSCRIPT", "MET_LHE",
	"MET_LHE_KNOW_HGRAIL", "MET_LHE_SEEN_MOSELY", "MET_MARCIE", "MET_TAXI_DRIVER", "MET_TWO_MEN",
	"MET_TWO_MEN_NOT_SPIED_WB", "MET_TWO_MEN_NOT_SPY_WB", "MET_TWO_MEN_SPIED_WB", "MET_TWO_MEN_SPIED_WB_NOT_SH",
	"MET_WILKES", "MET_WILKES_1", "MET_WILKES_2", "MET_WILKES_3", "MET_WILKES_IN_DINING",
	"MET_WILKES_IN_DINING_ROOM", "MET_WILKES_NOT_GRAIL", "MET_WILKES_NOT_MACHINE_1", "MET_WILKES_NOT_MACHINE_2",
	"MET_WILKES_NOT_MACHINE_3", "MET_WILKES_NOT_TREASURE_1", "MET_WILKES_NOT_TREASURE_2", "MIRROR_2_DOWN",
	"MONT_ENTRY_GRACE_HID", "MONT_ENTRY_GRACE_NOT_HID", "MONTREAUX_LEFT", "MONTREAUX_NOT_LEFT",
	"MONTREAUX_ON_WAY", "MONTREAUXS_ENTRY", "MOSE_DONE_LBY_PATH_NOT_DONE_PASSPORT", "MOSE_NEAR_ROOM",
	"MOSE_ON_VALLEY_ROADS", "MOSELY_AT_BLOOD_POOLS", "MOSELY_AT_TWO_MEN", "MOSELY_FIDGET",
	"MOSELY_GOT_ALL_OTHERS", "MOSELY_HERE", "MOSELY_IN_HIS_ROOM", "MOSELY_NOT_HERE", "MOSELY_ON_PATH_BR_LBY",
	"MOSELY_ON_PATH_BR_LBY_NO_PASS", "MOSELY_ON_PATH_LBY_BR", "MOSELY_ON_PATH_LBY_BR_NO_PASS", "MOSELY_PAUSED",
	"MOVED_BLANKET", "MOVED_HEAD_FAR_LEFT", "MOVED_HEAD_FAR_RIGHT", "MOVED_HEAD_NOT_FAR_LEFT",
	"MOVED_HEAD_NOT_FAR_RIGHT", "NEVER_OPENED_VENT", "NIGHTSTAND_CLOSED", "NIGHTSTAND_OPEN", "NO_ANSWER",
	"NO_CANDY_IN_INVENTORY", "NO_GLOVE", "NO_GUN_1", "NO_ONE_IN_ROOM", "NO_OPEN_ITEMS_IN_ROOM",
	"NO_OPEN_ITEMS_IN_ROOM_DW", "NO_PRINTS_THERE", "NO_TOPIC_FEMALE", "NO_TOPIC_MALE", "NO_TOPICS",
	"NO_WATER_1ST", "NO_WATER_OTR", "NOT_1_12P_DIALOGUE_LEFT", "NOT_1ST_NO_FAKE_IDS_IN_INV", "NOT_210A_KNOCK",
	"NOT_210A_OPEN", "NOT_302A", "NOT_312P", "NOT_6PM", "NOT_ADDED_SUM_TO_ARCADIA", "NOT_ANALYZED_PARCHMENTS",
	"NOT_ARMC_NOT_LARRYS", "NOT_ASK_BUCHELLI_CHECKIN", "NOT_ASK_BUCHELLI_CHECKIN_1",
	"NOT_ASK_BUCHELLI_CHECKIN_OTR", "NOT_ASKED_FREEMASONRY", "NOT_ASKED_GRACE", "NOT_ASKED_GRACE_CHESS_NOT_DIED",
	"NOT_ASKED_GRACE_ID_MIND", "NOT_ASKED_GRACE_PORCH_1", "NOT_ASKED_LSR", "NOT_AT_DOORS", "NOT_AT_LERM_HEX_CAR",
	"NOT_AT_TABLE", "NOT_BEEN_EMILIOS_ROOM", "NOT_BEEN_IN_ATTIC", "NOT_BEEN_IN_BARN", "NOT_BEEN_IN_CHURCH",
	"NOT_BEEN_IN_MUSEUM", "NOT_BEEN_IN_OFFICE", "NOT_BEEN_IN_ROOMS", "NOT_BEEN_TO_LHM",
	"NOT_BEEN_TO_TOUR_MAGDALA", "NOT_BIKE_HERE", "NOT_BUCH_ASKS_ANGELS", "NOT_BUCHELLI_LICENSE_IN_SIDNEY",
	"NOT_BUTHANE_ASK_GR_MOSELY", "NOT_BUTHANE_ASK_GR_MOSELY_1", "NOT_BUTHANE_ASK_GR_MOSELY_OTR",
	"NOT_CALLED_PRINCE_JAMES", "NOT_CAUGHT_BY_MONTREAUX", "NOT_CHAT_BUTHANE", "NOT_CIRCLE_ON_MAP",
	"NOT_CIRCLE_ON_MAP_1", "NOT_CIRCLE_ON_MAP_NOT_PAMPH", "NOT_CIRCLE_ON_MAP_OTR", "NOT_CIRCLE_ON_MAP_PAMPH",
	"NOT_CIRCLE_ON_MAP_PAMPH_PISCES", "NOT_CLOSEUP", "NOT_COVER_OF_BOOK", "NOT_CRIME_SCENE_AND_ALARM_1",
	"NOT_D1_10_NOON", "NOT_D3_3PM", "NOT_D3_NOON", "NOT_DAY1_12P_DIALOGUE_LEFT", "NOT_DIALOGUE_TOPICS_LEFT",
	"NOT_DID_CRIME", "NOT_DID_CRIME_NOT_GOT_ALARM", "NOT_DID_CRIME_NOT_GOT_ALARM_1",
	"NOT_DID_CRIME_NOT_GOT_ALARM_2", "NOT_DIED_YET_BY_TILES", "NOT_DISCUSSED_ROYAL_BLOOD",
	"NOT_DISGUISED_AS_MOSELY", "NOT_DONE_ALL_DIALOGUE", "NOT_DONE_INSPECT", "NOT_DONE_LEO", "NOT_DONE_TALKING",
	"NOT_DONE_TRACING", "NOT_DRAWN_MOUSTACHE", "NOT_DUG_MANUSCRIPT", "NOT_DUSTED_FOR_PRINTS",
	"NOT_EMAILED_FLOORPLAN", "NOT_EMILIO_EAR_TIME", "NOT_EMILIO_LEFT_FOR_MESMI", "NOT_EMLIOS_STORY",
	"NOT_END_OF_BOOK", "NOT_FINGERPRINT_LSR", "NOT_FIRE_IN_MAZE", "NOT_FOUND_BLOOD_POOLS_1",
	"NOT_FOUND_BLOOD_POOLS_OTR", "NOT_FOUND_CENTER", "NOT_FOUND_WILKES_TALKED_LARRY", "NOT_G_GOT_BUCH_LICENSE",
	"NOT_G_GOT_ESTELLE_PRINT", "NOT_GABE_TALKED_MONTREAUX", "NOT_GOT_2_PAINTINGS", "NOT_GOT_A_GLOVE_ALREADY",
	"NOT_GOT_ABBES_PRINTS", "NOT_GOT_ALARM_TIME", "NOT_GOT_BLACK_FIBERS", "NOT_GOT_BUCH_LICENSE",
	"NOT_GOT_CLUE_NOTE_1", "NOT_GOT_CLUE_NOTE_3", "NOT_GOT_CLUE_NOTE_3_1ST", "NOT_GOT_COORDINATE_DEVICE",
	"NOT_GOT_DISGUISE", "NOT_GOT_EMILIOS_LICENSE", "NOT_GOT_ESTELLES_PRINT", "NOT_GOT_FINGERPRINT_KIT",
	"NOT_GOT_FINGERPRINT_KIT_GRACE", "NOT_GOT_GL", "NOT_GOT_LADYH_LICENSE", "NOT_GOT_LSR", "NOT_GOT_LSR_INV",
	"NOT_GOT_MANUSCRIPT", "NOT_GOT_MOSELYS_LICENSE", "NOT_GOT_MOSELYS_PASSPORT", "NOT_GOT_PERM_ENTER_KITCH",
	"NOT_GOT_STONE_FROM_FIRE", "NOT_GOT_TREAD_PATTERN", "NOT_GOT_VESSEL_PHOTO", "NOT_GOT_WILKES_LICENSE",
	"NOT_GRACE_MET_BUTHANE", "NOT_GRID_ON_MAP", "NOT_GRID_ON_MAP_GRACE_EGO", "NOT_HAVE_ALL_PRINTS",
	"NOT_HAVE_ESTELLE_PRINTS", "NOT_HEXAGRAM_ON_MAP", "NOT_IN_BOOTH", "NOT_IN_PUZZLE", "NOT_IN_SIDNEY_ADD_DATA",
	"NOT_INSPECTED_BLOOD_POOLS", "NOT_INTRODUCED_EMILIO", "NOT_KAB_OR_NOT_SF", "NOT_KNOW_ABBE_IN_OFFICE",
	"NOT_KNOW_ABBES_OFFICE", "NOT_KNOW_ABOUT_BIKES", "NOT_KNOW_ABOUT_SAUNIERE", "NOT_KNOW_EMILIOS_MUSLIM",
	"NOT_KNOW_EMILIOS_STORY", "NOT_KNOW_MACHINE", "NOT_KNOW_SPRAY_HOSE", "NOT_KNOW_ST_PAULS_GESTURE",
	"NOT_KNOW_ST_PAULS_GESTURE_VIRGO", "NOT_LARRY_GONE", "NOT_LARRY_LEFT_HOUSE", "NOT_LEFT_TOWN_MOSE_HERE",
	"NOT_LEFT_TOWN_MOSE_NOT_HERE", "NOT_LIT_TROUGH", "NOT_LOOKED_CLOSET_BED", "NOT_LOOKED_ONCE_AT_INDENTS",
	"NOT_LOOKED_UP_ASMODEUS", "NOT_MAID_DONE", "NOT_MARKED_SWARM_SPOT", "NOT_MARKED_TEMPLE_DIVISIONS",
	"NOT_MEN_SAW_GABE", "NOT_MET_ABBE", "NOT_MET_BUCHELLI", "NOT_MET_BUTHANE", "NOT_MET_GIRARD", "NOT_MET_JEAN",
	"NOT_MET_LARRY", "NOT_MET_LHE", "NOT_MET_MARCIE", "NOT_MET_TAXI_DRIVER", "NOT_MET_WILKES",
	"NOT_MET_WILKES_IN_DR", "NOT_MET_WITH_TWO_MEN", "NOT_MIRROR_2_DOWN", "NOT_MOSELY_IN_HIS_ROOM",
	"NOT_MOSELY_LEFT", "NOT_MOVED_BLANKET", "NOT_MOVED_FAR_LEFT", "NOT_MOVED_FAR_RIGHT", "NOT_ON_PATH_TO_MESMI",
	"NOT_ON_PLATFORM", "NOT_ON_PLATFORM_PLAT_DOWN", "NOT_ON_PLATFORM_PLAT_UP", "NOT_OPENED_DRESSER",
	"NOT_OPENED_DW", "NOT_OPENED_DW_GRACE", "NOT_OPENED_TEMPLE_DIAGRAM", "NOT_OPENED_TRUNK",
	"NOT_PICKED_UP_MAGAZINE", "NOT_PLAYER_KNOWS_ALL", "NOT_PUSHED_MIRROR_NOT_YY", "NOT_READ_PLACARD",
	"NOT_READ_VB_SIGN", "NOT_RENTED_BIKE", "NOT_RENTED_BIKE_MOSE_HERE", "NOT_RENTED_MOPED", "NOT_RETURNED_COAT",
	"NOT_RETURNED_MANUSCRIPT", "NOT_SAW_CIG_PACK_IN_ABBE_OFFICE", "NOT_SAW_MOSE_BUTHANE_COLLIDE",
	"NOT_SCANNED_INTO_SIDNEY", "NOT_SCANNED_INTO_SIDNEY_NO_TEMP", "NOT_SCANNED_INTO_SIDNEY_TEMP",
	"NOT_SCANNED_MAP", "NOT_SCANNED_PARCHMENT_1", "NOT_SCANNED_PARCHMENT_2", "NOT_SEARCHED_HEXAGRAM",
	"NOT_SEARCHED_TEMPLE", "NOT_SEEN_BLACK_FIBERS", "NOT_SEEN_DEVIL_IN_CHURCH", "NOT_SEEN_EMILIO",
	"NOT_SEEN_ENTRIES", "NOT_SEEN_LADYH_ON_ROAD", "NOT_SEEN_LARRY_BURY_MANUSCRIPT", "NOT_SEEN_LIST_CU",
	"NOT_SEEN_MAD_MOSE_SCENE", "NOT_SEEN_MIRROR_IMAG", "NOT_SEEN_MOSE_BUTHANE_COLLIDE", "NOT_SEEN_MOSELY",
	"NOT_SEEN_MOSELY_1", "NOT_SEEN_MOSELY_2", "NOT_SEEN_MOSELY_EXIT_GABES_ROOM",
	"NOT_SEEN_MOSELY_NOT_SEEN_REGISTER", "NOT_SEEN_MOSELY_OTR", "NOT_SEEN_MOSELY_SEEN_REGISTER",
	"NOT_SEEN_REGISTER", "NOT_SEEN_ROOM_CHANGE", "NOT_SEEN_ROOM_CHANGE_MET_EMILIO",
	"NOT_SEEN_ROOM_CHANGE_MET_LHE", "NOT_SEEN_ROOM_CHANGE_NOT_MET_EMILIO", "NOT_SEEN_ROOM_CHANGE_NOT_MET_LHE",
	"NOT_SEEN_TWO_MEN_ABBE_1", "NOT_SEEN_TWO_MEN_ABBE_OTR", "NOT_SEEN_WILKES", "NOT_SERRAS_MER_ON_MAP",
	"NOT_SPIED_ON_MAID", "NOT_SPOKE_TO_ABBE_RE_MAGDALEN", "NOT_SRL_ON_MAP_NOT_RA", "NOT_SRL_ON_MAP_READ_RA",
	"NOT_TALK_BUCHELLI_TRAIN", "NOT_TALKED_BUTHANE", "NOT_TALKED_EMILIO", "NOT_TALKED_JEAN_MAID",
	"NOT_TALKED_TO_ESTELLE_SINCE_ENTRY", "NOT_TEMPLE_DIV_ON_MAP", "NOT_TEMPLE_WALLS_ON_MAP",
	"NOT_TILTED_SQUARE_ON_MAP", "NOT_TILTED_SQUARE_ON_MAP_CANCER", "NOT_TILTED_SQUARE_ON_MAP_DIN",
	"NOT_TIME_TO_GO_LE_BEC", "NOT_TOLD_MOSELY_CASE", "NOT_TOOK_FIRE_STONE", "NOT_TOOK_GUN", "NOT_TOUR_TIME",
	"NOT_TRANSLATED", "NOT_TRANSLATED_ARCADIA", "NOT_TRANSLATED_SUM", "NOT_TRIED_DOOR", "NOT_TRIED_TINDER",
	"NOT_TURNED_ON_OIL", "NOT_TURNED_ON_WATER", "NOT_USED_DUMB_WAITER", "NOTE_PAGE_1", "NOTHING_SELECTED",
	"NOTICED_LINE_FAR_LEFT", "NOTICED_LINE_FAR_RIGHT", "NOTICED_LINE_NOT_FAR_LEFT",
	"NOTICED_LINE_NOT_FAR_RIGHT", "ON_HEXAGRAM_SIDE_OF_CHASM", "ON_NECK_FROM_SARCOPHAGUS",
	"ON_NEST_FOR_10_SECONDS", "ON_SARCOPHAGUS", "ONE_WALL_LINE_ON_MAP", "ONTO_OTHER_SIDE", "OPEN_ITEMS_IN_ROOM",
	"OPEN_ITEMS_IN_ROOM_DW", "OPEN_NOT_USED_PREP_H", "OPEN_SEEN_MBC_1ST", "OPEN_SEEN_MOSE_BUTHANE_1ST",
	"OPENED_DIAGRAM_NOT_MARKED_DIVISIONS", "OPENED_DW", "OPENED_DW_GRACE", "OPENED_SUITCASE_NOT_GOT_PRINT",
	"OPENED_TRUNK", "OPENING_OF_GAME", "OTHER", "OTR_ABBE_NOT_IN_OFFICE", "OTR_CALL_PRINCE_JAMES",
	"OTR_GOT_PRINT", "OTR_HOLY_GRAIL", "OTR_LOOK_NOT_SAW_VISIONS", "OTR_TIME", "OTR_TIME_2CD",
	"OTR_TIME_2CD_RIGHT", "OTR_TIME_2CD_WRONG", "OTR_TIME_ABBE_IN_OFFICE", "OTR_TIME_BLOCK", "OTR_TIME_BOOK",
	"OTR_TIME_BUTHANE", "OTR_TIME_CHAT", "OTR_TIME_CLOTHES", "OTR_TIME_DONE", "OTR_TIME_ENTER", "OTR_TIME_FOOT",
	"OTR_TIME_GABE", "OTR_TIME_IN_HEX", "OTR_TIME_KNOCK", "OTR_TIME_LOOK_BLOOD", "OTR_TIME_MAG",
	"OTR_TIME_NOT_DONE", "OTR_TIME_NOT_KNOW_ABOUT_BLK_SEDAN", "OTR_TIME_NOT_KNOW_BLK_SEDAN",
	"OTR_TIME_NOT_LOCKED", "OTR_TIME_POEM_INV", "OTR_TIME_PULLEY", "OTR_TIME_SEARCH", "OTR_TIME_THROATS",
	"OTR_TIME_TRUNK", "OTR_TIME_TURN", "OTR_TIMES", "OTR_TIMES_BUTTON", "OTR_TIMES_NOT_ASKED_FREEMASONRY",
	"OTR_TIMES_PRESS", "OTR_TIMES_THINK_BLOOD", "PARCHMENT_1_LOADED", "PARCHMENT_2_LOADED", "PARCHMENT_2_OTR",
	"PAST_SARCOPHAGUS", "PET_CAT", "PET_CAT_KNOW_ABOUT_BIKES", "PICKED_UP_CIG_PACK", "PICKED_UP_MAGAZINE",
	"PINPOINTED_CENTER_AT_LERMITAGE", "PISCES_DONE_NOT_QUATERNITY_STMIKE", "PLATFORM_DOWN", "PLATFORM_UP",
	"PLATFORM_UP_GE", "PLATFORM_UP_WB", "PLAYER_KNOWS_ALL", "POSITION_OVER_BUTTON_AND_LOWER",
	"POST_FIVE_MIN_PRE_MBC", "POST_FIVE_MIN_TIMER_C_1", "POST_FIVE_MIN_TIMER_C_2", "POST_FIVE_MIN_TIMER_C_3",
	"POST_FIVE_MIN_TIMER_C_4", "POST_FIVE_MIN_TIMER_C_5", "POST_FIVE_MIN_TIMER_C_6", "POST_FIVE_MIN_TIMER_C_7",
	"POST_FIVE_MINUTE_TIMER", "POST_PHONE_CALL_PRE_CRIMESCENE", "POUSSIN_LOADED", "PRE_CHAMBER_HEX",
	"PRE_CRIME_SCENE", "PRE_CRIME_SCENE_1", "PRE_CRIME_SCENE_2", "PRE_CRIME_SCENE_3", "PRE_CRIME_SCENE_OTR",
	"PRE_LSR", "PRESSED_A_SYMBOL", "PRINCE_JAMES_HERE", "PRINCE_JAMES_HERE_1ST", "PRINCE_JAMES_LEFT_1ST",
	"PRINCE_JAMES_LEFT_OTR", "QUATERNITY_STMIKE_NOT_SQUARE_ON_MAP", "RANDOM1", "RANDOM2", "RANDOM3",
	"REACH_BOTTOM", "REACH_THIRD_LEVEL", "READ_DIARY", "READ_HBHG_BOOK", "READ_PLACARD", "READ_VB_SIGN",
	"READY_FOR_DEMON_FIGHT", "RENTED_BIKE", "RENTED_MOPED", "RENTED_MOPED_SHOP_CLOSED", "RETURNED_COAT",
	"RETURNED_MANUSCRIPT_TO_PJ", "REUSE_SHAPE", "RUCKSACK_CLOSED", "RUCKSACK_OPEN",
	"SAW_CIG_PACK_IN_ABBE_OFFICE", "SAW_HER_LAST_TIME_BLOCK", "SAW_MESMI_EMILIO", "SAW_MESMI_EMILIO_1",
	"SAW_MOSE_BUTHANE_COLLIDE", "SAW_MOSELY_SAW_REGISTER", "SAW_SBOARD_ASKED_TOUR", "SAW_VISION_MURDER_1",
	"SAW_VISION_MURDER_2", "SCANNED_MAP", "SCANNED_PARCHMENT_1", "SCANNED_PARCHMENT_2", "SCREW_UP",
	"SEEN_2M_LARRY", "SEEN_4_STATIONS", "SEEN_4_STATIONS_OTR", "SEEN_BUCH_BIKE", "SEEN_BUCH_BIKE_BINOC",
	"SEEN_BUCHELLI_NOT_COUIZA", "SEEN_BUCHELLIS_COLLAR", "SEEN_BUTHANE_DIGGING", "SEEN_BUTHANE_NOT_BUCHELLI",
	"SEEN_COORDDEV_INSET", "SEEN_DEVIL_IN_CHURCH", "SEEN_EAR_IN_KEY_HOLE_1", "SEEN_EAR_IN_KEY_HOLE_OTR",
	"SEEN_EMILIO", "SEEN_EMILIO_IN_SNEAK", "SEEN_LADYH_ON_ROAD", "SEEN_LADYH_ON_ROAD_1",
	"SEEN_LARRY_2MEN_FROM_LOBBY", "SEEN_LARRY_BURY_MANUSCRIPT", "SEEN_LARRY_TWO_MEN", "SEEN_LARRY_TWO_MEN_1",
	"SEEN_LARRY_TWO_MEN_OTR", "SEEN_LIST_CU_NOT_RENTED_BIKE", "SEEN_MAD_MOSE_SCENE", "SEEN_MBC_NOT_HEARD_AB",
	"SEEN_MOSE_AND_REGISTER_1", "SEEN_MOSE_AND_REGISTER_2", "SEEN_MOSE_BUTHANE_COLLIDE",
	"SEEN_MOSE_NOT_ASKED_TOUR", "SEEN_MOSE_NOT_BUTHANE", "SEEN_MOSE_NOT_CHAT_1", "SEEN_MOSELY", "SEEN_MOSELY_1",
	"SEEN_MOSELY_2", "SEEN_MOSELY_CHAT_BUTHANE_1", "SEEN_MOSELY_DIGGING", "SEEN_MOSELY_INTRO_EMILIO",
	"SEEN_MOSELY_NOT_TALKED_HIS_ROOM", "SEEN_MOSELY_SEEN_REGISTER", "SEEN_REGISTER", "SEEN_REGISTER_GABE",
	"SEEN_REGISTER_MET_BUCH", "SEEN_REGISTER_MET_EMILIO", "SEEN_REGISTER_MET_LHE", "SEEN_REGISTER_NOT_MET_BUCH",
	"SEEN_REGISTER_NOT_MET_EMILIO", "SEEN_REGISTER_NOT_MET_LHE", "SEEN_REGISTER_NOT_MET_MAD",
	"SEEN_REGISTER_NOT_MET_WILKES", "SEEN_ROOM_CHANGE", "SEEN_TWO_MEN_ABBE", "SEEN_TWO_MEN_ABBE_1",
	"SEEN_TWO_MEN_ABBE_2", "SEEN_TWO_MEN_ABBE_OTR", "SEEN_WILKES", "SEEN_WILKES_1", "SEEN_WILKES_OTR",
	"SERPENT_ON_MAP", "SERPENT_ON_MAP_CAPRICORN", "SERRES_MER_ON_MAP_NOT_TILTED", "SET_CORRECT_TIME",
	"SHADES_THAT_ARE_DOWN", "SHOP_CLOSED", "SHOVEL_NOT_ON_SCREEN", "SHOVEL_ON_SCREEN", "SIMONE_GENERAL",
	"SIMONE_HERE_1", "SIMONE_HERE_ASLEEP_GABE", "SIMONE_HERE_AWAKE_GABE", "SIMONE_HERE_GABE",
	"SIMONE_HERE_GRACE", "SIMONE_HERE_OTR", "SITE_CHAT_1", "SITE_CHAT_2", "SITE_MARKED_ON_MAP",
	"SNEAK_FROM_HALL", "SNEAK_MOSE_DONE_DIALOGUE", "SNEAK_MOSE_NOT_DONE_DIALOGUE", "SOLVE_PUZZLE",
	"SPIED_ON_MAID", "SQUARE_ON_MAP_NOT_TILTED", "SQUARE_ON_MAP_NOT_TILTED_TAURUS", "STAIRCASE_OPEN",
	"STAIRS_DOWN_NOT_OPEN", "START_TIME_BLOCK", "STEPPED_ON_EITHER_PLATFORM", "STILL_DARK", "STOOL_MOVED_1",
	"STOOL_MOVED_2", "STOOL_NOT_MOVED", "SUBJECT_ARCADIA", "SUBJECT_ARIADNE", "SUBJECT_ASMODEUS",
	"SUBJECT_BLOODLINE", "SUBJECT_CATHARS", "SUBJECT_CHESS", "SUBJECT_CHESSBOARD", "SUBJECT_DUALITY",
	"SUBJECT_FREEMASONRY", "SUBJECT_GRAIL", "SUBJECT_HEXAGRAM", "SUBJECT_IICHRONICLES3", "SUBJECT_MAGI",
	"SUBJECT_OSIRIS", "SUBJECT_POUSSIN", "SUBJECT_PYTHAGORAS", "SUBJECT_QUATERNITY", "SUBJECT_RA",
	"SUBJECT_SEAL", "SUBJECT_SOLOMON", "SUBJECT_SOUL", "SUBJECT_ST_MICHAEL", "SUBJECT_ST_VINCENT",
	"SUBJECT_TEMPLE", "SUBJECT_TENIERS", "SUBJECT_VAMPIRES", "SUBJECT_WISDOM", "SUITCASE_CLOSED",
	"SUITCASE_OPEN", "SUNRISE_LINE_ON_MAP", "T_BABY", "T_CHECK_IN", "T_GUEST_ROOMS", "T_HOLY_GRAIL",
	"T_INTRODUCE", "T_INTRODUCTION", "T_INTRODUCTION_A", "T_INTRODUCTION_B", "T_RENNES_L_C", "T_ROOM_CHANGE",
	"T_TOUR_GROUP", "T_TREASURE", "T_TWO_MEN_TRUNK", "T_TWO_MEN_TRUNK_1", "T_TWO_MEN_TRUNK_2",
	"TALK_ABBE_BUCHELLI_HERE", "TALKED_BUTHANE", "TALKED_JEAN_RE_WILKES", "TALKED_JEAN_WILKES_ROOM",
	"TALKED_MACHINE_LERMITAGE", "TALKED_MAID_IN_ROOM", "TALKED_MAID_SUPPLY_ROM_2", "TALKED_MAID_SUPPLY_ROM_OTR",
	"TALKED_TO_ESTELLE_SINCE_ENTRY", "TALKED_WILKES_LERMITAGE", "TALKED_WILKES_MACHINE_LERM", "TAPE_ON_HOLE",
	"TEMPLE_WALLS_ON_MAP", "TENIERS_LOADED_LEO_NOT_VIRGO", "TENIERS_NO_TEMP_LOADED", "TENIERS_TEMP_LOADED",
	"TENTH_TIME", "TILE_NOT_VALID_MOVE", "TILE_OUT_OF_RANGE", "TILE_VALID_1ST_MOVE", "TILE_VALID_MOVE",
	"TILTED_SQUARE_ON_MAP", "TILTED_SQUARE_ON_MAP_1", "TILTED_SQUARE_ON_MAP_CANCER", "TILTED_SQUARE_ON_MAP_DIN",
	"TILTED_SQUARE_ON_MAP_GEMINI", "TIME_BLOCK", "TIME_BLOCK_END", "TIME_BLOCK_INV", "TIME_BLOCK_OVERRIDE",
	"TIME_BLOCK_START", "TIME_TO_END_TIME_BLOCK", "TO_CHURCH", "TO_CHURCH_GET_TOO_CLOSE", "TO_CHURCH_STOPPED",
	"TO_CHURCH_WALKING", "TOLD_MOSELY_CASE", "TOLD_MOSELY_CASE_NOT_ASK_2M", "TOLD_MOSELY_CASE_NOT_ASK_BB",
	"TOLD_MOSELY_CASE_NOT_ASK_HG", "TOLD_TWO_MEN_LARRY", "TOMB_TO_BLANCHE", "TOMB_TO_BLANCHE_CONTD",
	"TOOK_GUN", "TOUR_PAUSED", "TOUR_PAUSED_POST_LSR", "TOUR_PAUSED_PRE_LSR", "TOUR_TIME", "TOUR_TIME_1",
	"TOUR_TIME_OTR", "TRACKS_AT_ARMCHAIR", "TRACKS_AT_LARRYS_HOUSE", "TRAILER", "TRIED_TINDER",
	"TRIED_TO_SPRAY_HOSE_NO_GUN", "TRY_TO_FILE", "TRY_TO_GO_BEHIND_HOUSE", "TURNED_ON_WATER",
	"TWO_MEN_AT_LARRYS", "TWO_MEN_BEGIN_PATH", "TWO_MEN_FIDGETING", "TWO_MEN_ON_PATH",
	"TWO_MEN_ON_PATH_CAR_CHURCH", "TWO_MEN_PATH_CAR_CHURCH", "TWO_MEN_PATH_CHURCH_CAR", "TWO_MEN_PATH_TO_LARRYS",
	"TWO_MEN_WAITING", "TWO_MEN_WAITING_GABE_NOT_SEEN", "TWO_MEN_WAITING_GABE_SEEN", "TWO_MEN_WALKING",
	"TWO_MENI_PATH_CHURCH_DR", "USED_BAD_ID", "USED_DUMB_WAITER", "USED_POSTCARD", "VALID_TIME_TO_CALL_PJ",
	"VALID_TO_ERASE", "VALID_TO_TAPE_ABBE", "VALID_TO_TRACE", "VENT_CLOSED", "VENT_OPEN",
	"VENT_OPEN_2CD_OR_3RD_TIME", "VENT_OPEN_4TH_TIME_IN_A_ROW", "VENTRY_TREATISE", "VIA_DIN_ROOM_DOOR",
	"VIA_DUMB_WAITER", "W_F2_EMI_DW_UNLOCKED", "W_F2_GAB_DW_UNLOCKED", "WALLET_CLOSED", "WALLET_OPEN",
	"WALLET_OPEN_NOT_GOT_FRANCS", "WANT_TO_ENTER_KITCHEN", "WATER_IN_TROUGH_NO_OIL", "WATER_OFF_1ST_TIME",
	"WATER_OFF_OTR_TIMES", "WATER_OIL_AIR", "WATER_OIL_NO_AIR", "WATER_ON", "WHERE_THERES_NO_STONE",
	"WILKES_GOT_ALL_OTHERS", "WINDOW_ACTIVITY", "WINDOW_CLOSED", "WINDOW_CLOSED_GRACE", "WINDOW_CLOSED_NO_ABBE",
	"WINDOW_FULLY_OPEN", "WINDOW_OPEN", "WINDOW_OPEN_ABBE", "WINDOW_OPEN_FULL", "WINDOW_OPEN_GRACE",
	"WINDOW_OPEN_NO_ABBE", "WINDOW_OPEN_NO_PREP_H", "WINDOW_OPEN_PART_PREP_H", "WONDERED_GUEST_ROOMS",
	"WRONG_LANGUAGE", "WRONG_PROFF_ON_CARD", "ZOOM_IN_ON_FEET"
};

const char *Gk3Engine::getCaseName(int value) {
	return lookupName(kCaseNames, kCaseCount, caseToIndex(value), "getCaseName");
}

bool Gk3Engine::parseCaseName(const char *text, int *value) {
	*value = 0;

	if (stringsEqualIgnoreCase(text, kCaseNames[0]))
		return true;

	int index = searchSortedStringTable(&kCaseNames[1], kCaseCount - 1, text, false);
	if (index != -1) {
		*value = index + 1;
		return true;
	}

	return false;
}

static const int kNounCount = 1363;

static const char *const kNounNames[kNounCount] = {
	"NONE", "2_WOMEN_PAINTING", "ABBE", "ABBE_CHAIR", "ABBE_CROSS", "ABBE_FINGERPRINT", "ABBE_GRAVE_FENCE",
	"ABBE_GRAVE_SITE", "ABBE_GRAVESTONE_FLAT", "ABBE_GRAVESTONE_STANDING", "ABBE_HOUSE", "ABBE_TAPE",
	"ABBES_CHAIR", "ADAM_EVE_PAINTING", "ADD_DATA", "ADD_DATA_CASSETTE", "ADD_DATA_FINGERP", "ADD_DATA_PAPERS",
	"AIR_CHIMES", "AIR_CRANK", "AIR_SYMBOL_AT_CENTER", "AIR_SYMBOL_AT_STATION", "AIR_VENT", "ALARM_CLOCK",
	"ALARM_CLOCK_IN_WINDOW", "ALARM_CLOCK_INTERFACE", "ALCHEMY_SQUARE", "ALCHEMY_SQUARING_CIRCLE",
	"ALCHEMY_TILTED_SQUARE", "ALL_BUZZERS", "ALL_DOORS", "ALL_HISTORY_PANELS", "ALL_PLATES",
	"ALL_SAUNIERE_PANELS", "ALTAR_CASTLE", "ALTAR_GRAIL", "ANALYSIS_ANALYZE_TEXT", "ANALYSIS_CIRCLE_SHAPE",
	"ANALYSIS_CLEAR_POINTS", "ANALYSIS_DRAW_GRID", "ANALYSIS_ENG_CHKBOX", "ANALYSIS_ENTER_POINTS",
	"ANALYSIS_ERROR_MSGS", "ANALYSIS_FR_CHKBOX", "ANALYSIS_HEXAGRAM_SHAPE", "ANALYSIS_LAT_CHKBOX",
	"ANALYSIS_OPEN_FILE", "ANALYSIS_PARCH2_TEXT", "ANALYSIS_SAVE_IMAGE", "ANALYSIS_SCREN",
	"ANALYSIS_SELECT_SQUARE_FOR_GRID", "ANALYSIS_SQUARE_SHAPE", "ANALYSIS_START_ANALYZE", "ANALYSIS_VIEW_ANAGRAMS",
	"ANALYSIS_VIEW_GEO", "ANALYSIS_VIEW_MSG", "ANALYSIS_VIEW_ROT", "ANALYSIS_VIEW_WORDS", "ANGEL_FIGURE",
	"ANGEL_FIGURE_HAND", "ANONYMOUS_NOTE", "ANY_CHAR", "ANY_DOOR", "ANY_FEMALE_CHAR", "ANY_LOCATION",
	"ANY_MALE_CHAR", "ANY_MOPED", "ANY_OBJECT", "ARCADIA_ENCYCL", "ARCHWAY", "ARIADNE_ENCYCLO", "ARMCHAIR",
	"ARMCHAIR_SIGN", "ARMOIRE", "ARMOIRE_INSET", "ARRIVALS_IN_CU", "AS_ABOVE_WORDS", "ASHTRAY_SAND", "ASHTRAYS",
	"ASMODEUS", "ASMODEUS_ENCYCLO", "AWAY_FROM_MOPED_SHOP", "BABY_FOOT_IN_TRUNK", "BACK_DOOR",
	"BACK_OF_CARDOU_SIGN", "BACK_WINDOWS", "BALCONIES", "BALCONY_DOORS", "BALLET_PAINTING", "BAPTIST_STATUE",
	"BAR", "BAR_CLOSED_SIGN", "BAR_DOOR", "BAR_SIGN", "BARE_BULB", "BARN", "BARN_DOOR", "BARN_SIGN",
	"BARN_WINDOWS", "BARREL", "BARRELS", "BARTENDER", "BASEBALL_CAP", "BASEMENT_DOORS", "BATHROOM_DOOR",
	"BATHROOM_SINK", "BEAST_SYMBOL", "BED", "BED1", "BED2", "BED_1", "BED_2", "BELL", "BENCH", "BENCHES",
	"BIG_GARAGE_DOORS", "BIG_ROCK", "BIKE", "BILLET_SIGN", "BINOCULARS", "BIRDS_NEST", "BIRDS_NEST_ON_GRND",
	"BLACK_BAG", "BLACK_FIBERS", "BLACK_MARKER", "BLACK_MARKER_ON_DESK", "BLACK_MOUSTACHE", "BLACK_RUG_IN_WINDOW",
	"BLACK_TILE_AT_CENTER", "BLANCHE_FROM_CARDOU", "BLANCHE_SIGN", "BLANCHEFORT", "BLANKET_IN_TRUNK",
	"BLOOD_CULTS", "BLOOD_POOL", "BLOOD_POOLS", "BLOODLINE_ENTRY", "BLOODLINE_MANUSCRIPT", "BLUE_APPLES_RIDDLE",
	"BOAT_PAINTING", "BODIES", "BODIES_IN_CU", "BOOK_IN_DRAWER", "BOOKPLATE", "BOOKS_ON_DESK", "BOOKSHELVES",
	"BOOKSHOP_WINDOW", "BOOKSTORE_DOOR", "BOOKSTORE_SIGN", "BOTTOM_WINDOW", "BOWL_OF_ACID", "BOWL_OF_ACID_STONE",
	"BOWL_OF_FIRE", "BOWL_OF_FIRE_STONE", "BOX_OF_BILLS", "BOXES", "BOXES1", "BOXES2", "BOXES3",
	"BRA_N_UNDERWEAR", "BRIDGE", "BRIDGE_PLAYERS", "BRIDGE_PUZZLE", "BROOM", "BRUSH", "BUCHELLI",
	"BUCHELLI_DOOR", "BUCHELLI_LICENSE_IN_VIEW", "BUCHELLI_MOPED_IN_VIEW", "BUCHELLI_TAPE", "BUCHELLIS_DOOR",
	"BUCHELLIS_FINGERPRINT", "BUCHELLIS_FINGERPRINT_LABELED_WILKES", "BUCHELLIS_LICENSE", "BUCHELLIS_MOPED",
	"BUCHELLIS_SHOES", "BUCHELLIS_TICKET", "BUFFET", "BUILDINGS", "BUTHANE", "BUTHANE_MOSE_BUCHELLI",
	"BUTHANES_BAG", "BUTHANES_BALCONY", "BUTHANES_DOOR", "BUTHANES_FINGERPRINT", "BUTHANES_VAN",
	"BUTTON_UNDER_DESK", "BUZZER_RM25", "BUZZER_RM29", "BUZZER_RM33", "BUZZERS_ALL", "C_DE_BLANCHEFORT",
	"CAFE_PAINTING", "CANDY", "CANDY_BASKET", "CANOE_PAINTING", "CAP_N_MOUSTACHE", "CAR", "CARD_DECK_NAPKIN",
	"CARDOU_SIGN", "CART", "CASE_ON_DESK", "CASE_UNDER_BED", "CASKS", "CASKS01", "CASKS02", "CASKS03",
	"CASKS04", "CASKS05", "CASKS06", "CASKS07", "CAT", "CATHAR_ENTRY", "CAVE", "CAVE_ENTRACE", "CAVE_ENTRANCE",
	"CAVE_INTERIOR", "CAVE_OPENING", "CEILING", "CELL_PHONE", "CELLAR_DOORS", "CELLAR_DOORS_REAR",
	"CENTER_AREA", "CENTER_MARK", "CHAFING_DISHES", "CHAIR", "CHAIR_1", "CHAIR_2", "CHAIRS",
	"CHAMPAGNE_PAINTING", "CHATEAU_SIGN", "CHEAP_SUITCASE_IN_CLOSET", "CHESSBOARD", "CHESSBOARD_ENCYCLO",
	"CHICKEN", "CHINA_CABINET", "CHINA_CABINET1", "CHOOSE_MASTER_WORDS", "CHOOSE_ONE_WORDS",
	"CHOOSE_ONE_WORDS_BOWL", "CHOOSE_PATH_WORDS", "CHURCH", "CHURCH_DOOR_FRIEZE", "CHURCH_PAMPHLET",
	"CHURCH_PAMPHLET_P1", "CHURCH_PAMPHLET_P2", "CHURCH_PAMPHLET_P3", "CHURCH_PAMPHLET_P4", "CHURCH_WINDOWS",
	"CHURCH_WINDOWS_REG", "CHURCH_WINDOWS_STAING", "CIG_PACK_IN_DRAWER", "CIGARETTE_BUTT_CU",
	"CIGARETTE_BUTT_PILE", "CIRCLE_PUZZLE", "CLEANING_PRODUCTS", "CLIFF_WALLS", "CLIMBING_WALL_INTERFACE",
	"CLOSED_BOOKS_ON_DESK", "CLOSET", "CLOSET_INSET", "CLOSET_INSET_EMPTY", "CLOSET_INSET_FULL",
	"CLOSET_INSET_MOSELY", "CLOTHES", "CLOTHES_IN_CLOSET", "CLOTHESLINE", "CLUE_NOTE_1", "CLUE_NOTE_2",
	"CLUE_NOTE_3", "CLUE_NOTE_4", "COAT_N_CAP", "COAT_N_MOUSTACHE", "COAT_RACK", "COATRACK", "COFFEE_CUPS",
	"COFFEE_POT", "COFFEE_TABLE", "COLUMNS", "COMB", "COMB_N_DEODERANT", "COMPUTER", "COMPUTER_SCREEN",
	"CONFESSIONAL", "COORD_DEVICE_CU", "COORD_DEVICE_IN_CLOSET", "COORDINATE_DEVICE_INTEFACE",
	"COORDINATE_DEVICE_INTERFACE", "COORDINATE_FIXING_DEVICE", "COP_CAR", "COSMETICS", "COUCH", "COUIZA",
	"COUPLE_PAINTING", "CRATES", "CRATES01", "CRATES02", "CRATES03", "CRATES04", "CRATES05", "CRATES06",
	"CRATES07", "CRATES08", "CREAM_N_SUGAR", "CROSS_CIRCLE_ON_CHAIR", "CROSS_TILES", "CROW", "CROW_AT_NEST",
	"CRYPT_SHELVES", "CRYPT_SHELVES01", "CRYPT_SHELVES02", "CUPBOARDS", "CUT_SCENE", "DAGGER", "DAGGER_TE6",
	"DARTBOARD", "DEAD_CLOTHES", "DEAD_CLOTHES_HE1", "DEAD_CLOTHES_HE2", "DEAD_FACES", "DEAD_FACES_HE1",
	"DEAD_FACES_HE2", "DEAD_THROAT_HE1", "DEAD_THROAT_HE2", "DEAD_THROATS", "DEATH_MESSAGE", "DEMO_3D_SOUND",
	"DEMON_FIGHT", "DEMON_FIGURE", "DEMON_FIGURE_HAND", "DEPARTURES_IN_CU", "DESK", "DESK_CANDLES",
	"DESK_CHAIR", "DESK_DRAWER", "DESK_DRAWER_INSET", "DESK_ELSE", "DESK_INSET", "DESK_N_CHAIR", "DEVIL_FONT",
	"DIAL_INSET", "DIALOGUE_TREE", "DIARY", "DIN_ROOM_DOOR", "DIRT_PILE", "DIRTY_GLASS_BUCHELLI",
	"DIRTY_GLASS_EMILIO", "DIRTY_GLASS_WILKES", "DIRTY_WINE_GLASS_BUCHELLI", "DOG", "DONATIONS_BASKET", "DOOR",
	"DOOR_LOCK_CU", "DOOR_NEAR_MUSEUM", "DOOR_TO_MAZE", "DOOR_TO_TRAINS", "DOORCURTAIN", "DOORS", "DOORS01",
	"DOORS02", "DOORS03", "DOORS04", "DOORS05", "DOORS06", "DOORS07", "DOORS08", "DOORS09", "DOORS_BACK",
	"DOORWAY_IN", "DOORWAY_OUT", "DRAWER_INSET", "DRAWN_CURTAIN", "DRESSER", "DRESSER_INSET",
	"DRIVING_INTERFACE", "DUALITY_ENCYCLOPEDIA", "DUG_HOLE_AT_CENTER_MARK", "DUMB_WAITER", "DUMB_WAITER_GE",
	"DUMB_WAITER_KNOB_GE", "DUMB_WAITER_KNOB_WB", "DUMB_WAITER_LOCK_R21", "DUMB_WAITER_LOCK_R23",
	"DUMB_WAITER_LOCK_R25", "DUMB_WAITER_LOCK_R27", "DUMB_WAITER_PLATFORM", "DUMB_WAITER_R21", "DUMB_WAITER_R23",
	"DUMB_WAITER_R25", "DUMB_WAITER_R27", "DUMB_WAITER_R29", "DUMB_WAITER_R31", "DUMB_WAITER_WB",
	"DW_DOOR_NEXT_ROOM", "DW_OPENING", "DW_OPENING_GE", "DW_OPENING_WB", "DW_PLATFORM", "DW_PLATFORM_GE",
	"DW_PLATFORM_WB", "DW_PULLEY", "EAR_IN_KEY_HOLE", "EGYPTIAN_PHOTO", "EMILIO", "EMILIO_BUCH_LOUNGE",
	"EMILIO_TIMER", "EMILIOS_DOOR", "EMILIOS_LICENSE", "EMILIOS_LICENSE_PLATE", "EMILIOS_MOPED", "EMILIOS_PAPER",
	"EMILIOS_SHOES", "EMILIOS_WINDOW", "EMPTY_HOLE", "ENTRY_RAMP", "ERRAS", "ESTELLE", "ESTELLES_FINGERPRINT",
	"ESTELLES_FINGERPRINT_G", "ESTELLES_FINGERPRINT_LSR", "EXIT", "EXIT1", "EXIT2", "EXIT3", "EXIT4", "EXIT5",
	"EXIT_CDB", "EXIT_DOOR", "EXIT_PATH", "EXIT_ROC", "EXIT_TO_ARM", "EXIT_TO_CDB", "EXIT_TO_LER", "EXIT_TO_LHE",
	"EXIT_TO_LHM", "EXIT_TO_LMB", "EXIT_TO_MAP", "EXIT_TO_PLO", "EXIT_TO_ROAD", "EXIT_TO_VG1", "EXIT_TO_VGR",
	"EXIT_TO_WOD", "EXP_CLOTHES_IN_CLOSET", "EXP_SUITCASE_IN_CLOSET", "EXP_SUITCASES_IN_CLOSET",
	"EXTRA_CARD_DECK", "FAKE_CAVE", "FAKE_ID", "FAKE_ID_BLOODBANK", "FAKE_ID_CAR", "FAKE_ID_DIAPERS",
	"FAKE_ID_NYT_REP", "FAKE_ID_REPORTER", "FAMILY_PAINTING", "FARM_PAINTING", "FENCE", "FENCE_SIGN",
	"FERME_SIGN", "FILE_FOLDER", "FILE_FOLDER_CU", "FINGERPRINT_KIT", "FINGERPRINT_KIT_GRACES",
	"FINGERPRINTS_INV", "FIRE_PU", "FIRE_STATION_CHAIN", "FIRE_SYMBOL_AT_CENTER", "FIRE_SYMBOL_AT_STATION",
	"FIREPLACE", "FIRING_PAINTING", "FIVE_HEADS", "FIVE_HEADS_1", "FIVE_HEADS_2", "FIVE_HEADS_3",
	"FIVE_HEADS_4", "FIVE_HEADS_5", "FIVE_HEADS_NECKLINE", "FLOOR", "FLOOR_TILES", "FLOWERPOTS", "FLOWERS",
	"FOOD_ON_DESK", "FOOTPRINT", "FOUNTAIN", "FOUR_ANGELS", "FOUR_ANGELS1", "FOUR_ANGELS2", "FOUR_ANGELS3",
	"FOUR_ANGELS4", "FOUR_ANGELS_BS", "FOUR_ANGELS_WORDS", "FOUR_STATUE_TRACE_INTERFACE", "FREEMASONRY_ENTRY",
	"FREEMASONRY_SYMBOLS", "FRESH_DIRT", "FRIDGE", "FRIEZE_MAGDALA", "FRONT_DESK", "FRONT_DOOR",
	"FRONT_WINDOW", "FRUIT_PAINTING", "FULL_BRIDGE", "FULL_ROOM_VIEW", "GABE_N_MOSE", "GABE_WINDOW",
	"GABES_DOP_KIT", "GABES_MOPED", "GABES_PASSPORT", "GABRIEL", "GABRIEL_DISGUISED", "GABRIELS_DOOR", "GARAGE",
	"GARAGE_DOOR", "GARAGE_DOORS", "GARAGE_WINDOWS", "GARBAGE", "GARDEN_HOSE", "GATE", "GET_CLOSE",
	"GILT_GLOVE", "GIRARD", "GIRL_PAINTING", "GK_BOOK", "GLASS", "GLOBAL", "GLOVE_TABLE", "GOAT", "GOLD_BLAZER",
	"GOLD_COAT", "GOLD_COAT_N_CAP", "GRACE", "GRACE_COORDINATE_PAPER_1", "GRACE_COORDINATE_PAPER_2",
	"GRACE_COORDINATE_PAPER_3", "GRACE_ID_BLOODBANK", "GRACE_ID_CAR", "GRACE_ID_DIAPERS", "GRACE_ID_NYT_REP",
	"GRACE_ID_REPORTER", "GRACE_N_MOSE", "GRACE_PRINT_LSR", "GRACE_WALLET", "GRACES_COSMETICS_BAG",
	"GRACES_PASSPORT", "GRAPE_PILES", "GRAPEVINE_MOTIF", "GRAPEVINE_MURAL", "GRAVE_C", "GRAVE_CHERISEY",
	"GRAVE_FRANCARD", "GRAVE_GERARD", "GRAVE_HOFFET", "GRAVE_LAFETE", "GRAVE_RAZES", "GREEN_PAINTING",
	"GRID_COORDINATES", "GROUND_AT_POOLS_CU", "GROUND_NEAR_CHAIR", "GUM", "GUN", "GUN_CASE", "GUN_IN_CASE",
	"GUN_INSET", "GUY_SITTING_PAINTING", "H_PANEL_1", "H_PANEL_10", "H_PANEL_2", "H_PANEL_3", "H_PANEL_4",
	"H_PANEL_5", "H_PANEL_6", "H_PANEL_7", "H_PANEL_8", "H_PANEL_9", "HALL_DOOR", "HALL_DOOR_LOCK_R21",
	"HALL_DOOR_LOCK_R23", "HALL_DOOR_LOCK_R25", "HALL_DOOR_LOCK_R27", "HALL_DOOR_LOCK_R29",
	"HALL_DOOR_LOCK_R31", "HALL_DOOR_LOCK_R33", "HALL_DOR", "HAND_MIRROR", "HANGER", "HANGER_IN_TRANSOM",
	"HANGING_LIGHTS", "HANGING_LIGHTS01", "HANGING_LIGHTS02", "HANGING_LIGHTS03", "HANGING_LIGHTS04",
	"HANGING_LIGHTS05", "HANGING_LIGHTS06", "HANGING_LIGHTS07", "HANGING_LIGHTS08", "HANGING_TOOLS",
	"HARLEY_FOR_RENT", "HARP_PAINTING", "HBHG_BOOK", "HEARTH", "HERM_SYMBOLS", "HERM_SYMBOLS_ON_ROBES",
	"HEXAGRAM_ENTRY", "HEXAGRAM_NW_ARM_ON_MAP", "HEXAGRAM_ON_MAP", "HEXAGRAM_SE_ARM_ON_MAP",
	"HHOLY_BLOOD_BOOK", "HIDE_TREE", "HIDING_STONE", "HIGH_WINDOWS", "HILL_BY_MUD", "HINT", "HISTORY_BOARD",
	"HOLE", "HOLE_IN_SHED", "HOLY_BLOOD_BOOK", "HOLY_GRAIL", "HOSE", "HOSE_AND_SPRAY_GUN", "HOTEL",
	"HOTEL_DOOR", "HOTEL_STATIONARY", "HOURS_SIGN", "HOUSE", "HOUSE_DOOR", "HOUSE_WINDOW", "HOWARDS_BALCONY",
	"HOWARDS_DOOR", "HOWARDS_FINGERPRINT", "HOWARDS_LICENSE", "I_AM_WORDS", "I_AM_WORDS_CU",
	"IDENTIFY_BODY_WORDS", "IDENTIFY_MIND_WORDS", "IICHRONICLES3_ENTRY", "ILLEGIBLE_GRAVES", "IMMORTAL_1",
	"IMMORTAL_2", "IMMORTAL_3", "IMMORTAL_4", "IMMORTAL_5", "IMMORTALS_BOOK_CU", "IMPRESS_PAINTING",
	"INFO_TABLE", "INNER_CIRCLE", "ITEMS_IN_ROOM", "JEAN", "JESUS_PICTURE", "JEWISH_GRAVES", "JOSEPH_STATUE",
	"JUICE_NOZZLES", "JUNK", "KEY_HOLE", "KEYS_ON_DESK", "KITCHEN_DOOR", "KNEE_INDENTS", "LADY_H_ESTELLE",
	"LADY_H_MOPED", "LADY_H_MOPED_BINCOS", "LADY_H_MOPED_LICENSE", "LADY_HOWARD", "LADY_PAINTING",
	"LADYH_ESTELLE_DOOR", "LADYH_ESTELLE_ON_BIKE", "LAMPS", "LANDSCAPE_PAINTING", "LARGE_COSMETICS_BAG",
	"LARRY", "LARRYS_CLEARING", "LARRYS_FINGERPRINT", "LARRYS_HOUSE", "LARRYS_HOUSE_BACK", "LARRYS_HOUSE_FRONT",
	"LARRYS_HOUSE_LEFT", "LARRYS_HOUSE_RIGHT", "LARRYS_STUDY_WINDOW", "LARRYS_STUDY_WINDOW_HOLE", "LAUNDRY_BIN",
	"LE_BEC_SIGN", "LE_SERPANT_ROUGE", "LEATHER_GLOVE", "LEFT_STAIR_LANDING", "LERMITAGE_SIGN", "LETTER_CBOY",
	"LETTER_FROM_WEN", "LETTER_IN_DESK_INSET", "LETTER_LLAMA", "LETTER_MOM", "LETTER_ON_CASE", "LETTER_ON_DESK",
	"LETTER_SIDNEY_TOS", "LEV_2_WINDOW", "LEV_3_OPEN_WINDOW", "LEV_3_WINDOW", "LIBRARY_DOOR", "LIBRARY_STAIRS",
	"LIGHT_PYRAMID", "LIGHT_SWITCH", "LINEN_CLOTH", "LINEN_CLOTH_CU", "LINEN_OUTFIT_IN_SACK", "LLAMA_PHOTO",
	"LOG", "LONE_DANCER_PAINTING", "LOOKOUT_POST", "LOST_AND_FOUND", "LOST_FOUND_SIGN", "LOVESEAT",
	"LOW_WINDOWS", "LOWER_WALL", "LRG_GARAGE_DOORS", "LRGHOUSE", "LRGHOUSE_DOOR", "LRGHOUSE_WINDOW", "LSR",
	"LSR_AQUARIUS", "LSR_ARIES", "LSR_CANCER", "LSR_CAPRICORN", "LSR_ENVELOPE_INV", "LSR_GEMINI", "LSR_LEO",
	"LSR_LIBRA", "LSR_OPHIUCHUS", "LSR_PISCES", "LSR_SAGITTARIUS", "LSR_SCORPIO", "LSR_TAURUS", "LSR_VIRGO",
	"LUGGAGE", "MACDOUGALL", "MACHINE", "MADELINE", "MAGAZINE", "MAGAZINES", "MAGI_ENTRY", "MAID",
	"MAID_OUTFIT", "MAIL_NEW_CBOY", "MAIL_NEW_LLAMA", "MAIL_NEW_MOM", "MAIL_NEW_SIDNEY_SYM",
	"MAIL_NEW_SIDNEY_TOS", "MAIL_OLD_ENTRIES", "MAIN_ANALYZE", "MAIN_EMAIL", "MAIN_EXIT", "MAIN_HOUSE",
	"MAIN_MAKE_ID", "MAIN_PART_OF_CEMETARY", "MAIN_PART_OF_SCREEN", "MAIN_SEARCH", "MAIN_SUSPECTS",
	"MAIN_TRANSLATE", "MAKE_ID_MAIN", "MALLORY", "MANUSCRIPT_IN_HOLE", "MAP", "MAP_IN_CLOSET", "MAP_OF_AREA",
	"MAP_SPOT_IN_CLOSET", "MARCIE", "MARIE_GRAVESITE", "MARIE_HEART", "MARKED_SPOT", "MARY_ALTAR_BAS",
	"MASKING_TAPE", "MAZE", "MECHANICS", "MESMI", "MICHEL_PAINTING", "MIRROR_1", "MIRROR_2", "MIRROR_PLAT_1",
	"MIRROR_PLAT_2", "MIRROR_POINTER", "MON_EYE", "MONSIEUR_BIGOUT", "MONT_POR_CU1_FACE", "MONT_POR_CU2_EYES",
	"MONT_POR_CU3_IMAGE", "MONTREAUX", "MONTREAUX_FINGERPRINT", "MONTREAUX_POR_CU1", "MONTREAUX_POR_CU2",
	"MONTREAUX_POR_CU3", "MONTREAUX_POR_CU4", "MONTREAUX_PORTRAIT", "MONTREAUX_PTG_FACE", "MOP_AND_BUCKET",
	"MOPED_HOURS_SIGN", "MOPED_KEYS", "MOPED_RENTAL_SIGN", "MOPED_SHOP_DOOR", "MOPED_SIGN_RC1", "MOPED_TRACKS",
	"MOPEDS_FOR_RENT", "MOSELY", "MOSELY_BRIEFCASE_INSET", "MOSELY_DISGUISE", "MOSELY_LICENSE_PLATE",
	"MOSELY_ON_BIKE", "MOSELY_SHOES", "MOSELYS_DOOR", "MOSELYS_HOLE", "MOSELYS_LICENSE", "MOSELYS_MOPED",
	"MOSELYS_MOPED_LICENSE", "MOSELYS_NEWSPAPER", "MOSELYS_PASSPORT", "MOSELYS_PASSPORT_MARKED", "MOSELYS_PRINT",
	"MOSELYS_ROOM_KEY", "MOUND_OF_DIRT", "MOUNT_BEATITUDE_FRESCO", "MOUNT_CARDOU", "MOUNTAIN_SYMBOL_AT_CENTER",
	"MOUNTAIN_SYMBOL_AT_STATION", "MOVIE", "MS3I_PANEL1", "MS3I_PANEL10", "MS3I_PANEL11", "MS3I_PANEL12",
	"MS3I_PANEL13", "MS3I_PANEL14", "MS3I_PANEL15", "MS3I_PANEL16", "MS3I_PANEL17", "MS3I_PANEL18",
	"MS3I_PANEL19", "MS3I_PANEL2", "MS3I_PANEL20", "MS3I_PANEL3", "MS3I_PANEL4", "MS3I_PANEL5", "MS3I_PANEL6",
	"MS3I_PANEL7", "MS3I_PANEL8", "MS3I_PANEL9", "MT_CARDOU", "MT_CARDOU_IN_VIEW", "MT_CARDOU_SIGN", "MUD",
	"MUSEUM", "MUSEUM_DOOR", "MUSEUM_DOOR_ENVELOPE", "MUSEUM_HOURS_SIGN", "MUSEUM_NAME_SIGN", "MUSEUM_STEPS",
	"NAPKIN", "NEAR_WATER", "NICHES", "NICHES01", "NICHES02", "NICHES03", "NIGHTSTAND", "NO_VACANCIES_SIGN",
	"NORTH_EXIT_DOOR", "NOTE_IN_SAND", "NOTE_ON_FENCE", "NOTEPAD", "NOTES", "NUDE_PAINTING", "OFFICE_DOOR",
	"OFFICE_WINDOW", "OIL_SPIGOT", "OIL_VASE", "OLD_LADY", "OLD_MOPED_FOR_RENT", "OPEN_BOOK_ON_DESK",
	"OPEN_CURTAIN", "ORANGE_ROCK", "OSIRIS_ENTRY", "OTHER_IN_TRUNK", "OTHER_OUTFIT_IN_SACK", "OTHER_POSTCARDS",
	"OTR_BOOKS", "OTR_BUILDINGS", "OTR_DOORS", "OTR_LATIN_WORDS", "OTR_MOPEDS_FOR_RENT", "OTR_PHONE_1",
	"OTR_PHONE_2", "OTR_REAR_WINDOW", "OTR_STAINED_GLASS", "OUTTER_CIRCLE", "OVEN_DOORS", "PAINTING",
	"PAINTING1", "PAINTING2", "PAINTING_1", "PAINTING_2", "PAINTING_3", "PAINTING_4", "PAINTING_5",
	"PAINTING_6", "PAINTING_7", "PAINTING_PLACARD", "PAINTING_PLACARD_CU", "PAINTING_POSTCARD", "PAINTINGS",
	"PAMP_CU_FLOOR", "PAMP_CU_GENERAL", "PAMP_CU_MAG_STATUE", "PAMP_CU_SUNRISE", "PAMPHLET", "PANORAMA",
	"PANTS_IN_SUITCASE", "PARCHMENT_1", "PARCHMENT_2", "PARCHMENTS", "PARCHMENTS_SPOT_IN_FOLDER",
	"PARKING_SIGN", "PARTIAL_BRIDGE", "PARTIALLY_DUG_HOLE", "PATH", "PATH_DOORWAY_1", "PATH_DOORWAY_2",
	"PATH_UP_CARDOU", "PATTERN_UNDER_STAIRS", "PENDULUM", "PHONE", "PHONE_RM_DOOR", "PILE_OF_LAUNDRY",
	"PILE_OF_ROCK", "PILLARS", "PILLOW_ON_BED", "PLAIN_CLOTHES_IN_CLOSET", "PLANETS_PAINTING", "PLANT",
	"PLANT1", "PLASTIC_BAG_IN_HOLE", "PLATFORM", "PLATFORM_DOORS", "POEM", "POEM_CU", "POEM_ON_TABLE",
	"POP_BOTTLE", "POSTCARD", "POSTCARD_MONEY_SIGN", "POSTCARD_RACK", "POT_RACK", "POUSSIN_BIO",
	"POUSSIN_CATALOGUE", "POUSSIN_POSTCARD", "POUSSIN_SIGN", "POUSSIN_TOMB_IN_VIEW", "PREPARATION_H_TUBE",
	"PRESS_CRUSHER", "PRESS_STAIRS", "PRIEST_COLLAR_IN_SUITCASE", "PRINCE_JAMES", "PRINCE_JAMES_CAR",
	"PRINCE_JAMES_CARD", "PRIV_PROP_SIGN", "PRIVATE_PROPERTY_SIGN", "PULLEY_GE", "PULLEY_WB", "PYRAMID_EYE",
	"PYTHAGORAS_ENCYCLO", "QUATERNITY_ENCYCL", "R21_PLATE", "R23_PLATE", "R25_PLATE", "R25_ROOM_KEY",
	"R25_ROOM_KEY_GRACE", "R27_PLATE", "R29_PLATE", "R31_PLATE", "R33_PLATE", "RA_ENCYCLO", "RADIO",
	"RADIO_HINT", "RAIL", "RAMP", "RAZOR", "RC2_DOORS", "RED_ROBES_IN_WARD", "REDHEAD_PAINTING", "REGISTER",
	"REGISTER_CU", "REGISTER_ENTRY", "REGISTER_PEN", "RESERVATION_INSET", "RESERVATION_SHEET", "RESET",
	"RIGHT_STAIR_LANDING", "RLC_BUILDINGS", "RLC_IN_PAN", "RM33_BUZZER", "ROAD", "ROAD_EXIT",
	"ROAD_SCENE_PAINTING", "ROAD_VIEW", "ROCK", "ROCK_PAINTING", "ROCKS", "ROOF_FROM_BALCONIES",
	"ROOF_FROM_GABE_WIN", "ROOF_LIP", "ROOM_SERVICE_CU", "ROOM_SERVICE_LIST", "ROQUE_NEGRE", "ROQUE_NEGRE_SIGN",
	"ROUND_PORTRAIT", "ROWING_PAINTING", "RUCKSACK", "RUCKSACK_INSET", "RUINS", "RUINS_SIGN", "RUINS_WALLS",
	"S_AND_M_INITIALS", "S_PANEL_1", "S_PANEL_10", "S_PANEL_2", "S_PANEL_3", "S_PANEL_4", "S_PANEL_5",
	"S_PANEL_6", "S_PANEL_7", "S_PANEL_8", "S_PANEL_9", "SACRED_HEART_WINDOWS", "SAILBOAT_PAINTING",
	"SALAMANDER_FIGURE", "SAN_GREAL_WORDS", "SARCOPHAGUS", "SAUNIERE_BOARD", "SAUNIERE_PORTRAIT", "SCALE",
	"SCALE_EGG", "SCALE_FOR", "SCALE_INF", "SCALE_ON_TABLE", "SCALE_POM", "SCALE_PYR", "SCALE_ZIG", "SCANNER",
	"SCENE", "SCHEDULE_BOARD", "SEA_PAINTING", "SEAL_ENCYCLOPEDIA", "SEARCH", "SEARCH_AENTRY_ENCYCLO",
	"SEARCH_ARCHIVES", "SEARCH_GENTRY_ENCYCLOPEDIA", "SEARCH_GENTRY_WOLFENBACH", "SEARCH_HLINK_BATHORY",
	"SEARCH_HLINK_BLOOD_CULTS", "SEARCH_HLINK_BLOOD_SYMPATHY", "SEARCH_HLINK_DUALITY",
	"SEARCH_HLINK_HOMUNCULUS", "SEARCH_HLINK_SUCCUBI", "SEARCH_HLINK_TREEKNOW", "SEARCH_HLINK_WAND_JEW",
	"SEARCH_VENTRY_DRACULA", "SEARCH_VENTRY_ENCYCLOP", "SEARCH_VENTRY_JOURNAL", "SEARCH_VENTRY_TREATISE",
	"SEARCH_WEB", "SERRAS_SYMBOL_MAIL", "SERRAS_TOWER_IN_VIEW", "SERRE", "SHAMPOO", "SHAVING_CREAM",
	"SHED_DOOR", "SHEEP_COMMAND", "SHEETS", "SHELF", "SHELVES", "SHOP_OWNER_DOOR", "SHORT_FILING_CABINET",
	"SHOVEL", "SHOWER", "SIDNEY_HINT", "SIGN_POST", "SIMONE", "SINK", "SITTING_AREA", "SKETCHPAD",
	"SKULL_N_BONES", "SKULL_PAINTING", "SKULL_TILES", "SMALL_BLDG_ATTACHED", "SMALL_ROCK",
	"SMALL_TABLE_WITH_LAMP", "SMHOUSE_DOOR", "SMHOUSE_WINDOW", "SOLD_OUT_SIGN", "SOLOMON_ENTRY",
	"SOLOMON_STATUE", "SOUL_ENCYCLOPEDIA", "SOUTH_EXIT_DOOR", "SOUTH_WALL", "SPECIAL_RESERVE", "SPILLED_SAND",
	"SPRAY_BOTTLE", "SPRAY_GUN", "ST_ANTHONY", "ST_ANTHONY_DE_PADOUE", "ST_ANTHONY_FOUR_ANGELS",
	"ST_GEORGE_ENTRY", "ST_GERMAINE", "ST_MAGDALEN_STATUE", "ST_ROCH", "STAINED_GLASS_ROUND", "STAIR_POLE",
	"STAIRCASE", "STAIRS_LEFT", "STAIRS_RIGHT", "STAIRS_TO_PRESS", "STATION", "STATION_DOOR", "STATION_I",
	"STATION_II", "STATION_III", "STATION_IV", "STATION_IX", "STATION_OF_THE_CROSS", "STATION_V", "STATION_VI",
	"STATION_VII", "STATION_VIII", "STATION_X", "STATION_XI", "STATION_XII", "STATION_XIII", "STATION_XIV",
	"STATIONS", "STICK", "STILL_LIFE_PAINTING", "STMICHAEL_ENCYCL", "STONE", "STONE_WALL", "STOOL", "STOOLS",
	"STOVE", "STREAM", "STVINCENTL_ENCYCL", "SUGAR_N_CREAM", "SUITCASE", "SUITCASE_IN_CLOSET", "SUITCASE_INSET",
	"SUITCASE_INSET_MOSELY", "SUITCASES", "SUN_SYMBOL", "SUPPLY_CLOSET_DOOR", "SUPPLY_CLOSET_SIGN",
	"SUSDET_FINGERPRINTS", "SUSDET_VEHICLE_ID", "SUSPECT_DETAIL", "SUSPECT_MAIN", "SWORD", "SWORD_TILES",
	"SYMBOL_ON_TABLE", "SYMBOLS_ON_DOORS", "SYRUP_DRIPPINGS", "SYRUP_PACKAGE", "SYRUP_PACKAGES", "TABLE",
	"TABLE_BY_FAM_PTG", "TABLE_BY_LANE_PTG", "TABLE_BY_UMBRELLA_PTG", "TABLE_IN_MIDDLE",
	"TABLE_SERVICE_ON_BUFFET", "TABLE_VIEW", "TABLES", "TALISMAN", "TALL_FILING_CABINET", "TAP", "TAPE_READER",
	"TAPE_RECORDER", "TAPESTRY1", "TAPS", "TAXI", "TAXI_DRIVER", "TELE_SIGH", "TELE_SIGN", "TELEPHONE_POLES",
	"TEMPLE_DIAGRAM", "TEMPLE_ENCYCLO", "TEMPLE_FILE", "TEMPLE_FLOORPLAN", "TENIERS_BIO", "TENIERS_CATALOGUE",
	"TENIERS_ELDER_BIO", "TENIERS_NO_TEMP", "TENIERS_POSTCARD_NO_TEMP", "TENIERS_POSTCARD_TEMP",
	"TENIERS_TEMP_1", "TENIERS_TEMP_2", "TERRIBILIS_EST", "TICKET_BOOTH", "TICKET_BOOTH_DOOR", "TILES",
	"TIRE_TRACKS", "TIRE_TRACKS_ARM", "TIRE_TRACKS_CS_EXT", "TIRE_TRACKS_LER", "TIRE_TRACKS_LHE", "TIRES",
	"TOILET", "TOILET_PAPER", "TOMB", "TOMB_HILL", "TOOL_BENCH", "TOOL_BOX", "TOOLS", "TOOTHBRUSH",
	"TOOTHBRUSHES", "TOP_OF_WALL", "TOP_WINDOW", "TOUR_MAGDALA", "TOUR_MAGDALA_IN_VIEW", "TOUR_MAGDALA_SIGN",
	"TOUR_MAGDALA_TOWER", "TOWELS", "TOWER", "TOWER_CHAIR", "TOWER_DOOR", "TOWER_ON_SIGN", "TOWER_WALLS",
	"TOWER_WINDOW", "TOWN_DOORS", "TRACKS", "TRAIN_SIGN", "TRANSLATE_ABBETAPE", "TRANSLATE_ARCADIA",
	"TRANSLATE_BUCHTAPE", "TRANSLATE_FROM", "TRANSLATE_PHRASE", "TRANSLATE_SUM", "TRANSLATE_TO",
	"TRANSOM_ON_STUDY_WINDOW", "TRASH_CAN", "TRASH_HEAP", "TRASH_NEAR_BIKES", "TRASH_NEAR_STAIRS",
	"TREAD_PATTERN", "TREE", "TREE_BACK_YARD", "TREE_BY_CAR", "TREE_NEAR_DRIVEWAY", "TREE_NEAR_WELL",
	"TREE_NEAR_WINDOW", "TREERING", "TREES", "TRIANGLE_ON_CHAIR", "TRUNK", "TRUNKS", "TWO_MEN", "TWO_MEN_CAR",
	"TWO_MEN_GRACE", "TWO_MEN_PAINTING", "UNKNOWN_PRINT_1", "UNKNOWN_PRINT_2", "UNKNOWN_PRINT_3",
	"UNKNOWN_PRINT_4", "UNKNOWN_PRINT_5", "UNKNOWN_PRINT_6", "UNKNOWN_PRINT_7", "UNKNOWN_PRINT_8",
	"UNKNOWN_PRINT_9", "VAMPIRE_1", "VAMPIRE_2", "VAMPIRE_TREATISE", "VAN", "VAN_DOOR", "VB_DOOR",
	"VB_WINDOWS_PLAIN", "VEIL", "VENT", "VIEW", "VIEW_C_DE_BLANCH", "VIEW_OF_COUME_SOURDE", "VIEW_OF_LERMITAGE",
	"VIEW_OF_LHOMME_MORE", "VIEW_OF_MOUNT_CARDOU", "VIEW_OF_ORANGE_ROCK", "VIEW_OF_ROADS",
	"VIEW_OF_ROQUE_NEGRE", "VIEW_OF_TOUR_MAGDALA", "VIEW_UP_HILL", "VIEWS_OF_WOODS_SITE", "VILLA_BETHANIA",
	"VILLA_BETHANIA_DOOR", "VILLA_BETHANIA_SIGN", "VINES", "VIRGIN", "VITICULTURE_BOOKS", "VOICEOVER",
	"WALL_NEAR_DINING_ROOM", "WALLET", "WANDERING_JEW", "WARDROBE", "WARDROBE_DOOR", "WARDROBE_INSET",
	"WASTECAN", "WATER_BOTTLE_ON_MOPED", "WATER_GARGOYLE", "WATER_INTERFACE", "WATER_MARKS",
	"WATER_PITCHER_N_GLASSES", "WATER_SPIGOT", "WATER_SYMBOL_AT_CENTER", "WATER_SYMBOL_AT_STATION", "WELL",
	"WILKES", "WILKES_CU", "WILKES_DOOR", "WILKES_FACE_CU", "WILKES_FINGERPRINT",
	"WILKES_FINGERPRINT_LABELED_BUCHELLI", "WILKES_HANDKERCHIEF", "WILKES_INSPECT", "WILKES_LETTER",
	"WILKES_LETTER_CU", "WILKES_LETTER_PUB", "WILKES_LICENSE", "WILKES_LICENSE_PLATE", "WILKES_MACHINE",
	"WILKES_MOPED", "WILKES_MOPED_LICENSE", "WILKES_N_BUCHELLI", "WILKES_N_BUTHANE", "WILKES_PJS_COLLAR_CU",
	"WILKES_PJS_CU", "WILKES_PJS_POCKET_CU", "WILKES_THROAT_CU", "WIND_SYMBOL_AT_CENTER", "WINDOW",
	"WINDOW_COURT", "WINDOW_CURTAINS", "WINDOW_HOLE", "WINDOW_REAR", "WINDOW_SASH", "WINDOW_SEATS",
	"WINDOW_SHADES", "WINDOW_SHADES1", "WINDOW_SHADES2", "WINDOW_SHADES3", "WINDOW_SHADES4", "WINDOWS",
	"WINE_PRESS_FAR", "WINE_SPOT", "WINERACK", "WINERACK01", "WINERACK02", "WINERACK03", "WINERACK04",
	"WINERACK05", "WINERACK06", "WINERACK07", "WINERACK08", "WINERACL", "WIRE_ALARM_INTERFACE", "WISDOM_ENTRY",
	"WOMAN_PAINTING", "WOMAN_UMBRELLA_PAINTING", "WOODEN_BEAMS", "WORDS_ABOVE_DOOR", "WORLDMAP_PAINTING",
	"YELLOW_TILES", "YING_YANG_SYMBOL"
};

static const int kInvItemCount = 142;

static const int kInvItemNouns[kInvItemCount] = {
	0, 5, 11, 102, 119, 123, 124, 126, 137, 138, 169, 171, 172, 173, 176, 184, 193, 196, 243, 244, 245, 246,
	267, 268, 269, 270, 271, 272, 288, 313, 402, 407, 417, 418, 419, 448, 449, 450, 451, 452, 460, 461, 506,
	518, 522, 527, 530, 531, 532, 533, 534, 535, 536, 537, 539, 540, 542, 583, 597, 599, 616, 617, 627, 628,
	629, 635, 636, 637, 638, 639, 668, 679, 713, 718, 756, 765, 775, 781, 790, 798, 804, 808, 809, 811, 818,
	819, 820, 821, 822, 823, 824, 825, 826, 827, 828, 829, 830, 831, 832, 833, 834, 835, 836, 837, 859, 907,
	908, 933, 943, 946, 952, 963, 964, 1029, 1030, 1031, 1033, 1034, 1035, 1071, 1078, 1096, 1131, 1156, 1166,
	1170, 1186, 1187, 1237, 1253, 1254, 1255, 1256, 1257, 1258, 1291, 1310, 1311, 1312, 1314, 1316, 1317
};

static const int kActorCount = 34;

static const int kActorNouns[kActorCount] = {
	0, 2, 79, 101, 165, 179, 211, 234, 349, 403, 416, 507, 508, 519, 525, 529, 645, 659, 666, 735, 729, 754,
	760, 768, 776, 780, 796, 866, 950, 1075, 1174, 1306, 1262, 1263
};

Common::String Gk3Engine::nounToString(int noun) {
	if (noun >= kNounCount)
		return Common::String::format("#%d", noun - kNounCount);

	return Common::String(lookupName(kNounNames, kNounCount, nounToIndex(noun), "nounToString"));
}

bool Gk3Engine::stringToNoun(const char *text, int *noun) {
	*noun = 0;

	if (*text == '#') {
		int32 number;

		if (fromString(text + 1, &number)) {
			*noun = number + kNounCount;
			return true;
		}

		return false;
	}

	if (stringsEqualIgnoreCase(text, kNounNames[0]))
		return true;

	int index = searchSortedStringTable(&kNounNames[1], kNounCount - 1, text, false);
	if (index != -1) {
		*noun = index + 1;
		return true;
	}

	if (stringsEqualIgnoreCase(text, "LADY HOWARD")) {
		*noun = 659;
		return true;
	}

	return false;
}

Common::String Gk3Engine::getInvItemName(int item) {
	int index = invItemToTableIndex(item);
	if (index < 0 || index >= kInvItemCount) {
		warning("Gk3Engine::getInvItemName(): item %d out of range", item);
		return Common::String();
	}

	return nounToString(kInvItemNouns[index]);
}

bool Gk3Engine::findInvItemByName(const char *text, int *item) {
	int noun;

	*item = 0;
	return stringToNoun(text, &noun) && findInvItemByNoun(noun, item);
}

bool Gk3Engine::findInvItemByNoun(int noun, int *item) {
	if (noun == 0) {
		*item = 0;
		return true;
	}

	int index = 0;
	while (index < kInvItemCount && kInvItemNouns[index] != noun)
		index++;

	if (index >= kInvItemCount) {
		*item = 0;
		return false;
	}

	*item = index;
	return true;
}

Common::String Gk3Engine::getActorName(int actor) {
	int index = actorToTableIndex(actor);
	if (index < 0 || index >= kActorCount) {
		warning("Gk3Engine::getActorName(): actor %d out of range", actor);
		return Common::String();
	}

	return nounToString(kActorNouns[index]);
}

int Gk3Engine::getActorNoun(int actor, int *noun) {
	int index = actorToTableIndex(actor);
	if (index < 0 || index >= kActorCount) {
		warning("Gk3Engine::getActorNoun(): actor %d out of range", actor);
		*noun = 0;
		return 0;
	}

	*noun = kActorNouns[index];
	return *noun;
}

bool Gk3Engine::findActorByName(const char *text, int *actor) {
	int noun;

	*actor = 0;
	return stringToNoun(text, &noun) && findActorByNoun(noun, actor);
}

bool Gk3Engine::findActorByNoun(int noun, int *actor) {
	*actor = 0;

	if (noun != 0) {
		int index = 0;
		while (index < kActorCount && kActorNouns[index] != noun)
			index++;

		if (index >= kActorCount) {
			*actor = 0;
			return false;
		}

		*actor = index;
	}

	return true;
}

} // End of namespace Gk3
