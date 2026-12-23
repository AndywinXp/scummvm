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
#include "gk3/game/generics.h"
#include "gk3/interface/app.h"
#include "gk3/sheep/sheep_call.h"

namespace Gk3 {

int Generics::sheepCallShowFingerprintInterface(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showFingerprintInterface(call->args[0].stringValue);
}

int Generics::sheepCallSetMemoryLimits(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setMemoryLimits(call->args[0].intValue, call->args[1].intValue, call->args[2].intValue);
}

int Generics::sheepCallDumpLoadedSurfaceObjects(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpLoadedSurfaceObjects();
}

int Generics::sheepCallPlaySheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playSheep(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallQAReport(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->qaReport();
}

int Generics::sheepCallRemoveTemplate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->removeTemplate(call->args[0].stringValue);
}

int Generics::sheepCallSetConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConsole(call->args[0].stringValue);
}

int Generics::sheepCallSetDebugFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDebugFlag(call->args[0].stringValue);
}

int Generics::sheepCallSetForceNativeLocal(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setForceNativeLocal(call->args[0].intValue);
}

int Generics::sheepCallSetFullReadOnOpen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setFullReadOnOpen(call->args[0].intValue, call->args[1].intValue);
}

int Generics::sheepCallSetTimeMultiplier(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTimeMultiplier(call->args[0].floatValue);
}

int Generics::sheepCallToggleConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->toggleConsole();
}

int Generics::sheepCallToggleDebugFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->toggleDebugFlag(call->args[0].stringValue);
}

int Generics::sheepCallUnalias(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unalias(call->args[0].stringValue);
}

int Generics::sheepCallUnbindDebugKey(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unbindDebugKey(call->args[0].stringValue);
}

int Generics::sheepCallUUDecode(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->uuDecode(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue);
}

int Generics::sheepCallCall(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->call(call->preload, call->wait, call->thread, call->args[0].stringValue);
}

int Generics::sheepCallCallDefaultSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callDefaultSheep(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::sheepCallCallGlobal(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callGlobal(call->preload, call->wait, call->thread, call->args[0].stringValue);
}

int Generics::sheepCallCallGlobalSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callGlobalSheep(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallCallIndexedSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callIndexedSheep(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].stringValue);
}

int Generics::sheepCallCallSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callSheep(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue, nullptr);
}

int Generics::sheepCallCompileSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->compileSheep(call->args[0].stringValue);
}

int Generics::sheepCallDisable2xLighting(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->set2xLightingEnabled(0);
}

int Generics::sheepCallDisableCinematics(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCinematicsEnabled(0);
}

int Generics::sheepCallDisableIncrementalRendering(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setIncrementalRenderingEnabled(0);
}

int Generics::sheepCallDisableSheepCaching(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSheepCachingEnabled(0);
}

int Generics::sheepCallDumpActiveSheepObjects(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActiveSheepObjects();
}

int Generics::sheepCallDumpActiveSheepThreads(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActiveSheepThreads();
}

int Generics::sheepCallDumpCommands(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpCommands();
}

int Generics::sheepCallDumpRawSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpRawSheep(call->args[0].stringValue);
}

int Generics::sheepCallDumpSheepEngine(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpSheepEngine();
}

int Generics::sheepCallEnable2xLighting(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->set2xLightingEnabled(1);
}

int Generics::sheepCallEnableCinematics(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCinematicsEnabled(1);
}

int Generics::sheepCallEnableIncrementalRendering(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setIncrementalRenderingEnabled(1);
}

int Generics::sheepCallEnableSheepCaching(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSheepCachingEnabled(1);
}

int Generics::sheepCallExecCommand(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->execCommand(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::sheepCallFindCommand(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->findCommand(call->args[0].stringValue);
}

int Generics::sheepCallFindHelp(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->findHelp(call->args[0].stringValue);
}

int Generics::sheepCallGetGamma(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getGamma(&call->result->floatValue);
}

int Generics::sheepCallGetLight2xMax(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getLight2xMax(&call->result->floatValue);
}

int Generics::sheepCallHelpCommand(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->helpCommand(call->args[0].stringValue);
}

int Generics::sheepCallHelpConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->helpConsole();
}

int Generics::sheepCallNukeAllSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->nukeAllSheep();
}

