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

namespace Gk3 {

const SysExport SysExports::kCommandRows4[117] = {
	{ 9, "HideInset", "HideInset()", "Return to scene from inset.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 9, "HidePlate", "HidePlate(string plateName)", "Hide the given inset plate.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 9, "ShowInset", "ShowInset(string insetName)", "Shows the given inset. Insets are specified in the SIF.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 9, "ShowPlate", "ShowPlate(string plateName)", "Shows the given inset plate. Inset plates are specified in the INS.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 15, "CombineInvItems", "CombineInvItems(string firstItemName, string secondItemName, string combinedItemName)", "Combines the first two inventory items to make the third. What it does internally is mark the first two as used and the third as 'ego has'. See 'EgoTakeInvItem()' and 'SetInvItemStatus()' for more info.", &SysExports::callPending, 0, 0, 0, 3, { 3, 3, 3 } },
	{ 18, "DoesEgoHaveInvItem", "int DoesEgoHaveInvItem(string itemName)", "Returns whether or not the current ego has this item in his/her inventory (1 if yes, 0 if no).", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 19, "DoesGabeHaveInvItem", "int DoesGabeHaveInvItem(string itemName)", "Returns whether or not Gabe has this item in his inventory (1 if yes, 0 if no).", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 20, "DoesGraceHaveInvItem", "int DoesGraceHaveInvItem(string itemName)", "Returns whether or not Grace has this item in her inventory (1 if yes, 0 if no).", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 20, "DumpEgoActiveInvItem", "DumpEgoActiveInvItem()", "Dumps the name of the inventory item that ego currently has 'active'.", &SysExports::callPending, 0, 2, 0, 0, {  } },
	{ 14, "EgoTakeInvItem", "EgoTakeInvItem(string itemName)", "Ego will take the given inventory item. This does nothing more than mark the item as being in the current ego's inventory so it shows up in the inventory screen. Hiding and showing of the model must be done separately.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 13, "HideInventory", "HideInventory()", "Hides the inventory screen. Does nothing if it's already hidden.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 16, "InventoryInspect", "InventoryInspect(string itemName)", "Go to a close up of the inventory item.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 18, "InventoryUnInspect", "InventoryUnInspect()", "Leave the close up of an inventory item. Does nothing if not in a close up.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 15, "IsActiveInvItem", "IsActiveInvItem(string itemName)", "Returns whether or not the given inventory item is active for ego.", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 19, "IsTopLayerInventory", "int IsTopLayerInventory()", "Returns true if the current top interface layer is one of the inventory layers (inventory, close-up, or lsr).", &SysExports::callPending, 0, 0, 1, 0, {  } },
	{ 19, "SetEgoActiveInvItem", "SetEgoActiveInvItem(string itemName)", "Sets the ego's active inventory item to be 'itemName'. This item will now show up in the verb chooser and the toolbar.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 16, "SetInvItemStatus", "SetInvItemStatus(string itemName, string status)", "Sets the status of the inventory item. Possible values of 'status' are: 'NotPlaced' (not in the game yet), 'Placed' (placed within the game, in a scene), 'GraceHas' (Grace has this item), 'GabeHas' (gabe has this item), 'BothHave' (both Gabe and Grace have this item), and 'Used' (this item has been 'used up' and is no longer available in the game).", &SysExports::callPending, 0, 0, 0, 2, { 3, 3 } },
	{ 15, "SetPamphletPage", "SetPamphletPage(int page)", "Sets current page of church pamphlet.", &SysExports::callPending, 0, 0, 0, 1, { 1 } },
	{ 15, "TurnLSRPageLeft", "TurnLSRPageLeft()", "Turns the LSR one page toward the beginning (if not the first page).  Does nothing if LSR is not shown.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 16, "TurnLSRPageRight", "TurnLSRPageRight()", "Turns the LSR one page toward the end (if not the last page).  Does nothing if LSR is not shown.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 13, "ShowInventory", "ShowInventory()", "Shows the inventory screen. Does nothing if it's already shown.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 17, "BuildModelLodKeys", "BuildModelLodKeys(string modelName, float dist, float error, int numLevels)", "Generate model level-of-detail keyframes for the given model. Parameters: 'dist' is the distance when LODs kick in, 'error' is some kind of number, bigger means more error, and 'numLevels' is how many key frames to generate.", &SysExports::callPending, 0, 2, 0, 4, { 3, 2, 2, 1 } },
	{ 23, "ClearModelShadowTexture", "ClearModelShadowTexture(string modelName)", "Reset the texture the model will use when drawing shadows to the default (game blobby shadow).", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 12, "ClearPropGAS", "ClearPropGAS(string modelName)", "Clear the fidget for a GAS prop.", &SysExports::callPending, 1, 0, 0, 1, { 3 } },
	{ 19, "DisableHitTestModel", "DisableHitTestModel(string modelName)", "Disable the given hit test model. This may be a scene or normal model but must be a hit test model as specified in the SIF.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 18, "DisableModelShadow", "DisableModelShadow(string modelName)", "Turns off a model's shadow. Does not affect the shadow texture, just whether or not it gets rendered.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 14, "DoesModelExist", "int DoesModelExist(string modelName)", "Returns whether or not the given model exists in the current scene. Note that this refers to a '.mod' model. For a list of all the current models, try 'DumpModelNames()'.", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 19, "DoesSceneModelExist", "int DoesSceneModelExist(string modelName)", "Returns whether or not the given model exists in the current scene. Note that this refers to a 'scene' model (must be defined as such in the SIF). For a list of all the current scene models, try 'DumpSceneModelNames()'.", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 14, "DoesActorExist", "int DoesActorExist(string modelName)", "Returns whether or not the given actor exists in the current scene.", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 8, "AddModel", "AddModel(string modelSpec)", "Given a model spec (identical to SIF), add this model to the scene.", &SysExports::callPending, 4, 0, 0, 1, { 3 } },
	{ 8, "AddActor", "AddActor(string modelSpec)", "Given an actor spec (identical to SIF), add the actor to the scene.", &SysExports::callPending, 4, 0, 0, 1, { 3 } },
	{ 11, "AddPosition", "AddPosition(string positionSpec)", "Given a position spec (identical to SIF), add the position to the scene.", &SysExports::callPending, 4, 0, 0, 1, { 3 } },
	{ 9, "DumpModel", "DumpModel(string modelName)", "Dump the contents of a '.mod' model to the console.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 14, "DumpModelNames", "DumpModelNames()", "Dump the names of all the current '.mod' models.", &SysExports::callPending, 0, 2, 0, 0, {  } },
	{ 19, "DumpSceneModelNames", "DumpSceneModelNames()", "Dump the names of all the current 'scene' models.", &SysExports::callPending, 0, 2, 0, 0, {  } },
	{ 18, "EnableHitTestModel", "EnableHitTestModel(string modelName)", "Enable the given hit test model. This may be a scene or normal model but must be a hit test model as specified in the SIF.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 17, "EnableModelShadow", "EnableModelShadow(string modelName)", "Turns on a model's shadow. Does not affect the shadow texture, just whether or not it gets rendered.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 13, "HideAllModels", "HideAllModels()", "Hides all '.mod' models.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 9, "HideModel", "HideModel(string modelName)", "Hide the given model in the current scene. Model must exist in the scene (try 'DoesModelExist()' if unsure). Note that this refers to a '.mod' model.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 14, "HideModelGroup", "HideModelGroup(string groupName)", "Hides the given model group in the current scene. See 'ShowSceneModel()' for more information.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 14, "HideSceneModel", "HideSceneModel(string modelName)", "Hide the given model in the current scene. Model must exist in the scene (try 'DoesSceneModelExist()' if unsure). Note that this refers to a 'scene' model (must be defined as such in the SIF).", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 14, "IsModelVisible", "int IsModelVisible(string modelName)", "Returns whether or not the given model is visible in the current scene. Model must exist in the scene (try 'DoesModelExist()' if unsure). Note that this refers to a '.mod' model.", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 19, "IsSceneModelVisible", "int IsSceneModelVisible(string modelName)", "Returns whether or not the given model is visible in the current scene. Model must exist in the scene (try 'DoesSceneModelExist()' if unsure). Note that this refers to a 'scene' model (must be defined as such in the SIF).", &SysExports::callPending, 0, 0, 1, 1, { 3 } },
	{ 10, "SetPropGAS", "SetPropGAS(string modelName, string gasName)", "Change the fidget for a GAS prop. The 'gasName' parameter is the name of a .gas file without the extension.", &SysExports::callPending, 5, 0, 0, 2, { 3, 3 } },
	{ 20, "SetModelAmbientRange", "SetModelAmbientRange(string modelName, float range)", "Sets the lighting ambient range. The range is a value from 0.0 to 1.0 and is used to multiply the full color value to get the ambient. This is only needed because the software model shader cannot shade smoothly so this prevents models from looking angular and robotic.", &SysExports::callPending, 0, 2, 0, 2, { 3, 2 } },
	{ 16, "SetModelLighting", "SetModelLighting(string modelName, float a, int r, int g, int b)", "Set the lighting for a model to be fixed and then choose its ambient range and full r/g/b colors. The first float is 0.0 - 1.0 for ambient, the rgb values are for full lighting color.", &SysExports::callPending, 0, 0, 0, 5, { 3, 2, 1, 1, 1 } },
	{ 21, "SetModelShadowTexture", "SetModelShadowTexture(string modelName, string textureName)", "Set the texture the model will use when drawing shadows. This will have no effect if models were disabled in the SIF.", &SysExports::callPending, 4, 0, 0, 2, { 3, 3 } },
	{ 13, "ShowAllModels", "ShowAllModels()", "Shows all '.mod' models.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 9, "ShowModel", "ShowModel(string modelName)", "Shows the given model in the current scene. Model must exist in the scene (try 'DoesModelExist()' if unsure). Note that this refers to a '.mod' model.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 14, "ShowModelGroup", "ShowModel(string groupName)", "Shows the given model group in the current scene. The model group must have been defined in a SIF and may include scene models, props, and actors.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 14, "ShowSceneModel", "ShowSceneModel(string modelName)", "Shows the given model in the current scene. Model must exist in the scene (try 'DoesSceneModelExist()' if unsure). Note that this refers to a 'scene' model (must be defined as such in the SIF).", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 15, "StartPropFidget", "StartPropFidget(string modelName)", "Start the fidget for a GAS prop.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 14, "StopPropFidget", "StopPropFidget(string modelName)", "Stop the fidget for a GAS prop.", &SysExports::callPending, 1, 0, 0, 1, { 3 } },
	{ 16, "AddStreamContent", "AddStreamContent(string streamName, string content)", "Adds an additional content type to the stream. Possible values for the 'content' parameter are: 'begin' (report headers), 'content' (report content), 'end' (report footers), 'category' (the category of the report), 'date' (the date the report was made), 'time' (the time the report was made), 'debug' (file/line debug info), 'timeblock' (the current timeblock if there is one), and 'location' (the current game scene location if there is one).", &SysExports::callPending, 0, 2, 0, 2, { 3, 3 } },
	{ 15, "AddStreamOutput", "AddStreamOutput(string streamName, string output)", "Adds an additional output type to the stream. Possible values for the 'output' parameter are: 'file' (output to file), 'dialog' (windows dialog message box), 'debugger' (the currently active debugger), 'memory' (to shared memory region for debugging by external app), and 'console' (the console).", &SysExports::callPending, 0, 2, 0, 2, { 3, 3 } },
	{ 18, "ClearStreamContent", "ClearStreamContent(string streamName)", "Clears all the current content types from the given stream. New content types can be added using the 'AddStreamContent()' command.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 17, "ClearStreamOutput", "ClearStreamOutput(string streamName)", "Clears all the current outputs from the given stream. New output types can be added using the 'AddStreamOutput()' command.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 13, "DisableStream", "DisableStream(string streamName)", "Disables the stream specified by 'streamName'.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 12, "EnableStream", "EnableStream(string streamName)", "Enables the stream specified by 'streamName'.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 15, "HideReportGraph", "HideReportGraph(string graphType)", "Hide a report graph of the given type. See 'ShowReportGraph()' for the list of available graph types.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 19, "RemoveStreamContent", "RemoveStreamContent(string streamName, string content)", "Removes a content type from the stream. Possible values for the 'content' parameter are: 'begin' (report headers), 'content' (report content), 'end' (report footers), 'category' (the category of the report), 'date' (the date the report was made), 'time' (the time the report was made), and 'debug' (file/line debug info).", &SysExports::callPending, 0, 2, 0, 2, { 3, 3 } },
	{ 18, "RemoveStreamOutput", "RemoveStreamOutput(string streamName, string output)", "Removes an output type from the stream. Possible values for the 'output' parameter are: 'file' (output to file), 'dialog' (windows dialog message box), 'debugger' (the currently active debugger), 'memory' (to shared memory region for debugging by external app), and 'console' (the console).", &SysExports::callPending, 0, 2, 0, 2, { 3, 3 } },
	{ 15, "SetStreamAction", "SetStreamAction(string streamName, string action)", "This sets the action for a stream. Possible values for the 'action' parameter are: 'log' (simple stream logging), 'prompt' (prompt user to continue), and 'fatal' (throw an exception and die).", &SysExports::callPending, 0, 2, 0, 2, { 3, 3 } },
	{ 17, "SetStreamFilename", "SetStreamFilename(string streamName, string filename)", "Sets the output filename for the given stream. Note that this does not automatically start outputting stream data to the given file - the 'file' output type must be added to the stream via 'AddStreamOutput()' command if not done already.", &SysExports::callPending, 0, 2, 0, 2, { 3, 3 } },
	{ 21, "SetStreamFileTruncate", "SetStreamFileTruncate(string streamName, int truncate)", "Sets whether or not the file for the given stream is truncated upon opening (truncate is a boolean value: 1 or 0).", &SysExports::callPending, 0, 2, 0, 2, { 3, 1 } },
	{ 15, "ShowReportGraph", "ShowReportGraph(string graphType)", "Show a report graph of the given type, which may be one of the following: 'FrameDelay'.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 17, "CallSceneFunction", "CallSceneFunction(String parameter)", "Calls the current scene's custom scene function, passing the string parameter", &SysExports::callPending, 1, 0, 0, 1, { 3 } },
	{ 13, "DumpLocations", "DumpLocations()", "Dump the name of every available location along with the three-character identifier to the 'Dump' stream.", &SysExports::callPending, 0, 2, 0, 0, {  } },
	{ 12, "DumpPosition", "DumpPosition(string positionName)", "Dump the info for the given position from the SIF to the 'Dump' stream.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 13, "DumpPositions", "DumpPositions()", "Dump the names and coordinates of all the available positions in the game to the 'Dump' stream. Positions are generally defined in SIFs.", &SysExports::callPending, 0, 2, 0, 0, {  } },
	{ 9, "DumpTimes", "DumpTimes()", "Dump the name of every available time along with the four-character identifier to the 'Dump' stream.", &SysExports::callPending, 0, 2, 0, 0, {  } },
	{ 7, "ReEnter", "ReEnter()", "This will exit and re-enter the current time and location.", &SysExports::callPending, 1, 1, 0, 0, {  } },
	{ 14, "SetAspectRatio", "SetAspectRatio(float ratio)", "Set the scene's aspect ratio (width / height).", &SysExports::callPending, 0, 0, 0, 1, { 2 } },
	{ 14, "SetGlobalLight", "SetGlobalLight(float x, float y, float z)", "Set the position of the global light used to shade models.", &SysExports::callPending, 0, 0, 0, 3, { 2, 2, 2 } },
	{ 11, "SetLocation", "SetLocation(string location)", "This will set the current location, reading in the proper SIFs, etc. The location must be a three-character code corresponding to the location code for a particular room. Examples: 'OFF', 'BEC', or 'R25'. For a complete listing of all available locations, call the 'DumpLocations()' function.", &SysExports::callPending, 1, 0, 0, 1, { 3 } },
	{ 15, "SetLocationTime", "SetLocationTime(string location, string time)", "This will set the current time and location. See the documentation on the 'SetLocation()' and 'SetTime()' functions (using the 'HelpCommand()' function) for further documentation on the format of the 'location' and 'time' strings.", &SysExports::callPending, 1, 0, 0, 2, { 3, 3 } },
	{ 8, "SetScene", "SetScene(string sceneName)", "This will change the current GEngine scene. Use to switch out light maps. The 'sceneName' param is the name of the scene spec file without the '.scn' extension.", &SysExports::callPending, 4, 0, 0, 1, { 3 } },
	{ 25, "SetSceneNoPreloadTextures", "SetSceneNoPreloadTextures(string sceneName)", "This will change the current GEngine scene. Use to switch out light maps. The 'sceneName' param is the name of the scene spec file without the '.scn' extension. Note that this will prevent scene textures from being flushed and reloaded.", &SysExports::callPending, 4, 0, 0, 1, { 3 } },
	{ 7, "SetTime", "SetTime(string time)", "This will set the current time. The time must be in the format 'DTTX' where 'D' is the current day (a number from 1 to 3), 'TT' is a two-digit time (a number from 01 to 12, don't forget the leading '0'), and 'X' is either 'a' or 'p' for a.m. or p.m. Examples: '102p', '310a', or '212p'. For a complete listing of all available times, call the 'DumpTimes()' function.", &SysExports::callPending, 1, 0, 0, 1, { 3 } },
	{ 20, "UploadSceneLightmaps", "UploadSceneLightmaps(string sceneName)", "This will force the lightmaps for the given scene to be uploaded to the 3d hardware memory.", &SysExports::callPending, 4, 0, 0, 1, { 3 } },
	{ 4, "Warp", "Warp(string locationAndTime)", "This is just a shorter simpler version of SetLocationTime(). Just attach both strings together when calling this function. Or don't. You can call it as 'Din110a' or '110a' or 'Din' and it will figure out what to do.", &SysExports::callPending, 1, 0, 0, 1, { 3 } },
	{ 12, "DisableSound", "DisableSound(string soundType)", "This will disable sound of type 'soundType'. See 'EnableSound()' for more info on 'soundType'.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 11, "EnableSound", "EnableSound(string soundType)", "This will enable sound of type 'soundType', which can be one of the following values: 'global' or '' (all sound), 'sfx' (sound effects), 'ambient' (ambient loops and musical score), and 'dialogue' (spoken lines of dialogue and voice overs).", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 9, "GetVolume", "int GetVolume(string soundType)", "This will return the current volume level for sound of type 'soundType'. See 'EnableSound()' for more info on 'soundType'.", &SysExports::callPending, 0, 2, 1, 1, { 3 } },
	{ 9, "PlaySound", "PlaySound(string soundName)", "This will play a sound with no 3D placement.", &SysExports::callPending, 5, 0, 0, 1, { 3 } },
	{ 14, "PlaySoundTrack", "PlaySoundTrack(string soundTrackName)", "Start the named soundtrack playing.", &SysExports::callPending, 4, 0, 0, 1, { 3 } },
	{ 9, "SetVolume", "SetVolume(string soundType, int volume)", "This will set the volume level for sound of type 'soundType'. The 'volume' parameter must be between 0 and 100 (it's a percentage). See 'EnableSound()' for more info on 'soundType'.", &SysExports::callPending, 0, 2, 0, 2, { 3, 1 } },
	{ 13, "StopAllSounds", "StopAllSounds()", "This will stop all currently playing sounds.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 18, "StopAllSoundTracks", "StopAllSoundTracks()", "Stop any soundtracks that may be playing.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 9, "StopSound", "StopSound(string soundName)", "This will stop the given sound.", &SysExports::callPending, 0, 0, 0, 1, { 3 } },
	{ 14, "StopSoundTrack", "StopSoundTrack(string soundTrackName)", "Stop the named soundtrack if it is playing.", &SysExports::callPending, 1, 0, 0, 1, { 3 } },
	{ 10, "PrintFloat", "PrintFloat(float value)", "Prints a floating point number to the 'SheepScript' stream.", &SysExports::callPending, 0, 2, 0, 1, { 2 } },
	{ 11, "PrintFloatX", "PrintFloatX(string category, float value)", "Prints a floating point number to the given category.", &SysExports::callPending, 0, 2, 0, 2, { 3, 2 } },
	{ 8, "PrintInt", "PrintInt(int value)", "Prints an integer to the 'SheepScript' stream.", &SysExports::callPending, 0, 2, 0, 1, { 1 } },
	{ 9, "PrintIntX", "PrintIntX(string category, int value)", "Prints an integer to the given category.", &SysExports::callPending, 0, 2, 0, 2, { 3, 1 } },
	{ 11, "PrintIntHex", "PrintIntHex(int value)", "Prints an integer to the 'SheepScript' stream as a hexadecimal value.", &SysExports::callPending, 0, 2, 0, 1, { 1 } },
	{ 12, "PrintIntHexX", "PrintIntHexX(string category, int value)", "Prints an integer to the given category as a hexadecimal value.", &SysExports::callPending, 0, 2, 0, 2, { 3, 1 } },
	{ 11, "PrintString", "PrintString(string message)", "Prints a string to the 'SheepScript' stream.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 12, "PrintStringX", "PrintStringX(string category, string message)", "Prints a string to the given category.", &SysExports::callPending, 0, 2, 0, 2, { 3, 3 } },
	{ 15, "EnableSurfFlags", "EnableSurfFlags(string modelName, int flags, int enable)", "", &SysExports::callPending, 0, 2, 0, 3, { 3, 1, 1 } },
	{ 16, "SetChromeTexture", "", "", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 6, "Lockup", "Lockup(int msec)", "Lock up machine for given msec.", &SysExports::callPending, 0, 2, 0, 1, { 1 } },
	{ 5, "Death", "Death()", "Nuke the app.", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 6, "Death2", "", "", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 4, "Hang", "", "", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 5, "Sleep", "", "", &SysExports::callPending, 0, 0, 0, 1, { 1 } },
	{ 10, "TestConfig", "", "", &SysExports::callPending, 0, 0, 0, 0, {  } },
	{ 7, "GetTime", "", "", &SysExports::callPending, 0, 2, 1, 0, {  } },
	{ 13, "GetSystemTime", "", "", &SysExports::callPending, 0, 2, 1, 0, {  } },
	{ 12, "GetWin32Time", "", "", &SysExports::callPending, 0, 2, 1, 0, {  } },
	{ 13, "BlitThumbnail", "BlitThumbnail(string saveFileName, int x, int y)", "Blit the thumbnail from the given preview to the screen at x and y.", &SysExports::callPending, 0, 2, 0, 3, { 3, 1, 1 } },
	{ 8, "OpenFile", "OpenFile(string fileName)", "Open the file.", &SysExports::callPending, 0, 2, 0, 1, { 3 } },
	{ 26, "DisableCurrentSheepCaching", "DisableCurrentSheepCaching()", "Disables caching of the currently executing sheep. Whenever all functions currently executing out of this sheep have returned, this sheep will be tossed.", &SysExports::callDisableCurrentSheepCaching, 2, 2, 0, 0, {  } },
	{ 23, "GetCurrentSheepFunction", "string GetCurrentSheepFunction()", "Returns the name of the currently executing sheep function.", &SysExports::callGetCurrentSheepFunction, 6, 0, 3, 0, {  } },
	{ 19, "GetCurrentSheepName", "string GetCurrentSheepName()", "Returns the name of the file containing the currently executing sheep function.", &SysExports::callGetCurrentSheepName, 6, 0, 3, 0, {  } },
	{ 14, "SetGlobalSheep", "SetGlobalSheep()", "Sets the currently executing Sheep to be attached to the global layer.", &SysExports::callPending, 2, 0, 0, 0, {  } },
	{ 11, "SetTopSheep", "SetTopSheep()", "Sets the currently executing Sheep to be attached to the top layer.", &SysExports::callSetTopSheep, 2, 0, 0, 0, {  } }
};

} // End of namespace Gk3
