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

#include "gk3/sheep/sys_exports.h"
#include "gk3/game/generics.h"

namespace Gk3 {

const SysExport SysExports::kCommandRows2[117] = {
	{ 17, "NeedDiscResources", "NeedDiscResources(int discNum)", "Make sure this disc's resources are available.", &Generics::callNeedDiscResources, 0, 0, 0, 1, { 1 } },
	{ 4, "Open", "Open(string filename)", "Open the given file externally. Don't forget the extension!", &Generics::callOpen, 0, 2, 0, 1, { 3 } },
	{ 8, "QuitGame", "QuitApp()", "Quit the game.", &Generics::callQuitGame, 0, 1, 0, 0, {  } },
	{ 13, "RefreshScreen", "RefreshScreen()", "Force a repaint of the screen.", &Generics::callRefreshScreen, 0, 1, 0, 0, {  } },
	{ 11, "RescanPaths", "RescanPaths()", "Force a rescan of file paths. Dumps the indexes and file map and will start over.", &Generics::callRescanPaths, 0, 2, 0, 0, {  } },
	{ 10, "RestartGK3", "RestartGK3()", "Restart GK3 with current Registry settings.", &Generics::callRestartGK3, 0, 1, 0, 0, {  } },
	{ 8, "SaveGame", "SaveGame(string fileName, string description)", "Save the current game state with the given description in the given file. File will be overwritten. Save game stored in binary when in production modes and in text in development modes.", &Generics::callSaveGame, 0, 1, 0, 2, { 3, 3 } },
	{ 14, "SaveGameBinary", "SaveGameBinary(string fileName, string description)", "Save the current game state with the given description in the given file. File will be overwritten. Save game forced to binary mode.", &Generics::callSaveGameBinary, 0, 1, 0, 2, { 3, 3 } },
	{ 12, "SaveGameText", "SaveGameText(string fileName)", "Save the current game state with the given description in the given file. File will be overwritten. Save game forced to text mode.", &Generics::callSaveGameText, 0, 1, 0, 2, { 3, 3 } },
	{ 10, "ScreenShot", "ScreenShot()", "Take a screenshot and put it in the current directory as 'screenshotx.bmp', where x is a number.", &Generics::callScreenShot, 0, 0, 0, 0, {  } },
	{ 15, "ScreenShotFront", "ScreenShotFront()", "Take a screenshot of the front buffer and put it in the current directory as 'screenshotx.bmp', where x is a number.", &Generics::callScreenShotFront, 0, 0, 0, 0, {  } },
	{ 16, "ScreenShotFrontX", "ScreenShotFrontX(string filename)", "Take a screenshot of the front buffer and put it in the current directory as 'filename'. If 'filename' contains path information then the file is put there instead.", &Generics::callScreenShotFrontX, 0, 2, 0, 1, { 3 } },
	{ 11, "ScreenShotX", "ScreenShotX(string filename)", "Take a screenshot and put it in the current directory as 'filename'. If 'filename' contains path information then the file is put there instead.", &Generics::callScreenShotX, 0, 2, 0, 1, { 3 } },
	{ 10, "ShowBinocs", "ShowBinocs()", "Show the binoculars interface.", &Generics::callShowBinocs, 0, 0, 0, 0, {  } },
	{ 14, "ShowDeathLayer", "ShowDeathLayer()", "Show the death layer with buttons", &Generics::callShowDeathLayer, 0, 0, 0, 0, {  } },
	{ 20, "ShowDrivingInterface", "ShowDrivingInterface()", "Show the driving interface. This will only be used from moped sheep code.", &Generics::callShowDrivingInterface, 0, 0, 0, 0, {  } },
	{ 24, "ShowFingerprintInterface", "ShowFingerprintInterface(string nounName)", "Show the fingerprint interface. This will only be used from fingerprint kit sheep code.  The parameter determines which object is being dusted for prints.", &Generics::sheepCallShowFingerprintInterface, 0, 0, 0, 1, { 3 } },
	{ 10, "ShowSidney", "ShowSidney()", "Show the Sidney interface.", &Generics::callShowSidney, 0, 0, 0, 0, {  } },
	{ 9, "StartGame", "StartGame()", "Start the game. Really only useful from the title screen - same as hitting \"Play\".", &Generics::callStartGame, 0, 1, 0, 0, {  } },
	{ 11, "TitleScreen", "TitleScreen()", "Go to the title screen.", &Generics::callTitleScreen, 0, 0, 0, 0, {  } },
	{ 14, "FinishedScreen", "FinishedScreen()", "Go to the game complete screen.", &Generics::callFinishedScreen, 0, 0, 0, 0, {  } },
	{ 13, "VerifyActions", "VerifyActions()", "Verify via preloading all the currently available actions. This will report all missing/misplaced resources.", &Generics::callVerifyActions, 0, 2, 0, 0, {  } },
	{ 11, "VerifyBarns", "VerifyBarns()", "Verify the integrity of all available barns. Best to run this only with local barns - will not check barns on other CD's.", &Generics::callVerifyBarns, 0, 2, 0, 0, {  } },
	{ 14, "VerifySaveGame", "VerifySaveGame(string fileName)", "Verify the integrity of a save game file. Dump any errors that result. This function only checks format, not versions.", &Generics::callVerifySaveGame, 0, 2, 0, 1, { 3 } },
	{ 24, "CameraBoundaryBlockModel", "CameraBoundaryBlockModel(string modelName)", "Add a new model to the list of camera boundary models. The camera will no longer be able to fly through that area.", &Generics::callCameraBoundaryBlockModel, 0, 0, 0, 1, { 3 } },
	{ 26, "CameraBoundaryUnblockModel", "CameraBoundaryUnblockModel(string modelName)", "Undo a block done by 'CameraBoundaryBlockModel()'.", &Generics::callCameraBoundaryUnblockModel, 0, 0, 0, 1, { 3 } },
	{ 21, "ClearForcedCameraCuts", "ClearForcedCameraCuts()", "Sets forced camera cut flag to false.", &Generics::callClearForcedCameraCuts, 0, 0, 0, 0, {  } },
	{ 16, "CutToCameraAngle", "CutToCameraAngle(string cameraName)", "Cut to a camera angle. The name must be a label from the current SIF.", &Generics::callCutToCameraAngle, 0, 0, 0, 1, { 3 } },
	{ 17, "CutToCameraAngleX", "CutToCameraAngleX(float horizAngle, float vertAngle, float x, float y, float z)", "Cut to a hard coded camera angle. Do NOT use this in script code - it is only meant for development.", &Generics::callCutToCameraAngleX, 0, 1, 0, 5, { 2, 2, 2, 2, 2 } },
	{ 14, "DefaultInspect", "DefaultInspect(string noun)", "Sets the camera to the default inspect camera angle for the noun. Glides it there so note that this function is waitable.", &Generics::callDefaultInspect, 1, 0, 0, 1, { 3 } },
	{ 23, "DisableCameraBoundaries", "DisableCameraBoundaries()", "Turn off camera boundaries. Sorta like idnoclip in doom. Only affects the camera, not the ego.", &Generics::callDisableCameraBoundaries, 0, 0, 0, 0, {  } },
	{ 22, "InspectModelUsingAngle", "InspectModelUsingAngle(string modelName, string cameraName)", "Inspect the given model (by Noun), using the given camera angle. For use in all cases where the default Inspect behavior of the camera is being overridden by script.", &Generics::callInspectModelUsingAngle, 0, 0, 0, 2, { 3, 3 } },
	{ 10, "DumpCamera", "DumpCamera()", "Dump the info for the current scene camera to the 'Dump' stream.", &Generics::callDumpCamera, 0, 2, 0, 0, {  } },
	{ 16, "DumpCameraAngles", "DumpCameraAngles()", "Dump the names and coordinates of all the available camera angles in the game to the 'Dump' stream. Camera angles are generally defined in SIFs.", &Generics::callDumpCameraAngles, 0, 2, 0, 0, {  } },
	{ 22, "EnableCameraBoundaries", "EnableCameraBoundaries()", "Turn on camera boundaries. Only affects the camera, not the ego.", &Generics::callEnableCameraBoundaries, 0, 0, 0, 0, {  } },
	{ 21, "ForceCutToCameraAngle", "ForceCutToCameraAngle(string cameraName)", "Cut to a camera angle. The name must be a label from the current SIF. This will cut no matter what the user settingsare.", &Generics::callForceCutToCameraAngle, 0, 0, 0, 1, { 3 } },
	{ 19, "GetCameraAngleCount", "int GetCameraAngleCount()", "Get the number of currently available camera angles.", &Generics::callGetCameraAngleCount, 0, 2, 1, 0, {  } },
	{ 18, "SetCameraAngleType", "SetCameraAngleType(string cameraName, string type)", "Sets the given camera to the specified type. NOTE: Room cameraschanged using this will NOT appear in the RCBar Camera anglesuntil they have been set back to the Room type.", &Generics::callSetCameraAngleType, 0, 0, 0, 2, { 3, 3 } },
	{ 17, "GetCameraClipBack", "float GetCameraClipBack()", "Returns the camera's current back clipping plane distance.", &Generics::callGetCameraClipBack, 0, 0, 2, 0, {  } },
	{ 18, "GetCameraClipFront", "float GetCameraClipFront()", "Returns the camera's current front clipping plane distance.", &Generics::callGetCameraClipFront, 0, 0, 2, 0, {  } },
	{ 12, "GetCameraFOV", "float GetCameraFOV()", "Returns the camera's current field-of-view setting. Angle is in degrees.", &Generics::callGetCameraFOV, 0, 0, 2, 0, {  } },
	{ 21, "GetIndexedCameraAngle", "string GetIndexedCameraAngle(int index)", "Gets a camera angle by index. Camera angles are alphabetically ordered.", &Generics::callGetIndexedCameraAngle, 0, 2, 3, 1, { 1 } },
	{ 18, "GlideToCameraAngle", "GlideToCameraAngle(string cameraName)", "Smoothly glide to a camera angle. The name must be a label from the current SIF. If gliding is turned off in user options then this will just cut or skip.", &Generics::callGlideToCameraAngle, 1, 0, 0, 1, { 3 } },
	{ 19, "GlideToCameraAngleX", "GlideToCameraAngleX(string cameraName, float numSteps)", "Glide to a camera angle using the specified number of steps to the target. The name must be a label from the current SIF. If gliding is turned off in user options then this will just cut or skip.", &Generics::callGlideToCameraAngleX, 1, 0, 0, 2, { 3, 2 } },
	{ 13, "InspectObject", "InspectObject()", "Glide to an inspect camera for the current object. If gliding is turned off in user options then this will just cut or skip.", &Generics::callInspectObject, 1, 0, 0, 0, {  } },
	{ 20, "IsCameraGlideEnabled", "int IsCameraGlideEnabled()", "Returns whether or not camera glide is enabled (1 if yes, 0 if no).", &Generics::callIsCameraGlideEnabled, 4, 0, 1, 0, {  } },
	{ 17, "SetCameraClipBack", "SetCameraClipBack(float distance)", "Sets the camera's current back clipping plane distance.", &Generics::callSetCameraClipBack, 0, 0, 0, 1, { 2 } },
	{ 18, "SetCameraClipFront", "SetCameraClipFront(float distance)", "Sets the camera's current front clipping plane distance.", &Generics::callSetCameraClipFront, 0, 0, 0, 1, { 2 } },
	{ 12, "SetCameraFOV", "SetCameraFOV(float fieldOfView)", "Sets the camera's current field-of-view. Use something like 45 or 60 for good results. Angle is in degrees.", &Generics::callSetCameraFOV, 0, 0, 0, 1, { 2 } },
	{ 14, "SetCameraGlide", "SetCameraGlide(int glide)", "Sets whether or not the camera can glide (smooth motion) from point to point. Glide is a boolean value: 1 or 0.", &Generics::callSetCameraGlide, 0, 0, 0, 1, { 1 } },
	{ 26, "ClearDefaultDialogueCamera", "ClearDefaultDialogueCamera()", "Clears the default dialogue camera (the camera to use if the player disables Cinematic mode during the current conversation.", &Generics::callClearDefaultDialogueCamera, 0, 0, 0, 0, {  } },
	{ 20, "ClearDialogueCameras", "ClearDialogueCameras()", "Clears the dialogue cameras set for use from the non-Cinematic Dialogue Camera button on the RCBar.", &Generics::callClearDialogueCameras, 0, 0, 0, 0, {  } },
	{ 24, "SetDefaultDialogueCamera", "SetDefaultDialogueCamera(string cameraName)", "Sets the default dialogue camera (the camera to use if the player disables Cinematic mode during the current conversation.", &Generics::callSetDefaultDialogueCamera, 0, 0, 0, 1, { 3 } },
	{ 18, "SetDialogueCameras", "SetDialogueCameras(string cameraNames)", "Sets the dialogue cameras for non-Cinematic mode. Up to six cameras may be specified, using comma delimiters. They must be cleared via ClearDialogueCameras() to deactivate the Dialogue Camera button on the RCBar.", &Generics::callSetDialogueCameras, 0, 0, 0, 1, { 3 } },
	{ 19, "SetForcedCameraCuts", "SetForcedCameraCuts(int flag)", "Sets whether or not subsequent camera cuts are to be forced. Flag is a boolean value: 1 or 0.", &Generics::callSetForcedCameraCuts, 0, 0, 0, 1, { 1 } },
	{ 9, "UnInspect", "UnInspect()", "Glide to the camera used before inspecting the current object. If gliding is turned off in user options then this will just cut or skip.", &Generics::callUnInspect, 1, 0, 0, 0, {  } },
	{ 22, "CreateCameraAngleGizmo", "string CreateCameraAngleGizmo()", "Create a new camera angle copied from the current camera. Returns its name.", &Generics::callCreateCameraAngleGizmo, 0, 2, 3, 0, {  } },
	{ 23, "CreateCameraAngleGizmoX", "string CreateCameraAngleGizmoX(float horizAngle, float vertAngle, float x, float y, float z)", "Create a new camera angle with the given SIF-like parameters. Returns its name.", &Generics::callCreateCameraAngleGizmoX, 0, 2, 3, 5, { 2, 2, 2, 2, 2 } },
	{ 19, "CreatePositionGizmo", "string CreatePositionGizmo()", "Create a new position gizmo right beneath the current camera. Returns its name.", &Generics::callCreatePositionGizmo, 0, 2, 3, 0, {  } },
	{ 20, "CreatePositionGizmoX", "string CreatePositionGizmoX(float heading, float x, float z)", "Create a new position gizmo with the given SIF-like parameters. Returns its name.", &Generics::callCreatePositionGizmoX, 0, 2, 3, 3, { 2, 2, 2 } },
	{ 20, "HideCameraAngleGizmo", "HideCameraAngleGizmo(string cameraName)", "Hide the camera angle gizmo.", &Generics::callHideCameraAngleGizmo, 0, 2, 0, 1, { 3 } },
	{ 16, "HideConstruction", "HideConstruction()", "Hide construction mode. Only works in a scene.", &Generics::callHideConstruction, 0, 2, 0, 0, {  } },
	{ 17, "HidePositionGizmo", "HidePositionGizmo(string positionName)", "Hide a position gizmo.", &Generics::callHidePositionGizmo, 0, 2, 0, 1, { 3 } },
	{ 23, "HideWalkerBoundaryGizmo", "HideWalkerBoundaryGizmo()", "Hide the walker boundaries as a gizmo.", &Generics::callHideWalkerBoundaryGizmo, 0, 2, 0, 0, {  } },
	{ 16, "SetSceneViewport", "SetSceneViewport(int xPercent, int yPercent, int widthPercent, int heightPercent)", "Set the scene viewport size to the given coordinates, where the location and size of the viewport is specified in percentages of overall screen size.", &Generics::callSetSceneViewport, 0, 2, 0, 4, { 1, 1, 1, 1 } },
	{ 20, "ShowCameraAngleGizmo", "ShowCameraAngleGizmo(string cameraName)", "Show a camera angle gizmo.", &Generics::callShowCameraAngleGizmo, 0, 2, 0, 1, { 3 } },
	{ 16, "ShowConstruction", "ShowConstruction()", "Show construction mode. Only works in a scene.", &Generics::callShowConstruction, 0, 2, 0, 0, {  } },
	{ 17, "ShowPositionGizmo", "ShowPositionGizmo(string positionName)", "Show a position gizmo.", &Generics::callShowPositionGizmo, 0, 2, 0, 1, { 3 } },
	{ 23, "ShowWalkerBoundaryGizmo", "ShowWalkerBoundaryGizmo()", "Show the walker boundaries as a gizmo.", &Generics::callShowWalkerBoundaryGizmo, 0, 2, 0, 0, {  } },
	{ 22, "TextInspectCameraGizmo", "TextInspectCameraGizmo(string cameraName)", "Inspect the given camera angle gizmo as text.", &Generics::callTextInspectCameraGizmo, 0, 2, 0, 1, { 3 } },
	{ 23, "TextInspectCameraGizmoX", "TextInspectCameraGizmoX(string cameraName, int xPercent, int yPercent, int fontSize)", "Inspect the given camera gizmo as text, where the location of the inspection window is specified in percentages of overall screen size and the fontSize is from 0 to 2, smallest to largest.", &Generics::callTextInspectCameraGizmoX, 0, 2, 0, 4, { 3, 1, 1, 1 } },
	{ 24, "TextInspectPositionGizmo", "TextInspectPositionGizmo(string positionName)", "Inspect the given position gizmo as text.", &Generics::callTextInspectPositionGizmo, 0, 2, 0, 1, { 3 } },
	{ 25, "TextInspectPositionGizmoX", "TextInspectPositionGizmoX(string positionName, int xPercent, int yPercent, int fontSize)", "Inspect the given position gizmo as text, where the location of the inspection window is specified in percentages of overall screen size and the fontSize is from 0 to 2, smallest to largest.", &Generics::callTextInspectPositionGizmoX, 0, 2, 0, 4, { 3, 1, 1, 1 } },
	{ 26, "ViewportInspectCameraGizmo", "ViewportInspectCameraGizmo(string cameraName)", "Inspect the given camera angle gizmo in a viewport", &Generics::callViewportInspectCameraGizmo, 0, 2, 0, 1, { 3 } },
	{ 27, "ViewportInspectCameraGizmoX", "ViewportInspectCameraGizmoX(string cameraName, int xPercent, int yPercent, int widthPercent, int heightPercent)", "Inspect the given camera angle gizmo in a viewport, where the location and size of the viewport is specified in percentages of overall screen size.", &Generics::callViewportInspectCameraGizmoX, 0, 2, 0, 5, { 3, 1, 1, 1, 1 } },
	{ 11, "AddTemplate", "AddTemplate(string template, string expandedText, int removeTemplate)", "Create a Sheep template for the console. The 'template' can be any combination of letters, numbers, or the underscore. The 'expandedText' parameter is any string. This new template be executed by hitting the space bar after typing in the template name. If 'removeTemplate' is true then the template name will be removed from the command line before the text is expanded. The new text is inserted using 'InsertConsole()', so be sure to see the help on that command for more information (especially concerning the ampersand (&) character).", &Generics::callAddTemplate, 0, 2, 0, 3, { 3, 3, 1 } },
	{ 5, "Alias", "Alias(string alias, string sheepCommand)", "Create a Sheep alias for the console. The 'alias' can be any string. The 'sheepCommand' parameter is any set of valid Sheep statements (separated by semicolons of course). Remember to prefix any quote characters in the command with a backslash (RTFM on escape characters in strings).", &Generics::callAlias, 0, 2, 0, 2, { 3, 3 } },
	{ 12, "BindDebugKey", "BindDebugKey(string keyName, string sheepCommand)", "Bind a Sheep command to a debug key. The 'keyName' must be a letter, number, space, or symbol (except the tilde key that brings down the console). It can also be a system key. See the Sheep reference manual for what the system key strings are. The 'sheepCommand' parameter is any set of valid Sheep statements (separated by semicolons of course). Remember to prefix any quote characters in the command with a backslash (RTFM on escape characters in strings).", &Generics::callBindDebugKey, 0, 2, 0, 2, { 3, 3 } },
	{ 4, "Blit", "Blit(string bitmap, int x, int y, int func, float src, float dst)", "Blit the given bitmap into the screen at x and y and then draw it there with the given blit fx.", &Generics::callBlit, 0, 2, 0, 6, { 3, 1, 1, 1, 2, 2 } },
	{ 12, "ClearConsole", "ClearConsole()", "Clear the console command line.", &Generics::callClearConsole, 0, 2, 0, 0, {  } },
	{ 18, "ClearConsoleBuffer", "ClearConsoleBuffer()", "Clear the console scrollback buffer.", &Generics::callClearConsoleBuffer, 0, 2, 0, 0, {  } },
	{ 14, "ClearDebugFlag", "ClearDebugFlag(string flagName)", "Clear a debug flag (set it to 0).", &Generics::callClearDebugFlag, 0, 0, 0, 1, { 3 } },
	{ 12, "CloseConsole", "CloseConsole()", "Close the console if it is open.", &Generics::callCloseConsole, 0, 2, 0, 0, {  } },
	{ 17, "DumpActionManager", "DumpActionManager()", "Dump the current state of the Action Manager to the 'dump stream.", &Generics::callDumpActionManager, 0, 2, 0, 0, {  } },
	{ 14, "DumpDebugFlags", "DumpDebugFlags()", "Dump the names and values of all the debug flags in the game to the 'Dump' stream.", &Generics::callDumpDebugFlags, 0, 2, 0, 0, {  } },
	{ 8, "DumpFile", "DumpFile(string fileName)", "Dump the given file to the 'dump' stream.", &Generics::callDumpFile, 0, 2, 0, 1, { 3 } },
	{ 11, "DumpFileMgr", "DumpFileMgr()", "Dump the file manager.", &Generics::callDumpFileMgr, 0, 2, 0, 0, {  } },
	{ 18, "DumpFileSysTracker", "DumpFileSysTracker()", "Dump all files being tracked in the DbgFileSysTracker.", &Generics::callDumpFileSysTracker, 0, 2, 0, 0, {  } },
	{ 13, "DumpRttiClass", "DumpRttiClass(string className)", "Dump info about instances of the given class.", &Generics::callDumpRttiClass, 0, 2, 0, 1, { 3 } },
	{ 16, "DumpRttiInstance", "DumpRttiInstance(string className, int instanceID)", "Dump a particular instance.", &Generics::callDumpRttiInstance, 0, 2, 0, 2, { 3, 1 } },
	{ 12, "DumpUIStates", "DumpUIStates()", "Dump the current User Inteface state (flags) to the 'dump stream.", &Generics::callDumpUIStates, 0, 2, 0, 0, {  } },
	{ 15, "SetMemoryLimits", "SetMemoryLimits(int BytesPhysicalMemory, int SurfacePercent, int SoftwareCachePercent)", "Set the memory limits of the system.\nSurface memory = BytesPhysicalMemory * SurfacePercent / 100\nSoftware cache memory = BytesPhysicalMemory * SoftwareCachePercent / 100\nApplication Memory = BytesPhysicalMemory - Surface memory - Software cache memory", &Generics::sheepCallSetMemoryLimits, 0, 0, 0, 3, { 1, 1, 1 } },
	{ 24, "DumpLoadedSurfaceObjects", "DumpLoadedSurfaceObjects()", "Dump all GSurface objects that are loaded", &Generics::sheepCallDumpLoadedSurfaceObjects, 0, 0, 0, 0, {  } },
	{ 15, "DumpPathFileMap", "DumpPathFileMap()", "Dump the contents of the path file map to the 'dump' stream.", &Generics::callDumpPathFileMap, 0, 2, 0, 0, {  } },
	{ 13, "DumpUsedPaths", "DumpUsedPaths()", "Dump the path file map's used paths to the 'dump' stream.", &Generics::callDumpUsedPaths, 0, 2, 0, 0, {  } },
	{ 13, "DumpUsedFiles", "DumpUsedFiles()", "Dump the path file map's used files to the 'dump' stream.", &Generics::callDumpUsedFiles, 0, 2, 0, 0, {  } },
	{ 12, "GetDebugFlag", "int GetDebugFlag(string flagName)", "Returns a debug flag (1 if set, 0 if clear).", &Generics::callGetDebugFlag, 0, 0, 1, 1, { 3 } },
	{ 17, "GetTimeMultiplier", "float GetTimeMultiplier()", "Gets the multiplier that adjusts global game time. See 'SetTimeMultiplier()' for more information.", &Generics::callGetTimeMultiplier, 0, 2, 2, 0, {  } },
	{ 13, "InsertConsole", "InsertConsole(string command)", "Insert a string 'command' into the console command line at the current cursor position. If the string contains a '&' (ampersand character) then the cursor will be placed there when the insert is complete.", &Generics::callInsertConsole, 0, 2, 0, 1, { 3 } },
	{ 11, "OpenConsole", "OpenConsole()", "Open the console if it is closed.", &Generics::callOpenConsole, 0, 2, 0, 0, {  } },
	{ 11, "PlayCommand", "PlayCommand(string sheepCommand)", "This function is identical to 'ExecCommand()' except that it runs through the action manager and cannot be waited on.", &Generics::callPlayCommand, 0, 2, 0, 1, { 3 } },
	{ 9, "PlaySheep", "PlaySheep(string sheepFileName, string functionName)", "This function is identical to 'CallSheep()' except that it runs through the action manager and cannot be waited on.", &Generics::sheepCallPlaySheep, 0, 2, 0, 2, { 3, 3 } },
	{ 8, "QAReport", "QAReport()", "This function will do a super report/savegame/screenshot all to the EXE directory.", &Generics::sheepCallQAReport, 0, 2, 0, 0, {  } },
	{ 14, "RemoveTemplate", "RemoveTemplate(string template)", "Clear the template for the console. If no template of this name exists this function does nothing. See 'AddTemplate()' for more information.", &Generics::sheepCallRemoveTemplate, 0, 2, 0, 1, { 3 } },
	{ 10, "SetConsole", "SetConsole(string command)", "Clear the console command line and set it to the string 'command'. If the string contains a '&' (ampersand character) then the cursor will be placed there when the insert is complete.", &Generics::sheepCallSetConsole, 0, 2, 0, 1, { 3 } },
	{ 12, "SetDebugFlag", "SetDebugFlag(string flagName)", "Set a debug flag (set it to 1).", &Generics::sheepCallSetDebugFlag, 0, 0, 0, 1, { 3 } },
	{ 19, "SetForceNativeLocal", "SetForceNativeLocal(int set)", "Set the barn file mgr to force all native files to local copy (i.e. run them through a simple memcpy decoder) on the fly.", &Generics::sheepCallSetForceNativeLocal, 0, 2, 0, 1, { 1 } },
	{ 17, "SetFullReadOnOpen", "SetFullReadOnOpen(int mgr, int set)", "Set the given file mgr to turn off nonlocal file mapping. The mgrs are 0 for custom path file mgr, 1 for barn file mgr, and 2 for default path file mgr.", &Generics::sheepCallSetFullReadOnOpen, 0, 2, 0, 2, { 1, 1 } },
	{ 17, "SetTimeMultiplier", "SetTimeMultiplier(float multiplier)", "Set the multiplier that adjusts global game time. Use values less than 1.0 to slow the game down and greater than 1.0 to speed it up.", &Generics::sheepCallSetTimeMultiplier, 0, 2, 0, 1, { 2 } },
	{ 13, "ToggleConsole", "ToggleConsole()", "Toggle the open/close state of the console.", &Generics::sheepCallToggleConsole, 0, 2, 0, 0, {  } },
	{ 15, "ToggleDebugFlag", "ToggleDebugFlag(string flagName)", "Toggle a debug flag (if it's 0, set to 1, and vice versa).", &Generics::sheepCallToggleDebugFlag, 0, 0, 0, 1, { 3 } },
	{ 7, "Unalias", "Unalias(string alias)", "Clear the alias for the console. If no alias of this name exists this function does nothing. See 'Alias()' for more information.", &Generics::sheepCallUnalias, 0, 2, 0, 1, { 3 } },
	{ 14, "UnbindDebugKey", "UnbindDebugKey(string keyName)", "Clear the key binding on a debug key. If no Sheep command is bound to the key this function does nothing. See 'BindDebugKey()' for more information.", &Generics::sheepCallUnbindDebugKey, 0, 2, 0, 1, { 3 } },
	{ 8, "UUDecode", "UUDecode(string inFile, string inSection, string outFile)", "UUDecode section 'inSection', from file 'inFile' and store the binary results to 'outFile'.", &Generics::sheepCallUUDecode, 0, 2, 0, 3, { 3, 3, 3 } },
	{ 4, "Call", "Call(string functionName)", "Call a Sheep function within the current Sheep file. This is exactly the same as 'CallSheep()' except you don't need to worry about the filename.", &Generics::sheepCallCall, 7, 0, 0, 1, { 3 } },
	{ 16, "CallDefaultSheep", "CallDefaultSheep(string sheepFileName)", "Call the first Sheep function in the file. This is the same as 'CallSheep()' except that the function name is not required. This function just finds the first Sheep function in the file and executes it.", &Generics::sheepCallCallDefaultSheep, 5, 0, 0, 1, { 3 } },
	{ 10, "CallGlobal", "CallGlobal(string functionName)", "Call a Sheep function within the current Sheep file. Identical to 'Call()' except that it attaches the Sheep to the global layer. See 'Call()' for more info.", &Generics::sheepCallCallGlobal, 7, 0, 0, 1, { 3 } }
};

} // End of namespace Gk3