int Generics::sheepCallNukeSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->nukeSheep(call->args[0].stringValue);
}

int Generics::sheepCallSaveSprite(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveSprite(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSaveTexture(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveTexture(call->args[0].stringValue, 0, call->args[1].stringValue);
}

int Generics::sheepCallSaveTextureX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveTexture(call->args[0].stringValue, call->args[1].intValue, call->args[2].stringValue);
}

int Generics::sheepCallSetGamma(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setGamma(call->args[0].floatValue, false, true);
}

int Generics::sheepCallSetLight2xMax(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setLight2xMax(call->args[0].floatValue);
}

int Generics::sheepCallSetMipMapLodBias(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setMipMapLodBias(call->args[0].floatValue);
}

int Generics::sheepCallSetModelAutoSmoothing(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelAutoSmoothing(call->args[0].intValue != 0);
}

int Generics::sheepCallSetModelShadeMode(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadeMode(call->args[0].stringValue);
}

int Generics::sheepCallSetRenderFlat(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderFlat();
}

int Generics::sheepCallSetRenderFull(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderFull();
}

int Generics::sheepCallSetRenderShaded(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderShaded();
}

int Generics::sheepCallSetRenderWireframe(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderWireframe();
}

int Generics::sheepCallSetRenderWireframeNoFill(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setRenderWireframeNoFill();
}

int Generics::sheepCallSetSceneShadeMode(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSceneShadeMode(call->args[0].stringValue);
}

int Generics::sheepCallSetShadowTypeNone(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setShadowTypeNone();
}

int Generics::sheepCallSetShadowTypeBlobby(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setShadowTypeBlobby();
}

int Generics::sheepCallSetShadowTypeModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setShadowTypeModel();
}

int Generics::sheepCallSetSurfaceHigh(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSurfaceQuality(2);
}

int Generics::sheepCallSetSurfaceLow(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSurfaceQuality(0);
}

int Generics::sheepCallSetSurfaceNormal(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSurfaceQuality(1);
}

int Generics::sheepCallSetTimerMs(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTimerMs(call->wait, call->thread, call->args[0].intValue);
}

int Generics::sheepCallSetTimerSeconds(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTimerSeconds(call->wait, call->thread, call->args[0].floatValue);
}

int Generics::sheepCallUnloadAll(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAll();
}

int Generics::sheepCallUnloadAllAnimations(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllAnimations();
}

int Generics::sheepCallUnloadAllModels(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllModels();
}

int Generics::sheepCallUnloadAllScenes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllScenes();
}

int Generics::sheepCallUnloadAllSounds(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllSounds();
}

int Generics::sheepCallUnloadAllSprites(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllSprites();
}

int Generics::sheepCallUnloadAllTextures(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAllTextures();
}

int Generics::sheepCallUnloadAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadAnimation(call->args[0].stringValue);
}

int Generics::sheepCallUnloadModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadModel(call->args[0].stringValue);
}

int Generics::sheepCallUnloadScene(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadScene(call->args[0].stringValue);
}

int Generics::sheepCallUnloadSound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadSound(call->args[0].stringValue);
}

int Generics::sheepCallUnloadSprite(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadSprite(call->args[0].stringValue);
}

int Generics::sheepCallUnloadTexture(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unloadTexture(call->args[0].stringValue);
}

