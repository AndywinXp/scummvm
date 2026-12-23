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
#include "gk3/sheep/sheep_value.h"

namespace Gk3 {

int Generics::callBlink(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->blink(call->preload, call->args[0].stringValue, "");
}

int Generics::callBlinkX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->blink(call->preload, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callChangeShoes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->changeShoes(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callClearMood(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearMood(call->args[0].stringValue);
}

int Generics::callClearRegion(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearRegion(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].floatValue, call->args[3].stringValue);
}

int Generics::callActionWaitClearRegion(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->actionWaitClearRegion(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].floatValue, call->args[3].stringValue);
}

int Generics::callHandsOffWalker(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->handsOffWalker(call->wait, call->args[0].stringValue);
}

int Generics::callSetBoundaryMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setBoundaryMap(call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].floatValue);
}

int Generics::callClownShoes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setClownShoes(call->args[0].stringValue, 1);
}

int Generics::callDisableEyeJitter(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->disableEyeJitter(call->args[0].stringValue);
}

int Generics::callDumpActor(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActor(call->args[0].stringValue);
}

int Generics::callDumpActorPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActorPosition(call->args[0].stringValue);
}

int Generics::callEnableEyeJitter(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableEyeJitter(call->args[0].stringValue);
}

int Generics::callExpression(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->expression(call->preload, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callEyeJitter(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->eyeJitter(call->args[0].stringValue);
}

int Generics::callGetEgoCurrentLocationCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getEgoCurrentLocationCount(&call->result->intValue);
}

int Generics::callGetEgoLocationCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getEgoLocationCount(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callGetEgoName(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getEgoName(&call->result->stringValue);
}

int Generics::callGetIndexedPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getIndexedPosition(&call->result->stringValue, call->args[0].intValue);
}

int Generics::callGetPositionCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getPositionCount(&call->result->intValue);
}

int Generics::callGlance(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->glance(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callGlanceX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->glanceX(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue, call->args[4].intValue, call->args[5].intValue);
}

int Generics::callInitEgoPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->initEgoPosition(call->args[0].stringValue);
}

