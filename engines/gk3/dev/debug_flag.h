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

#ifndef GK3_DEV_DEBUG_FLAG_H
#define GK3_DEV_DEBUG_FLAG_H

namespace Gk3 {

enum DebugFlag {
	kDebugFlagUnknown = -1,
	kDebugFlagCameraFlashlight = 0,
	kDebugFlagCDEnforcer = 1,
	kDebugFlagConsoleAutoHelp = 2,
	kDebugFlagConsoleAutoPopup = 3,
	kDebugFlagDisableActorBlink = 4,
	kDebugFlagDisableBlinkyLights = 5,
	kDebugFlagDisableCaptions = 6,
	kDebugFlagDisableCompressedSaves = 7,
	kDebugFlagDisableDirtyZBuffer = 8,
	kDebugFlagDisableNonBarnResCheck = 9,
	kDebugFlagDisableScreenShotStamp = 10,
	kDebugFlagDisableSheepPreloading = 11,
	kDebugFlagDumpRawSheepOnCompile = 12,
	kDebugFlagEnablePageFileMaps = 13,
	kDebugFlagFakeQA = 14,
	kDebugFlagFastQuitGame = 15,
	kDebugFlagShowCameraBounds = 16,
	kDebugFlagShowDebugToolTips = 17,
	kDebugFlagShowDirtyRects = 18,
	kDebugFlagShowFontDirtyRects = 19,
	kDebugFlagShowHitTests = 20,
	kDebugFlagSkipIntroMovie = 21,
	kDebugFlagSkipTimeblockScreens = 22,
	kDebugFlagTraceCamera = 23,
	kDebugFlagTraceCollision = 24,
	kDebugFlagTraceFrameTicks = 25,
	kDebugFlagTraceLookitFailures = 26,
	kDebugFlagTraceSceneClicks = 27,
	kDebugFlagTraceSheepActivity = 28,
	kDebugFlagTraceSheepOpCodes = 29,
	kDebugFlagTraceSheepStack = 30,
	kDebugFlagTraceSheepStats = 31,
	kDebugFlagTraceSheepSysCalls = 32
};

} // End of namespace Gk3

#endif // GK3_DEV_DEBUG_FLAG_H
