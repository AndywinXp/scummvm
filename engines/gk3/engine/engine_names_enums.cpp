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

#include "gk3/base/string_tokenizer.h"
#include "gk3/gk3.h"

namespace Gk3 {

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

} // End of namespace Gk3