int Generics::callIsActorAtLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorAtLocation(&call->result->intValue, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callIsActorNear(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorNear(call->preload, &call->result->intValue, call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue, 0);
}

int Generics::callIsCurrentEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isCurrentEgo(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callIsWalkingActorNear(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorNear(call->preload, &call->result->intValue, call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue, 1);
}

int Generics::callLookitActor(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitActor(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitActorQuick(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitActor(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 1);
}

int Generics::callLookitCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitCameraAngle(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitCancel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitCancel(call->args[0].stringValue);
}

int Generics::callLookitLock(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitLock(call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue);
}

int Generics::callLookitModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitModel(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitModelQuick(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitModel(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 1);
}

int Generics::callLookitModelX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitModelX(call->args[0].stringValue, call->args[1].stringValue, call->args[2].intValue, call->args[3].stringValue, call->args[4].floatValue, call->args[5].floatValue, call->args[6].floatValue, call->args[7].stringValue, call->args[8].floatValue, 0);
}

int Generics::callLookitModelQuickX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitModelX(call->args[0].stringValue, call->args[1].stringValue, call->args[2].intValue, call->args[3].stringValue, call->args[4].floatValue, call->args[5].floatValue, call->args[6].floatValue, call->args[7].stringValue, call->args[8].floatValue, 1);
}

int Generics::callLookitMouse(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitMouse(call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue, 0);
}

int Generics::callLookitNoun(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitNoun(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitNounQuick(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitNoun(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 1);
}

int Generics::callLookitPlayer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitPlayer(call->args[0].stringValue, call->args[1].stringValue, call->args[2].floatValue, 0);
}

int Generics::callLookitPoint(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitPoint(call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].stringValue, call->args[5].floatValue, 0);
}

int Generics::callLookitSceneModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitSceneModel(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 0);
}

int Generics::callLookitSceneModelQuick(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitSceneModel(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].floatValue, 1);
}

int Generics::callLookitUnlock(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->lookitUnlock(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callNormalShoes(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setClownShoes(call->args[0].stringValue, 0);
}

int Generics::callSetActorLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setActorLocation(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetActorOnMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setActorOnMap(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::callIsActorOnMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorOnMap(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callSetActorOffstage(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setActorOffstage(call->args[0].stringValue);
}

int Generics::callIsActorOffstage(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isActorOffstage(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callSetActorPosition(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setActorPosition(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setEgo(call->args[0].stringValue);
}

int Generics::callSetEgoLocationCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setEgoLocationCount(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::callSetEyeOffsets(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setEyeOffsets(call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].floatValue);
}

int Generics::callSetIdleGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setIdleGAS(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetListenGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setListenGAS(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetMood(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setMood(call->preload, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetNextEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setNextEgo();
}

int Generics::callSetPrevEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPrevEgo();
}

int Generics::callSetTalkGAS(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setTalkGAS(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSetWalkAnim(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkAnim(call->preload, call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue, call->args[3].stringValue, call->args[4].stringValue);
}

int Generics::callStartIdleFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startIdleFidget(call->wait, call->args[0].stringValue);
}

int Generics::callStartListenFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startListenFidget(call->wait, call->args[0].stringValue);
}

int Generics::callStartTalkFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startTalkFidget(call->wait, call->args[0].stringValue);
}

int Generics::callStopFidget(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopFidget(call->wait, call->args[0].stringValue);
}

int Generics::callTurnHead(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->turnHead(call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callTurnToModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->turnToModel(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkerBoundaryBlockModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryModelBlocked(call->args[0].stringValue, 1);
}

int Generics::callWalkerBoundaryUnblockModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryModelBlocked(call->args[0].stringValue, 0);
}

int Generics::callWalkerBoundaryBlockRegion(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryRegionBlocked(call->args[0].intValue, call->args[1].intValue, 1);
}

int Generics::callWalkerBoundaryUnblockRegion(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryRegionBlocked(call->args[0].intValue, call->args[1].intValue, 0);
}

int Generics::callWalkNear(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkNear(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkNearModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkNearModel(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkTo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkTo(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkToAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkToAnimation(call->preload, call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkToSeeModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkToSeeModel(call->wait, call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callWalkToXZ(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->walkToXZ(call->wait, call->args[0].stringValue, call->args[1].floatValue, call->args[2].floatValue);
}

int Generics::callWasEgoEverInLocation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->wasEgoEverInLocation(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callAddCaptionDefault(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addCaptionDefault(call->args[0].stringValue);
}

int Generics::callAddCaptionEgo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addCaptionEgo(call->args[0].stringValue);
}

int Generics::callAddCaptionVoiceOver(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addCaptionVoiceOver(call->args[0].stringValue);
}

int Generics::callAnimEvent(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->animEvent(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callClearCaptionText(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearCaptionText();
}

int Generics::callContinueDialogue(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->continueDialogue(call->preload, call->wait, call->args[0].intValue, 1);
}

int Generics::callContinueDialogueNoFidgets(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->continueDialogue(call->preload, call->wait, call->args[0].intValue, 0);
}

int Generics::callDisableInterpolation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setInterpolationEnabled(0);
}

int Generics::callDumpAnimator(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpAnimator();
}

int Generics::callEnableInterpolation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setInterpolationEnabled(1);
}

int Generics::callEndConversation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->endConversation(call->wait);
}

int Generics::callLoopAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startAnimationCommon(call->preload, nullptr, -1, 1, 0, call->args[0].stringValue);
}

int Generics::callSetConversation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConversation(call->wait, call->args[0].stringValue);
}

int Generics::callStartAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startAnimationCommon(call->preload, call->wait, -1, 0, 0, call->args[0].stringValue);
}

int Generics::callStartDialogue(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startDialogue(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue, 1);
}

int Generics::callStartDialogueNoFidgets(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startDialogue(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue, 0);
}

int Generics::callStartMom(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startMom(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::callStartMorphAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startMorphAnimation(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue);
}

int Generics::callStartMoveAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startAnimationCommon(call->preload, call->wait, -1, 0, 1, call->args[0].stringValue);
}

int Generics::callStartVoiceOver(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startVoiceOver(call->preload, call->wait, call->args[0].stringValue, call->args[1].intValue);
}

int Generics::callStartYak(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startYak(call->preload, call->wait, call->args[0].stringValue);
}

int Generics::callStopAllAnimations(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAllAnimations();
}

int Generics::callStopAllMorphAnimations(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAllMorphAnimations();
}

int Generics::callStopAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopAnimation(call->args[0].stringValue);
}

int Generics::callStopMorphAnimation(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->stopMorphAnimation(call->args[0].stringValue);
}

int Generics::callAddPath(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addPath(call->args[0].stringValue);
}

int Generics::callDoesSidneyFileExist(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->doesSidneyFileExist(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callDumpBuildInfo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpBuildInfo();
}

int Generics::callDumpDriverInfo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpDriverInfo();
}

int Generics::callDumpLayerStack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpLayerStack();
}

int Generics::callEdit(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->edit(call->args[0].stringValue);
}

int Generics::callExtract(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->extract(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callExtractResourceDir(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->extractResourceDir(call->args[0].stringValue);
}

int Generics::callForceQuitGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->forceQuitGame();
}

int Generics::callFullReset(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->fullReset();
}

int Generics::callFullScanPaths(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->fullScanPaths();
}

int Generics::callHideDeathLayer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDeathLayerShown(0);
}

int Generics::callInitMainGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->initMainGame();
}

int Generics::callLoadGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->loadGame(call->args[0].stringValue);
}

int Generics::callNeedDiscResources(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->needDiscResources(call->args[0].intValue);
}

int Generics::callOpen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->open(call->args[0].stringValue);
}

int Generics::callQuitGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->quitGame();
}

int Generics::callRefreshScreen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->refreshScreen();
}

int Generics::callRescanPaths(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->rescanPaths();
}

int Generics::callRestartGK3(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->restartGK3();
}

int Generics::callSaveGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveGame(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSaveGameBinary(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveGameBinary(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callSaveGameText(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->saveGameText(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callScreenShot(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->screenShot(0);
}

int Generics::callScreenShotFront(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->screenShot(1);
}

int Generics::callScreenShotFrontX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->screenShotX(1, call->args[0].stringValue);
}

int Generics::callScreenShotX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->screenShotX(0, call->args[0].stringValue);
}

int Generics::callShowBinocs(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showBinocs();
}

int Generics::callShowDeathLayer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDeathLayerShown(1);
}

int Generics::callShowDrivingInterface(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showDrivingInterface();
}

int Generics::callShowSidney(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->showSidney();
}

int Generics::callStartGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->startGame();
}

int Generics::callTitleScreen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->titleScreen();
}

int Generics::callFinishedScreen(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->finishedScreen();
}

int Generics::callVerifyActions(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->verifyActions();
}

int Generics::callVerifyBarns(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->verifyBarns();
}

int Generics::callVerifySaveGame(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->verifySaveGame(call->args[0].stringValue);
}

int Generics::callCameraBoundaryBlockModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraBoundaryModelBlocked(call->args[0].stringValue, 1);
}

int Generics::callCameraBoundaryUnblockModel(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraBoundaryModelBlocked(call->args[0].stringValue, 0);
}

int Generics::callClearForcedCameraCuts(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearForcedCameraCuts();
}

int Generics::callCutToCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->cutToCameraAngle(call->args[0].stringValue, 0);
}

int Generics::callCutToCameraAngleX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->cutToCameraAngleX(call->args[0].floatValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].floatValue);
}

int Generics::callDefaultInspect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->defaultInspect(call->wait, call->args[0].stringValue);
}

int Generics::callDisableCameraBoundaries(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->disableCameraBoundaries();
}

int Generics::callInspectModelUsingAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->inspectModelUsingAngle(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callDumpCamera(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpCamera();
}

int Generics::callDumpCameraAngles(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpCameraAngles();
}

int Generics::callEnableCameraBoundaries(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->enableCameraBoundaries();
}

int Generics::callForceCutToCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->cutToCameraAngle(call->args[0].stringValue, 1);
}

int Generics::callGetCameraAngleCount(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getCameraAngleCount(&call->result->intValue);
}

int Generics::callSetCameraAngleType(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraAngleType(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callGetCameraClipBack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getCameraClipBack(&call->result->floatValue);
}

int Generics::callGetCameraClipFront(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getCameraClipFront(&call->result->floatValue);
}

int Generics::callGetCameraFOV(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getCameraFOV(&call->result->floatValue);
}

int Generics::callGetIndexedCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getIndexedCameraAngle(&call->result->stringValue, call->args[0].intValue);
}

int Generics::callGlideToCameraAngle(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->glideToCameraAngle(call->wait, call->args[0].stringValue, 0.0f);
}

int Generics::callGlideToCameraAngleX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->glideToCameraAngle(call->wait, call->args[0].stringValue, call->args[1].floatValue);
}

