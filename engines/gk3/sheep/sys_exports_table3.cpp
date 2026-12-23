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
#include "gk3/sheep/sys_exports.h"
#include "gk3/game/generics.h"

namespace Gk3 {

const SysExport SysExports::kCommandRows3[117] = {
	{ 15, "CallGlobalSheep", "CallGlobalSheep(string sheepFileName, string functionName)", "Call a Sheep function. Identical to 'CallSheep()' except that it attaches the Sheep to the global layer. See 'CallSheep()' for more info.", &Generics::sheepCallCallGlobalSheep, 5, 0, 0, 2, { 3, 3 } },
	{ 16, "CallIndexedSheep", "CallIndexedSheep(string sheepFileName, int sheepIndex, string functionName)", "Call a function from an indexed Sheep file. This is the same as 'CallSheep()' except that the 'sheepIndex' parameter is converted to a string and appended to the 'sheepFile' parameter. This function is useful for demos and that's about it. Use CallSheep() nearly all the time unless you're feeling, like, *seriously* nerdy.", &Generics::sheepCallCallIndexedSheep, 5, 1, 0, 3, { 3, 1, 3 } },
	{ 9, "CallSheep", "CallSheep(string sheepFileName, string functionName)", "Call a Sheep function. The 'sheepFileName' is the name of the .shp file without the extension, and the 'functionName' is the name of the function within the Sheep file. Including the trailing '$' on the function name is a good idea for consistency, but it's not *absolutely* necessary).", &Generics::sheepCallCallSheep, 5, 0, 0, 2, { 3, 3 } },
	{ 12, "CompileSheep", "CompileSheep(string sheepFileName)", "Compile a Sheep script and print out any errors that it causes without actually executing any of its functions.", &Generics::sheepCallCompileSheep, 4, 2, 0, 1, { 3 } },
	{ 10, "DebugBreak", "DebugBreak()", "Throw a debugger breakpoint.", &Gk3Engine::sheepCallDebugBreak, 0, 2, 0, 0, {  } },
	{ 17, "Disable2xLighting", "Disable2xLighting()", "Disable 2x lighting.", &Generics::sheepCallDisable2xLighting, 0, 0, 0, 0, {  } },
	{ 17, "DisableCinematics", "DisableCinematics()", "Disable cinematic cameras. This will prevent script-based camera activity.", &Generics::sheepCallDisableCinematics, 0, 0, 0, 0, {  } },
	{ 27, "DisableIncrementalRendering", "DisableIncrementalRendering()", "Completely disable incremental rendering (regardless of camera motion). Call this if you've got driver problems.", &Generics::sheepCallDisableIncrementalRendering, 0, 1, 0, 0, {  } },
	{ 19, "DisableSheepCaching", "DisableSheepCaching()", "Disable caching of all Sheep (currently loaded and yet-to-be-loaded).", &Generics::sheepCallDisableSheepCaching, 0, 2, 0, 0, {  } },
	{ 22, "DumpActiveSheepObjects", "DumpActiveSheepObjects()", "Dump all currently active Sheep objects.", &Generics::sheepCallDumpActiveSheepObjects, 0, 2, 0, 0, {  } },
	{ 22, "DumpActiveSheepThreads", "DumpActiveSheepThreads()", "Dump all currently active Sheep threads.", &Generics::sheepCallDumpActiveSheepThreads, 0, 2, 0, 0, {  } },
	{ 12, "DumpCommands", "DumpCommands()", "Dump every available function to the 'Dump' stream. For more information on individual commands, use 'HelpCommand()'.", &Generics::sheepCallDumpCommands, 0, 2, 0, 0, {  } },
	{ 12, "DumpRawSheep", "DumpRawSheep(string sheepName)", "Dump a raw Sheep file (disassembly).", &Generics::sheepCallDumpRawSheep, 0, 2, 0, 1, { 3 } },
	{ 15, "DumpSheepEngine", "DumpSheepEngine()", "Dump the state of the Sheep engine.", &Generics::sheepCallDumpSheepEngine, 0, 2, 0, 0, {  } },
	{ 16, "Enable2xLighting", "Enable2xLighting()", "Enable 2x lighting.", &Generics::sheepCallEnable2xLighting, 0, 0, 0, 0, {  } },
	{ 16, "EnableCinematics", "EnableCinematics()", "Enable cinematic cameras. This will allow script-based camera activity.", &Generics::sheepCallEnableCinematics, 0, 0, 0, 0, {  } },
	{ 26, "EnableIncrementalRendering", "EnableIncrementalRendering()", "Enable incremental rendering when the camera is not in motion.Call this if you're in software mode or running on a Rendition.", &Generics::sheepCallEnableIncrementalRendering, 0, 1, 0, 0, {  } },
	{ 18, "EnableSheepCaching", "EnableSheepCaching()", "Enable caching of all Sheep (currently loaded and yet-to-be-loaded).", &Generics::sheepCallEnableSheepCaching, 0, 2, 0, 0, {  } },
	{ 11, "ExecCommand", "ExecCommand(string sheepCommand)", "Execute a Sheep command. The 'sheepCommand' parameter can be a series of Sheep statements. If the statements are in fact a full-fledged Sheep function with symbols{} and/or code{} sections, prepend the command with a '#' symbol. Generally try to avoid using this function - put the code into a .shp file and use the 'CallSheep()' function instead.", &Generics::sheepCallExecCommand, 5, 1, 0, 1, { 3 } },
	{ 11, "FindCommand", "FindCommand(string commandGuess)", "Tries to find all the Sheep commands that contain the text in 'commandGuess'. Useful when you can't remember what the hell that command was...", &Generics::sheepCallFindCommand, 0, 2, 0, 1, { 3 } },
	{ 8, "FindHelp", "FindHelp(string helpGuess)", "Tries to find all the Sheep commands that contain the text in 'helpGuess' in the function name, prototype, or help text. Useful when you can't remember what the hell that command was...", &Generics::sheepCallFindHelp, 0, 2, 0, 1, { 3 } },
	{ 8, "GetGamma", "float GetGamma()", "Returns the current gamma level. See 'SetGamma()' for more information.", &Generics::sheepCallGetGamma, 0, 1, 2, 0, {  } },
	{ 13, "GetLight2xMax", "float GetLight2xMax()", "Get the clamp value for models when 2x lighting enabled.", &Generics::sheepCallGetLight2xMax, 0, 0, 2, 0, {  } },
	{ 11, "HelpCommand", "HelpCommand(string commandName)", "This function will get help on a particular command. Example: 'HelpCommand(\"SetCameraFOV\")' will dump the help for the 'SetCameraFOV()' command to the 'Dump' stream.", &Generics::sheepCallHelpCommand, 0, 2, 0, 1, { 3 } },
	{ 11, "HelpConsole", "HelpConsole()", "Get some useful help on using the console.", &Generics::sheepCallHelpConsole, 0, 2, 0, 0, {  } },
	{ 12, "NukeAllSheep", "NukeAllSheep()", "Nukes and unloads all current Sheep.", &Generics::sheepCallNukeAllSheep, 0, 1, 0, 0, {  } },
	{ 9, "NukeSheep", "NukeSheep(string sheepName)", "Nukes and unloads the given Sheep file. Any currently running functions are aborted.", &Generics::sheepCallNukeSheep, 0, 1, 0, 1, { 3 } },
	{ 7, "Preload", "Preload(string fileName)", "Preloads a specific file. What this function does is dependent on the file type, so be sure to include the file extension, otherwise this function will fail.", &Generics::callPreload, 4, 0, 0, 1, { 3 } },
	{ 22, "PreloadEntireSheepFile", "PreloadEntireSheepFile()", "Preloads each and every function inside a sheep file", &Generics::callPreloadEntireSheepFile, 0, 0, 0, 1, { 3 } },
	{ 10, "PreloadNVC", "PreloadNVC(string noun, string verb, string case)", "Preloads the sequence for an existing NVC action.", &Generics::callPreloadNVC, 4, 0, 0, 3, { 3, 3, 3 } },
	{ 12, "PreloadSheep", "PreloadSheep(string sheepFileName, string functionName)", "Preload a Sheep function. The 'sheepFileName' is the name of the .shp file without the extension, and the 'functionName' is the name of the function within the Sheep file. Including the trailing '$' on the function name is a good idea for consistency, but it's not *absolutely* necessary).", &Generics::callPreloadSheep, 4, 0, 0, 2, { 3, 3 } },
	{ 10, "SaveSprite", "SaveSprite(string spriteName, string fileName)", "Saves the GEngine sprite to the given filename. If no path info is included in 'fileName' then it goes to the working directory.", &Generics::sheepCallSaveSprite, 0, 1, 0, 2, { 3, 3 } },
	{ 11, "SaveTexture", "SaveTexture(string textureName, string fileName)", "Saves the GEngine texture to the given filename. If no path info is included in 'fileName' then it goes to the working directory.", &Generics::sheepCallSaveTexture, 0, 1, 0, 2, { 3, 3 } },
	{ 12, "SaveTextureX", "SaveTexture(string textureName, int surfaceIndex, string fileName)", "Saves the GEngine texture to the given filename. If no path info is included in 'fileName' then it goes to the working directory. The 'surfaceIndex' variable is the index of the surface within the texture to save. Use -1 to save them all out in sequentially numbered format.", &Generics::sheepCallSaveTextureX, 0, 1, 0, 3, { 3, 1, 3 } },
	{ 8, "SetGamma", "SetGamma(float gamma)", "Sets the gamma level for the scene. Must be a value from 0.0 to 10.0.", &Generics::sheepCallSetGamma, 0, 1, 0, 1, { 2 } },
	{ 13, "SetLight2xMax", "SetLight2xMax(float max)", "Set the clamp value for models when 2x lighting enabled.", &Generics::sheepCallSetLight2xMax, 0, 0, 0, 1, { 2 } },
	{ 16, "SetMipMapLodBias", "SetMipMapLodBias(float bias)", "Set the mipmap LOD bias if the hardware supports it. This will adjust the range at which the card will mip map. Set to 1.0 for normal.", &Generics::sheepCallSetMipMapLodBias, 0, 2, 0, 1, { 2 } },
	{ 21, "SetModelAutoSmoothing", "SetModelAutoSmoothing(int flag)", "Globally set model auto smoothing globally. Flag is a boolean.", &Generics::sheepCallSetModelAutoSmoothing, 0, 2, 0, 1, { 1 } },
	{ 17, "SetModelShadeMode", "SetModelShadeMode(string mode)", "Set 3D viewport shading mode for models. May be one of: 'Hide', 'WireframeNoFill', 'Wireframe', 'Plain', 'Flat', and 'Diffuse'.", &Generics::sheepCallSetModelShadeMode, 0, 1, 0, 1, { 3 } },
	{ 13, "SetRenderFlat", "SetRenderFlat()", "Set 3D viewport to render without light maps or model shading.", &Generics::sheepCallSetRenderFlat, 0, 1, 0, 0, {  } },
	{ 13, "SetRenderFull", "SetRenderFull()", "Set 3D viewport to use maximum available rendering quality.", &Generics::sheepCallSetRenderFull, 0, 1, 0, 0, {  } },
	{ 15, "SetRenderShaded", "SetRenderShaded()", "Set 3D viewport to render without light maps.", &Generics::sheepCallSetRenderShaded, 0, 1, 0, 0, {  } },
	{ 18, "SetRenderWireframe", "SetRenderWireframe()", "Set 3D viewport to render in filled wireframe only.", &Generics::sheepCallSetRenderWireframe, 0, 1, 0, 0, {  } },
	{ 24, "SetRenderWireframeNoFill", "SetRenderWireframeNoFill()", "Set 3D viewport to render in nonfilled wireframe only.", &Generics::sheepCallSetRenderWireframeNoFill, 0, 1, 0, 0, {  } },
	{ 17, "SetSceneShadeMode", "SetSceneShadeMode(string mode)", "Set 3D viewport shading mode for scenes. May be one of: 'Hide', 'WireframeNoFill', 'Wireframe', 'Plain', 'LMaps'.", &Generics::sheepCallSetSceneShadeMode, 0, 1, 0, 1, { 3 } },
	{ 19, "SetShadowTypeBlobby", "SetShadowTypeBlobby()", "Uses 'blobby' shadows. These are fast to draw but don't look as good as model shadows. They just paint a warped texture ('shadow.bmp') on the floor.", &Generics::sheepCallSetShadowTypeBlobby, 0, 1, 0, 0, {  } },
	{ 18, "SetShadowTypeModel", "SetShadowTypeModel()", "Uses 'model' shadows. These look the best but are the slowest to draw. Based on the model's true shadow.", &Generics::sheepCallSetShadowTypeModel, 0, 1, 0, 0, {  } },
	{ 17, "SetShadowTypeNone", "SetShadowTypeNone()", "Turns off shadows.", &Generics::sheepCallSetShadowTypeNone, 0, 1, 0, 0, {  } },
	{ 14, "SetSurfaceHigh", "SetSurfaceHigh()", "Sets software surface quality to high.", &Generics::sheepCallSetSurfaceHigh, 0, 1, 0, 0, {  } },
	{ 13, "SetSurfaceLow", "SetSurfaceLow()", "Sets software surface quality to low.", &Generics::sheepCallSetSurfaceLow, 0, 1, 0, 0, {  } },
	{ 16, "SetSurfaceNormal", "SetSurfaceNormal()", "Sets software surface quality to normal.", &Generics::sheepCallSetSurfaceNormal, 0, 1, 0, 0, {  } },
	{ 10, "SetTimerMs", "SetTimerMs(int milliseconds)", "This function will create a timer for the given amount of milliseconds. Waiting on this function will cause the current Sheep function to pause until the timer expires. Note that it will not freeze the game, only the current Sheep.", &Generics::sheepCallSetTimerMs, 3, 0, 0, 1, { 1 } },
	{ 15, "SetTimerSeconds", "SetTimerSeconds(float seconds)", "This function will create a timer for the given amount of seconds. Waiting on this function will cause the current Sheep function to pause until the timer expires. Note that it will not freeze the game, only the current Sheep.", &Generics::sheepCallSetTimerSeconds, 3, 0, 0, 1, { 2 } },
	{ 14, "ThrowException", "ThrowException()", "This will throw a generic C++ exception. For testing only.", &Gk3Engine::sheepCallThrowException, 0, 2, 0, 0, {  } },
	{ 9, "UnloadAll", "UnloadAll()", "Force the g-engine to unload everything. Dumps its cache.", &Generics::sheepCallUnloadAll, 0, 2, 0, 0, {  } },
	{ 19, "UnloadAllAnimations", "UnloadAllAnimations()", "Force the g-engine to unload all animations.", &Generics::sheepCallUnloadAllAnimations, 0, 2, 0, 0, {  } },
	{ 15, "UnloadAllModels", "UnloadAllModels()", "Force the g-engine to unload all models.", &Generics::sheepCallUnloadAllModels, 0, 2, 0, 0, {  } },
	{ 15, "UnloadAllScenes", "UnloadAllScenes()", "Force the g-engine to unload all scenes.", &Generics::sheepCallUnloadAllScenes, 0, 2, 0, 0, {  } },
	{ 15, "UnloadAllSounds", "UnloadAllSounds()", "Force the g-engine to unload all sounds.", &Generics::sheepCallUnloadAllSounds, 0, 2, 0, 0, {  } },
	{ 16, "UnloadAllSprites", "UnloadAllSprites()", "Force the g-engine to unload all sprites.", &Generics::sheepCallUnloadAllSprites, 0, 2, 0, 0, {  } },
	{ 17, "UnloadAllTextures", "UnloadAllTextures()", "Force the g-engine to unload all textures.", &Generics::sheepCallUnloadAllTextures, 0, 2, 0, 0, {  } },
	{ 15, "UnloadAnimation", "UnloadAnimation(string animName)", "Force the g-engine to unload this animation. Don't include an extension or path in the name.", &Generics::sheepCallUnloadAnimation, 0, 2, 0, 1, { 3 } },
	{ 11, "UnloadModel", "UnloadModel(string modelName)", "Force the g-engine to unload this model. Don't include an extension or path in the name.", &Generics::sheepCallUnloadModel, 0, 2, 0, 1, { 3 } },
	{ 11, "UnloadScene", "UnloadScene(string sceneName)", "Force the g-engine to unload this scene. Don't include an extension or path in the name.", &Generics::sheepCallUnloadScene, 0, 2, 0, 1, { 3 } },
	{ 11, "UnloadSound", "UnloadSound(string soundName)", "Force the g-engine to unload this sound. Don't include an extension or path in the name.", &Generics::sheepCallUnloadSound, 0, 2, 0, 1, { 3 } },
	{ 12, "UnloadSprite", "UnloadSprite(string spriteName)", "Force the g-engine to unload this sprite. Don't include an extension or path in the name.", &Generics::sheepCallUnloadSprite, 0, 2, 0, 1, { 3 } },
	{ 13, "UnloadTexture", "UnloadTexture(string textureName)", "Force the g-engine to unload this texture. Don't include an extension or path in the name.", &Generics::sheepCallUnloadTexture, 0, 2, 0, 1, { 3 } },
	{ 12, "AddCaseLogic", "AddCaseLogic(string case, string logic)", "Add new logic for the given case. If the case is already added this new code will not get called. Note that if the logic has already been committed, then calling this function will force a reset.", &Generics::sheepCallAddCaseLogic, 0, 1, 0, 2, { 3, 3 } },
	{ 11, "ChangeScore", "ChangeScore(string scoreValue)", "Give the player score for the specified value.", &Generics::sheepCallChangeScore, 0, 0, 0, 1, { 3 } },
	{ 9, "CheckCase", "int CheckCase(string noun, string verb, string case)", "Returns whether or not the given noun-verb-case combination is true (1 if true, 0 if false).", &Generics::sheepCallCheckCase, 0, 1, 1, 3, { 3, 3, 3 } },
	{ 9, "ClearFlag", "ClearFlag(string flagName)", "Clear a game flag (set it to 0).", &Generics::sheepCallClearFlag, 0, 0, 0, 1, { 3 } },
	{ 15, "CommitCaseLogic", "CommitCaseLogic()", "Commit the current set of case evaluation logic added via 'AddCaseLogic()'. This must be called before new logic can be used.", &Generics::sheepCallCommitCaseLogic, 0, 1, 0, 0, {  } },
	{ 12, "DumpCaseCode", "DumpCaseCode()", "Dump the generated Sheep code for the currently active case evaluation logic.", &Generics::sheepCallDumpCaseCode, 0, 2, 0, 0, {  } },
	{ 9, "DumpFlags", "DumpFlags()", "Dump the names and values of all the flags in the game to the 'Dump' stream.", &Generics::sheepCallDumpFlags, 0, 2, 0, 0, {  } },
	{ 9, "DumpNouns", "DumpNouns()", "Dump the names of all the active nouns for the current stage.", &Generics::sheepCallDumpNouns, 0, 2, 0, 0, {  } },
	{ 17, "ExecNounVerbFiles", "ExecNounVerbFiles(string nounFile, string verbFile)", "Reads in the contents of the given Noun and Verb files, and attempts to Trigger all combinations.", &Generics::sheepCallExecNounVerbFiles, 0, 2, 0, 2, { 3, 3 } },
	{ 12, "GetChatCount", "int GetChatCount(string noun)", "Get the chat count for the given noun.", &Generics::sheepCallGetChatCount, 4, 0, 1, 1, { 3 } },
	{ 15, "GetChatCountInt", "int GetChatCountInt(int nounEnum)", "Get the chat count for the given noun by number.", &Generics::sheepCallGetChatCountInt, 4, 0, 1, 1, { 1 } },
	{ 7, "GetFlag", "int GetFlag(string flagName)", "Returns a game flag (1 if set, 0 if clear).", &Generics::sheepCallGetFlag, 4, 0, 1, 1, { 3 } },
	{ 10, "GetFlagInt", "int GetFlagInt(int flagEnum)", "Returns a game flag by number (1 if set, 0 if clear).", &Generics::sheepCallGetFlagInt, 4, 0, 1, 1, { 1 } },
	{ 18, "GetGameVariableInt", "int GetGameVariableInt(string varName)", "Returns an integer game variable.", &Generics::sheepCallGetGameVariableInt, 4, 0, 1, 1, { 3 } },
	{ 16, "GetNounVerbCount", "int GetNounVerbCount(string noun, string verb)", "Get the count for this noun-verb combination. Use this for non-topic verbs. These are not incremented automatically by the system.", &Generics::sheepCallGetNounVerbCount, 4, 0, 1, 2, { 3, 3 } },
	{ 19, "GetNounVerbCountInt", "int GetNounVerbCountInt(int nounEnum, int verbEnum)", "Get the count for this noun-verb combination by number.", &Generics::sheepCallGetNounVerbCountInt, 4, 0, 1, 2, { 1, 1 } },
	{ 8, "GetScore", "int GetScore()", "Returns the current game score.", &Generics::sheepCallGetScore, 4, 0, 1, 0, {  } },
	{ 13, "GetTopicCount", "int GetTopicCount(string noun, string verb)", "Get the topic count for the noun-verb combination.", &Generics::sheepCallGetTopicCount, 4, 0, 1, 2, { 3, 3 } },
	{ 16, "GetTopicCountInt", "int GetTopicCountInt(int nounEnum, int verbEnum)", "Get the topic count for the noun-verb combination by number.", &Generics::sheepCallGetTopicCountInt, 4, 0, 1, 2, { 1, 1 } },
	{ 13, "HasTopicsLeft", "int HasTopicsLeft(string noun)", "Returns whether the passed noun has any topics available.(1 if yes, 0 if no)", &Generics::sheepCallHasTopicsLeft, 4, 0, 1, 1, { 3 } },
	{ 18, "IncGameVariableInt", "IncGameVariableInt(string varName)", "Increments an integer game variable.", &Generics::sheepCallIncGameVariableInt, 0, 0, 0, 1, { 3 } },
	{ 16, "IncNounVerbCount", "IncNounVerbCount(string noun, string verb)", "Increment the count for this noun-verb combination.", &Generics::sheepCallIncNounVerbCount, 0, 0, 0, 2, { 3, 3 } },
	{ 13, "IncreaseScore", "IncreaseScore(int value)", "Increase the current game score by the given amount.", &Generics::sheepCallIncreaseScore, 0, 0, 0, 1, { 1 } },
	{ 17, "IsCurrentLocation", "int IsCurrentLocation(string location)", "Returns whether or not the current location is this one (1 if yes, 0 if no). See 'SetLocation()' for more information.", &Generics::sheepCallIsCurrentLocation, 4, 0, 1, 1, { 3 } },
	{ 13, "IsCurrentTime", "int IsCurrentTime(string time)", "Returns whether or not the current timeblock is this one (1 if yes, 0 if no). See 'SetTime()' for more information.", &Generics::sheepCallIsCurrentTime, 4, 0, 1, 1, { 3 } },
	{ 14, "ResetCaseLogic", "ResetCaseLogic()", "Clear out the current custom SIF-based case evaluation logic.", &Generics::sheepCallResetCaseLogic, 0, 1, 0, 0, {  } },
	{ 13, "ResetGameData", "ResetGameData()", "Reset all game data. This includes flags, counts, game variables, and dialogue completion settings.", &Generics::sheepCallResetGameData, 0, 1, 0, 0, {  } },
	{ 12, "SetChatCount", "SetChatCount(string noun, int count)", "Set the chat count for the noun to the given value.", &Generics::sheepCallSetChatCount, 0, 0, 0, 2, { 3, 1 } },
	{ 7, "SetFlag", "SetFlag(string flagName)", "Set a game flag (set it to 1).", &Generics::sheepCallSetFlag, 0, 0, 0, 1, { 3 } },
	{ 12, "SetGameTimer", "SetGameTimer(string noun, string verb, int milliseconds)", "Set a game timer to expire after 'milliseconds' and fire off the noun/verb pair when it does. Game timers persist across scenes and game sessions.", &Generics::sheepCallSetGameTimer, 0, 0, 0, 3, { 3, 3, 1 } },
	{ 18, "SetGameVariableInt", "SetGameVariableInt(string varName, int value)", "Sets an integer game variable to the given value.", &Generics::sheepCallSetGameVariableInt, 0, 0, 0, 2, { 3, 1 } },
	{ 16, "SetNounVerbCount", "SetNounVerbCount(string noun, string verb, int count)", "Set the count for the noun-verb combination to the given value.", &Generics::sheepCallSetNounVerbCount, 0, 0, 0, 3, { 3, 3, 1 } },
	{ 13, "SetTopicCount", "SetTopicCount(string noun, string verb, int count)", "Set the topic count for the noun-verb combination to the given value.", &Generics::sheepCallSetTopicCount, 0, 0, 0, 3, { 3, 3, 1 } },
	{ 20, "IncNounVerbCountBoth", "IncNounVerbCountBoth(string noun, string verb)", "Increment the count for this noun-verb combination, for both Gabriel and Grace.", &Generics::sheepCallIncNounVerbCountBoth, 0, 0, 0, 2, { 3, 3 } },
	{ 20, "SetNounVerbCountBoth", "SetNounVerbCountBoth(string noun, string verb, int count)", "Set the count for the noun-verb combination to the given value, for both Gabriel and Grace.", &Generics::sheepCallSetNounVerbCountBoth, 0, 0, 0, 3, { 3, 3, 1 } },
	{ 15, "TriggerNounVerb", "TriggerNounVerb(string noun, string verb)", "Trigger a noun-verb combination. Same as if you chose it off the verb chooser.", &Generics::sheepCallTriggerNounVerb, 0, 2, 0, 2, { 3, 3 } },
	{ 15, "WasLastLocation", "int WasLastLocation(string lastLocation)", "Returns whether or not the previous location was this one (1 if yes, 0 if no). See 'SetLocation()' for more information.", &Generics::sheepCallWasLastLocation, 4, 0, 1, 1, { 3 } },
	{ 11, "WasLastTime", "int WasLastTime(string lastTime)", "Returns whether or not the previous timeblock was this one (1 if yes, 0 if no). See 'SetTime()' for more information.", &Generics::sheepCallWasLastTime, 4, 0, 1, 1, { 3 } },
	{ 14, "DrawFilledRect", "DrawFilledRect(int left, int top, int right, int bottom, int red, int green, int blue)", "This will draw a filled rectangle on the screen. This function is meant for testing purposes only, and shouldn't generally be used.", &Generics::sheepCallDrawFilledRect, 0, 2, 0, 7, { 1, 1, 1, 1, 1, 1, 1 } },
	{ 18, "FollowOnDrivingMap", "FollowOnDrivingMap(int followState)", "Opens the driving map in response to a follow command. This function will allow scripters to tie in the following code on the driving map instead of calling ShowDrivingInterface(), they will call this function in response to the FOLLOW command. They will pass in a parameter which lets the driving layer know which followers to create based on this table.\n\nThese assume they drive from the current location to the location specified:\n\n0 - No followers (Just like 'ShowDrivingInterface()')\n\nThe following are during 102p:\n\n1 - Buthane is driving to pl2 (Coume Sourde)\n2 - Wiles is driving to pl4 (L'Ermitage)\n3 - Mosely is driving around in circles\n\n104p:\n\n4 - Lady Howard and Estelle are driving around in circles, picked up from PLO.\n\n106p:\n\n5 - The Two Men drive off from rc1 to lhe (Larry's House)\n\n202p:\n\n6 - Lady Howard & Estelle drive to Wen's Site\n", &Generics::sheepCallFollowOnDrivingMap, 0, 0, 0, 1, { 1 } },
	{ 14, "GetRandomFloat", "float GetRandomFloat(float lower, float upper)", "Returns a random floating point value between 'lower' and 'upper', inclusive.", &Generics::sheepCallGetRandomFloat, 4, 0, 2, 2, { 2, 2 } },
	{ 12, "GetRandomInt", "int GetRandomInt(int lower, int upper)", "Returns a random integer value between 'lower' and 'upper', inclusive.", &Generics::sheepCallGetRandomInt, 4, 0, 1, 2, { 1, 1 } },
	{ 19, "PlayFullScreenMovie", "PlayFullScreenMovie(string movieName)", "Bring up the movie layer and play a movie (.avi). 'movieName' is the name of the movie without the .avi extension. This function differs from 'PlayMovie()' in that it does not use the caption bar or toolbar.", &Generics::sheepCallPlayFullScreenMovie, 5, 0, 0, 1, { 3 } },
	{ 20, "PlayFullScreenMovieX", "PlayFullScreenMovieX(string movieName, int autoClose)", "Bring up the movie layer and play a movie (.avi). 'movieName' is the name of the movie without the .avi extension. This function differs from 'PlayMovie()' in that it does not use the caption bar or toolbar. The 'autoClose' parameter is for whether or not the movie should automatically shut down after it is done playing. Set to false (0) if a scene transition is to immediately follow.", &Generics::sheepCallPlayFullScreenMovieX, 5, 0, 0, 2, { 3, 1 } },
	{ 9, "PlayMovie", "PlayMovie(string movieName)", "Bring up the movie layer and play a movie (.avi). 'movieName' is the name of the movie without the .avi extension.", &Generics::sheepCallPlayMovie, 5, 0, 0, 1, { 3 } },
	{ 12, "SetVerbModal", "SetVerbModal(int modalState)", "Make the verb chooser modal so that it cannot be killed by the user clicking away from it.", &Generics::sheepCallSetVerbModal, 0, 0, 0, 1, { 1 } },
	{ 23, "SidneySearchLoadSubject", "SidneySearchLoadSubject(string subject)", "Load subject for the Sidney search screen.", &Generics::sheepCallSidneySearchLoadSubject, 0, 0, 0, 1, { 3 } },
	{ 15, "StartVerbCancel", "StartVerbCancel()", "Restarts Cancel Icon appearing in verb chooser.", &Generics::sheepCallStartVerbCancel, 0, 0, 0, 0, {  } },
	{ 14, "StopVerbCancel", "StopVerbCancel()", "Stops Cancel Icon from appearing in verb chooser.", &Generics::sheepCallStopVerbCancel, 0, 0, 0, 0, {  } },
	{ 14, "DumpInsetNames", "DumpInsetNames()", "Dumps the names of all currently available insets (specified in the SIF.", &Generics::sheepCallDumpInsetNames, 0, 2, 0, 0, {  } }
};

} // End of namespace Gk3