int Generics::sheepCallAddCaseLogic(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addCaseLogic(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallChangeScore(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->changeScore(call->args[0].stringValue);
}

int Generics::sheepCallCheckCase(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->checkCase(&call->result->intValue, call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue);
}

int Generics::sheepCallClearFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearFlag(call->args[0].stringValue);
}

int Generics::sheepCallCommitCaseLogic(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->commitCaseLogic();
}

int Generics::sheepCallDumpCaseCode(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpCaseCode();
}

int Generics::sheepCallDumpFlags(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpFlags();
}

int Generics::sheepCallDumpNouns(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpNouns();
}

int Generics::sheepCallExecNounVerbFiles(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->execNounVerbFiles(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallGetChatCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getChatCount(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallGetChatCountInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getChatCountInt(&call->result->intValue, call->args[0].intValue);
}

int Generics::sheepCallGetFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getFlag(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallGetFlagInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getFlagInt(&call->result->intValue, call->args[0].intValue);
}

int Generics::sheepCallGetGameVariableInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getGameVariableInt(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallGetNounVerbCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getNounVerbCount(&call->result->intValue, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallGetNounVerbCountInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getNounVerbCountInt(&call->result->intValue, call->args[0].intValue, call->args[1].intValue);
}

int Generics::sheepCallGetScore(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getScore(&call->result->intValue);
}

int Generics::sheepCallGetTopicCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getTopicCount(&call->result->intValue, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallGetTopicCountInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getTopicCountInt(&call->result->intValue, call->args[0].intValue, call->args[1].intValue);
}

int Generics::sheepCallHasTopicsLeft(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->hasTopicsLeft(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallIncGameVariableInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->incGameVariableInt(call->args[0].stringValue);
}

int Generics::sheepCallIncNounVerbCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->incNounVerbCount(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallIncreaseScore(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->increaseScore(call->args[0].intValue);
}

int Generics::sheepCallIsCurrentLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isCurrentLocation(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallIsCurrentTime(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isCurrentTime(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallResetCaseLogic(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->resetCaseLogic();
}

int Generics::sheepCallResetGameData(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->resetGameData();
}

int Generics::sheepCallSetChatCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setChatCount(call->args[0].stringValue, (uint32)call->args[1].intValue);
}

int Generics::sheepCallSetFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setFlag(call->args[0].stringValue);
}

int Generics::sheepCallSetGameTimer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setGameTimer(call->args[0].stringValue, call->args[1].stringValue, call->args[2].intValue);
}

int Generics::sheepCallSetGameVariableInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setGameVariableInt(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::sheepCallSetNounVerbCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setNounVerbCount(call->args[0].stringValue, call->args[1].stringValue, (uint32)call->args[2].intValue);
}

int Generics::sheepCallSetTopicCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTopicCount(call->args[0].stringValue, call->args[1].stringValue, (uint32)call->args[2].intValue);
}

int Generics::sheepCallIncNounVerbCountBoth(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->incNounVerbCountBoth(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetNounVerbCountBoth(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setNounVerbCountBoth(call->args[0].stringValue, call->args[1].stringValue, (uint32)call->args[2].intValue);
}

int Generics::sheepCallTriggerNounVerb(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->triggerNounVerb(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallWasLastLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->wasLastLocation(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallWasLastTime(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->wasLastTime(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDrawFilledRect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->drawFilledRect(call->args[0].intValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue, (uint8)call->args[4].intValue, (uint8)call->args[5].intValue, (uint8)call->args[6].intValue);
}

int Generics::sheepCallFollowOnDrivingMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->followOnDrivingMap(call->args[0].intValue);
}

int Generics::sheepCallGetRandomFloat(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getRandomFloat(&call->result->floatValue, call->args[0].floatValue, call->args[1].floatValue);
}

int Generics::sheepCallGetRandomInt(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getRandomInt(&call->result->intValue, call->args[0].intValue, call->args[1].intValue);
}

int Generics::sheepCallPlayFullScreenMovie(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playMovie(call->preload, call->wait, call->args[0].stringValue, true, true);
}

int Generics::sheepCallPlayFullScreenMovieX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playMovie(call->preload, call->wait, call->args[0].stringValue, true, call->args[1].intValue != 0);
}

int Generics::sheepCallPlayMovie(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playMovie(call->preload, call->wait, call->args[0].stringValue, false, true);
}

int Generics::sheepCallSetVerbModal(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setVerbModal(call->args[0].intValue);
}

int Generics::sheepCallSidneySearchLoadSubject(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->sidneySearchLoadSubject(call->args[0].stringValue);
}

int Generics::sheepCallStartVerbCancel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startVerbCancel();
}

int Generics::sheepCallStopVerbCancel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopVerbCancel();
}

int Generics::sheepCallDumpInsetNames(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpInsetNames();
}

int Generics::sheepCallHideInset(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->hideInset();
}

int Generics::sheepCallHidePlate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->hidePlate(call->args[0].stringValue);
}

int Generics::sheepCallShowInset(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showInset(call->args[0].stringValue);
}

int Generics::sheepCallShowPlate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showPlate(call->args[0].stringValue);
}

int Generics::sheepCallCombineInvItems(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->combineInvItems(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue);
}

int Generics::sheepCallDoesEgoHaveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesEgoHaveInvItem(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDoesGabeHaveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesGabeHaveInvItem(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDoesGraceHaveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesGraceHaveInvItem(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDumpEgoActiveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpEgoActiveInvItem();
}

int Generics::sheepCallEgoTakeInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->egoTakeInvItem(call->args[0].stringValue);
}

int Generics::sheepCallHideInventory(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->hideInventory();
}

int Generics::sheepCallInventoryInspect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->inventoryInspect(call->args[0].stringValue);
}

int Generics::sheepCallInventoryUnInspect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->inventoryUnInspect();
}

int Generics::sheepCallIsActiveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActiveInvItem(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallIsTopLayerInventory(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isTopLayerInventory(&call->result->intValue);
}

int Generics::sheepCallSetEgoActiveInvItem(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setEgoActiveInvItem(call->args[0].stringValue);
}

int Generics::sheepCallSetInvItemStatus(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setInvItemStatus(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetPamphletPage(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPamphletPage(call->args[0].intValue);
}

int Generics::sheepCallTurnLSRPageLeft(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->turnLSRPageLeft();
}

int Generics::sheepCallTurnLSRPageRight(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->turnLSRPageRight();
}

int Generics::sheepCallShowInventory(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showInventory();
}

int Generics::sheepCallBuildModelLodKeys(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->buildModelLodKeys(call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].intValue);
}

int Generics::sheepCallClearModelShadowTexture(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadowTexture(0, call->args[0].stringValue, "");
}

int Generics::sheepCallClearPropGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearPropGAS(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallDisableHitTestModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setHitTestModelEnabled(call->args[0].stringValue, false);
}

int Generics::sheepCallDisableModelShadow(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadowEnabled(call->args[0].stringValue, false);
}

int Generics::sheepCallDoesModelExist(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesModelExist(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDoesSceneModelExist(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesSceneModelExist(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallDoesActorExist(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesActorExist(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallAddModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addModel(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallAddActor(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addActor(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallAddPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addPosition(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallDumpModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpModel(call->args[0].stringValue);
}

int Generics::sheepCallDumpModelNames(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpModelNames();
}

int Generics::sheepCallDumpSceneModelNames(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpSceneModelNames();
}

int Generics::sheepCallEnableHitTestModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setHitTestModelEnabled(call->args[0].stringValue, true);
}

int Generics::sheepCallEnableModelShadow(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadowEnabled(call->args[0].stringValue, true);
}

int Generics::sheepCallHideAllModels(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setAllModelsVisible(0);
}

int Generics::sheepCallHideModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelVisible(call->args[0].stringValue, 0);
}

int Generics::sheepCallHideModelGroup(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelGroupVisible(call->args[0].stringValue, 0);
}

int Generics::sheepCallHideSceneModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSceneModelVisible(call->args[0].stringValue, 0);
}

int Generics::sheepCallIsModelVisible(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isModelVisible(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallIsSceneModelVisible(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isSceneModelVisible(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallSetPropGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPropGAS(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetModelAmbientRange(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelAmbientRange(call->args[0].stringValue, call->args[1].floatValue);
}

int Generics::sheepCallSetModelLighting(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelLighting(call->args[0].stringValue, call->args[1].floatValue, call->args[2].intValue, call->args[3].intValue, call->args[4].intValue);
}

int Generics::sheepCallSetModelShadowTexture(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelShadowTexture(call->preload, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallShowAllModels(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setAllModelsVisible(1);
}

int Generics::sheepCallShowModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelVisible(call->args[0].stringValue, 1);
}

int Generics::sheepCallShowModelGroup(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setModelGroupVisible(call->args[0].stringValue, 1);
}

int Generics::sheepCallShowSceneModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSceneModelVisible(call->args[0].stringValue, 1);
}

int Generics::sheepCallStartPropFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startPropFidget(call->args[0].stringValue);
}

int Generics::sheepCallStopPropFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopPropFidget(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallAddStreamContent(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addStreamContent(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallAddStreamOutput(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addStreamOutput(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallClearStreamContent(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearStreamContent(call->args[0].stringValue);
}

int Generics::sheepCallClearStreamOutput(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearStreamOutput(call->args[0].stringValue);
}

int Generics::sheepCallDisableStream(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->disableStream(call->args[0].stringValue);
}

int Generics::sheepCallEnableStream(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableStream(call->args[0].stringValue);
}

int Generics::sheepCallHideReportGraph(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setReportGraphShown(call->args[0].stringValue, 0);
}

int Generics::sheepCallRemoveStreamContent(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->removeStreamContent(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallRemoveStreamOutput(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->removeStreamOutput(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetStreamAction(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setStreamAction(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetStreamFilename(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setStreamFilename(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetStreamFileTruncate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setStreamFileTruncate(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::sheepCallShowReportGraph(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setReportGraphShown(call->args[0].stringValue, 1);
}

int Generics::sheepCallCallSceneFunction(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->callSceneFunction(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallDumpLocations(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpLocations();
}

int Generics::sheepCallDumpPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpPosition(call->args[0].stringValue);
}

int Generics::sheepCallDumpPositions(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpPositions();
}

int Generics::sheepCallDumpTimes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpTimes();
}

int Generics::sheepCallReEnter(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->reEnter(call->wait);
}

int Generics::sheepCallSetAspectRatio(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setAspectRatio(call->args[0].floatValue);
}

int Generics::sheepCallSetGlobalLight(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setGlobalLight(call->args[0].floatValue, call->args[1].floatValue, call->args[2].floatValue);
}

int Generics::sheepCallSetLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setLocation(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallSetLocationTime(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setLocationTime(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::sheepCallSetScene(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setScene(call->preload, call->args[0].stringValue, true);
}

int Generics::sheepCallSetSceneNoPreloadTextures(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setScene(call->preload, call->args[0].stringValue, false);
}

int Generics::sheepCallSetTime(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTime(call->wait, call->args[0].stringValue);
}

int Generics::sheepCallUploadSceneLightmaps(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->uploadSceneLightmaps(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallWarp(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->warp(call->wait, call->args[0].stringValue, false, 0);
}

int Generics::sheepCallDisableSound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableSound(call->args[0].stringValue, 0);
}

int Generics::sheepCallEnableSound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableSound(call->args[0].stringValue, 1);
}

int Generics::sheepCallGetVolume(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getVolume(&call->result->intValue, call->args[0].stringValue);
}

int Generics::sheepCallPlaySound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playSound(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::sheepCallPlaySoundTrack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playSoundTrack(call->preload, call->args[0].stringValue);
}

int Generics::sheepCallSetVolume(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setVolume(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::sheepCallStopAllSounds(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAllSounds();
}

int Generics::sheepCallStopAllSoundTracks(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAllSoundTracks();
}

int Generics::sheepCallStopSound(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopSound(call->args[0].stringValue);
}

int Generics::sheepCallStopSoundTrack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopSoundTrack(call->wait, call->args[0].stringValue);
}

} // End of namespace Gk3