int Generics::callInspectObject(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->inspectObject(call->wait);
}

int Generics::callIsCameraGlideEnabled(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->isCameraGlideEnabled(&call->result->intValue);
}

int Generics::callSetCameraClipBack(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraClipBack(call->args[0].floatValue);
}

int Generics::callSetCameraClipFront(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraClipFront(call->args[0].floatValue);
}

int Generics::callSetCameraFOV(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraFOV(call->args[0].floatValue);
}

int Generics::callSetCameraGlide(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraGlide(call->args[0].intValue);
}

int Generics::callClearDefaultDialogueCamera(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearDefaultDialogueCamera();
}

int Generics::callClearDialogueCameras(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearDialogueCameras();
}

int Generics::callSetDefaultDialogueCamera(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDefaultDialogueCamera(call->args[0].stringValue);
}

int Generics::callSetDialogueCameras(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setDialogueCameras(call->args[0].stringValue);
}

int Generics::callSetForcedCameraCuts(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setForcedCameraCuts(call->args[0].intValue);
}

int Generics::callUnInspect(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->unInspect(call->wait);
}

int Generics::callCreateCameraAngleGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->createCameraAngleGizmo(&call->result->stringValue);
}

int Generics::callCreateCameraAngleGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->createCameraAngleGizmoX(&call->result->stringValue, call->args[0].floatValue, call->args[1].floatValue, call->args[2].floatValue, call->args[3].floatValue, call->args[4].floatValue);
}

int Generics::callCreatePositionGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->createPositionGizmo(&call->result->stringValue);
}

int Generics::callCreatePositionGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->createPositionGizmoX(&call->result->stringValue, call->args[0].floatValue, call->args[1].floatValue, call->args[2].floatValue);
}

int Generics::callHideCameraAngleGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraAngleGizmoShown(call->args[0].stringValue, 0);
}

int Generics::callHideConstruction(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConstructionShown(0);
}

int Generics::callHidePositionGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPositionGizmoShown(call->args[0].stringValue, 0);
}

int Generics::callHideWalkerBoundaryGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryGizmoShown(0);
}

int Generics::callSetSceneViewport(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setSceneViewport(call->args[0].intValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callShowCameraAngleGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setCameraAngleGizmoShown(call->args[0].stringValue, 1);
}

int Generics::callShowConstruction(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConstructionShown(1);
}

int Generics::callShowPositionGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setPositionGizmoShown(call->args[0].stringValue, 1);
}

int Generics::callShowWalkerBoundaryGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setWalkerBoundaryGizmoShown(1);
}

int Generics::callTextInspectCameraGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->textInspectCameraGizmo(call->args[0].stringValue);
}

int Generics::callTextInspectCameraGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->textInspectCameraGizmoX(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callTextInspectPositionGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->textInspectPositionGizmo(call->args[0].stringValue);
}

int Generics::callTextInspectPositionGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->textInspectPositionGizmoX(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue);
}

int Generics::callViewportInspectCameraGizmo(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->viewportInspectCameraGizmo(call->args[0].stringValue);
}

int Generics::callViewportInspectCameraGizmoX(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->viewportInspectCameraGizmoX(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue, call->args[4].intValue);
}

int Generics::callAddTemplate(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->addTemplate(call->args[0].stringValue, call->args[1].stringValue, call->args[2].intValue);
}

int Generics::callAlias(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->alias(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callBindDebugKey(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->bindDebugKey(call->args[0].stringValue, call->args[1].stringValue);
}

int Generics::callBlit(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->blit(call->args[0].stringValue, call->args[1].intValue, call->args[2].intValue, call->args[3].intValue, call->args[4].floatValue, call->args[5].floatValue);
}

int Generics::callClearConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearConsole();
}

int Generics::callClearConsoleBuffer(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearConsoleBuffer();
}

int Generics::callClearDebugFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->clearDebugFlag(call->args[0].stringValue);
}

int Generics::callCloseConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConsoleOpen(0);
}

int Generics::callDumpActionManager(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpActionManager();
}

int Generics::callDumpDebugFlags(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpDebugFlags();
}

int Generics::callDumpFile(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpFile(call->args[0].stringValue);
}

int Generics::callDumpFileMgr(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpFileMgr();
}

int Generics::callDumpFileSysTracker(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpFileSysTracker();
}

int Generics::callDumpRttiClass(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpRttiClass(call->args[0].stringValue);
}

int Generics::callDumpRttiInstance(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpRttiInstance(call->args[0].stringValue, call->args[1].intValue);
}

int Generics::callDumpUIStates(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpUIStates();
}

int Generics::callDumpPathFileMap(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpPathFileMap();
}

int Generics::callDumpUsedPaths(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpUsedPaths();
}

int Generics::callDumpUsedFiles(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->dumpUsedFiles();
}

int Generics::callGetDebugFlag(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getDebugFlag(&call->result->intValue, call->args[0].stringValue);
}

int Generics::callGetTimeMultiplier(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->getTimeMultiplier(&call->result->floatValue);
}

int Generics::callInsertConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->insertConsole(call->args[0].stringValue);
}

int Generics::callOpenConsole(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->setConsoleOpen(1);
}

int Generics::callPlayCommand(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->playCommand(call->args[0].stringValue);
}

int Generics::callPreload(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->preloadFile(call->args[0].stringValue, "");
}

int Generics::callPreloadEntireSheepFile(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->preloadSheepFile(call->args[0].stringValue);
}

int Generics::callPreloadNVC(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->preloadNVC(call->args[0].stringValue, call->args[1].stringValue, call->args[2].stringValue);
}

int Generics::callPreloadSheep(SheepCall *call) {
	return g_engine->getApp()->getGenerics()->preloadSheepFunction(call->args[0].stringValue, call->args[1].stringValue);
}

} // End of namespace Gk3
