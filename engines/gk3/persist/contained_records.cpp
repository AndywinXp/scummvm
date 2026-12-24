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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/persist/class_info.h"

namespace Gk3 {

struct ContainedTable {
	const char *className;
	const ContainedRecord *records;
	int32 count;
};

static const ContainedRecord kContainedTopicPopupCallback[] = {
	{"Callback", 0},
};

static const ContainedRecord kContainedActionMgr[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedActor[] = {
	{"AnimProp", 0}, {"ModelObject", 0}, {"CameraAngleSpec", 48},
};

static const ContainedRecord kContainedActorFace[] = {
	{"GNotifyTarget", 100}, {"GNotifyTarget", 304}, {"GNotifyTarget", 364}, {"GNotifyTarget", 780}, {"GNotifyTarget", 944}, {"GNotifyTarget", 1112},
};

static const ContainedRecord kContainedActorFidget[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedActorLookit[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedActorSchedule[] = {
	{"Timer", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedActorWalker[] = {
	{"GNotifyTarget", 0}, {"PathWalker", 408},
};

static const ContainedRecord kContainedAnimatedControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedAnimator[] = {
	{"GNotifyTarget", 0}, {"BroadcastTarget", 12},
};

static const ContainedRecord kContainedAnimGasProp[] = {
	{"AnimProp", 0}, {"ModelObject", 0}, {"CameraAngleSpec", 48}, {"GNotifyTarget", 92},
};

static const ContainedRecord kContainedAnimProp[] = {
	{"ModelObject", 0}, {"CameraAngleSpec", 48},
};

static const ContainedRecord kContainedStripSequence[] = {
	{"AnimSequence", 0},
};

static const ContainedRecord kContainedSeriesSequence[] = {
	{"AnimSequence", 0},
};

static const ContainedRecord kContainedAnimSequencer[] = {
	{"BroadcastTarget", 0},
};

static const ContainedRecord kContainedApp[] = {
	{"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 12},
};

static const ContainedRecord kContainedAnimNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedChooseWalkNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedClearMoodNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedDlgNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedExpressionNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedGlanceNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedGotoNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedHdrNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedIfNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedLabelNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedListNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedLocationNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedLookAtNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedLoopNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedMathNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedNewIdleNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedOneOfNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedResetIPOSNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedSetMoodNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedStopLookAtNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedTurnHeadNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedWaitNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedWalkToNode[] = {
	{"ScrNode", 0},
};

static const ContainedRecord kContainedCleanupScript[] = {
	{"CScript", 0}, {"GNotifyTarget", 0}, {"BroadcastTarget", 12},
};

static const ContainedRecord kContainedAutoScript[] = {
	{"CScript", 0}, {"GNotifyTarget", 0}, {"BroadcastTarget", 12},
};

static const ContainedRecord kContainedBackgroundControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedBarnFileMgr[] = {
	{"GFileMgr", 0},
};

static const ContainedRecord kContainedBridgeViewport[] = {
	{"Viewport", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedButton[] = {
	{"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 72},
};

static const ContainedRecord kContainedToggleButton[] = {
	{"Button", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 72},
};

static const ContainedRecord kContainedHoldButton[] = {
	{"Button", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 72},
};

static const ContainedRecord kContainedCallbackMgr[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedCameraController[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedCameraControllerPopper[] = {
	{"Callback", 0},
};

static const ContainedRecord kContainedUserCameraController[] = {
	{"CameraController", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedUserSceneController[] = {
	{"UserCameraController", 0}, {"CameraController", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0},
	{"BroadcastTarget", 0}, {"LockedDragUtil", 240},
};

static const ContainedRecord kContainedCaption[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 44},
};

static const ContainedRecord kContainedCaptionMgr[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"ColorControl", 424}, {"Control", 424},
	{"EventHandler", 424}, {"BroadcastTarget", 424},
};

static const ContainedRecord kContainedStaticConfig[] = {
	{"ConfigFile", 0}, {"ConfigParser", 0},
};

static const ContainedRecord kContainedConfigFile[] = {
	{"ConfigParser", 0},
};

static const ContainedRecord kContainedMiniConsoleDisplay[] = {
	{"TextControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedMiniConsoleCommand[] = {
	{"SingleLineEditBox", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedMiniConsole[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedBasicConstrainer[] = {
	{"Constrainer", 0},
};

static const ContainedRecord kContainedControl[] = {
	{"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedColorControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSpriteControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedTextControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedFadingTextControl[] = {
	{"TextControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedMouseTrap[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedConversation[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedCScript[] = {
	{"GNotifyTarget", 0}, {"BroadcastTarget", 12},
};

static const ContainedRecord kContainedCursor[] = {
	{"GMousePainter", 0}, {"GNotifyTarget", 76}, {"AnimSequencer", 100}, {"BroadcastTarget", 100}, {"CursorSpec", 124}, {"CursorSpec", 156},
	{"LocalTimer", 196}, {"Timer", 196}, {"BroadcastTarget", 196}, {"LocalTimer", 276}, {"Timer", 276}, {"BroadcastTarget", 276}, {"AlphaFader", 336},
	{"FakeControl", 392}, {"Control", 392}, {"EventHandler", 392}, {"BroadcastTarget", 392},
};

static const ContainedRecord kContainedFakeControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedLocalTimer[] = {
	{"Timer", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedCyclerControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedDialogueLine[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedDialogueSeq[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedDialogueMgr[] = {
	{"BroadcastTarget", 0},
};

static const ContainedRecord kContainedPathFollower[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSingleLineEditBox[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedMultiLineEditBox[] = {
	{"SingleLineEditBox", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedEventHandler[] = {
	{"BroadcastTarget", 0},
};

static const ContainedRecord kContainedFileMgr[] = {
	{"GFileMgr", 0},
};

static const ContainedRecord kContainedGameEngine[] = {
	{"GEngine", 0}, {"GNotifyTarget", 0},
};

static const ContainedRecord kContainedGameLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedActionSkipper[] = {
	{"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedHandsOffControl[] = {
	{"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedGenericWaiter[] = {
	{"GenericWaiter", 0}, {"GNotifyTarget", 8},
};

static const ContainedRecord kContainedGenericWarper[] = {
	{"GenericWaiterAction", 0}, {"GNotifyTarget", 4},
};

static const ContainedRecord kContainedGenericActionWaiter[] = {
	{"GenericWaiterAction", 0}, {"GNotifyTarget", 4},
};

static const ContainedRecord kContainedLayerOpener[] = {
	{"GenericWaiterAction", 0},
};

static const ContainedRecord kContainedLayerCloser[] = {
	{"GenericWaiterAction", 0},
};

static const ContainedRecord kContainedGenericFSM[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedGenericActionFSM[] = {
	{"GenericFSM", 0}, {"GNotifyTarget", 0},
};

static const ContainedRecord kContainedGenericTimer[] = {
	{"Timer", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedGenerics[] = {
	{"BroadcastTarget", 28}, {"GenericWaiter", 28}, {"GNotifyTarget", 36},
};

static const ContainedRecord kContainedHeadTurn[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedHookControl[] = {
	{"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedStackedHookControl[] = {
	{"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedInset[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedPrivateBottomLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedPauseCookie[] = {
	{"GPauseCookie", 0},
};

static const ContainedRecord kContainedUITranslator[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedLayer[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedListBox[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"ScrollTarget", 208}, {"SpriteControl", 264}, {"Control", 264}, {"EventHandler", 264}, {"BroadcastTarget", 264},
};

static const ContainedRecord kContainedTextBox[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedTitleBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"ColorControl", 216}, {"Control", 216}, {"EventHandler", 216}, {"BroadcastTarget", 216}, {"Button", 268}, {"SpriteControl", 268}, {"Control", 268},
	{"EventHandler", 268}, {"BroadcastTarget", 268}, {"GNotifyTarget", 340}, {"TextBox", 424}, {"Control", 424}, {"EventHandler", 424},
	{"BroadcastTarget", 424},
};

static const ContainedRecord kContainedSaveGameEditControl[] = {
	{"SingleLineEditBox", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedMenu[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"BackgroundControl", 356},
	{"Control", 356}, {"EventHandler", 356}, {"BroadcastTarget", 356},
};

static const ContainedRecord kContainedPauseLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedFinishedLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedModelObject[] = {
	{"CameraAngleSpec", 48},
};

static const ContainedRecord kContainedMovieControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 44},
};

static const ContainedRecord kContainedObserver[] = {
	{"Multilink", 0},
};

static const ContainedRecord kContainedSubject[] = {
	{"Multilink", 0},
};

static const ContainedRecord kContainedParentControl[] = {
	{"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedPathFileMgr[] = {
	{"GSimpleFileMgr", 0}, {"GFileMgr", 0},
};

static const ContainedRecord kContainedPlate[] = {
	{"CyclerControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedCameraBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
};

static const ContainedRecord kContainedSelectionDisplayBox[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"ColorControl", 308}, {"Control", 308}, {"EventHandler", 308}, {"BroadcastTarget", 308}, {"AppearanceUtil", 372},
};

static const ContainedRecord kContainedSoundOptionsBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"LockedDragUtil", 264},
};

static const ContainedRecord kContainedAdvancedGraphicsOptionsBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SpriteControl", 296}, {"Control", 296}, {"EventHandler", 296}, {"BroadcastTarget", 296}, {"LockedDragUtil", 368}, {"TextControl", 388},
	{"Control", 388}, {"EventHandler", 388}, {"BroadcastTarget", 388}, {"TextControl", 476}, {"Control", 476}, {"EventHandler", 476},
	{"BroadcastTarget", 476},
};

static const ContainedRecord kContainedGraphicsOptionsBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"AdvancedGraphicsOptionsBar", 208}, {"ParentControl", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208},
	{"BroadcastTarget", 208}, {"GNotifyTarget", 404}, {"SpriteControl", 504}, {"Control", 504}, {"EventHandler", 504}, {"BroadcastTarget", 504},
	{"LockedDragUtil", 576}, {"TextControl", 596}, {"Control", 596}, {"EventHandler", 596}, {"BroadcastTarget", 596}, {"TextControl", 684},
	{"Control", 684}, {"EventHandler", 684}, {"BroadcastTarget", 684}, {"SpriteControl", 808}, {"Control", 808}, {"EventHandler", 808},
	{"BroadcastTarget", 808}, {"LockedDragUtil", 888}, {"TextControl", 908}, {"Control", 908}, {"EventHandler", 908}, {"BroadcastTarget", 908},
	{"TextControl", 996}, {"Control", 996}, {"EventHandler", 996}, {"BroadcastTarget", 996},
};

static const ContainedRecord kContainedGameOptionsBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
};

static const ContainedRecord kContainedAdvancedOptionsBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SoundOptionsBar", 208}, {"ParentControl", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208},
	{"GNotifyTarget", 404}, {"LockedDragUtil", 472}, {"GraphicsOptionsBar", 532}, {"ParentControl", 532}, {"SpriteControl", 532}, {"Control", 532},
	{"EventHandler", 532}, {"BroadcastTarget", 532}, {"GNotifyTarget", 728}, {"AdvancedGraphicsOptionsBar", 740}, {"ParentControl", 740},
	{"SpriteControl", 740}, {"Control", 740}, {"EventHandler", 740}, {"BroadcastTarget", 740}, {"GNotifyTarget", 936}, {"SpriteControl", 1036},
	{"Control", 1036}, {"EventHandler", 1036}, {"BroadcastTarget", 1036}, {"LockedDragUtil", 1108}, {"TextControl", 1128}, {"Control", 1128},
	{"EventHandler", 1128}, {"BroadcastTarget", 1128}, {"TextControl", 1216}, {"Control", 1216}, {"EventHandler", 1216}, {"BroadcastTarget", 1216},
	{"SpriteControl", 1340}, {"Control", 1340}, {"EventHandler", 1340}, {"BroadcastTarget", 1340}, {"LockedDragUtil", 1420}, {"TextControl", 1440},
	{"Control", 1440}, {"EventHandler", 1440}, {"BroadcastTarget", 1440}, {"TextControl", 1528}, {"Control", 1528}, {"EventHandler", 1528},
	{"BroadcastTarget", 1528}, {"GameOptionsBar", 1620}, {"ParentControl", 1620}, {"SpriteControl", 1620}, {"Control", 1620}, {"EventHandler", 1620},
	{"BroadcastTarget", 1620}, {"GNotifyTarget", 1816},
};

static const ContainedRecord kContainedOptionsBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"AdvancedOptionsBar", 208}, {"ParentControl", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208},
	{"GNotifyTarget", 404}, {"SoundOptionsBar", 416}, {"ParentControl", 416}, {"SpriteControl", 416}, {"Control", 416}, {"EventHandler", 416},
	{"BroadcastTarget", 416}, {"GNotifyTarget", 612}, {"LockedDragUtil", 680}, {"GraphicsOptionsBar", 740}, {"ParentControl", 740},
	{"SpriteControl", 740}, {"Control", 740}, {"EventHandler", 740}, {"BroadcastTarget", 740}, {"GNotifyTarget", 936},
	{"AdvancedGraphicsOptionsBar", 948}, {"ParentControl", 948}, {"SpriteControl", 948}, {"Control", 948}, {"EventHandler", 948},
	{"BroadcastTarget", 948}, {"GNotifyTarget", 1144}, {"SpriteControl", 1244}, {"Control", 1244}, {"EventHandler", 1244}, {"BroadcastTarget", 1244},
	{"LockedDragUtil", 1316}, {"TextControl", 1336}, {"Control", 1336}, {"EventHandler", 1336}, {"BroadcastTarget", 1336}, {"TextControl", 1424},
	{"Control", 1424}, {"EventHandler", 1424}, {"BroadcastTarget", 1424}, {"SpriteControl", 1548}, {"Control", 1548}, {"EventHandler", 1548},
	{"BroadcastTarget", 1548}, {"LockedDragUtil", 1628}, {"TextControl", 1648}, {"Control", 1648}, {"EventHandler", 1648}, {"BroadcastTarget", 1648},
	{"TextControl", 1736}, {"Control", 1736}, {"EventHandler", 1736}, {"BroadcastTarget", 1736}, {"GameOptionsBar", 1828}, {"ParentControl", 1828},
	{"SpriteControl", 1828}, {"Control", 1828}, {"EventHandler", 1828}, {"BroadcastTarget", 1828}, {"GNotifyTarget", 2024}, {"SpriteControl", 2132},
	{"Control", 2132}, {"EventHandler", 2132}, {"BroadcastTarget", 2132}, {"LockedDragUtil", 2204},
};

static const ContainedRecord kContainedRCBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"OptionsBar", 208}, {"ParentControl", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208},
	{"GNotifyTarget", 404}, {"AdvancedOptionsBar", 416}, {"ParentControl", 416}, {"SpriteControl", 416}, {"Control", 416}, {"EventHandler", 416},
	{"BroadcastTarget", 416}, {"GNotifyTarget", 612}, {"SoundOptionsBar", 624}, {"ParentControl", 624}, {"SpriteControl", 624}, {"Control", 624},
	{"EventHandler", 624}, {"BroadcastTarget", 624}, {"GNotifyTarget", 820}, {"LockedDragUtil", 888}, {"GraphicsOptionsBar", 948},
	{"ParentControl", 948}, {"SpriteControl", 948}, {"Control", 948}, {"EventHandler", 948}, {"BroadcastTarget", 948}, {"GNotifyTarget", 1144},
	{"AdvancedGraphicsOptionsBar", 1156}, {"ParentControl", 1156}, {"SpriteControl", 1156}, {"Control", 1156}, {"EventHandler", 1156},
	{"BroadcastTarget", 1156}, {"GNotifyTarget", 1352}, {"SpriteControl", 1452}, {"Control", 1452}, {"EventHandler", 1452}, {"BroadcastTarget", 1452},
	{"LockedDragUtil", 1524}, {"TextControl", 1544}, {"Control", 1544}, {"EventHandler", 1544}, {"BroadcastTarget", 1544}, {"TextControl", 1632},
	{"Control", 1632}, {"EventHandler", 1632}, {"BroadcastTarget", 1632}, {"SpriteControl", 1756}, {"Control", 1756}, {"EventHandler", 1756},
	{"BroadcastTarget", 1756}, {"LockedDragUtil", 1836}, {"TextControl", 1856}, {"Control", 1856}, {"EventHandler", 1856}, {"BroadcastTarget", 1856},
	{"TextControl", 1944}, {"Control", 1944}, {"EventHandler", 1944}, {"BroadcastTarget", 1944}, {"GameOptionsBar", 2036}, {"ParentControl", 2036},
	{"SpriteControl", 2036}, {"Control", 2036}, {"EventHandler", 2036}, {"BroadcastTarget", 2036}, {"GNotifyTarget", 2232}, {"SpriteControl", 2340},
	{"Control", 2340}, {"EventHandler", 2340}, {"BroadcastTarget", 2340}, {"LockedDragUtil", 2412}, {"TextControl", 2444}, {"Control", 2444},
	{"EventHandler", 2444}, {"BroadcastTarget", 2444}, {"TextControl", 2532}, {"Control", 2532}, {"EventHandler", 2532}, {"BroadcastTarget", 2532},
	{"TextControl", 2620}, {"Control", 2620}, {"EventHandler", 2620}, {"BroadcastTarget", 2620}, {"Button", 2760}, {"SpriteControl", 2760},
	{"Control", 2760}, {"EventHandler", 2760}, {"BroadcastTarget", 2760}, {"GNotifyTarget", 2832}, {"SpriteControl", 2916}, {"Control", 2916},
	{"EventHandler", 2916}, {"BroadcastTarget", 2916}, {"CameraBar", 2988}, {"ParentControl", 2988}, {"SpriteControl", 2988}, {"Control", 2988},
	{"EventHandler", 2988}, {"BroadcastTarget", 2988}, {"GNotifyTarget", 3184}, {"MoveResizeUtil", 3284},
};

static const ContainedRecord kContainedGameHelpText[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedRCBarPopper[] = {
	{"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 12},
};

static const ContainedRecord kContainedReportMgr[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedScrollThumb[] = {
	{"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 72},
};

static const ContainedRecord kContainedScrollBar[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"HoldButton", 260}, {"Button", 260}, {"SpriteControl", 260}, {"Control", 260}, {"EventHandler", 260}, {"BroadcastTarget", 260},
	{"GNotifyTarget", 332}, {"HoldButton", 432}, {"Button", 432}, {"SpriteControl", 432}, {"Control", 432}, {"EventHandler", 432},
	{"BroadcastTarget", 432}, {"GNotifyTarget", 504},
};

static const ContainedRecord kContainedAutoInputDialog[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"TextControl", 284}, {"Control", 284},
	{"EventHandler", 284}, {"BroadcastTarget", 284}, {"TextControl", 372}, {"Control", 372}, {"EventHandler", 372}, {"BroadcastTarget", 372},
	{"TextControl", 460}, {"Control", 460}, {"EventHandler", 460}, {"BroadcastTarget", 460}, {"SidneyButton", 548}, {"Button", 548},
	{"SpriteControl", 548}, {"Control", 548}, {"EventHandler", 548}, {"BroadcastTarget", 548}, {"GNotifyTarget", 620}, {"AppearanceUtil", 812},
};

static const ContainedRecord kContainedZoomWindow[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208}, {"TextBox", 280}, {"Control", 280},
	{"EventHandler", 280}, {"BroadcastTarget", 280}, {"SidneyButton", 452}, {"Button", 452}, {"SpriteControl", 452}, {"Control", 452},
	{"EventHandler", 452}, {"BroadcastTarget", 452}, {"GNotifyTarget", 524}, {"SidneyButton", 680}, {"Button", 680}, {"SpriteControl", 680},
	{"Control", 680}, {"EventHandler", 680}, {"BroadcastTarget", 680}, {"GNotifyTarget", 752}, {"SidneyButton", 908}, {"Button", 908},
	{"SpriteControl", 908}, {"Control", 908}, {"EventHandler", 908}, {"BroadcastTarget", 908}, {"GNotifyTarget", 980}, {"AppearanceUtil", 1164},
};

static const ContainedRecord kContainedLanguageChooser[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SidneyButton", 208}, {"Button", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208},
	{"GNotifyTarget", 280}, {"SidneyButton", 436}, {"Button", 436}, {"SpriteControl", 436}, {"Control", 436}, {"EventHandler", 436},
	{"BroadcastTarget", 436}, {"GNotifyTarget", 508}, {"SidneyButton", 664}, {"Button", 664}, {"SpriteControl", 664}, {"Control", 664},
	{"EventHandler", 664}, {"BroadcastTarget", 664}, {"GNotifyTarget", 736}, {"TextBox", 892}, {"Control", 892}, {"EventHandler", 892},
	{"BroadcastTarget", 892}, {"AppearanceUtil", 1104},
};

static const ContainedRecord kContainedAnalyseWindow[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SpriteControl", 220}, {"Control", 220}, {"EventHandler", 220}, {"BroadcastTarget", 220}, {"MovieControl", 292}, {"Control", 292},
	{"EventHandler", 292}, {"BroadcastTarget", 292}, {"GNotifyTarget", 336}, {"SpriteControl", 392}, {"Control", 392}, {"EventHandler", 392},
	{"BroadcastTarget", 392}, {"ZoomWindow", 464}, {"ParentControl", 464}, {"SpriteControl", 464}, {"Control", 464}, {"EventHandler", 464},
	{"BroadcastTarget", 464}, {"GNotifyTarget", 660}, {"SpriteControl", 672}, {"Control", 672}, {"EventHandler", 672}, {"BroadcastTarget", 672},
	{"TextBox", 744}, {"Control", 744}, {"EventHandler", 744}, {"BroadcastTarget", 744}, {"SidneyButton", 916}, {"Button", 916}, {"SpriteControl", 916},
	{"Control", 916}, {"EventHandler", 916}, {"BroadcastTarget", 916}, {"GNotifyTarget", 988}, {"SidneyButton", 1144}, {"Button", 1144},
	{"SpriteControl", 1144}, {"Control", 1144}, {"EventHandler", 1144}, {"BroadcastTarget", 1144}, {"GNotifyTarget", 1216}, {"SidneyButton", 1372},
	{"Button", 1372}, {"SpriteControl", 1372}, {"Control", 1372}, {"EventHandler", 1372}, {"BroadcastTarget", 1372}, {"GNotifyTarget", 1444},
	{"AppearanceUtil", 1628}, {"Timer", 1676}, {"BroadcastTarget", 1676},
};

static const ContainedRecord kContainedAnagramWindow[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SidneyControl", 3352}, {"Control", 3352}, {"EventHandler", 3352}, {"BroadcastTarget", 3352}, {"AppearanceUtil", 3396}, {"SidneyControl", 3448},
	{"Control", 3448}, {"EventHandler", 3448}, {"BroadcastTarget", 3448}, {"AppearanceUtil", 3492}, {"SidneyControl", 3540}, {"Control", 3540},
	{"EventHandler", 3540}, {"BroadcastTarget", 3540}, {"AppearanceUtil", 3584}, {"SidneyControl", 3632}, {"Control", 3632}, {"EventHandler", 3632},
	{"BroadcastTarget", 3632}, {"AppearanceUtil", 3676}, {"SidneyTextControl", 3724}, {"TextControl", 3724}, {"Control", 3724}, {"EventHandler", 3724},
	{"BroadcastTarget", 3724}, {"AppearanceUtil", 3816}, {"SidneyTextControl", 3872}, {"TextControl", 3872}, {"Control", 3872}, {"EventHandler", 3872},
	{"BroadcastTarget", 3872}, {"AppearanceUtil", 3964}, {"SidneyButton", 4020}, {"Button", 4020}, {"SpriteControl", 4020}, {"Control", 4020},
	{"EventHandler", 4020}, {"BroadcastTarget", 4020}, {"GNotifyTarget", 4092}, {"SidneyButton", 4248}, {"Button", 4248}, {"SpriteControl", 4248},
	{"Control", 4248}, {"EventHandler", 4248}, {"BroadcastTarget", 4248}, {"GNotifyTarget", 4320}, {"TextControl", 4476}, {"Control", 4476},
	{"EventHandler", 4476}, {"BroadcastTarget", 4476}, {"TextControl", 4564}, {"Control", 4564}, {"EventHandler", 4564}, {"BroadcastTarget", 4564},
	{"TextControl", 4868}, {"Control", 4868}, {"EventHandler", 4868}, {"BroadcastTarget", 4868}, {"Timer", 4960}, {"BroadcastTarget", 4960},
};

static const ContainedRecord kContainedSidneyContentNodeImage[] = {
	{"SidneyContentNode", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSidneyContentNodeList[] = {
	{"SidneyContentNodeText", 0}, {"SidneyContentNode", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSidneyContentNodeText[] = {
	{"SidneyContentNode", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSidneyContentNode[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSidneyContentNodeP[] = {
	{"SidneyContentNode", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSidneyEMailFile[] = {
	{"SidneyFile", 0},
};

static const ContainedRecord kContainedSidneyContentWindow[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"ScrollTarget", 200},
	{"TextControl", 276}, {"Control", 276}, {"EventHandler", 276}, {"BroadcastTarget", 276}, {"ColorControl", 364}, {"Control", 364},
	{"EventHandler", 364}, {"BroadcastTarget", 364},
};

static const ContainedRecord kContainedSidneyEMailScreen[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208}, {"SpriteControl", 280}, {"Control", 280},
	{"EventHandler", 280}, {"BroadcastTarget", 280}, {"TextControl", 352}, {"Control", 352}, {"EventHandler", 352}, {"BroadcastTarget", 352},
	{"SpriteControl", 440}, {"Control", 440}, {"EventHandler", 440}, {"BroadcastTarget", 440}, {"SpriteControl", 512}, {"Control", 512},
	{"EventHandler", 512}, {"BroadcastTarget", 512}, {"EMailForm", 592}, {"ParentControl", 592}, {"SpriteControl", 592}, {"Control", 592},
	{"EventHandler", 592}, {"BroadcastTarget", 592}, {"EMailInfo", 792}, {"ParentControl", 792}, {"SpriteControl", 792}, {"Control", 792},
	{"EventHandler", 792}, {"BroadcastTarget", 792}, {"SpriteControl", 992}, {"Control", 992}, {"EventHandler", 992}, {"BroadcastTarget", 992},
	{"TextControl", 1064}, {"Control", 1064}, {"EventHandler", 1064}, {"BroadcastTarget", 1064}, {"TextControl", 1152}, {"Control", 1152},
	{"EventHandler", 1152}, {"BroadcastTarget", 1152}, {"TextControl", 1240}, {"Control", 1240}, {"EventHandler", 1240}, {"BroadcastTarget", 1240},
	{"TextControl", 1328}, {"Control", 1328}, {"EventHandler", 1328}, {"BroadcastTarget", 1328}, {"SidneyTextControl", 1416}, {"TextControl", 1416},
	{"Control", 1416}, {"EventHandler", 1416}, {"BroadcastTarget", 1416}, {"AppearanceUtil", 1508}, {"SidneyTextControl", 1564}, {"TextControl", 1564},
	{"Control", 1564}, {"EventHandler", 1564}, {"BroadcastTarget", 1564}, {"AppearanceUtil", 1656}, {"SidneyTextControl", 1712}, {"TextControl", 1712},
	{"Control", 1712}, {"EventHandler", 1712}, {"BroadcastTarget", 1712}, {"AppearanceUtil", 1804}, {"SidneyTextControl", 1860}, {"TextControl", 1860},
	{"Control", 1860}, {"EventHandler", 1860}, {"BroadcastTarget", 1860}, {"AppearanceUtil", 1952}, {"SidneyTextControl", 2008}, {"TextControl", 2008},
	{"Control", 2008}, {"EventHandler", 2008}, {"BroadcastTarget", 2008}, {"AppearanceUtil", 2100}, {"AppearanceUtil", 2160}, {"EMailButtons", 2212},
	{"ParentControl", 2212}, {"SpriteControl", 2212}, {"Control", 2212}, {"EventHandler", 2212}, {"BroadcastTarget", 2212}, {"SidneyButton", 2412},
	{"Button", 2412}, {"SpriteControl", 2412}, {"Control", 2412}, {"EventHandler", 2412}, {"BroadcastTarget", 2412}, {"GNotifyTarget", 2484},
	{"SidneyButton", 2640}, {"Button", 2640}, {"SpriteControl", 2640}, {"Control", 2640}, {"EventHandler", 2640}, {"BroadcastTarget", 2640},
	{"GNotifyTarget", 2712}, {"SidneyButton", 2868}, {"Button", 2868}, {"SpriteControl", 2868}, {"Control", 2868}, {"EventHandler", 2868},
	{"BroadcastTarget", 2868}, {"GNotifyTarget", 2940}, {"SidneyButton", 3096}, {"Button", 3096}, {"SpriteControl", 3096}, {"Control", 3096},
	{"EventHandler", 3096}, {"BroadcastTarget", 3096}, {"GNotifyTarget", 3168}, {"SidneyButton", 3324}, {"Button", 3324}, {"SpriteControl", 3324},
	{"Control", 3324}, {"EventHandler", 3324}, {"BroadcastTarget", 3324}, {"GNotifyTarget", 3396}, {"SidneyButton", 3552}, {"Button", 3552},
	{"SpriteControl", 3552}, {"Control", 3552}, {"EventHandler", 3552}, {"BroadcastTarget", 3552}, {"GNotifyTarget", 3624}, {"AppearanceUtil", 3788},
	{"Timer", 3844}, {"BroadcastTarget", 3844},
};

static const ContainedRecord kContainedEMailForm[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"EMailInfo", 200}, {"ParentControl", 200},
	{"SpriteControl", 200}, {"Control", 200}, {"EventHandler", 200}, {"BroadcastTarget", 200}, {"SpriteControl", 400}, {"Control", 400},
	{"EventHandler", 400}, {"BroadcastTarget", 400}, {"TextControl", 472}, {"Control", 472}, {"EventHandler", 472}, {"BroadcastTarget", 472},
	{"TextControl", 560}, {"Control", 560}, {"EventHandler", 560}, {"BroadcastTarget", 560}, {"TextControl", 648}, {"Control", 648},
	{"EventHandler", 648}, {"BroadcastTarget", 648}, {"TextControl", 736}, {"Control", 736}, {"EventHandler", 736}, {"BroadcastTarget", 736},
	{"SidneyTextControl", 824}, {"TextControl", 824}, {"Control", 824}, {"EventHandler", 824}, {"BroadcastTarget", 824}, {"AppearanceUtil", 916},
	{"SidneyTextControl", 972}, {"TextControl", 972}, {"Control", 972}, {"EventHandler", 972}, {"BroadcastTarget", 972}, {"AppearanceUtil", 1064},
	{"SidneyTextControl", 1120}, {"TextControl", 1120}, {"Control", 1120}, {"EventHandler", 1120}, {"BroadcastTarget", 1120}, {"AppearanceUtil", 1212},
	{"SidneyTextControl", 1268}, {"TextControl", 1268}, {"Control", 1268}, {"EventHandler", 1268}, {"BroadcastTarget", 1268}, {"AppearanceUtil", 1360},
	{"SidneyTextControl", 1416}, {"TextControl", 1416}, {"Control", 1416}, {"EventHandler", 1416}, {"BroadcastTarget", 1416}, {"AppearanceUtil", 1508},
	{"AppearanceUtil", 1568}, {"EMailButtons", 1620}, {"ParentControl", 1620}, {"SpriteControl", 1620}, {"Control", 1620}, {"EventHandler", 1620},
	{"BroadcastTarget", 1620}, {"SidneyButton", 1820}, {"Button", 1820}, {"SpriteControl", 1820}, {"Control", 1820}, {"EventHandler", 1820},
	{"BroadcastTarget", 1820}, {"GNotifyTarget", 1892}, {"SidneyButton", 2048}, {"Button", 2048}, {"SpriteControl", 2048}, {"Control", 2048},
	{"EventHandler", 2048}, {"BroadcastTarget", 2048}, {"GNotifyTarget", 2120}, {"SidneyButton", 2276}, {"Button", 2276}, {"SpriteControl", 2276},
	{"Control", 2276}, {"EventHandler", 2276}, {"BroadcastTarget", 2276}, {"GNotifyTarget", 2348}, {"SidneyButton", 2504}, {"Button", 2504},
	{"SpriteControl", 2504}, {"Control", 2504}, {"EventHandler", 2504}, {"BroadcastTarget", 2504}, {"GNotifyTarget", 2576}, {"SidneyButton", 2732},
	{"Button", 2732}, {"SpriteControl", 2732}, {"Control", 2732}, {"EventHandler", 2732}, {"BroadcastTarget", 2732}, {"GNotifyTarget", 2804},
	{"SidneyButton", 2960}, {"Button", 2960}, {"SpriteControl", 2960}, {"Control", 2960}, {"EventHandler", 2960}, {"BroadcastTarget", 2960},
	{"GNotifyTarget", 3032}, {"AppearanceUtil", 3196},
};

static const ContainedRecord kContainedEMailInfo[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"SpriteControl", 200}, {"Control", 200},
	{"EventHandler", 200}, {"BroadcastTarget", 200}, {"TextControl", 272}, {"Control", 272}, {"EventHandler", 272}, {"BroadcastTarget", 272},
	{"TextControl", 360}, {"Control", 360}, {"EventHandler", 360}, {"BroadcastTarget", 360}, {"TextControl", 448}, {"Control", 448},
	{"EventHandler", 448}, {"BroadcastTarget", 448}, {"TextControl", 536}, {"Control", 536}, {"EventHandler", 536}, {"BroadcastTarget", 536},
	{"SidneyTextControl", 624}, {"TextControl", 624}, {"Control", 624}, {"EventHandler", 624}, {"BroadcastTarget", 624}, {"AppearanceUtil", 716},
	{"SidneyTextControl", 772}, {"TextControl", 772}, {"Control", 772}, {"EventHandler", 772}, {"BroadcastTarget", 772}, {"AppearanceUtil", 864},
	{"SidneyTextControl", 920}, {"TextControl", 920}, {"Control", 920}, {"EventHandler", 920}, {"BroadcastTarget", 920}, {"AppearanceUtil", 1012},
	{"SidneyTextControl", 1068}, {"TextControl", 1068}, {"Control", 1068}, {"EventHandler", 1068}, {"BroadcastTarget", 1068}, {"AppearanceUtil", 1160},
	{"SidneyTextControl", 1216}, {"TextControl", 1216}, {"Control", 1216}, {"EventHandler", 1216}, {"BroadcastTarget", 1216}, {"AppearanceUtil", 1308},
	{"AppearanceUtil", 1368},
};

static const ContainedRecord kContainedEMailText[] = {
	{"SidneyListBox", 0}, {"ListBox", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"GNotifyTarget", 196}, {"ScrollTarget", 208}, {"SpriteControl", 264}, {"Control", 264}, {"EventHandler", 264}, {"BroadcastTarget", 264},
	{"SidneyButton", 464}, {"Button", 464}, {"SpriteControl", 464}, {"Control", 464}, {"EventHandler", 464}, {"BroadcastTarget", 464},
	{"GNotifyTarget", 536}, {"AppearanceUtil", 756},
};

static const ContainedRecord kContainedEMailButtons[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"SidneyButton", 200}, {"Button", 200},
	{"SpriteControl", 200}, {"Control", 200}, {"EventHandler", 200}, {"BroadcastTarget", 200}, {"GNotifyTarget", 272}, {"SidneyButton", 428},
	{"Button", 428}, {"SpriteControl", 428}, {"Control", 428}, {"EventHandler", 428}, {"BroadcastTarget", 428}, {"GNotifyTarget", 500},
	{"SidneyButton", 656}, {"Button", 656}, {"SpriteControl", 656}, {"Control", 656}, {"EventHandler", 656}, {"BroadcastTarget", 656},
	{"GNotifyTarget", 728}, {"SidneyButton", 884}, {"Button", 884}, {"SpriteControl", 884}, {"Control", 884}, {"EventHandler", 884},
	{"BroadcastTarget", 884}, {"GNotifyTarget", 956}, {"SidneyButton", 1112}, {"Button", 1112}, {"SpriteControl", 1112}, {"Control", 1112},
	{"EventHandler", 1112}, {"BroadcastTarget", 1112}, {"GNotifyTarget", 1184}, {"SidneyButton", 1340}, {"Button", 1340}, {"SpriteControl", 1340},
	{"Control", 1340}, {"EventHandler", 1340}, {"BroadcastTarget", 1340}, {"GNotifyTarget", 1412}, {"AppearanceUtil", 1576},
};

static const ContainedRecord kContainedSolomonLayout[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"TextControl", 200}, {"Control", 200},
	{"EventHandler", 200}, {"BroadcastTarget", 200}, {"TextControl", 288}, {"Control", 288}, {"EventHandler", 288}, {"BroadcastTarget", 288},
	{"TextControl", 376}, {"Control", 376}, {"EventHandler", 376}, {"BroadcastTarget", 376}, {"TextBox", 464}, {"Control", 464}, {"EventHandler", 464},
	{"BroadcastTarget", 464}, {"TextControl", 636}, {"Control", 636}, {"EventHandler", 636}, {"BroadcastTarget", 636}, {"TextControl", 724},
	{"Control", 724}, {"EventHandler", 724}, {"BroadcastTarget", 724}, {"TextBox", 812}, {"Control", 812}, {"EventHandler", 812},
	{"BroadcastTarget", 812}, {"TextControl", 984}, {"Control", 984}, {"EventHandler", 984}, {"BroadcastTarget", 984}, {"TextControl", 1072},
	{"Control", 1072}, {"EventHandler", 1072}, {"BroadcastTarget", 1072}, {"TextBox", 1160}, {"Control", 1160}, {"EventHandler", 1160},
	{"BroadcastTarget", 1160}, {"SidneyControl", 1332}, {"Control", 1332}, {"EventHandler", 1332}, {"BroadcastTarget", 1332}, {"AppearanceUtil", 1376},
	{"SidneyControl", 1424}, {"Control", 1424}, {"EventHandler", 1424}, {"BroadcastTarget", 1424}, {"AppearanceUtil", 1468}, {"SidneyControl", 1516},
	{"Control", 1516}, {"EventHandler", 1516}, {"BroadcastTarget", 1516}, {"AppearanceUtil", 1560},
};

static const ContainedRecord kContainedHermeticalSymbols[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"TextControl", 200}, {"Control", 200},
	{"EventHandler", 200}, {"BroadcastTarget", 200}, {"TextControl", 288}, {"Control", 288}, {"EventHandler", 288}, {"BroadcastTarget", 288},
	{"SpriteControl", 376}, {"Control", 376}, {"EventHandler", 376}, {"BroadcastTarget", 376}, {"SpriteControl", 448}, {"Control", 448},
	{"EventHandler", 448}, {"BroadcastTarget", 448}, {"SpriteControl", 520}, {"Control", 520}, {"EventHandler", 520}, {"BroadcastTarget", 520},
	{"SpriteControl", 592}, {"Control", 592}, {"EventHandler", 592}, {"BroadcastTarget", 592}, {"TextControl", 664}, {"Control", 664},
	{"EventHandler", 664}, {"BroadcastTarget", 664}, {"TextControl", 752}, {"Control", 752}, {"EventHandler", 752}, {"BroadcastTarget", 752},
	{"TextControl", 840}, {"Control", 840}, {"EventHandler", 840}, {"BroadcastTarget", 840}, {"TextControl", 928}, {"Control", 928},
	{"EventHandler", 928}, {"BroadcastTarget", 928}, {"TextControl", 1016}, {"Control", 1016}, {"EventHandler", 1016}, {"BroadcastTarget", 1016},
	{"TextControl", 1104}, {"Control", 1104}, {"EventHandler", 1104}, {"BroadcastTarget", 1104}, {"TextControl", 1192}, {"Control", 1192},
	{"EventHandler", 1192}, {"BroadcastTarget", 1192},
};

static const ContainedRecord kContainedSidneyMainScreen[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208}, {"Button", 284}, {"SpriteControl", 284},
	{"Control", 284}, {"EventHandler", 284}, {"BroadcastTarget", 284}, {"GNotifyTarget", 356}, {"Button", 440}, {"SpriteControl", 440},
	{"Control", 440}, {"EventHandler", 440}, {"BroadcastTarget", 440}, {"GNotifyTarget", 512}, {"Button", 596}, {"SpriteControl", 596},
	{"Control", 596}, {"EventHandler", 596}, {"BroadcastTarget", 596}, {"GNotifyTarget", 668}, {"Button", 752}, {"SpriteControl", 752},
	{"Control", 752}, {"EventHandler", 752}, {"BroadcastTarget", 752}, {"GNotifyTarget", 824}, {"Button", 908}, {"SpriteControl", 908},
	{"Control", 908}, {"EventHandler", 908}, {"BroadcastTarget", 908}, {"GNotifyTarget", 980}, {"Button", 1064}, {"SpriteControl", 1064},
	{"Control", 1064}, {"EventHandler", 1064}, {"BroadcastTarget", 1064}, {"GNotifyTarget", 1136}, {"Button", 1220}, {"SpriteControl", 1220},
	{"Control", 1220}, {"EventHandler", 1220}, {"BroadcastTarget", 1220}, {"GNotifyTarget", 1292}, {"Button", 1376}, {"SpriteControl", 1376},
	{"Control", 1376}, {"EventHandler", 1376}, {"BroadcastTarget", 1376}, {"GNotifyTarget", 1448}, {"SidneyButton", 1532}, {"Button", 1532},
	{"SpriteControl", 1532}, {"Control", 1532}, {"EventHandler", 1532}, {"BroadcastTarget", 1532}, {"GNotifyTarget", 1604},
	{"SidneyStatusMessage", 1760}, {"ParentControl", 1760}, {"SpriteControl", 1760}, {"Control", 1760}, {"EventHandler", 1760},
	{"BroadcastTarget", 1760}, {"SidneyTextControl", 1976}, {"TextControl", 1976}, {"Control", 1976}, {"EventHandler", 1976}, {"BroadcastTarget", 1976},
	{"AppearanceUtil", 2068}, {"AppearanceUtil", 2140}, {"AutoInputDialog", 2188}, {"ParentControl", 2188}, {"SpriteControl", 2188}, {"Control", 2188},
	{"EventHandler", 2188}, {"BroadcastTarget", 2188}, {"TextControl", 2472}, {"Control", 2472}, {"EventHandler", 2472}, {"BroadcastTarget", 2472},
	{"TextControl", 2560}, {"Control", 2560}, {"EventHandler", 2560}, {"BroadcastTarget", 2560}, {"TextControl", 2648}, {"Control", 2648},
	{"EventHandler", 2648}, {"BroadcastTarget", 2648}, {"SidneyButton", 2736}, {"Button", 2736}, {"SpriteControl", 2736}, {"Control", 2736},
	{"EventHandler", 2736}, {"BroadcastTarget", 2736}, {"GNotifyTarget", 2808}, {"AppearanceUtil", 3000},
};

static const ContainedRecord kContainedSidneyMakeIDScreen[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196}, {"IDMaker", 208},
	{"ParentControl", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208}, {"SidneyTextControl", 412},
	{"TextControl", 412}, {"Control", 412}, {"EventHandler", 412}, {"BroadcastTarget", 412}, {"AppearanceUtil", 504}, {"SidneyTextControl", 560},
	{"TextControl", 560}, {"Control", 560}, {"EventHandler", 560}, {"BroadcastTarget", 560}, {"AppearanceUtil", 652}, {"SidneyControl", 708},
	{"Control", 708}, {"EventHandler", 708}, {"BroadcastTarget", 708}, {"AppearanceUtil", 752}, {"SidneyControl", 800}, {"Control", 800},
	{"EventHandler", 800}, {"BroadcastTarget", 800}, {"AppearanceUtil", 844}, {"SidneyControl", 892}, {"Control", 892}, {"EventHandler", 892},
	{"BroadcastTarget", 892}, {"AppearanceUtil", 936}, {"SidneyButton", 984}, {"Button", 984}, {"SpriteControl", 984}, {"Control", 984},
	{"EventHandler", 984}, {"BroadcastTarget", 984}, {"GNotifyTarget", 1056}, {"Button", 1212}, {"SpriteControl", 1212}, {"Control", 1212},
	{"EventHandler", 1212}, {"BroadcastTarget", 1212}, {"GNotifyTarget", 1284}, {"Button", 1368}, {"SpriteControl", 1368}, {"Control", 1368},
	{"EventHandler", 1368}, {"BroadcastTarget", 1368}, {"GNotifyTarget", 1440}, {"SpriteControl", 1524}, {"Control", 1524}, {"EventHandler", 1524},
	{"BroadcastTarget", 1524}, {"SpriteControl", 1596}, {"Control", 1596}, {"EventHandler", 1596}, {"BroadcastTarget", 1596}, {"SidneyMenu", 1684},
	{"ParentControl", 1684}, {"SpriteControl", 1684}, {"Control", 1684}, {"EventHandler", 1684}, {"BroadcastTarget", 1684}, {"SidneyMenuName", 2140},
	{"SpriteControl", 2140}, {"Control", 2140}, {"EventHandler", 2140}, {"BroadcastTarget", 2140}, {"SidneyMenu", 2244}, {"ParentControl", 2244},
	{"SpriteControl", 2244}, {"Control", 2244}, {"EventHandler", 2244}, {"BroadcastTarget", 2244}, {"SidneyMenuName", 2700}, {"SpriteControl", 2700},
	{"Control", 2700}, {"EventHandler", 2700}, {"BroadcastTarget", 2700}, {"SidneyMenu", 2804}, {"ParentControl", 2804}, {"SpriteControl", 2804},
	{"Control", 2804}, {"EventHandler", 2804}, {"BroadcastTarget", 2804}, {"SidneyMenuName", 3260}, {"SpriteControl", 3260}, {"Control", 3260},
	{"EventHandler", 3260}, {"BroadcastTarget", 3260}, {"SidneyMenu", 3364}, {"ParentControl", 3364}, {"SpriteControl", 3364}, {"Control", 3364},
	{"EventHandler", 3364}, {"BroadcastTarget", 3364}, {"SidneyMenuName", 3820}, {"SpriteControl", 3820}, {"Control", 3820}, {"EventHandler", 3820},
	{"BroadcastTarget", 3820}, {"SidneyMenu", 3924}, {"ParentControl", 3924}, {"SpriteControl", 3924}, {"Control", 3924}, {"EventHandler", 3924},
	{"BroadcastTarget", 3924}, {"SidneyMenuName", 4380}, {"SpriteControl", 4380}, {"Control", 4380}, {"EventHandler", 4380}, {"BroadcastTarget", 4380},
	{"SpriteControl", 4484}, {"Control", 4484}, {"EventHandler", 4484}, {"BroadcastTarget", 4484}, {"SpriteControl", 4556}, {"Control", 4556},
	{"EventHandler", 4556}, {"BroadcastTarget", 4556}, {"TextControl", 4628}, {"Control", 4628}, {"EventHandler", 4628}, {"BroadcastTarget", 4628},
	{"SpriteControl", 4716}, {"Control", 4716}, {"EventHandler", 4716}, {"BroadcastTarget", 4716}, {"SpriteControl", 4788}, {"Control", 4788},
	{"EventHandler", 4788}, {"BroadcastTarget", 4788},
};

static const ContainedRecord kContainedIDMaker[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"SidneyTextControl", 204},
	{"TextControl", 204}, {"Control", 204}, {"EventHandler", 204}, {"BroadcastTarget", 204}, {"AppearanceUtil", 296}, {"SidneyTextControl", 352},
	{"TextControl", 352}, {"Control", 352}, {"EventHandler", 352}, {"BroadcastTarget", 352}, {"AppearanceUtil", 444}, {"SidneyControl", 500},
	{"Control", 500}, {"EventHandler", 500}, {"BroadcastTarget", 500}, {"AppearanceUtil", 544}, {"SidneyControl", 592}, {"Control", 592},
	{"EventHandler", 592}, {"BroadcastTarget", 592}, {"AppearanceUtil", 636}, {"SidneyControl", 684}, {"Control", 684}, {"EventHandler", 684},
	{"BroadcastTarget", 684}, {"AppearanceUtil", 728}, {"SidneyButton", 776}, {"Button", 776}, {"SpriteControl", 776}, {"Control", 776},
	{"EventHandler", 776}, {"BroadcastTarget", 776}, {"GNotifyTarget", 848}, {"Button", 1004}, {"SpriteControl", 1004}, {"Control", 1004},
	{"EventHandler", 1004}, {"BroadcastTarget", 1004}, {"GNotifyTarget", 1076}, {"Button", 1160}, {"SpriteControl", 1160}, {"Control", 1160},
	{"EventHandler", 1160}, {"BroadcastTarget", 1160}, {"GNotifyTarget", 1232}, {"SpriteControl", 1316}, {"Control", 1316}, {"EventHandler", 1316},
	{"BroadcastTarget", 1316}, {"SpriteControl", 1388}, {"Control", 1388}, {"EventHandler", 1388}, {"BroadcastTarget", 1388},
};

static const ContainedRecord kContainedSidneyMapScreen[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SidneyWindow", 212}, {"ParentControl", 212}, {"SpriteControl", 212}, {"Control", 212}, {"EventHandler", 212}, {"BroadcastTarget", 212},
	{"TextBox", 432}, {"Control", 432}, {"EventHandler", 432}, {"BroadcastTarget", 432}, {"SidneyTextControl", 604}, {"TextControl", 604},
	{"Control", 604}, {"EventHandler", 604}, {"BroadcastTarget", 604}, {"AppearanceUtil", 696}, {"SidneyControl", 752}, {"Control", 752},
	{"EventHandler", 752}, {"BroadcastTarget", 752}, {"AppearanceUtil", 796}, {"SpriteControl", 844}, {"Control", 844}, {"EventHandler", 844},
	{"BroadcastTarget", 844}, {"SidneyWindow", 936}, {"ParentControl", 936}, {"SpriteControl", 936}, {"Control", 936}, {"EventHandler", 936},
	{"BroadcastTarget", 936}, {"TextBox", 1156}, {"Control", 1156}, {"EventHandler", 1156}, {"BroadcastTarget", 1156}, {"SidneyTextControl", 1328},
	{"TextControl", 1328}, {"Control", 1328}, {"EventHandler", 1328}, {"BroadcastTarget", 1328}, {"AppearanceUtil", 1420}, {"SidneyControl", 1476},
	{"Control", 1476}, {"EventHandler", 1476}, {"BroadcastTarget", 1476}, {"AppearanceUtil", 1520}, {"SpriteControl", 1568}, {"Control", 1568},
	{"EventHandler", 1568}, {"BroadcastTarget", 1568}, {"AnalyseWindow", 1664}, {"ParentControl", 1664}, {"SpriteControl", 1664}, {"Control", 1664},
	{"EventHandler", 1664}, {"BroadcastTarget", 1664}, {"GNotifyTarget", 1860}, {"SpriteControl", 1884}, {"Control", 1884}, {"EventHandler", 1884},
	{"BroadcastTarget", 1884}, {"MovieControl", 1956}, {"Control", 1956}, {"EventHandler", 1956}, {"BroadcastTarget", 1956}, {"GNotifyTarget", 2000},
	{"SpriteControl", 2056}, {"Control", 2056}, {"EventHandler", 2056}, {"BroadcastTarget", 2056}, {"ZoomWindow", 2128}, {"ParentControl", 2128},
	{"SpriteControl", 2128}, {"Control", 2128}, {"EventHandler", 2128}, {"BroadcastTarget", 2128}, {"GNotifyTarget", 2324}, {"SpriteControl", 2336},
	{"Control", 2336}, {"EventHandler", 2336}, {"BroadcastTarget", 2336}, {"TextBox", 2408}, {"Control", 2408}, {"EventHandler", 2408},
	{"BroadcastTarget", 2408}, {"SidneyButton", 2580}, {"Button", 2580}, {"SpriteControl", 2580}, {"Control", 2580}, {"EventHandler", 2580},
	{"BroadcastTarget", 2580}, {"GNotifyTarget", 2652}, {"SidneyButton", 2808}, {"Button", 2808}, {"SpriteControl", 2808}, {"Control", 2808},
	{"EventHandler", 2808}, {"BroadcastTarget", 2808}, {"GNotifyTarget", 2880}, {"SidneyButton", 3036}, {"Button", 3036}, {"SpriteControl", 3036},
	{"Control", 3036}, {"EventHandler", 3036}, {"BroadcastTarget", 3036}, {"GNotifyTarget", 3108}, {"AppearanceUtil", 3292}, {"Timer", 3340},
	{"BroadcastTarget", 3340}, {"LanguageChooser", 3396}, {"ParentControl", 3396}, {"SpriteControl", 3396}, {"Control", 3396}, {"EventHandler", 3396},
	{"BroadcastTarget", 3396}, {"GNotifyTarget", 3592}, {"SidneyButton", 3604}, {"Button", 3604}, {"SpriteControl", 3604}, {"Control", 3604},
	{"EventHandler", 3604}, {"BroadcastTarget", 3604}, {"GNotifyTarget", 3676}, {"SidneyButton", 3832}, {"Button", 3832}, {"SpriteControl", 3832},
	{"Control", 3832}, {"EventHandler", 3832}, {"BroadcastTarget", 3832}, {"GNotifyTarget", 3904}, {"SidneyButton", 4060}, {"Button", 4060},
	{"SpriteControl", 4060}, {"Control", 4060}, {"EventHandler", 4060}, {"BroadcastTarget", 4060}, {"GNotifyTarget", 4132}, {"TextBox", 4288},
	{"Control", 4288}, {"EventHandler", 4288}, {"BroadcastTarget", 4288}, {"AppearanceUtil", 4500}, {"SidneyMenu", 4548}, {"ParentControl", 4548},
	{"SpriteControl", 4548}, {"Control", 4548}, {"EventHandler", 4548}, {"BroadcastTarget", 4548}, {"SidneyMenuName", 5004}, {"SpriteControl", 5004},
	{"Control", 5004}, {"EventHandler", 5004}, {"BroadcastTarget", 5004}, {"SidneyMenu", 5108}, {"ParentControl", 5108}, {"SpriteControl", 5108},
	{"Control", 5108}, {"EventHandler", 5108}, {"BroadcastTarget", 5108}, {"SidneyMenuName", 5564}, {"SpriteControl", 5564}, {"Control", 5564},
	{"EventHandler", 5564}, {"BroadcastTarget", 5564}, {"SidneyMenuName", 5668}, {"SpriteControl", 5668}, {"Control", 5668}, {"EventHandler", 5668},
	{"BroadcastTarget", 5668}, {"SidneyMenu", 5772}, {"ParentControl", 5772}, {"SpriteControl", 5772}, {"Control", 5772}, {"EventHandler", 5772},
	{"BroadcastTarget", 5772}, {"SidneyMenuName", 6228}, {"SpriteControl", 6228}, {"Control", 6228}, {"EventHandler", 6228}, {"BroadcastTarget", 6228},
	{"SidneyButton", 6332}, {"Button", 6332}, {"SpriteControl", 6332}, {"Control", 6332}, {"EventHandler", 6332}, {"BroadcastTarget", 6332},
	{"GNotifyTarget", 6404}, {"SpriteControl", 6560}, {"Control", 6560}, {"EventHandler", 6560}, {"BroadcastTarget", 6560}, {"SpriteControl", 6632},
	{"Control", 6632}, {"EventHandler", 6632}, {"BroadcastTarget", 6632}, {"TextControl", 6704}, {"Control", 6704}, {"EventHandler", 6704},
	{"BroadcastTarget", 6704}, {"SpriteControl", 6792}, {"Control", 6792}, {"EventHandler", 6792}, {"BroadcastTarget", 6792}, {"SpriteControl", 6864},
	{"Control", 6864}, {"EventHandler", 6864}, {"BroadcastTarget", 6864}, {"Timer", 6952}, {"BroadcastTarget", 6952}, {"SidneyMainMap", 7004},
	{"SpriteControl", 7004}, {"Control", 7004}, {"EventHandler", 7004}, {"BroadcastTarget", 7004}, {"GNotifyTarget", 7076}, {"SidneyScrollMap", 7184},
	{"SpriteControl", 7184}, {"Control", 7184}, {"EventHandler", 7184}, {"BroadcastTarget", 7184}, {"GNotifyTarget", 7256}, {"TextControl", 7336},
	{"Control", 7336}, {"EventHandler", 7336}, {"BroadcastTarget", 7336}, {"SidneyMenu", 7428}, {"ParentControl", 7428}, {"SpriteControl", 7428},
	{"Control", 7428}, {"EventHandler", 7428}, {"BroadcastTarget", 7428},
};

static const ContainedRecord kContainedSidneyMainMap[] = {
	{"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 72},
};

static const ContainedRecord kContainedSidneyScrollMap[] = {
	{"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 72},
};

static const ContainedRecord kContainedSidneyLine[] = {
	{"SidneyPrimitive", 0},
};

static const ContainedRecord kContainedSidneyPoint[] = {
	{"SidneyPrimitive", 0},
};

static const ContainedRecord kContainedSidneyCircle[] = {
	{"SidneyPrimitive", 0},
};

static const ContainedRecord kContainedSidneyGrid[] = {
	{"SidneyPrimitive", 0},
};

static const ContainedRecord kContainedSidneySquare[] = {
	{"SidneyPrimitive", 0},
};

static const ContainedRecord kContainedSidneyHexagram[] = {
	{"SidneyPrimitive", 0},
};

static const ContainedRecord kContainedSidneySerpent[] = {
	{"SidneyPrimitive", 0},
};

static const ContainedRecord kContainedSidneyTheSite[] = {
	{"SidneyPrimitive", 0},
};

static const ContainedRecord kContainedSidneyButton[] = {
	{"Button", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 72},
};

static const ContainedRecord kContainedSidneyStickyButton[] = {
	{"SidneyButton", 0}, {"Button", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 72},
};

static const ContainedRecord kContainedSidneyMenu[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSidneyMenuName[] = {
	{"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSidneyMessageBox[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SidneyButton", 208}, {"Button", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208},
	{"GNotifyTarget", 280}, {"TextBox", 436}, {"Control", 436}, {"EventHandler", 436}, {"BroadcastTarget", 436}, {"AppearanceUtil", 644},
};

static const ContainedRecord kContainedSidneyListBoxData[] = {
	{"ListItemData", 0},
};

static const ContainedRecord kContainedSidneyListBox[] = {
	{"ListBox", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"ScrollTarget", 208}, {"SpriteControl", 264}, {"Control", 264}, {"EventHandler", 264}, {"BroadcastTarget", 264}, {"SidneyButton", 464},
	{"Button", 464}, {"SpriteControl", 464}, {"Control", 464}, {"EventHandler", 464}, {"BroadcastTarget", 464}, {"GNotifyTarget", 536},
	{"AppearanceUtil", 756},
};

static const ContainedRecord kContainedSidneyTitleBar[] = {
	{"TitleBar", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"ColorControl", 216}, {"Control", 216}, {"EventHandler", 216}, {"BroadcastTarget", 216}, {"Button", 268}, {"SpriteControl", 268}, {"Control", 268},
	{"EventHandler", 268}, {"BroadcastTarget", 268}, {"GNotifyTarget", 340}, {"TextBox", 424}, {"Control", 424}, {"EventHandler", 424},
	{"BroadcastTarget", 424}, {"AppearanceUtil", 600},
};

static const ContainedRecord kContainedSidneyControl[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"AppearanceUtil", 44},
};

static const ContainedRecord kContainedSidneyTextControl[] = {
	{"TextControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"AppearanceUtil", 92},
};

static const ContainedRecord kContainedSidneyStatusMessage[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"SidneyTextControl", 216},
	{"TextControl", 216}, {"Control", 216}, {"EventHandler", 216}, {"BroadcastTarget", 216}, {"AppearanceUtil", 308}, {"AppearanceUtil", 380},
};

static const ContainedRecord kContainedSidneyWindow[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"TextBox", 220}, {"Control", 220},
	{"EventHandler", 220}, {"BroadcastTarget", 220}, {"SidneyTextControl", 392}, {"TextControl", 392}, {"Control", 392}, {"EventHandler", 392},
	{"BroadcastTarget", 392}, {"AppearanceUtil", 484}, {"SidneyControl", 540}, {"Control", 540}, {"EventHandler", 540}, {"BroadcastTarget", 540},
	{"AppearanceUtil", 584}, {"SpriteControl", 632}, {"Control", 632}, {"EventHandler", 632}, {"BroadcastTarget", 632},
};

static const ContainedRecord kContainedSidneyFingerprintFile[] = {
	{"SidneyFile", 0},
};

static const ContainedRecord kContainedSidneySearchEditControl[] = {
	{"SingleLineEditBox", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 120}, {"AppearanceUtil", 132},
};

static const ContainedRecord kContainedSidneySuspectsScreen[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SidneyWindow", 252}, {"ParentControl", 252}, {"SpriteControl", 252}, {"Control", 252}, {"EventHandler", 252}, {"BroadcastTarget", 252},
	{"TextBox", 472}, {"Control", 472}, {"EventHandler", 472}, {"BroadcastTarget", 472}, {"SidneyTextControl", 644}, {"TextControl", 644},
	{"Control", 644}, {"EventHandler", 644}, {"BroadcastTarget", 644}, {"AppearanceUtil", 736}, {"SidneyControl", 792}, {"Control", 792},
	{"EventHandler", 792}, {"BroadcastTarget", 792}, {"AppearanceUtil", 836}, {"SpriteControl", 884}, {"Control", 884}, {"EventHandler", 884},
	{"BroadcastTarget", 884}, {"MatchWindow", 1020}, {"SidneyWindow", 1020}, {"ParentControl", 1020}, {"SpriteControl", 1020}, {"Control", 1020},
	{"EventHandler", 1020}, {"BroadcastTarget", 1020}, {"TextBox", 1240}, {"Control", 1240}, {"EventHandler", 1240}, {"BroadcastTarget", 1240},
	{"SidneyTextControl", 1412}, {"TextControl", 1412}, {"Control", 1412}, {"EventHandler", 1412}, {"BroadcastTarget", 1412}, {"AppearanceUtil", 1504},
	{"SidneyControl", 1560}, {"Control", 1560}, {"EventHandler", 1560}, {"BroadcastTarget", 1560}, {"AppearanceUtil", 1604}, {"SpriteControl", 1652},
	{"Control", 1652}, {"EventHandler", 1652}, {"BroadcastTarget", 1652}, {"SidneyTextControl", 1744}, {"TextControl", 1744}, {"Control", 1744},
	{"EventHandler", 1744}, {"BroadcastTarget", 1744}, {"AppearanceUtil", 1836}, {"TextBox", 1892}, {"Control", 1892}, {"EventHandler", 1892},
	{"BroadcastTarget", 1892}, {"TextControl", 2064}, {"Control", 2064}, {"EventHandler", 2064}, {"BroadcastTarget", 2064}, {"SidneyControl", 2152},
	{"Control", 2152}, {"EventHandler", 2152}, {"BroadcastTarget", 2152}, {"AppearanceUtil", 2196}, {"SpriteControl", 2244}, {"Control", 2244},
	{"EventHandler", 2244}, {"BroadcastTarget", 2244}, {"SpriteControl", 2316}, {"Control", 2316}, {"EventHandler", 2316}, {"BroadcastTarget", 2316},
	{"MovieControl", 2388}, {"Control", 2388}, {"EventHandler", 2388}, {"BroadcastTarget", 2388}, {"GNotifyTarget", 2432}, {"SidneyButton", 2488},
	{"Button", 2488}, {"SpriteControl", 2488}, {"Control", 2488}, {"EventHandler", 2488}, {"BroadcastTarget", 2488}, {"GNotifyTarget", 2560},
	{"SidneyButton", 2716}, {"Button", 2716}, {"SpriteControl", 2716}, {"Control", 2716}, {"EventHandler", 2716}, {"BroadcastTarget", 2716},
	{"GNotifyTarget", 2788}, {"Timer", 2952}, {"BroadcastTarget", 2952}, {"SidneyMenu", 3020}, {"ParentControl", 3020}, {"SpriteControl", 3020},
	{"Control", 3020}, {"EventHandler", 3020}, {"BroadcastTarget", 3020}, {"SidneyMenuName", 3476}, {"SpriteControl", 3476}, {"Control", 3476},
	{"EventHandler", 3476}, {"BroadcastTarget", 3476}, {"SidneyMenu", 3580}, {"ParentControl", 3580}, {"SpriteControl", 3580}, {"Control", 3580},
	{"EventHandler", 3580}, {"BroadcastTarget", 3580}, {"SidneyMenuName", 4036}, {"SpriteControl", 4036}, {"Control", 4036}, {"EventHandler", 4036},
	{"BroadcastTarget", 4036}, {"SidneyMenu", 4140}, {"ParentControl", 4140}, {"SpriteControl", 4140}, {"Control", 4140}, {"EventHandler", 4140},
	{"BroadcastTarget", 4140}, {"SidneyMenuName", 4596}, {"SpriteControl", 4596}, {"Control", 4596}, {"EventHandler", 4596}, {"BroadcastTarget", 4596},
	{"SpriteControl", 4700}, {"Control", 4700}, {"EventHandler", 4700}, {"BroadcastTarget", 4700}, {"SpriteControl", 4772}, {"Control", 4772},
	{"EventHandler", 4772}, {"BroadcastTarget", 4772}, {"TextControl", 4844}, {"Control", 4844}, {"EventHandler", 4844}, {"BroadcastTarget", 4844},
	{"SpriteControl", 4932}, {"Control", 4932}, {"EventHandler", 4932}, {"BroadcastTarget", 4932}, {"SpriteControl", 5004}, {"Control", 5004},
	{"EventHandler", 5004}, {"BroadcastTarget", 5004},
};

static const ContainedRecord kContainedLinkWindow[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SpriteControl", 248}, {"Control", 248}, {"EventHandler", 248}, {"BroadcastTarget", 248}, {"SidneyControl", 320}, {"Control", 320},
	{"EventHandler", 320}, {"BroadcastTarget", 320}, {"AppearanceUtil", 364}, {"SidneyControl", 412}, {"Control", 412}, {"EventHandler", 412},
	{"BroadcastTarget", 412}, {"AppearanceUtil", 456}, {"SidneyControl", 504}, {"Control", 504}, {"EventHandler", 504}, {"BroadcastTarget", 504},
	{"AppearanceUtil", 548}, {"SidneyControl", 596}, {"Control", 596}, {"EventHandler", 596}, {"BroadcastTarget", 596}, {"AppearanceUtil", 640},
	{"TextControl", 688}, {"Control", 688}, {"EventHandler", 688}, {"BroadcastTarget", 688}, {"TextControl", 776}, {"Control", 776},
	{"EventHandler", 776}, {"BroadcastTarget", 776}, {"TextControl", 864}, {"Control", 864}, {"EventHandler", 864}, {"BroadcastTarget", 864},
	{"SidneyTextControl", 952}, {"TextControl", 952}, {"Control", 952}, {"EventHandler", 952}, {"BroadcastTarget", 952}, {"AppearanceUtil", 1044},
	{"SidneyTextControl", 1100}, {"TextControl", 1100}, {"Control", 1100}, {"EventHandler", 1100}, {"BroadcastTarget", 1100}, {"AppearanceUtil", 1192},
	{"SidneyTextControl", 1248}, {"TextControl", 1248}, {"Control", 1248}, {"EventHandler", 1248}, {"BroadcastTarget", 1248}, {"AppearanceUtil", 1340},
	{"TextControl", 1396}, {"Control", 1396}, {"EventHandler", 1396}, {"BroadcastTarget", 1396}, {"SidneyTextControl", 1484}, {"TextControl", 1484},
	{"Control", 1484}, {"EventHandler", 1484}, {"BroadcastTarget", 1484}, {"AppearanceUtil", 1576}, {"MultiLineEditBox", 1632},
	{"SingleLineEditBox", 1632}, {"Control", 1632}, {"EventHandler", 1632}, {"BroadcastTarget", 1632},
};

static const ContainedRecord kContainedMatchWindow[] = {
	{"SidneyWindow", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"TextBox", 220},
	{"Control", 220}, {"EventHandler", 220}, {"BroadcastTarget", 220}, {"SidneyTextControl", 392}, {"TextControl", 392}, {"Control", 392},
	{"EventHandler", 392}, {"BroadcastTarget", 392}, {"AppearanceUtil", 484}, {"SidneyControl", 540}, {"Control", 540}, {"EventHandler", 540},
	{"BroadcastTarget", 540}, {"AppearanceUtil", 584}, {"SpriteControl", 632}, {"Control", 632}, {"EventHandler", 632}, {"BroadcastTarget", 632},
	{"SidneyTextControl", 724}, {"TextControl", 724}, {"Control", 724}, {"EventHandler", 724}, {"BroadcastTarget", 724}, {"AppearanceUtil", 816},
	{"TextBox", 872}, {"Control", 872}, {"EventHandler", 872}, {"BroadcastTarget", 872}, {"TextControl", 1044}, {"Control", 1044},
	{"EventHandler", 1044}, {"BroadcastTarget", 1044}, {"SidneyControl", 1132}, {"Control", 1132}, {"EventHandler", 1132}, {"BroadcastTarget", 1132},
	{"AppearanceUtil", 1176}, {"SpriteControl", 1224}, {"Control", 1224}, {"EventHandler", 1224}, {"BroadcastTarget", 1224}, {"SpriteControl", 1296},
	{"Control", 1296}, {"EventHandler", 1296}, {"BroadcastTarget", 1296}, {"MovieControl", 1368}, {"Control", 1368}, {"EventHandler", 1368},
	{"BroadcastTarget", 1368}, {"GNotifyTarget", 1412}, {"SidneyButton", 1468}, {"Button", 1468}, {"SpriteControl", 1468}, {"Control", 1468},
	{"EventHandler", 1468}, {"BroadcastTarget", 1468}, {"GNotifyTarget", 1540}, {"SidneyButton", 1696}, {"Button", 1696}, {"SpriteControl", 1696},
	{"Control", 1696}, {"EventHandler", 1696}, {"BroadcastTarget", 1696}, {"GNotifyTarget", 1768},
};

static const ContainedRecord kContainedSidneyTranslateScreen[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"TranslateWindow", 208}, {"SidneyWindow", 208}, {"ParentControl", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208},
	{"BroadcastTarget", 208}, {"TextBox", 428}, {"Control", 428}, {"EventHandler", 428}, {"BroadcastTarget", 428}, {"SidneyTextControl", 600},
	{"TextControl", 600}, {"Control", 600}, {"EventHandler", 600}, {"BroadcastTarget", 600}, {"AppearanceUtil", 692}, {"SidneyControl", 748},
	{"Control", 748}, {"EventHandler", 748}, {"BroadcastTarget", 748}, {"AppearanceUtil", 792}, {"SpriteControl", 840}, {"Control", 840},
	{"EventHandler", 840}, {"BroadcastTarget", 840}, {"SidneyControl", 964}, {"Control", 964}, {"EventHandler", 964}, {"BroadcastTarget", 964},
	{"AppearanceUtil", 1008}, {"TextControl", 1056}, {"Control", 1056}, {"EventHandler", 1056}, {"BroadcastTarget", 1056}, {"TextControl", 1144},
	{"Control", 1144}, {"EventHandler", 1144}, {"BroadcastTarget", 1144}, {"SidneyButton", 1232}, {"Button", 1232}, {"SpriteControl", 1232},
	{"Control", 1232}, {"EventHandler", 1232}, {"BroadcastTarget", 1232}, {"GNotifyTarget", 1304}, {"SidneyStickyButton", 1460}, {"SidneyButton", 1460},
	{"Button", 1460}, {"SpriteControl", 1460}, {"Control", 1460}, {"EventHandler", 1460}, {"BroadcastTarget", 1460}, {"GNotifyTarget", 1532},
	{"SidneyStickyButton", 1692}, {"SidneyButton", 1692}, {"Button", 1692}, {"SpriteControl", 1692}, {"Control", 1692}, {"EventHandler", 1692},
	{"BroadcastTarget", 1692}, {"GNotifyTarget", 1764}, {"SidneyStickyButton", 1924}, {"SidneyButton", 1924}, {"Button", 1924}, {"SpriteControl", 1924},
	{"Control", 1924}, {"EventHandler", 1924}, {"BroadcastTarget", 1924}, {"GNotifyTarget", 1996}, {"SidneyStickyButton", 2156}, {"SidneyButton", 2156},
	{"Button", 2156}, {"SpriteControl", 2156}, {"Control", 2156}, {"EventHandler", 2156}, {"BroadcastTarget", 2156}, {"GNotifyTarget", 2228},
	{"SidneyStickyButton", 2388}, {"SidneyButton", 2388}, {"Button", 2388}, {"SpriteControl", 2388}, {"Control", 2388}, {"EventHandler", 2388},
	{"BroadcastTarget", 2388}, {"GNotifyTarget", 2460}, {"SidneyStickyButton", 2620}, {"SidneyButton", 2620}, {"Button", 2620}, {"SpriteControl", 2620},
	{"Control", 2620}, {"EventHandler", 2620}, {"BroadcastTarget", 2620}, {"GNotifyTarget", 2692}, {"SidneyStickyButton", 2852}, {"SidneyButton", 2852},
	{"Button", 2852}, {"SpriteControl", 2852}, {"Control", 2852}, {"EventHandler", 2852}, {"BroadcastTarget", 2852}, {"GNotifyTarget", 2924},
	{"SidneyStickyButton", 3084}, {"SidneyButton", 3084}, {"Button", 3084}, {"SpriteControl", 3084}, {"Control", 3084}, {"EventHandler", 3084},
	{"BroadcastTarget", 3084}, {"GNotifyTarget", 3156}, {"SpriteControl", 3316}, {"Control", 3316}, {"EventHandler", 3316}, {"BroadcastTarget", 3316},
	{"Timer", 3392}, {"BroadcastTarget", 3392}, {"ArcadiaYesNoBox", 3464}, {"ParentControl", 3464}, {"SpriteControl", 3464}, {"Control", 3464},
	{"EventHandler", 3464}, {"BroadcastTarget", 3464}, {"GNotifyTarget", 3660}, {"SidneyControl", 3688}, {"Control", 3688}, {"EventHandler", 3688},
	{"BroadcastTarget", 3688}, {"AppearanceUtil", 3732}, {"TextBox", 3780}, {"Control", 3780}, {"EventHandler", 3780}, {"BroadcastTarget", 3780},
	{"TextControl", 3952}, {"Control", 3952}, {"EventHandler", 3952}, {"BroadcastTarget", 3952}, {"SidneyButton", 4040}, {"Button", 4040},
	{"SpriteControl", 4040}, {"Control", 4040}, {"EventHandler", 4040}, {"BroadcastTarget", 4040}, {"GNotifyTarget", 4112}, {"SidneyButton", 4268},
	{"Button", 4268}, {"SpriteControl", 4268}, {"Control", 4268}, {"EventHandler", 4268}, {"BroadcastTarget", 4268}, {"GNotifyTarget", 4340},
	{"ArcadiaInputBox", 4512}, {"ParentControl", 4512}, {"SpriteControl", 4512}, {"Control", 4512}, {"EventHandler", 4512}, {"BroadcastTarget", 4512},
	{"GNotifyTarget", 4708}, {"SidneyControl", 4736}, {"Control", 4736}, {"EventHandler", 4736}, {"BroadcastTarget", 4736}, {"AppearanceUtil", 4780},
	{"TextControl", 4828}, {"Control", 4828}, {"EventHandler", 4828}, {"BroadcastTarget", 4828}, {"ArcadiaEditControl", 4916},
	{"SingleLineEditBox", 4916}, {"Control", 4916}, {"EventHandler", 4916}, {"BroadcastTarget", 4916}, {"SidneyMenu", 5052}, {"ParentControl", 5052},
	{"SpriteControl", 5052}, {"Control", 5052}, {"EventHandler", 5052}, {"BroadcastTarget", 5052}, {"SidneyMenuName", 5508}, {"SpriteControl", 5508},
	{"Control", 5508}, {"EventHandler", 5508}, {"BroadcastTarget", 5508}, {"SpriteControl", 5612}, {"Control", 5612}, {"EventHandler", 5612},
	{"BroadcastTarget", 5612}, {"SpriteControl", 5684}, {"Control", 5684}, {"EventHandler", 5684}, {"BroadcastTarget", 5684}, {"TextControl", 5756},
	{"Control", 5756}, {"EventHandler", 5756}, {"BroadcastTarget", 5756}, {"SpriteControl", 5844}, {"Control", 5844}, {"EventHandler", 5844},
	{"BroadcastTarget", 5844}, {"SpriteControl", 5916}, {"Control", 5916}, {"EventHandler", 5916}, {"BroadcastTarget", 5916},
};

static const ContainedRecord kContainedTranslateWindow[] = {
	{"SidneyWindow", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"TextBox", 220},
	{"Control", 220}, {"EventHandler", 220}, {"BroadcastTarget", 220}, {"SidneyTextControl", 392}, {"TextControl", 392}, {"Control", 392},
	{"EventHandler", 392}, {"BroadcastTarget", 392}, {"AppearanceUtil", 484}, {"SidneyControl", 540}, {"Control", 540}, {"EventHandler", 540},
	{"BroadcastTarget", 540}, {"AppearanceUtil", 584}, {"SpriteControl", 632}, {"Control", 632}, {"EventHandler", 632}, {"BroadcastTarget", 632},
	{"SidneyControl", 756}, {"Control", 756}, {"EventHandler", 756}, {"BroadcastTarget", 756}, {"AppearanceUtil", 800}, {"TextControl", 848},
	{"Control", 848}, {"EventHandler", 848}, {"BroadcastTarget", 848}, {"TextControl", 936}, {"Control", 936}, {"EventHandler", 936},
	{"BroadcastTarget", 936}, {"SidneyButton", 1024}, {"Button", 1024}, {"SpriteControl", 1024}, {"Control", 1024}, {"EventHandler", 1024},
	{"BroadcastTarget", 1024}, {"GNotifyTarget", 1096}, {"SidneyStickyButton", 1252}, {"SidneyButton", 1252}, {"Button", 1252}, {"SpriteControl", 1252},
	{"Control", 1252}, {"EventHandler", 1252}, {"BroadcastTarget", 1252}, {"GNotifyTarget", 1324}, {"SidneyStickyButton", 1484}, {"SidneyButton", 1484},
	{"Button", 1484}, {"SpriteControl", 1484}, {"Control", 1484}, {"EventHandler", 1484}, {"BroadcastTarget", 1484}, {"GNotifyTarget", 1556},
	{"SidneyStickyButton", 1716}, {"SidneyButton", 1716}, {"Button", 1716}, {"SpriteControl", 1716}, {"Control", 1716}, {"EventHandler", 1716},
	{"BroadcastTarget", 1716}, {"GNotifyTarget", 1788}, {"SidneyStickyButton", 1948}, {"SidneyButton", 1948}, {"Button", 1948}, {"SpriteControl", 1948},
	{"Control", 1948}, {"EventHandler", 1948}, {"BroadcastTarget", 1948}, {"GNotifyTarget", 2020}, {"SidneyStickyButton", 2180}, {"SidneyButton", 2180},
	{"Button", 2180}, {"SpriteControl", 2180}, {"Control", 2180}, {"EventHandler", 2180}, {"BroadcastTarget", 2180}, {"GNotifyTarget", 2252},
	{"SidneyStickyButton", 2412}, {"SidneyButton", 2412}, {"Button", 2412}, {"SpriteControl", 2412}, {"Control", 2412}, {"EventHandler", 2412},
	{"BroadcastTarget", 2412}, {"GNotifyTarget", 2484}, {"SidneyStickyButton", 2644}, {"SidneyButton", 2644}, {"Button", 2644}, {"SpriteControl", 2644},
	{"Control", 2644}, {"EventHandler", 2644}, {"BroadcastTarget", 2644}, {"GNotifyTarget", 2716}, {"SidneyStickyButton", 2876}, {"SidneyButton", 2876},
	{"Button", 2876}, {"SpriteControl", 2876}, {"Control", 2876}, {"EventHandler", 2876}, {"BroadcastTarget", 2876}, {"GNotifyTarget", 2948},
	{"SpriteControl", 3108}, {"Control", 3108}, {"EventHandler", 3108}, {"BroadcastTarget", 3108}, {"Timer", 3184}, {"BroadcastTarget", 3184},
};

static const ContainedRecord kContainedArcadiaYesNoBox[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SidneyControl", 224}, {"Control", 224}, {"EventHandler", 224}, {"BroadcastTarget", 224}, {"AppearanceUtil", 268}, {"TextBox", 316},
	{"Control", 316}, {"EventHandler", 316}, {"BroadcastTarget", 316}, {"TextControl", 488}, {"Control", 488}, {"EventHandler", 488},
	{"BroadcastTarget", 488}, {"SidneyButton", 576}, {"Button", 576}, {"SpriteControl", 576}, {"Control", 576}, {"EventHandler", 576},
	{"BroadcastTarget", 576}, {"GNotifyTarget", 648}, {"SidneyButton", 804}, {"Button", 804}, {"SpriteControl", 804}, {"Control", 804},
	{"EventHandler", 804}, {"BroadcastTarget", 804}, {"GNotifyTarget", 876},
};

static const ContainedRecord kContainedArcadiaInputBox[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SidneyControl", 224}, {"Control", 224}, {"EventHandler", 224}, {"BroadcastTarget", 224}, {"AppearanceUtil", 268}, {"TextControl", 316},
	{"Control", 316}, {"EventHandler", 316}, {"BroadcastTarget", 316}, {"ArcadiaEditControl", 404}, {"SingleLineEditBox", 404}, {"Control", 404},
	{"EventHandler", 404}, {"BroadcastTarget", 404},
};

static const ContainedRecord kContainedArcadiaEditControl[] = {
	{"SingleLineEditBox", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedSndTrack[] = {
	{"CScript", 0}, {"GNotifyTarget", 0}, {"BroadcastTarget", 12},
};

static const ContainedRecord kContainedSoundTrackMgr[] = {
	{"BroadcastTarget", 0},
};

static const ContainedRecord kContainedStageCallback[] = {
	{"Callback", 0},
};

static const ContainedRecord kContainedStageTimer[] = {
	{"Timer", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedStageMgr[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedTimer[] = {
	{"BroadcastTarget", 0},
};

static const ContainedRecord kContainedToolTip[] = {
	{"BackgroundControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 184}, {"Timer", 196},
	{"BroadcastTarget", 196}, {"Timer", 248}, {"BroadcastTarget", 248}, {"Timer", 300}, {"BroadcastTarget", 300}, {"ToolTipSpec", 396},
};

static const ContainedRecord kContainedTrigger[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedVerbChooser[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
};

static const ContainedRecord kContainedViewport[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedGEngine[] = {
	{"GNotifyTarget", 0},
};

static const ContainedRecord kContainedGSimpleFileMgr[] = {
	{"GFileMgr", 0},
};

static const ContainedRecord kContainedGCacheCookie[] = {
	{"GPauseCookie", 0},
};

static const ContainedRecord kContainedXSheepEngine[] = {
	{"GNotifyTarget", 0}, {"ZBasicReporter", 44}, {"ZReporter", 44},
};

static const ContainedRecord kContainedXSheepMachine[] = {
	{"BroadcastTarget", 0},
};

static const ContainedRecord kContainedZBasicReporter[] = {
	{"ZReporter", 0},
};

static const ContainedRecord kContainedProductionAngelScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 208},
};

static const ContainedRecord kContainedProductionBinocsController[] = {
	{"CameraController", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"GNotifyTarget", 220}, {"SpriteControl", 232}, {"Control", 232}, {"EventHandler", 232}, {"BroadcastTarget", 232}, {"SpriteControl", 304},
	{"Control", 304}, {"EventHandler", 304}, {"BroadcastTarget", 304}, {"Button", 376}, {"SpriteControl", 376}, {"Control", 376}, {"EventHandler", 376},
	{"BroadcastTarget", 376}, {"GNotifyTarget", 448}, {"Button", 532}, {"SpriteControl", 532}, {"Control", 532}, {"EventHandler", 532},
	{"BroadcastTarget", 532}, {"GNotifyTarget", 604}, {"Button", 688}, {"SpriteControl", 688}, {"Control", 688}, {"EventHandler", 688},
	{"BroadcastTarget", 688}, {"GNotifyTarget", 760}, {"Button", 844}, {"SpriteControl", 844}, {"Control", 844}, {"EventHandler", 844},
	{"BroadcastTarget", 844}, {"GNotifyTarget", 916}, {"Button", 1000}, {"SpriteControl", 1000}, {"Control", 1000}, {"EventHandler", 1000},
	{"BroadcastTarget", 1000}, {"GNotifyTarget", 1072}, {"Button", 1156}, {"SpriteControl", 1156}, {"Control", 1156}, {"EventHandler", 1156},
	{"BroadcastTarget", 1156}, {"GNotifyTarget", 1228}, {"Button", 1312}, {"SpriteControl", 1312}, {"Control", 1312}, {"EventHandler", 1312},
	{"BroadcastTarget", 1312}, {"GNotifyTarget", 1384}, {"CameraAngle", 1512}, {"CameraAngleSpec", 1512}, {"DevSubject", 1544}, {"CameraAngle", 1548},
	{"CameraAngleSpec", 1548}, {"DevSubject", 1580},
};

static const ContainedRecord kContainedProductionBinocsLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"CameraAngle", 304},
	{"CameraAngleSpec", 304}, {"DevSubject", 336}, {"BroadcastTarget", 392}, {"GenericWaiter", 392}, {"GNotifyTarget", 400},
};

static const ContainedRecord kContainedProductionBridgeScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 208},
	{"CameraAngle", 224}, {"CameraAngleSpec", 224}, {"DevSubject", 256},
};

static const ContainedRecord kContainedProductionGlideController[] = {
	{"CameraController", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"CameraAngle", 224}, {"CameraAngleSpec", 224}, {"DevSubject", 256}, {"CameraAngle", 260}, {"CameraAngleSpec", 260}, {"DevSubject", 292},
	{"CameraAngle", 296}, {"CameraAngleSpec", 296}, {"DevSubject", 328}, {"CameraAngle", 332}, {"CameraAngleSpec", 332}, {"DevSubject", 364},
	{"CameraAngle", 368}, {"CameraAngleSpec", 368}, {"DevSubject", 400},
};

static const ContainedRecord kContainedProductionInspectGlideController[] = {
	{"GlideController", 0}, {"CameraController", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0},
	{"BroadcastTarget", 0}, {"CameraAngle", 224}, {"CameraAngleSpec", 224}, {"DevSubject", 256}, {"CameraAngle", 260}, {"CameraAngleSpec", 260},
	{"DevSubject", 292}, {"CameraAngle", 296}, {"CameraAngleSpec", 296}, {"DevSubject", 328}, {"CameraAngle", 332}, {"CameraAngleSpec", 332},
	{"DevSubject", 364}, {"CameraAngle", 368}, {"CameraAngleSpec", 368}, {"DevSubject", 400},
};

static const ContainedRecord kContainedProductionCamera[] = {
	{"StackedHookControl", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"CameraAngle", 280}, {"CameraAngleSpec", 280}, {"DevSubject", 312}, {"CameraAngle", 316}, {"CameraAngleSpec", 316}, {"DevSubject", 348},
	{"CameraAngle", 352}, {"CameraAngleSpec", 352}, {"DevSubject", 384}, {"CameraAngle", 388}, {"CameraAngleSpec", 388}, {"DevSubject", 420},
	{"CameraAngle", 464}, {"CameraAngleSpec", 464}, {"DevSubject", 496},
};

static const ContainedRecord kContainedProductionCameraAngle[] = {
	{"CameraAngleSpec", 0}, {"DevSubject", 32},
};

static const ContainedRecord kContainedProductionChessScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 208},
};

static const ContainedRecord kContainedProductionCircleScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 208},
};

static const ContainedRecord kContainedProductionCloseUpLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"ColorControl", 320}, {"Control", 320}, {"EventHandler", 320}, {"BroadcastTarget", 320}, {"Button", 392}, {"SpriteControl", 392}, {"Control", 392},
	{"EventHandler", 392}, {"BroadcastTarget", 392}, {"GNotifyTarget", 464},
};

static const ContainedRecord kContainedProductionCollision[] = {
	{"DevSubject", 0},
};

static const ContainedRecord kContainedProductionCoordinateDeviceScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 208},
	{"SpriteControl", 220}, {"Control", 220}, {"EventHandler", 220}, {"BroadcastTarget", 220}, {"SpriteControl", 292}, {"Control", 292},
	{"EventHandler", 292}, {"BroadcastTarget", 292}, {"SpriteControl", 364}, {"Control", 364}, {"EventHandler", 364}, {"BroadcastTarget", 364},
	{"SpriteControl", 436}, {"Control", 436}, {"EventHandler", 436}, {"BroadcastTarget", 436}, {"Button", 508}, {"SpriteControl", 508},
	{"Control", 508}, {"EventHandler", 508}, {"BroadcastTarget", 508}, {"GNotifyTarget", 580}, {"TextControl", 684}, {"Control", 684},
	{"EventHandler", 684}, {"BroadcastTarget", 684}, {"TextControl", 772}, {"Control", 772}, {"EventHandler", 772}, {"BroadcastTarget", 772},
};

static const ContainedRecord kContainedProductionDrivingLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"ColorControl", 320}, {"Control", 320}, {"EventHandler", 320}, {"BroadcastTarget", 320}, {"SpriteControl", 372}, {"Control", 372},
	{"EventHandler", 372}, {"BroadcastTarget", 372}, {"TextControl", 688}, {"Control", 688}, {"EventHandler", 688}, {"BroadcastTarget", 688},
};

static const ContainedRecord kContainedProductionFingerprintLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"SpriteControl", 332}, {"Control", 332}, {"EventHandler", 332}, {"BroadcastTarget", 332}, {"SpriteControl", 404}, {"Control", 404},
	{"EventHandler", 404}, {"BroadcastTarget", 404}, {"SpriteControl", 476}, {"Control", 476}, {"EventHandler", 476}, {"BroadcastTarget", 476},
	{"SpriteControl", 548}, {"Control", 548}, {"EventHandler", 548}, {"BroadcastTarget", 548}, {"SpriteControl", 620}, {"Control", 620},
	{"EventHandler", 620}, {"BroadcastTarget", 620}, {"SpriteControl", 692}, {"Control", 692}, {"EventHandler", 692}, {"BroadcastTarget", 692},
	{"SpriteControl", 764}, {"Control", 764}, {"EventHandler", 764}, {"BroadcastTarget", 764}, {"SpriteControl", 836}, {"Control", 836},
	{"EventHandler", 836}, {"BroadcastTarget", 836}, {"SpriteControl", 908}, {"Control", 908}, {"EventHandler", 908}, {"BroadcastTarget", 908},
	{"SpriteControl", 980}, {"Control", 980}, {"EventHandler", 980}, {"BroadcastTarget", 980}, {"SpriteControl", 1052}, {"Control", 1052},
	{"EventHandler", 1052}, {"BroadcastTarget", 1052}, {"Button", 1124}, {"SpriteControl", 1124}, {"Control", 1124}, {"EventHandler", 1124},
	{"BroadcastTarget", 1124}, {"GNotifyTarget", 1196}, {"ColorControl", 1280}, {"Control", 1280}, {"EventHandler", 1280}, {"BroadcastTarget", 1280},
	{"ColorControl", 1332}, {"Control", 1332}, {"EventHandler", 1332}, {"BroadcastTarget", 1332}, {"ColorControl", 1384}, {"Control", 1384},
	{"EventHandler", 1384}, {"BroadcastTarget", 1384}, {"ColorControl", 1436}, {"Control", 1436}, {"EventHandler", 1436}, {"BroadcastTarget", 1436},
};

static const ContainedRecord kContainedProductionHolyScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 208},
};

static const ContainedRecord kContainedProductionInventoryLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"ScrollTarget", 304},
	{"GNotifyTarget", 308}, {"SpriteControl", 324}, {"Control", 324}, {"EventHandler", 324}, {"BroadcastTarget", 324}, {"Button", 468},
	{"SpriteControl", 468}, {"Control", 468}, {"EventHandler", 468}, {"BroadcastTarget", 468}, {"GNotifyTarget", 540},
};

static const ContainedRecord kContainedProductionLangolierScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedProductionLaserScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 208},
};

static const ContainedRecord kContainedProductionLoadSaveLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"ScrollTarget", 304},
	{"GNotifyTarget", 308}, {"Button", 320}, {"SpriteControl", 320}, {"Control", 320}, {"EventHandler", 320}, {"BroadcastTarget", 320},
	{"GNotifyTarget", 392}, {"Button", 476}, {"SpriteControl", 476}, {"Control", 476}, {"EventHandler", 476}, {"BroadcastTarget", 476},
	{"GNotifyTarget", 548}, {"SpriteControl", 724}, {"Control", 724}, {"EventHandler", 724}, {"BroadcastTarget", 724},
};

static const ContainedRecord kContainedProductionLoadGameLayer[] = {
	{"LoadSaveLayer", 0}, {"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"ScrollTarget", 304}, {"GNotifyTarget", 308}, {"Button", 320}, {"SpriteControl", 320}, {"Control", 320}, {"EventHandler", 320},
	{"BroadcastTarget", 320}, {"GNotifyTarget", 392}, {"Button", 476}, {"SpriteControl", 476}, {"Control", 476}, {"EventHandler", 476},
	{"BroadcastTarget", 476}, {"GNotifyTarget", 548}, {"SpriteControl", 724}, {"Control", 724}, {"EventHandler", 724}, {"BroadcastTarget", 724},
};

static const ContainedRecord kContainedProductionSaveGameLayer[] = {
	{"LoadSaveLayer", 0}, {"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"ScrollTarget", 304}, {"GNotifyTarget", 308}, {"Button", 320}, {"SpriteControl", 320}, {"Control", 320}, {"EventHandler", 320},
	{"BroadcastTarget", 320}, {"GNotifyTarget", 392}, {"Button", 476}, {"SpriteControl", 476}, {"Control", 476}, {"EventHandler", 476},
	{"BroadcastTarget", 476}, {"GNotifyTarget", 548}, {"SpriteControl", 724}, {"Control", 724}, {"EventHandler", 724}, {"BroadcastTarget", 724},
	{"SaveGameEditControl", 832}, {"SingleLineEditBox", 832}, {"Control", 832}, {"EventHandler", 832}, {"BroadcastTarget", 832},
};

static const ContainedRecord kContainedProductionLSRLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"ColorControl", 324}, {"Control", 324}, {"EventHandler", 324}, {"BroadcastTarget", 324}, {"SpriteControl", 376}, {"Control", 376},
	{"EventHandler", 376}, {"BroadcastTarget", 376}, {"Button", 448}, {"SpriteControl", 448}, {"Control", 448}, {"EventHandler", 448},
	{"BroadcastTarget", 448}, {"GNotifyTarget", 520},
};

static const ContainedRecord kContainedProductionConfirmQuitLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"Button", 320}, {"SpriteControl", 320}, {"Control", 320}, {"EventHandler", 320}, {"BroadcastTarget", 320}, {"GNotifyTarget", 392}, {"Button", 476},
	{"SpriteControl", 476}, {"Control", 476}, {"EventHandler", 476}, {"BroadcastTarget", 476}, {"GNotifyTarget", 548}, {"Button", 632},
	{"SpriteControl", 632}, {"Control", 632}, {"EventHandler", 632}, {"BroadcastTarget", 632}, {"GNotifyTarget", 704},
};

static const ContainedRecord kContainedProductionModalMessageLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"AppearanceUtil", 340},
};

static const ContainedRecord kContainedProductionTimeBlockLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"Button", 316}, {"SpriteControl", 316}, {"Control", 316}, {"EventHandler", 316}, {"BroadcastTarget", 316}, {"GNotifyTarget", 388}, {"Button", 472},
	{"SpriteControl", 472}, {"Control", 472}, {"EventHandler", 472}, {"BroadcastTarget", 472}, {"GNotifyTarget", 544}, {"Timer", 628},
	{"BroadcastTarget", 628}, {"CyclerControl", 680}, {"Control", 680}, {"EventHandler", 680}, {"BroadcastTarget", 680}, {"ColorControl", 752},
	{"Control", 752}, {"EventHandler", 752}, {"BroadcastTarget", 752}, {"ColorControl", 804}, {"Control", 804}, {"EventHandler", 804},
	{"BroadcastTarget", 804}, {"ColorControl", 856}, {"Control", 856}, {"EventHandler", 856}, {"BroadcastTarget", 856}, {"ColorControl", 908},
	{"Control", 908}, {"EventHandler", 908}, {"BroadcastTarget", 908},
};

static const ContainedRecord kContainedProductionDeathLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"Button", 316}, {"SpriteControl", 316}, {"Control", 316}, {"EventHandler", 316}, {"BroadcastTarget", 316}, {"GNotifyTarget", 388}, {"Button", 472},
	{"SpriteControl", 472}, {"Control", 472}, {"EventHandler", 472}, {"BroadcastTarget", 472}, {"GNotifyTarget", 544}, {"Button", 628},
	{"SpriteControl", 628}, {"Control", 628}, {"EventHandler", 628}, {"BroadcastTarget", 628}, {"GNotifyTarget", 700},
};

static const ContainedRecord kContainedProductionMovieLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
};

static const ContainedRecord kContainedProductionPosition[] = {
	{"DevSubject", 0},
};

static const ContainedRecord kContainedProductionThumbnail[] = {
	{"SpriteViewport", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"CameraAngle", 64}, {"CameraAngleSpec", 64},
	{"DevSubject", 96},
};

static const ContainedRecord kContainedProductionGameHelpLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"TextControl", 416}, {"Control", 416}, {"EventHandler", 416}, {"BroadcastTarget", 416}, {"Button", 520}, {"SpriteControl", 520}, {"Control", 520},
	{"EventHandler", 520}, {"BroadcastTarget", 520}, {"GNotifyTarget", 592}, {"Button", 676}, {"SpriteControl", 676}, {"Control", 676},
	{"EventHandler", 676}, {"BroadcastTarget", 676}, {"GNotifyTarget", 748}, {"Button", 832}, {"SpriteControl", 832}, {"Control", 832},
	{"EventHandler", 832}, {"BroadcastTarget", 832}, {"GNotifyTarget", 904},
};

static const ContainedRecord kContainedProductionConfigControlsLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"TextControl", 472}, {"Control", 472}, {"EventHandler", 472}, {"BroadcastTarget", 472},
};

static const ContainedRecord kContainedProductionScene[] = {
	{"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedProductionSidneyMgr[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
	{"SidneyButton", 428}, {"Button", 428}, {"SpriteControl", 428}, {"Control", 428}, {"EventHandler", 428}, {"BroadcastTarget", 428},
	{"GNotifyTarget", 500}, {"SpriteControl", 656}, {"Control", 656}, {"EventHandler", 656}, {"BroadcastTarget", 656}, {"SpriteControl", 728},
	{"Control", 728}, {"EventHandler", 728}, {"BroadcastTarget", 728}, {"SpriteControl", 800}, {"Control", 800}, {"EventHandler", 800},
	{"BroadcastTarget", 800}, {"SpriteControl", 872}, {"Control", 872}, {"EventHandler", 872}, {"BroadcastTarget", 872}, {"SpriteControl", 944},
	{"Control", 944}, {"EventHandler", 944}, {"BroadcastTarget", 944}, {"TextControl", 1048}, {"Control", 1048}, {"EventHandler", 1048},
	{"BroadcastTarget", 1048}, {"SidneyMessageBox", 1140}, {"ParentControl", 1140}, {"SpriteControl", 1140}, {"Control", 1140}, {"EventHandler", 1140},
	{"BroadcastTarget", 1140}, {"GNotifyTarget", 1336}, {"SidneyButton", 1348}, {"Button", 1348}, {"SpriteControl", 1348}, {"Control", 1348},
	{"EventHandler", 1348}, {"BroadcastTarget", 1348}, {"GNotifyTarget", 1420}, {"TextBox", 1576}, {"Control", 1576}, {"EventHandler", 1576},
	{"BroadcastTarget", 1576}, {"AppearanceUtil", 1784},
};

static const ContainedRecord kContainedProductionSidneySearchScreen[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SearchWindow", 208}, {"ParentControl", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208},
	{"GNotifyTarget", 404}, {"SidneyControl", 416}, {"Control", 416}, {"EventHandler", 416}, {"BroadcastTarget", 416}, {"AppearanceUtil", 460},
	{"SidneyContentWindow", 508}, {"ParentControl", 508}, {"SpriteControl", 508}, {"Control", 508}, {"EventHandler", 508}, {"BroadcastTarget", 508},
	{"ScrollTarget", 708}, {"TextControl", 784}, {"Control", 784}, {"EventHandler", 784}, {"BroadcastTarget", 784}, {"ColorControl", 872},
	{"Control", 872}, {"EventHandler", 872}, {"BroadcastTarget", 872}, {"SidneyControl", 924}, {"Control", 924}, {"EventHandler", 924},
	{"BroadcastTarget", 924}, {"AppearanceUtil", 968}, {"SidneySearchEditControl", 1016}, {"SingleLineEditBox", 1016}, {"Control", 1016},
	{"EventHandler", 1016}, {"BroadcastTarget", 1016}, {"GNotifyTarget", 1136}, {"AppearanceUtil", 1148}, {"SidneyButton", 1220}, {"Button", 1220},
	{"SpriteControl", 1220}, {"Control", 1220}, {"EventHandler", 1220}, {"BroadcastTarget", 1220}, {"GNotifyTarget", 1292}, {"SidneyButton", 1448},
	{"Button", 1448}, {"SpriteControl", 1448}, {"Control", 1448}, {"EventHandler", 1448}, {"BroadcastTarget", 1448}, {"GNotifyTarget", 1520},
	{"SidneyButton", 1676}, {"Button", 1676}, {"SpriteControl", 1676}, {"Control", 1676}, {"EventHandler", 1676}, {"BroadcastTarget", 1676},
	{"GNotifyTarget", 1748}, {"SidneyButton", 1904}, {"Button", 1904}, {"SpriteControl", 1904}, {"Control", 1904}, {"EventHandler", 1904},
	{"BroadcastTarget", 1904}, {"GNotifyTarget", 1976}, {"SpriteControl", 2240}, {"Control", 2240}, {"EventHandler", 2240}, {"BroadcastTarget", 2240},
	{"SpriteControl", 2312}, {"Control", 2312}, {"EventHandler", 2312}, {"BroadcastTarget", 2312}, {"TextControl", 2384}, {"Control", 2384},
	{"EventHandler", 2384}, {"BroadcastTarget", 2384}, {"SpriteControl", 2472}, {"Control", 2472}, {"EventHandler", 2472}, {"BroadcastTarget", 2472},
	{"SpriteControl", 2544}, {"Control", 2544}, {"EventHandler", 2544}, {"BroadcastTarget", 2544}, {"SidneyMenu", 2648}, {"ParentControl", 2648},
	{"SpriteControl", 2648}, {"Control", 2648}, {"EventHandler", 2648}, {"BroadcastTarget", 2648}, {"SidneyMenuName", 3104}, {"SpriteControl", 3104},
	{"Control", 3104}, {"EventHandler", 3104}, {"BroadcastTarget", 3104},
};

static const ContainedRecord kContainedProductionSearchWindow[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SidneyControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208}, {"AppearanceUtil", 252}, {"SidneyContentWindow", 300},
	{"ParentControl", 300}, {"SpriteControl", 300}, {"Control", 300}, {"EventHandler", 300}, {"BroadcastTarget", 300}, {"ScrollTarget", 500},
	{"TextControl", 576}, {"Control", 576}, {"EventHandler", 576}, {"BroadcastTarget", 576}, {"ColorControl", 664}, {"Control", 664},
	{"EventHandler", 664}, {"BroadcastTarget", 664}, {"SidneyControl", 716}, {"Control", 716}, {"EventHandler", 716}, {"BroadcastTarget", 716},
	{"AppearanceUtil", 760}, {"SidneySearchEditControl", 808}, {"SingleLineEditBox", 808}, {"Control", 808}, {"EventHandler", 808},
	{"BroadcastTarget", 808}, {"GNotifyTarget", 928}, {"AppearanceUtil", 940}, {"SidneyButton", 1012}, {"Button", 1012}, {"SpriteControl", 1012},
	{"Control", 1012}, {"EventHandler", 1012}, {"BroadcastTarget", 1012}, {"GNotifyTarget", 1084}, {"SidneyButton", 1240}, {"Button", 1240},
	{"SpriteControl", 1240}, {"Control", 1240}, {"EventHandler", 1240}, {"BroadcastTarget", 1240}, {"GNotifyTarget", 1312}, {"SidneyButton", 1468},
	{"Button", 1468}, {"SpriteControl", 1468}, {"Control", 1468}, {"EventHandler", 1468}, {"BroadcastTarget", 1468}, {"GNotifyTarget", 1540},
	{"SidneyButton", 1696}, {"Button", 1696}, {"SpriteControl", 1696}, {"Control", 1696}, {"EventHandler", 1696}, {"BroadcastTarget", 1696},
	{"GNotifyTarget", 1768},
};

static const ContainedRecord kContainedProductionTitleLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 304},
};

static const ContainedRecord kContainedProductionSpriteViewport[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"CameraAngle", 64}, {"CameraAngleSpec", 64}, {"DevSubject", 96},
};

static const ContainedRecord kContainedReleaseAngelScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228}, {"GNotifyTarget", 336},
};

static const ContainedRecord kContainedReleaseBinocsController[] = {
	{"CameraController", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"GNotifyTarget", 220}, {"SpriteControl", 232}, {"Control", 232}, {"EventHandler", 232}, {"BroadcastTarget", 232}, {"SpriteControl", 304},
	{"Control", 304}, {"EventHandler", 304}, {"BroadcastTarget", 304}, {"Button", 376}, {"SpriteControl", 376}, {"Control", 376}, {"EventHandler", 376},
	{"BroadcastTarget", 376}, {"GNotifyTarget", 448}, {"Button", 532}, {"SpriteControl", 532}, {"Control", 532}, {"EventHandler", 532},
	{"BroadcastTarget", 532}, {"GNotifyTarget", 604}, {"Button", 688}, {"SpriteControl", 688}, {"Control", 688}, {"EventHandler", 688},
	{"BroadcastTarget", 688}, {"GNotifyTarget", 760}, {"Button", 844}, {"SpriteControl", 844}, {"Control", 844}, {"EventHandler", 844},
	{"BroadcastTarget", 844}, {"GNotifyTarget", 916}, {"Button", 1000}, {"SpriteControl", 1000}, {"Control", 1000}, {"EventHandler", 1000},
	{"BroadcastTarget", 1000}, {"GNotifyTarget", 1072}, {"Button", 1156}, {"SpriteControl", 1156}, {"Control", 1156}, {"EventHandler", 1156},
	{"BroadcastTarget", 1156}, {"GNotifyTarget", 1228}, {"Button", 1312}, {"SpriteControl", 1312}, {"Control", 1312}, {"EventHandler", 1312},
	{"BroadcastTarget", 1312}, {"GNotifyTarget", 1384}, {"CameraAngle", 1512}, {"Subject", 1512}, {"Multilink", 1512}, {"CameraAngleSpec", 1536},
	{"CameraAngle", 1568}, {"Subject", 1568}, {"Multilink", 1568}, {"CameraAngleSpec", 1592},
};

static const ContainedRecord kContainedReleaseBinocsLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"CameraAngle", 324},
	{"Subject", 324}, {"Multilink", 324}, {"CameraAngleSpec", 348}, {"BroadcastTarget", 432}, {"GenericWaiter", 432}, {"GNotifyTarget", 440},
};

static const ContainedRecord kContainedReleaseBridgeScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228}, {"GNotifyTarget", 336}, {"CameraAngle", 352}, {"Subject", 352}, {"Multilink", 352}, {"CameraAngleSpec", 376},
};

static const ContainedRecord kContainedReleaseGlideController[] = {
	{"CameraController", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"CameraAngle", 224}, {"Subject", 224}, {"Multilink", 224}, {"CameraAngleSpec", 248}, {"CameraAngle", 280}, {"Subject", 280}, {"Multilink", 280},
	{"CameraAngleSpec", 304}, {"CameraAngle", 336}, {"Subject", 336}, {"Multilink", 336}, {"CameraAngleSpec", 360}, {"CameraAngle", 392},
	{"Subject", 392}, {"Multilink", 392}, {"CameraAngleSpec", 416}, {"CameraAngle", 448}, {"Subject", 448}, {"Multilink", 448},
	{"CameraAngleSpec", 472},
};

static const ContainedRecord kContainedReleaseInspectGlideController[] = {
	{"GlideController", 0}, {"CameraController", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0},
	{"BroadcastTarget", 0}, {"CameraAngle", 224}, {"Subject", 224}, {"Multilink", 224}, {"CameraAngleSpec", 248}, {"CameraAngle", 280},
	{"Subject", 280}, {"Multilink", 280}, {"CameraAngleSpec", 304}, {"CameraAngle", 336}, {"Subject", 336}, {"Multilink", 336},
	{"CameraAngleSpec", 360}, {"CameraAngle", 392}, {"Subject", 392}, {"Multilink", 392}, {"CameraAngleSpec", 416}, {"CameraAngle", 448},
	{"Subject", 448}, {"Multilink", 448}, {"CameraAngleSpec", 472},
};

static const ContainedRecord kContainedReleaseCamera[] = {
	{"StackedHookControl", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"CameraAngle", 280}, {"Subject", 280}, {"Multilink", 280}, {"CameraAngleSpec", 304}, {"CameraAngle", 336}, {"Subject", 336}, {"Multilink", 336},
	{"CameraAngleSpec", 360}, {"CameraAngle", 392}, {"Subject", 392}, {"Multilink", 392}, {"CameraAngleSpec", 416}, {"CameraAngle", 448},
	{"Subject", 448}, {"Multilink", 448}, {"CameraAngleSpec", 472}, {"CameraAngle", 544}, {"Subject", 544}, {"Multilink", 544},
	{"CameraAngleSpec", 568},
};

static const ContainedRecord kContainedReleaseCameraAngle[] = {
	{"Subject", 0}, {"Multilink", 0}, {"CameraAngleSpec", 24},
};

static const ContainedRecord kContainedReleaseChessScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228}, {"GNotifyTarget", 336},
};

static const ContainedRecord kContainedReleaseCircleScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228}, {"GNotifyTarget", 336},
};

static const ContainedRecord kContainedReleaseCloseUpLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"ColorControl", 336}, {"Control", 336}, {"EventHandler", 336}, {"BroadcastTarget", 336}, {"Button", 408}, {"SpriteControl", 408}, {"Control", 408},
	{"EventHandler", 408}, {"BroadcastTarget", 408}, {"GNotifyTarget", 480},
};

static const ContainedRecord kContainedReleaseCollision[] = {
	{"Subject", 0}, {"Multilink", 0},
};

static const ContainedRecord kContainedReleaseConsoleDisplay[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"ConsoleBuffer", 68},
};

static const ContainedRecord kContainedReleaseConsoleCommand[] = {
	{"SingleLineEditBox", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedReleaseConsole[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedReleaseCoordinateDeviceScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228}, {"GNotifyTarget", 336}, {"SpriteControl", 348}, {"Control", 348}, {"EventHandler", 348}, {"BroadcastTarget", 348},
	{"SpriteControl", 420}, {"Control", 420}, {"EventHandler", 420}, {"BroadcastTarget", 420}, {"SpriteControl", 492}, {"Control", 492},
	{"EventHandler", 492}, {"BroadcastTarget", 492}, {"SpriteControl", 564}, {"Control", 564}, {"EventHandler", 564}, {"BroadcastTarget", 564},
	{"Button", 636}, {"SpriteControl", 636}, {"Control", 636}, {"EventHandler", 636}, {"BroadcastTarget", 636}, {"GNotifyTarget", 708},
	{"TextControl", 812}, {"Control", 812}, {"EventHandler", 812}, {"BroadcastTarget", 812}, {"TextControl", 900}, {"Control", 900},
	{"EventHandler", 900}, {"BroadcastTarget", 900},
};

static const ContainedRecord kContainedReleaseDebugMgr[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 44}, {"SpriteControl", 64}, {"Control", 64}, {"EventHandler", 64},
	{"BroadcastTarget", 64},
};

static const ContainedRecord kContainedReleaseDevControl[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
};

static const ContainedRecord kContainedReleaseKillIndicator[] = {
	{"Callback", 0},
};

static const ContainedRecord kContainedReleaseDevIndicator[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"Observer", 200}, {"Multilink", 200},
	{"GNotifyTarget", 236}, {"MoveResizeUtil", 248},
};

static const ContainedRecord kContainedReleaseViewportIndicator[] = {
	{"DevIndicator", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"Observer", 200},
	{"Multilink", 200}, {"GNotifyTarget", 236}, {"MoveResizeUtil", 248}, {"SpriteViewport", 356}, {"Control", 356}, {"EventHandler", 356},
	{"BroadcastTarget", 356}, {"CameraAngle", 420}, {"Subject", 420}, {"Multilink", 420}, {"CameraAngleSpec", 444},
};

static const ContainedRecord kContainedReleaseTextIndicator[] = {
	{"DevIndicator", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"Observer", 200},
	{"Multilink", 200}, {"GNotifyTarget", 236}, {"MoveResizeUtil", 248},
};

static const ContainedRecord kContainedReleaseDrivingLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"ColorControl", 336}, {"Control", 336}, {"EventHandler", 336}, {"BroadcastTarget", 336}, {"SpriteControl", 388}, {"Control", 388},
	{"EventHandler", 388}, {"BroadcastTarget", 388}, {"TextControl", 704}, {"Control", 704}, {"EventHandler", 704}, {"BroadcastTarget", 704},
};

static const ContainedRecord kContainedReleaseFingerprintLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"SpriteControl", 348}, {"Control", 348}, {"EventHandler", 348}, {"BroadcastTarget", 348}, {"SpriteControl", 420}, {"Control", 420},
	{"EventHandler", 420}, {"BroadcastTarget", 420}, {"SpriteControl", 492}, {"Control", 492}, {"EventHandler", 492}, {"BroadcastTarget", 492},
	{"SpriteControl", 564}, {"Control", 564}, {"EventHandler", 564}, {"BroadcastTarget", 564}, {"SpriteControl", 636}, {"Control", 636},
	{"EventHandler", 636}, {"BroadcastTarget", 636}, {"SpriteControl", 708}, {"Control", 708}, {"EventHandler", 708}, {"BroadcastTarget", 708},
	{"SpriteControl", 780}, {"Control", 780}, {"EventHandler", 780}, {"BroadcastTarget", 780}, {"SpriteControl", 852}, {"Control", 852},
	{"EventHandler", 852}, {"BroadcastTarget", 852}, {"SpriteControl", 924}, {"Control", 924}, {"EventHandler", 924}, {"BroadcastTarget", 924},
	{"SpriteControl", 996}, {"Control", 996}, {"EventHandler", 996}, {"BroadcastTarget", 996}, {"SpriteControl", 1068}, {"Control", 1068},
	{"EventHandler", 1068}, {"BroadcastTarget", 1068}, {"Button", 1140}, {"SpriteControl", 1140}, {"Control", 1140}, {"EventHandler", 1140},
	{"BroadcastTarget", 1140}, {"GNotifyTarget", 1212}, {"ColorControl", 1296}, {"Control", 1296}, {"EventHandler", 1296}, {"BroadcastTarget", 1296},
	{"ColorControl", 1348}, {"Control", 1348}, {"EventHandler", 1348}, {"BroadcastTarget", 1348}, {"ColorControl", 1400}, {"Control", 1400},
	{"EventHandler", 1400}, {"BroadcastTarget", 1400}, {"ColorControl", 1452}, {"Control", 1452}, {"EventHandler", 1452}, {"BroadcastTarget", 1452},
};

static const ContainedRecord kContainedReleaseGizmoBase[] = {
	{"Observer", 0}, {"Multilink", 0}, {"Subject", 40}, {"Multilink", 40}, {"PrimitiveOwner", 64},
};

static const ContainedRecord kContainedReleaseKillGizmo[] = {
	{"Callback", 0},
};

static const ContainedRecord kContainedReleaseGizmo[] = {
	{"GizmoBase", 0}, {"Observer", 0}, {"Multilink", 0}, {"Subject", 40}, {"Multilink", 40}, {"PrimitiveOwner", 64}, {"BroadcastTarget", 76},
};

static const ContainedRecord kContainedReleasePositionGizmo[] = {
	{"Gizmo", 0}, {"GizmoBase", 0}, {"Observer", 0}, {"Multilink", 0}, {"Subject", 40}, {"Multilink", 40}, {"PrimitiveOwner", 64},
	{"BroadcastTarget", 76}, {"GNotifyTarget", 128}, {"Timer", 148}, {"BroadcastTarget", 148},
};

static const ContainedRecord kContainedReleaseCameraAngleGizmo[] = {
	{"Gizmo", 0}, {"GizmoBase", 0}, {"Observer", 0}, {"Multilink", 0}, {"Subject", 40}, {"Multilink", 40}, {"PrimitiveOwner", 64},
	{"BroadcastTarget", 76}, {"GNotifyTarget", 128}, {"Timer", 148}, {"BroadcastTarget", 148},
};

static const ContainedRecord kContainedReleaseWalkerBoundaryGizmo[] = {
	{"Gizmo", 0}, {"GizmoBase", 0}, {"Observer", 0}, {"Multilink", 0}, {"Subject", 40}, {"Multilink", 40}, {"PrimitiveOwner", 64},
	{"BroadcastTarget", 76}, {"GNotifyTarget", 128},
};

static const ContainedRecord kContainedReleaseGlobalLightGizmo[] = {
	{"Gizmo", 0}, {"GizmoBase", 0}, {"Observer", 0}, {"Multilink", 0}, {"Subject", 40}, {"Multilink", 40}, {"PrimitiveOwner", 64},
	{"BroadcastTarget", 76}, {"GNotifyTarget", 128},
};

static const ContainedRecord kContainedReleaseHolyScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228}, {"GNotifyTarget", 336},
};

static const ContainedRecord kContainedReleaseInventoryLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"ScrollTarget", 324},
	{"GNotifyTarget", 328}, {"SpriteControl", 344}, {"Control", 344}, {"EventHandler", 344}, {"BroadcastTarget", 344}, {"Button", 488},
	{"SpriteControl", 488}, {"Control", 488}, {"EventHandler", 488}, {"BroadcastTarget", 488}, {"GNotifyTarget", 560},
};

static const ContainedRecord kContainedReleaseLangolierScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228},
};

static const ContainedRecord kContainedReleaseLaserScene[] = {
	{"Scene", 0}, {"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228}, {"GNotifyTarget", 336},
};

static const ContainedRecord kContainedReleaseLoadSaveLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"ScrollTarget", 324},
	{"GNotifyTarget", 328}, {"Button", 340}, {"SpriteControl", 340}, {"Control", 340}, {"EventHandler", 340}, {"BroadcastTarget", 340},
	{"GNotifyTarget", 412}, {"Button", 496}, {"SpriteControl", 496}, {"Control", 496}, {"EventHandler", 496}, {"BroadcastTarget", 496},
	{"GNotifyTarget", 568}, {"SpriteControl", 744}, {"Control", 744}, {"EventHandler", 744}, {"BroadcastTarget", 744},
};

static const ContainedRecord kContainedReleaseLoadGameLayer[] = {
	{"LoadSaveLayer", 0}, {"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"ScrollTarget", 324}, {"GNotifyTarget", 328}, {"Button", 340}, {"SpriteControl", 340}, {"Control", 340}, {"EventHandler", 340},
	{"BroadcastTarget", 340}, {"GNotifyTarget", 412}, {"Button", 496}, {"SpriteControl", 496}, {"Control", 496}, {"EventHandler", 496},
	{"BroadcastTarget", 496}, {"GNotifyTarget", 568}, {"SpriteControl", 744}, {"Control", 744}, {"EventHandler", 744}, {"BroadcastTarget", 744},
};

static const ContainedRecord kContainedReleaseSaveGameLayer[] = {
	{"LoadSaveLayer", 0}, {"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
	{"ScrollTarget", 324}, {"GNotifyTarget", 328}, {"Button", 340}, {"SpriteControl", 340}, {"Control", 340}, {"EventHandler", 340},
	{"BroadcastTarget", 340}, {"GNotifyTarget", 412}, {"Button", 496}, {"SpriteControl", 496}, {"Control", 496}, {"EventHandler", 496},
	{"BroadcastTarget", 496}, {"GNotifyTarget", 568}, {"SpriteControl", 744}, {"Control", 744}, {"EventHandler", 744}, {"BroadcastTarget", 744},
	{"SaveGameEditControl", 852}, {"SingleLineEditBox", 852}, {"Control", 852}, {"EventHandler", 852}, {"BroadcastTarget", 852},
};

static const ContainedRecord kContainedReleaseLSRLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"ColorControl", 340}, {"Control", 340}, {"EventHandler", 340}, {"BroadcastTarget", 340}, {"SpriteControl", 392}, {"Control", 392},
	{"EventHandler", 392}, {"BroadcastTarget", 392}, {"Button", 464}, {"SpriteControl", 464}, {"Control", 464}, {"EventHandler", 464},
	{"BroadcastTarget", 464}, {"GNotifyTarget", 536},
};

static const ContainedRecord kContainedReleaseConfirmQuitLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"Button", 336}, {"SpriteControl", 336}, {"Control", 336}, {"EventHandler", 336}, {"BroadcastTarget", 336}, {"GNotifyTarget", 408}, {"Button", 492},
	{"SpriteControl", 492}, {"Control", 492}, {"EventHandler", 492}, {"BroadcastTarget", 492}, {"GNotifyTarget", 564}, {"Button", 648},
	{"SpriteControl", 648}, {"Control", 648}, {"EventHandler", 648}, {"BroadcastTarget", 648}, {"GNotifyTarget", 720},
};

static const ContainedRecord kContainedReleaseModalMessageLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"AppearanceUtil", 356},
};

static const ContainedRecord kContainedReleaseTimeBlockLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"Button", 332}, {"SpriteControl", 332}, {"Control", 332}, {"EventHandler", 332}, {"BroadcastTarget", 332}, {"GNotifyTarget", 404}, {"Button", 488},
	{"SpriteControl", 488}, {"Control", 488}, {"EventHandler", 488}, {"BroadcastTarget", 488}, {"GNotifyTarget", 560}, {"Timer", 644},
	{"BroadcastTarget", 644}, {"CyclerControl", 696}, {"Control", 696}, {"EventHandler", 696}, {"BroadcastTarget", 696}, {"ColorControl", 768},
	{"Control", 768}, {"EventHandler", 768}, {"BroadcastTarget", 768}, {"ColorControl", 820}, {"Control", 820}, {"EventHandler", 820},
	{"BroadcastTarget", 820}, {"ColorControl", 872}, {"Control", 872}, {"EventHandler", 872}, {"BroadcastTarget", 872}, {"ColorControl", 924},
	{"Control", 924}, {"EventHandler", 924}, {"BroadcastTarget", 924},
};

static const ContainedRecord kContainedReleaseDeathLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"Button", 332}, {"SpriteControl", 332}, {"Control", 332}, {"EventHandler", 332}, {"BroadcastTarget", 332}, {"GNotifyTarget", 404}, {"Button", 488},
	{"SpriteControl", 488}, {"Control", 488}, {"EventHandler", 488}, {"BroadcastTarget", 488}, {"GNotifyTarget", 560}, {"Button", 644},
	{"SpriteControl", 644}, {"Control", 644}, {"EventHandler", 644}, {"BroadcastTarget", 644}, {"GNotifyTarget", 716},
};

static const ContainedRecord kContainedReleaseMovieLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
};

static const ContainedRecord kContainedReleasePosition[] = {
	{"Subject", 0}, {"Multilink", 0},
};

static const ContainedRecord kContainedReleasePrimitiveMgr[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"LockedDragUtil", 248},
};

static const ContainedRecord kContainedReleaseThumbnail[] = {
	{"SpriteViewport", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"CameraAngle", 64}, {"Subject", 64}, {"Multilink", 64},
	{"CameraAngleSpec", 88},
};

static const ContainedRecord kContainedReleaseGameHelpLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"TextControl", 432}, {"Control", 432}, {"EventHandler", 432}, {"BroadcastTarget", 432}, {"Button", 536}, {"SpriteControl", 536}, {"Control", 536},
	{"EventHandler", 536}, {"BroadcastTarget", 536}, {"GNotifyTarget", 608}, {"Button", 692}, {"SpriteControl", 692}, {"Control", 692},
	{"EventHandler", 692}, {"BroadcastTarget", 692}, {"GNotifyTarget", 764}, {"Button", 848}, {"SpriteControl", 848}, {"Control", 848},
	{"EventHandler", 848}, {"BroadcastTarget", 848}, {"GNotifyTarget", 920},
};

static const ContainedRecord kContainedReleaseConfigControlsLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"TextControl", 488}, {"Control", 488}, {"EventHandler", 488}, {"BroadcastTarget", 488},
};

static const ContainedRecord kContainedReleaseReportIndicator[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0},
};

static const ContainedRecord kContainedReleaseReportGraph[] = {
	{"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"MoveResizeUtil", 72},
};

static const ContainedRecord kContainedReleaseFrameDelayGraph[] = {
	{"ReportGraph", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"MoveResizeUtil", 72},
};

static const ContainedRecord kContainedReleasePageFaultGraph[] = {
	{"ReportGraph", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"MoveResizeUtil", 72},
};

static const ContainedRecord kContainedReleaseScene[] = {
	{"HookControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"LockedDragUtil", 208},
	{"MoveResizeUtil", 228},
};

static const ContainedRecord kContainedReleaseSidneyMgr[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
	{"SidneyButton", 444}, {"Button", 444}, {"SpriteControl", 444}, {"Control", 444}, {"EventHandler", 444}, {"BroadcastTarget", 444},
	{"GNotifyTarget", 516}, {"SpriteControl", 672}, {"Control", 672}, {"EventHandler", 672}, {"BroadcastTarget", 672}, {"SpriteControl", 744},
	{"Control", 744}, {"EventHandler", 744}, {"BroadcastTarget", 744}, {"SpriteControl", 816}, {"Control", 816}, {"EventHandler", 816},
	{"BroadcastTarget", 816}, {"SpriteControl", 888}, {"Control", 888}, {"EventHandler", 888}, {"BroadcastTarget", 888}, {"SpriteControl", 960},
	{"Control", 960}, {"EventHandler", 960}, {"BroadcastTarget", 960}, {"TextControl", 1064}, {"Control", 1064}, {"EventHandler", 1064},
	{"BroadcastTarget", 1064}, {"SidneyMessageBox", 1156}, {"ParentControl", 1156}, {"SpriteControl", 1156}, {"Control", 1156}, {"EventHandler", 1156},
	{"BroadcastTarget", 1156}, {"GNotifyTarget", 1352}, {"SidneyButton", 1364}, {"Button", 1364}, {"SpriteControl", 1364}, {"Control", 1364},
	{"EventHandler", 1364}, {"BroadcastTarget", 1364}, {"GNotifyTarget", 1436}, {"TextBox", 1592}, {"Control", 1592}, {"EventHandler", 1592},
	{"BroadcastTarget", 1592}, {"AppearanceUtil", 1800},
};

static const ContainedRecord kContainedReleaseSidneySearchScreen[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"SearchWindow", 208}, {"ParentControl", 208}, {"SpriteControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208},
	{"GNotifyTarget", 404}, {"TextControl", 416}, {"Control", 416}, {"EventHandler", 416}, {"BroadcastTarget", 416}, {"SidneyControl", 504},
	{"Control", 504}, {"EventHandler", 504}, {"BroadcastTarget", 504}, {"AppearanceUtil", 548}, {"SidneyContentWindow", 596}, {"ParentControl", 596},
	{"SpriteControl", 596}, {"Control", 596}, {"EventHandler", 596}, {"BroadcastTarget", 596}, {"ScrollTarget", 796}, {"TextControl", 872},
	{"Control", 872}, {"EventHandler", 872}, {"BroadcastTarget", 872}, {"ColorControl", 960}, {"Control", 960}, {"EventHandler", 960},
	{"BroadcastTarget", 960}, {"SidneyControl", 1012}, {"Control", 1012}, {"EventHandler", 1012}, {"BroadcastTarget", 1012}, {"AppearanceUtil", 1056},
	{"SidneySearchEditControl", 1104}, {"SingleLineEditBox", 1104}, {"Control", 1104}, {"EventHandler", 1104}, {"BroadcastTarget", 1104},
	{"GNotifyTarget", 1224}, {"AppearanceUtil", 1236}, {"SidneyButton", 1308}, {"Button", 1308}, {"SpriteControl", 1308}, {"Control", 1308},
	{"EventHandler", 1308}, {"BroadcastTarget", 1308}, {"GNotifyTarget", 1380}, {"SidneyButton", 1536}, {"Button", 1536}, {"SpriteControl", 1536},
	{"Control", 1536}, {"EventHandler", 1536}, {"BroadcastTarget", 1536}, {"GNotifyTarget", 1608}, {"SidneyButton", 1764}, {"Button", 1764},
	{"SpriteControl", 1764}, {"Control", 1764}, {"EventHandler", 1764}, {"BroadcastTarget", 1764}, {"GNotifyTarget", 1836}, {"SidneyButton", 1992},
	{"Button", 1992}, {"SpriteControl", 1992}, {"Control", 1992}, {"EventHandler", 1992}, {"BroadcastTarget", 1992}, {"GNotifyTarget", 2064},
	{"SpriteControl", 2328}, {"Control", 2328}, {"EventHandler", 2328}, {"BroadcastTarget", 2328}, {"SpriteControl", 2400}, {"Control", 2400},
	{"EventHandler", 2400}, {"BroadcastTarget", 2400}, {"TextControl", 2472}, {"Control", 2472}, {"EventHandler", 2472}, {"BroadcastTarget", 2472},
	{"SpriteControl", 2560}, {"Control", 2560}, {"EventHandler", 2560}, {"BroadcastTarget", 2560}, {"SpriteControl", 2632}, {"Control", 2632},
	{"EventHandler", 2632}, {"BroadcastTarget", 2632}, {"SidneyMenu", 2736}, {"ParentControl", 2736}, {"SpriteControl", 2736}, {"Control", 2736},
	{"EventHandler", 2736}, {"BroadcastTarget", 2736}, {"SidneyMenuName", 3192}, {"SpriteControl", 3192}, {"Control", 3192}, {"EventHandler", 3192},
	{"BroadcastTarget", 3192},
};

static const ContainedRecord kContainedReleaseSearchWindow[] = {
	{"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 196},
	{"TextControl", 208}, {"Control", 208}, {"EventHandler", 208}, {"BroadcastTarget", 208}, {"SidneyControl", 296}, {"Control", 296},
	{"EventHandler", 296}, {"BroadcastTarget", 296}, {"AppearanceUtil", 340}, {"SidneyContentWindow", 388}, {"ParentControl", 388},
	{"SpriteControl", 388}, {"Control", 388}, {"EventHandler", 388}, {"BroadcastTarget", 388}, {"ScrollTarget", 588}, {"TextControl", 664},
	{"Control", 664}, {"EventHandler", 664}, {"BroadcastTarget", 664}, {"ColorControl", 752}, {"Control", 752}, {"EventHandler", 752},
	{"BroadcastTarget", 752}, {"SidneyControl", 804}, {"Control", 804}, {"EventHandler", 804}, {"BroadcastTarget", 804}, {"AppearanceUtil", 848},
	{"SidneySearchEditControl", 896}, {"SingleLineEditBox", 896}, {"Control", 896}, {"EventHandler", 896}, {"BroadcastTarget", 896},
	{"GNotifyTarget", 1016}, {"AppearanceUtil", 1028}, {"SidneyButton", 1100}, {"Button", 1100}, {"SpriteControl", 1100}, {"Control", 1100},
	{"EventHandler", 1100}, {"BroadcastTarget", 1100}, {"GNotifyTarget", 1172}, {"SidneyButton", 1328}, {"Button", 1328}, {"SpriteControl", 1328},
	{"Control", 1328}, {"EventHandler", 1328}, {"BroadcastTarget", 1328}, {"GNotifyTarget", 1400}, {"SidneyButton", 1556}, {"Button", 1556},
	{"SpriteControl", 1556}, {"Control", 1556}, {"EventHandler", 1556}, {"BroadcastTarget", 1556}, {"GNotifyTarget", 1628}, {"SidneyButton", 1784},
	{"Button", 1784}, {"SpriteControl", 1784}, {"Control", 1784}, {"EventHandler", 1784}, {"BroadcastTarget", 1784}, {"GNotifyTarget", 1856},
};

static const ContainedRecord kContainedReleaseTitleLayer[] = {
	{"Layer", 0}, {"ParentControl", 0}, {"SpriteControl", 0}, {"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"GNotifyTarget", 320},
};

static const ContainedRecord kContainedReleaseSpriteViewport[] = {
	{"Control", 0}, {"EventHandler", 0}, {"BroadcastTarget", 0}, {"CameraAngle", 64}, {"Subject", 64}, {"Multilink", 64}, {"CameraAngleSpec", 88},
};

static const ContainedTable kProductionTables[] = {
	{"TopicPopupCallback", kContainedTopicPopupCallback, ARRAYSIZE(kContainedTopicPopupCallback)},
	{"ActionMgr", kContainedActionMgr, ARRAYSIZE(kContainedActionMgr)},
	{"Actor", kContainedActor, ARRAYSIZE(kContainedActor)},
	{"ActorFace", kContainedActorFace, ARRAYSIZE(kContainedActorFace)},
	{"ActorFidget", kContainedActorFidget, ARRAYSIZE(kContainedActorFidget)},
	{"ActorLookit", kContainedActorLookit, ARRAYSIZE(kContainedActorLookit)},
	{"ActorSchedule", kContainedActorSchedule, ARRAYSIZE(kContainedActorSchedule)},
	{"ActorWalker", kContainedActorWalker, ARRAYSIZE(kContainedActorWalker)},
	{"AngelScene", kContainedProductionAngelScene, ARRAYSIZE(kContainedProductionAngelScene)},
	{"AnimatedControl", kContainedAnimatedControl, ARRAYSIZE(kContainedAnimatedControl)},
	{"Animator", kContainedAnimator, ARRAYSIZE(kContainedAnimator)},
	{"AnimGasProp", kContainedAnimGasProp, ARRAYSIZE(kContainedAnimGasProp)},
	{"AnimProp", kContainedAnimProp, ARRAYSIZE(kContainedAnimProp)},
	{"StripSequence", kContainedStripSequence, ARRAYSIZE(kContainedStripSequence)},
	{"SeriesSequence", kContainedSeriesSequence, ARRAYSIZE(kContainedSeriesSequence)},
	{"AnimSequencer", kContainedAnimSequencer, ARRAYSIZE(kContainedAnimSequencer)},
	{"App", kContainedApp, ARRAYSIZE(kContainedApp)},
	{"AnimNode", kContainedAnimNode, ARRAYSIZE(kContainedAnimNode)},
	{"ChooseWalkNode", kContainedChooseWalkNode, ARRAYSIZE(kContainedChooseWalkNode)},
	{"ClearMoodNode", kContainedClearMoodNode, ARRAYSIZE(kContainedClearMoodNode)},
	{"DlgNode", kContainedDlgNode, ARRAYSIZE(kContainedDlgNode)},
	{"ExpressionNode", kContainedExpressionNode, ARRAYSIZE(kContainedExpressionNode)},
	{"GlanceNode", kContainedGlanceNode, ARRAYSIZE(kContainedGlanceNode)},
	{"GotoNode", kContainedGotoNode, ARRAYSIZE(kContainedGotoNode)},
	{"HdrNode", kContainedHdrNode, ARRAYSIZE(kContainedHdrNode)},
	{"IfNode", kContainedIfNode, ARRAYSIZE(kContainedIfNode)},
	{"LabelNode", kContainedLabelNode, ARRAYSIZE(kContainedLabelNode)},
	{"ListNode", kContainedListNode, ARRAYSIZE(kContainedListNode)},
	{"LocationNode", kContainedLocationNode, ARRAYSIZE(kContainedLocationNode)},
	{"LookAtNode", kContainedLookAtNode, ARRAYSIZE(kContainedLookAtNode)},
	{"LoopNode", kContainedLoopNode, ARRAYSIZE(kContainedLoopNode)},
	{"MathNode", kContainedMathNode, ARRAYSIZE(kContainedMathNode)},
	{"NewIdleNode", kContainedNewIdleNode, ARRAYSIZE(kContainedNewIdleNode)},
	{"OneOfNode", kContainedOneOfNode, ARRAYSIZE(kContainedOneOfNode)},
	{"ResetIPOSNode", kContainedResetIPOSNode, ARRAYSIZE(kContainedResetIPOSNode)},
	{"SetMoodNode", kContainedSetMoodNode, ARRAYSIZE(kContainedSetMoodNode)},
	{"StopLookAtNode", kContainedStopLookAtNode, ARRAYSIZE(kContainedStopLookAtNode)},
	{"TurnHeadNode", kContainedTurnHeadNode, ARRAYSIZE(kContainedTurnHeadNode)},
	{"WaitNode", kContainedWaitNode, ARRAYSIZE(kContainedWaitNode)},
	{"WalkToNode", kContainedWalkToNode, ARRAYSIZE(kContainedWalkToNode)},
	{"CleanupScript", kContainedCleanupScript, ARRAYSIZE(kContainedCleanupScript)},
	{"AutoScript", kContainedAutoScript, ARRAYSIZE(kContainedAutoScript)},
	{"BackgroundControl", kContainedBackgroundControl, ARRAYSIZE(kContainedBackgroundControl)},
	{"BarnFileMgr", kContainedBarnFileMgr, ARRAYSIZE(kContainedBarnFileMgr)},
	{"BinocsController", kContainedProductionBinocsController, ARRAYSIZE(kContainedProductionBinocsController)},
	{"BinocsLayer", kContainedProductionBinocsLayer, ARRAYSIZE(kContainedProductionBinocsLayer)},
	{"BridgeViewport", kContainedBridgeViewport, ARRAYSIZE(kContainedBridgeViewport)},
	{"BridgeScene", kContainedProductionBridgeScene, ARRAYSIZE(kContainedProductionBridgeScene)},
	{"Button", kContainedButton, ARRAYSIZE(kContainedButton)},
	{"ToggleButton", kContainedToggleButton, ARRAYSIZE(kContainedToggleButton)},
	{"HoldButton", kContainedHoldButton, ARRAYSIZE(kContainedHoldButton)},
	{"CallbackMgr", kContainedCallbackMgr, ARRAYSIZE(kContainedCallbackMgr)},
	{"CameraController", kContainedCameraController, ARRAYSIZE(kContainedCameraController)},
	{"CameraControllerPopper", kContainedCameraControllerPopper, ARRAYSIZE(kContainedCameraControllerPopper)},
	{"GlideController", kContainedProductionGlideController, ARRAYSIZE(kContainedProductionGlideController)},
	{"InspectGlideController", kContainedProductionInspectGlideController, ARRAYSIZE(kContainedProductionInspectGlideController)},
	{"UserCameraController", kContainedUserCameraController, ARRAYSIZE(kContainedUserCameraController)},
	{"UserSceneController", kContainedUserSceneController, ARRAYSIZE(kContainedUserSceneController)},
	{"Camera", kContainedProductionCamera, ARRAYSIZE(kContainedProductionCamera)},
	{"CameraAngle", kContainedProductionCameraAngle, ARRAYSIZE(kContainedProductionCameraAngle)},
	{"Caption", kContainedCaption, ARRAYSIZE(kContainedCaption)},
	{"CaptionMgr", kContainedCaptionMgr, ARRAYSIZE(kContainedCaptionMgr)},
	{"ChessScene", kContainedProductionChessScene, ARRAYSIZE(kContainedProductionChessScene)},
	{"CircleScene", kContainedProductionCircleScene, ARRAYSIZE(kContainedProductionCircleScene)},
	{"CloseUpLayer", kContainedProductionCloseUpLayer, ARRAYSIZE(kContainedProductionCloseUpLayer)},
	{"Collision", kContainedProductionCollision, ARRAYSIZE(kContainedProductionCollision)},
	{"StaticConfig", kContainedStaticConfig, ARRAYSIZE(kContainedStaticConfig)},
	{"ConfigFile", kContainedConfigFile, ARRAYSIZE(kContainedConfigFile)},
	{"MiniConsoleDisplay", kContainedMiniConsoleDisplay, ARRAYSIZE(kContainedMiniConsoleDisplay)},
	{"MiniConsoleCommand", kContainedMiniConsoleCommand, ARRAYSIZE(kContainedMiniConsoleCommand)},
	{"MiniConsole", kContainedMiniConsole, ARRAYSIZE(kContainedMiniConsole)},
	{"BasicConstrainer", kContainedBasicConstrainer, ARRAYSIZE(kContainedBasicConstrainer)},
	{"Control", kContainedControl, ARRAYSIZE(kContainedControl)},
	{"ColorControl", kContainedColorControl, ARRAYSIZE(kContainedColorControl)},
	{"SpriteControl", kContainedSpriteControl, ARRAYSIZE(kContainedSpriteControl)},
	{"TextControl", kContainedTextControl, ARRAYSIZE(kContainedTextControl)},
	{"FadingTextControl", kContainedFadingTextControl, ARRAYSIZE(kContainedFadingTextControl)},
	{"MouseTrap", kContainedMouseTrap, ARRAYSIZE(kContainedMouseTrap)},
	{"Conversation", kContainedConversation, ARRAYSIZE(kContainedConversation)},
	{"CoordinateDeviceScene", kContainedProductionCoordinateDeviceScene, ARRAYSIZE(kContainedProductionCoordinateDeviceScene)},
	{"CScript", kContainedCScript, ARRAYSIZE(kContainedCScript)},
	{"Cursor", kContainedCursor, ARRAYSIZE(kContainedCursor)},
	{"FakeControl", kContainedFakeControl, ARRAYSIZE(kContainedFakeControl)},
	{"LocalTimer", kContainedLocalTimer, ARRAYSIZE(kContainedLocalTimer)},
	{"CyclerControl", kContainedCyclerControl, ARRAYSIZE(kContainedCyclerControl)},
	{"DialogueLine", kContainedDialogueLine, ARRAYSIZE(kContainedDialogueLine)},
	{"DialogueSeq", kContainedDialogueSeq, ARRAYSIZE(kContainedDialogueSeq)},
	{"DialogueMgr", kContainedDialogueMgr, ARRAYSIZE(kContainedDialogueMgr)},
	{"PathFollower", kContainedPathFollower, ARRAYSIZE(kContainedPathFollower)},
	{"DrivingLayer", kContainedProductionDrivingLayer, ARRAYSIZE(kContainedProductionDrivingLayer)},
	{"SingleLineEditBox", kContainedSingleLineEditBox, ARRAYSIZE(kContainedSingleLineEditBox)},
	{"MultiLineEditBox", kContainedMultiLineEditBox, ARRAYSIZE(kContainedMultiLineEditBox)},
	{"EventHandler", kContainedEventHandler, ARRAYSIZE(kContainedEventHandler)},
	{"FileMgr", kContainedFileMgr, ARRAYSIZE(kContainedFileMgr)},
	{"FingerprintLayer", kContainedProductionFingerprintLayer, ARRAYSIZE(kContainedProductionFingerprintLayer)},
	{"GameEngine", kContainedGameEngine, ARRAYSIZE(kContainedGameEngine)},
	{"GameLayer", kContainedGameLayer, ARRAYSIZE(kContainedGameLayer)},
	{"ActionSkipper", kContainedActionSkipper, ARRAYSIZE(kContainedActionSkipper)},
	{"HandsOffControl", kContainedHandsOffControl, ARRAYSIZE(kContainedHandsOffControl)},
	{"GenericWaiter", kContainedGenericWaiter, ARRAYSIZE(kContainedGenericWaiter)},
	{"GenericWarper", kContainedGenericWarper, ARRAYSIZE(kContainedGenericWarper)},
	{"GenericActionWaiter", kContainedGenericActionWaiter, ARRAYSIZE(kContainedGenericActionWaiter)},
	{"LayerOpener", kContainedLayerOpener, ARRAYSIZE(kContainedLayerOpener)},
	{"LayerCloser", kContainedLayerCloser, ARRAYSIZE(kContainedLayerCloser)},
	{"GenericFSM", kContainedGenericFSM, ARRAYSIZE(kContainedGenericFSM)},
	{"GenericActionFSM", kContainedGenericActionFSM, ARRAYSIZE(kContainedGenericActionFSM)},
	{"GenericTimer", kContainedGenericTimer, ARRAYSIZE(kContainedGenericTimer)},
	{"Generics", kContainedGenerics, ARRAYSIZE(kContainedGenerics)},
	{"HeadTurn", kContainedHeadTurn, ARRAYSIZE(kContainedHeadTurn)},
	{"HolyScene", kContainedProductionHolyScene, ARRAYSIZE(kContainedProductionHolyScene)},
	{"HookControl", kContainedHookControl, ARRAYSIZE(kContainedHookControl)},
	{"StackedHookControl", kContainedStackedHookControl, ARRAYSIZE(kContainedStackedHookControl)},
	{"Inset", kContainedInset, ARRAYSIZE(kContainedInset)},
	{"PrivateBottomLayer", kContainedPrivateBottomLayer, ARRAYSIZE(kContainedPrivateBottomLayer)},
	{"PauseCookie", kContainedPauseCookie, ARRAYSIZE(kContainedPauseCookie)},
	{"UITranslator", kContainedUITranslator, ARRAYSIZE(kContainedUITranslator)},
	{"InventoryLayer", kContainedProductionInventoryLayer, ARRAYSIZE(kContainedProductionInventoryLayer)},
	{"LangolierScene", kContainedProductionLangolierScene, ARRAYSIZE(kContainedProductionLangolierScene)},
	{"LaserScene", kContainedProductionLaserScene, ARRAYSIZE(kContainedProductionLaserScene)},
	{"Layer", kContainedLayer, ARRAYSIZE(kContainedLayer)},
	{"ListBox", kContainedListBox, ARRAYSIZE(kContainedListBox)},
	{"TextBox", kContainedTextBox, ARRAYSIZE(kContainedTextBox)},
	{"TitleBar", kContainedTitleBar, ARRAYSIZE(kContainedTitleBar)},
	{"LoadSaveLayer", kContainedProductionLoadSaveLayer, ARRAYSIZE(kContainedProductionLoadSaveLayer)},
	{"LoadGameLayer", kContainedProductionLoadGameLayer, ARRAYSIZE(kContainedProductionLoadGameLayer)},
	{"SaveGameLayer", kContainedProductionSaveGameLayer, ARRAYSIZE(kContainedProductionSaveGameLayer)},
	{"SaveGameEditControl", kContainedSaveGameEditControl, ARRAYSIZE(kContainedSaveGameEditControl)},
	{"LSRLayer", kContainedProductionLSRLayer, ARRAYSIZE(kContainedProductionLSRLayer)},
	{"Menu", kContainedMenu, ARRAYSIZE(kContainedMenu)},
	{"PauseLayer", kContainedPauseLayer, ARRAYSIZE(kContainedPauseLayer)},
	{"ConfirmQuitLayer", kContainedProductionConfirmQuitLayer, ARRAYSIZE(kContainedProductionConfirmQuitLayer)},
	{"ModalMessageLayer", kContainedProductionModalMessageLayer, ARRAYSIZE(kContainedProductionModalMessageLayer)},
	{"TimeBlockLayer", kContainedProductionTimeBlockLayer, ARRAYSIZE(kContainedProductionTimeBlockLayer)},
	{"DeathLayer", kContainedProductionDeathLayer, ARRAYSIZE(kContainedProductionDeathLayer)},
	{"FinishedLayer", kContainedFinishedLayer, ARRAYSIZE(kContainedFinishedLayer)},
	{"ModelObject", kContainedModelObject, ARRAYSIZE(kContainedModelObject)},
	{"MovieControl", kContainedMovieControl, ARRAYSIZE(kContainedMovieControl)},
	{"MovieLayer", kContainedProductionMovieLayer, ARRAYSIZE(kContainedProductionMovieLayer)},
	{"Observer", kContainedObserver, ARRAYSIZE(kContainedObserver)},
	{"Subject", kContainedSubject, ARRAYSIZE(kContainedSubject)},
	{"ParentControl", kContainedParentControl, ARRAYSIZE(kContainedParentControl)},
	{"PathFileMgr", kContainedPathFileMgr, ARRAYSIZE(kContainedPathFileMgr)},
	{"Plate", kContainedPlate, ARRAYSIZE(kContainedPlate)},
	{"Position", kContainedProductionPosition, ARRAYSIZE(kContainedProductionPosition)},
	{"Thumbnail", kContainedProductionThumbnail, ARRAYSIZE(kContainedProductionThumbnail)},
	{"CameraBar", kContainedCameraBar, ARRAYSIZE(kContainedCameraBar)},
	{"SelectionDisplayBox", kContainedSelectionDisplayBox, ARRAYSIZE(kContainedSelectionDisplayBox)},
	{"SoundOptionsBar", kContainedSoundOptionsBar, ARRAYSIZE(kContainedSoundOptionsBar)},
	{"AdvancedGraphicsOptionsBar", kContainedAdvancedGraphicsOptionsBar, ARRAYSIZE(kContainedAdvancedGraphicsOptionsBar)},
	{"GraphicsOptionsBar", kContainedGraphicsOptionsBar, ARRAYSIZE(kContainedGraphicsOptionsBar)},
	{"GameOptionsBar", kContainedGameOptionsBar, ARRAYSIZE(kContainedGameOptionsBar)},
	{"AdvancedOptionsBar", kContainedAdvancedOptionsBar, ARRAYSIZE(kContainedAdvancedOptionsBar)},
	{"OptionsBar", kContainedOptionsBar, ARRAYSIZE(kContainedOptionsBar)},
	{"RCBar", kContainedRCBar, ARRAYSIZE(kContainedRCBar)},
	{"GameHelpText", kContainedGameHelpText, ARRAYSIZE(kContainedGameHelpText)},
	{"GameHelpLayer", kContainedProductionGameHelpLayer, ARRAYSIZE(kContainedProductionGameHelpLayer)},
	{"ConfigControlsLayer", kContainedProductionConfigControlsLayer, ARRAYSIZE(kContainedProductionConfigControlsLayer)},
	{"RCBarPopper", kContainedRCBarPopper, ARRAYSIZE(kContainedRCBarPopper)},
	{"ReportMgr", kContainedReportMgr, ARRAYSIZE(kContainedReportMgr)},
	{"Scene", kContainedProductionScene, ARRAYSIZE(kContainedProductionScene)},
	{"ScrollThumb", kContainedScrollThumb, ARRAYSIZE(kContainedScrollThumb)},
	{"ScrollBar", kContainedScrollBar, ARRAYSIZE(kContainedScrollBar)},
	{"AutoInputDialog", kContainedAutoInputDialog, ARRAYSIZE(kContainedAutoInputDialog)},
	{"ZoomWindow", kContainedZoomWindow, ARRAYSIZE(kContainedZoomWindow)},
	{"LanguageChooser", kContainedLanguageChooser, ARRAYSIZE(kContainedLanguageChooser)},
	{"AnalyseWindow", kContainedAnalyseWindow, ARRAYSIZE(kContainedAnalyseWindow)},
	{"AnagramWindow", kContainedAnagramWindow, ARRAYSIZE(kContainedAnagramWindow)},
	{"SidneyContentNodeImage", kContainedSidneyContentNodeImage, ARRAYSIZE(kContainedSidneyContentNodeImage)},
	{"SidneyContentNodeList", kContainedSidneyContentNodeList, ARRAYSIZE(kContainedSidneyContentNodeList)},
	{"SidneyContentNodeText", kContainedSidneyContentNodeText, ARRAYSIZE(kContainedSidneyContentNodeText)},
	{"SidneyContentNode", kContainedSidneyContentNode, ARRAYSIZE(kContainedSidneyContentNode)},
	{"SidneyContentNodeP", kContainedSidneyContentNodeP, ARRAYSIZE(kContainedSidneyContentNodeP)},
	{"SidneyEMailFile", kContainedSidneyEMailFile, ARRAYSIZE(kContainedSidneyEMailFile)},
	{"SidneyContentWindow", kContainedSidneyContentWindow, ARRAYSIZE(kContainedSidneyContentWindow)},
	{"SidneyEMailScreen", kContainedSidneyEMailScreen, ARRAYSIZE(kContainedSidneyEMailScreen)},
	{"EMailForm", kContainedEMailForm, ARRAYSIZE(kContainedEMailForm)},
	{"EMailInfo", kContainedEMailInfo, ARRAYSIZE(kContainedEMailInfo)},
	{"EMailText", kContainedEMailText, ARRAYSIZE(kContainedEMailText)},
	{"EMailButtons", kContainedEMailButtons, ARRAYSIZE(kContainedEMailButtons)},
	{"SolomonLayout", kContainedSolomonLayout, ARRAYSIZE(kContainedSolomonLayout)},
	{"HermeticalSymbols", kContainedHermeticalSymbols, ARRAYSIZE(kContainedHermeticalSymbols)},
	{"SidneyMainScreen", kContainedSidneyMainScreen, ARRAYSIZE(kContainedSidneyMainScreen)},
	{"SidneyMakeIDScreen", kContainedSidneyMakeIDScreen, ARRAYSIZE(kContainedSidneyMakeIDScreen)},
	{"IDMaker", kContainedIDMaker, ARRAYSIZE(kContainedIDMaker)},
	{"SidneyMapScreen", kContainedSidneyMapScreen, ARRAYSIZE(kContainedSidneyMapScreen)},
	{"SidneyMainMap", kContainedSidneyMainMap, ARRAYSIZE(kContainedSidneyMainMap)},
	{"SidneyScrollMap", kContainedSidneyScrollMap, ARRAYSIZE(kContainedSidneyScrollMap)},
	{"SidneyLine", kContainedSidneyLine, ARRAYSIZE(kContainedSidneyLine)},
	{"SidneyPoint", kContainedSidneyPoint, ARRAYSIZE(kContainedSidneyPoint)},
	{"SidneyCircle", kContainedSidneyCircle, ARRAYSIZE(kContainedSidneyCircle)},
	{"SidneyGrid", kContainedSidneyGrid, ARRAYSIZE(kContainedSidneyGrid)},
	{"SidneySquare", kContainedSidneySquare, ARRAYSIZE(kContainedSidneySquare)},
	{"SidneyHexagram", kContainedSidneyHexagram, ARRAYSIZE(kContainedSidneyHexagram)},
	{"SidneySerpent", kContainedSidneySerpent, ARRAYSIZE(kContainedSidneySerpent)},
	{"SidneyTheSite", kContainedSidneyTheSite, ARRAYSIZE(kContainedSidneyTheSite)},
	{"SidneyButton", kContainedSidneyButton, ARRAYSIZE(kContainedSidneyButton)},
	{"SidneyStickyButton", kContainedSidneyStickyButton, ARRAYSIZE(kContainedSidneyStickyButton)},
	{"SidneyMenu", kContainedSidneyMenu, ARRAYSIZE(kContainedSidneyMenu)},
	{"SidneyMenuName", kContainedSidneyMenuName, ARRAYSIZE(kContainedSidneyMenuName)},
	{"SidneyMessageBox", kContainedSidneyMessageBox, ARRAYSIZE(kContainedSidneyMessageBox)},
	{"SidneyListBoxData", kContainedSidneyListBoxData, ARRAYSIZE(kContainedSidneyListBoxData)},
	{"SidneyListBox", kContainedSidneyListBox, ARRAYSIZE(kContainedSidneyListBox)},
	{"SidneyTitleBar", kContainedSidneyTitleBar, ARRAYSIZE(kContainedSidneyTitleBar)},
	{"SidneyControl", kContainedSidneyControl, ARRAYSIZE(kContainedSidneyControl)},
	{"SidneyTextControl", kContainedSidneyTextControl, ARRAYSIZE(kContainedSidneyTextControl)},
	{"SidneyStatusMessage", kContainedSidneyStatusMessage, ARRAYSIZE(kContainedSidneyStatusMessage)},
	{"SidneyWindow", kContainedSidneyWindow, ARRAYSIZE(kContainedSidneyWindow)},
	{"SidneyMgr", kContainedProductionSidneyMgr, ARRAYSIZE(kContainedProductionSidneyMgr)},
	{"SidneyFingerprintFile", kContainedSidneyFingerprintFile, ARRAYSIZE(kContainedSidneyFingerprintFile)},
	{"SidneySearchScreen", kContainedProductionSidneySearchScreen, ARRAYSIZE(kContainedProductionSidneySearchScreen)},
	{"SidneySearchEditControl", kContainedSidneySearchEditControl, ARRAYSIZE(kContainedSidneySearchEditControl)},
	{"SearchWindow", kContainedProductionSearchWindow, ARRAYSIZE(kContainedProductionSearchWindow)},
	{"SidneySuspectsScreen", kContainedSidneySuspectsScreen, ARRAYSIZE(kContainedSidneySuspectsScreen)},
	{"LinkWindow", kContainedLinkWindow, ARRAYSIZE(kContainedLinkWindow)},
	{"MatchWindow", kContainedMatchWindow, ARRAYSIZE(kContainedMatchWindow)},
	{"SidneyTranslateScreen", kContainedSidneyTranslateScreen, ARRAYSIZE(kContainedSidneyTranslateScreen)},
	{"TranslateWindow", kContainedTranslateWindow, ARRAYSIZE(kContainedTranslateWindow)},
	{"ArcadiaYesNoBox", kContainedArcadiaYesNoBox, ARRAYSIZE(kContainedArcadiaYesNoBox)},
	{"ArcadiaInputBox", kContainedArcadiaInputBox, ARRAYSIZE(kContainedArcadiaInputBox)},
	{"ArcadiaEditControl", kContainedArcadiaEditControl, ARRAYSIZE(kContainedArcadiaEditControl)},
	{"SndTrack", kContainedSndTrack, ARRAYSIZE(kContainedSndTrack)},
	{"SoundTrackMgr", kContainedSoundTrackMgr, ARRAYSIZE(kContainedSoundTrackMgr)},
	{"StageCallback", kContainedStageCallback, ARRAYSIZE(kContainedStageCallback)},
	{"StageTimer", kContainedStageTimer, ARRAYSIZE(kContainedStageTimer)},
	{"StageMgr", kContainedStageMgr, ARRAYSIZE(kContainedStageMgr)},
	{"Timer", kContainedTimer, ARRAYSIZE(kContainedTimer)},
	{"TitleLayer", kContainedProductionTitleLayer, ARRAYSIZE(kContainedProductionTitleLayer)},
	{"ToolTip", kContainedToolTip, ARRAYSIZE(kContainedToolTip)},
	{"Trigger", kContainedTrigger, ARRAYSIZE(kContainedTrigger)},
	{"VerbChooser", kContainedVerbChooser, ARRAYSIZE(kContainedVerbChooser)},
	{"Viewport", kContainedViewport, ARRAYSIZE(kContainedViewport)},
	{"SpriteViewport", kContainedProductionSpriteViewport, ARRAYSIZE(kContainedProductionSpriteViewport)},
	{"GEngine", kContainedGEngine, ARRAYSIZE(kContainedGEngine)},
	{"GSimpleFileMgr", kContainedGSimpleFileMgr, ARRAYSIZE(kContainedGSimpleFileMgr)},
	{"GCacheCookie", kContainedGCacheCookie, ARRAYSIZE(kContainedGCacheCookie)},
	{"XSheepEngine", kContainedXSheepEngine, ARRAYSIZE(kContainedXSheepEngine)},
	{"XSheepMachine", kContainedXSheepMachine, ARRAYSIZE(kContainedXSheepMachine)},
	{"ZBasicReporter", kContainedZBasicReporter, ARRAYSIZE(kContainedZBasicReporter)},
};

static const ContainedTable kReleaseTables[] = {
	{"TopicPopupCallback", kContainedTopicPopupCallback, ARRAYSIZE(kContainedTopicPopupCallback)},
	{"ActionMgr", kContainedActionMgr, ARRAYSIZE(kContainedActionMgr)},
	{"Actor", kContainedActor, ARRAYSIZE(kContainedActor)},
	{"ActorFace", kContainedActorFace, ARRAYSIZE(kContainedActorFace)},
	{"ActorFidget", kContainedActorFidget, ARRAYSIZE(kContainedActorFidget)},
	{"ActorLookit", kContainedActorLookit, ARRAYSIZE(kContainedActorLookit)},
	{"ActorSchedule", kContainedActorSchedule, ARRAYSIZE(kContainedActorSchedule)},
	{"ActorWalker", kContainedActorWalker, ARRAYSIZE(kContainedActorWalker)},
	{"AngelScene", kContainedReleaseAngelScene, ARRAYSIZE(kContainedReleaseAngelScene)},
	{"AnimatedControl", kContainedAnimatedControl, ARRAYSIZE(kContainedAnimatedControl)},
	{"Animator", kContainedAnimator, ARRAYSIZE(kContainedAnimator)},
	{"AnimGasProp", kContainedAnimGasProp, ARRAYSIZE(kContainedAnimGasProp)},
	{"AnimProp", kContainedAnimProp, ARRAYSIZE(kContainedAnimProp)},
	{"StripSequence", kContainedStripSequence, ARRAYSIZE(kContainedStripSequence)},
	{"SeriesSequence", kContainedSeriesSequence, ARRAYSIZE(kContainedSeriesSequence)},
	{"AnimSequencer", kContainedAnimSequencer, ARRAYSIZE(kContainedAnimSequencer)},
	{"App", kContainedApp, ARRAYSIZE(kContainedApp)},
	{"AnimNode", kContainedAnimNode, ARRAYSIZE(kContainedAnimNode)},
	{"ChooseWalkNode", kContainedChooseWalkNode, ARRAYSIZE(kContainedChooseWalkNode)},
	{"ClearMoodNode", kContainedClearMoodNode, ARRAYSIZE(kContainedClearMoodNode)},
	{"DlgNode", kContainedDlgNode, ARRAYSIZE(kContainedDlgNode)},
	{"ExpressionNode", kContainedExpressionNode, ARRAYSIZE(kContainedExpressionNode)},
	{"GlanceNode", kContainedGlanceNode, ARRAYSIZE(kContainedGlanceNode)},
	{"GotoNode", kContainedGotoNode, ARRAYSIZE(kContainedGotoNode)},
	{"HdrNode", kContainedHdrNode, ARRAYSIZE(kContainedHdrNode)},
	{"IfNode", kContainedIfNode, ARRAYSIZE(kContainedIfNode)},
	{"LabelNode", kContainedLabelNode, ARRAYSIZE(kContainedLabelNode)},
	{"ListNode", kContainedListNode, ARRAYSIZE(kContainedListNode)},
	{"LocationNode", kContainedLocationNode, ARRAYSIZE(kContainedLocationNode)},
	{"LookAtNode", kContainedLookAtNode, ARRAYSIZE(kContainedLookAtNode)},
	{"LoopNode", kContainedLoopNode, ARRAYSIZE(kContainedLoopNode)},
	{"MathNode", kContainedMathNode, ARRAYSIZE(kContainedMathNode)},
	{"NewIdleNode", kContainedNewIdleNode, ARRAYSIZE(kContainedNewIdleNode)},
	{"OneOfNode", kContainedOneOfNode, ARRAYSIZE(kContainedOneOfNode)},
	{"ResetIPOSNode", kContainedResetIPOSNode, ARRAYSIZE(kContainedResetIPOSNode)},
	{"SetMoodNode", kContainedSetMoodNode, ARRAYSIZE(kContainedSetMoodNode)},
	{"StopLookAtNode", kContainedStopLookAtNode, ARRAYSIZE(kContainedStopLookAtNode)},
	{"TurnHeadNode", kContainedTurnHeadNode, ARRAYSIZE(kContainedTurnHeadNode)},
	{"WaitNode", kContainedWaitNode, ARRAYSIZE(kContainedWaitNode)},
	{"WalkToNode", kContainedWalkToNode, ARRAYSIZE(kContainedWalkToNode)},
	{"CleanupScript", kContainedCleanupScript, ARRAYSIZE(kContainedCleanupScript)},
	{"AutoScript", kContainedAutoScript, ARRAYSIZE(kContainedAutoScript)},
	{"BackgroundControl", kContainedBackgroundControl, ARRAYSIZE(kContainedBackgroundControl)},
	{"BarnFileMgr", kContainedBarnFileMgr, ARRAYSIZE(kContainedBarnFileMgr)},
	{"BinocsController", kContainedReleaseBinocsController, ARRAYSIZE(kContainedReleaseBinocsController)},
	{"BinocsLayer", kContainedReleaseBinocsLayer, ARRAYSIZE(kContainedReleaseBinocsLayer)},
	{"BridgeViewport", kContainedBridgeViewport, ARRAYSIZE(kContainedBridgeViewport)},
	{"BridgeScene", kContainedReleaseBridgeScene, ARRAYSIZE(kContainedReleaseBridgeScene)},
	{"Button", kContainedButton, ARRAYSIZE(kContainedButton)},
	{"ToggleButton", kContainedToggleButton, ARRAYSIZE(kContainedToggleButton)},
	{"HoldButton", kContainedHoldButton, ARRAYSIZE(kContainedHoldButton)},
	{"CallbackMgr", kContainedCallbackMgr, ARRAYSIZE(kContainedCallbackMgr)},
	{"CameraController", kContainedCameraController, ARRAYSIZE(kContainedCameraController)},
	{"CameraControllerPopper", kContainedCameraControllerPopper, ARRAYSIZE(kContainedCameraControllerPopper)},
	{"GlideController", kContainedReleaseGlideController, ARRAYSIZE(kContainedReleaseGlideController)},
	{"InspectGlideController", kContainedReleaseInspectGlideController, ARRAYSIZE(kContainedReleaseInspectGlideController)},
	{"UserCameraController", kContainedUserCameraController, ARRAYSIZE(kContainedUserCameraController)},
	{"UserSceneController", kContainedUserSceneController, ARRAYSIZE(kContainedUserSceneController)},
	{"Camera", kContainedReleaseCamera, ARRAYSIZE(kContainedReleaseCamera)},
	{"CameraAngle", kContainedReleaseCameraAngle, ARRAYSIZE(kContainedReleaseCameraAngle)},
	{"Caption", kContainedCaption, ARRAYSIZE(kContainedCaption)},
	{"CaptionMgr", kContainedCaptionMgr, ARRAYSIZE(kContainedCaptionMgr)},
	{"ChessScene", kContainedReleaseChessScene, ARRAYSIZE(kContainedReleaseChessScene)},
	{"CircleScene", kContainedReleaseCircleScene, ARRAYSIZE(kContainedReleaseCircleScene)},
	{"CloseUpLayer", kContainedReleaseCloseUpLayer, ARRAYSIZE(kContainedReleaseCloseUpLayer)},
	{"Collision", kContainedReleaseCollision, ARRAYSIZE(kContainedReleaseCollision)},
	{"StaticConfig", kContainedStaticConfig, ARRAYSIZE(kContainedStaticConfig)},
	{"ConfigFile", kContainedConfigFile, ARRAYSIZE(kContainedConfigFile)},
	{"ConsoleDisplay", kContainedReleaseConsoleDisplay, ARRAYSIZE(kContainedReleaseConsoleDisplay)},
	{"ConsoleCommand", kContainedReleaseConsoleCommand, ARRAYSIZE(kContainedReleaseConsoleCommand)},
	{"Console", kContainedReleaseConsole, ARRAYSIZE(kContainedReleaseConsole)},
	{"MiniConsoleDisplay", kContainedMiniConsoleDisplay, ARRAYSIZE(kContainedMiniConsoleDisplay)},
	{"MiniConsoleCommand", kContainedMiniConsoleCommand, ARRAYSIZE(kContainedMiniConsoleCommand)},
	{"MiniConsole", kContainedMiniConsole, ARRAYSIZE(kContainedMiniConsole)},
	{"BasicConstrainer", kContainedBasicConstrainer, ARRAYSIZE(kContainedBasicConstrainer)},
	{"Control", kContainedControl, ARRAYSIZE(kContainedControl)},
	{"ColorControl", kContainedColorControl, ARRAYSIZE(kContainedColorControl)},
	{"SpriteControl", kContainedSpriteControl, ARRAYSIZE(kContainedSpriteControl)},
	{"TextControl", kContainedTextControl, ARRAYSIZE(kContainedTextControl)},
	{"FadingTextControl", kContainedFadingTextControl, ARRAYSIZE(kContainedFadingTextControl)},
	{"MouseTrap", kContainedMouseTrap, ARRAYSIZE(kContainedMouseTrap)},
	{"Conversation", kContainedConversation, ARRAYSIZE(kContainedConversation)},
	{"CoordinateDeviceScene", kContainedReleaseCoordinateDeviceScene, ARRAYSIZE(kContainedReleaseCoordinateDeviceScene)},
	{"CScript", kContainedCScript, ARRAYSIZE(kContainedCScript)},
	{"Cursor", kContainedCursor, ARRAYSIZE(kContainedCursor)},
	{"FakeControl", kContainedFakeControl, ARRAYSIZE(kContainedFakeControl)},
	{"LocalTimer", kContainedLocalTimer, ARRAYSIZE(kContainedLocalTimer)},
	{"CyclerControl", kContainedCyclerControl, ARRAYSIZE(kContainedCyclerControl)},
	{"DebugMgr", kContainedReleaseDebugMgr, ARRAYSIZE(kContainedReleaseDebugMgr)},
	{"DevControl", kContainedReleaseDevControl, ARRAYSIZE(kContainedReleaseDevControl)},
	{"KillIndicator", kContainedReleaseKillIndicator, ARRAYSIZE(kContainedReleaseKillIndicator)},
	{"DevIndicator", kContainedReleaseDevIndicator, ARRAYSIZE(kContainedReleaseDevIndicator)},
	{"ViewportIndicator", kContainedReleaseViewportIndicator, ARRAYSIZE(kContainedReleaseViewportIndicator)},
	{"TextIndicator", kContainedReleaseTextIndicator, ARRAYSIZE(kContainedReleaseTextIndicator)},
	{"DialogueLine", kContainedDialogueLine, ARRAYSIZE(kContainedDialogueLine)},
	{"DialogueSeq", kContainedDialogueSeq, ARRAYSIZE(kContainedDialogueSeq)},
	{"DialogueMgr", kContainedDialogueMgr, ARRAYSIZE(kContainedDialogueMgr)},
	{"PathFollower", kContainedPathFollower, ARRAYSIZE(kContainedPathFollower)},
	{"DrivingLayer", kContainedReleaseDrivingLayer, ARRAYSIZE(kContainedReleaseDrivingLayer)},
	{"SingleLineEditBox", kContainedSingleLineEditBox, ARRAYSIZE(kContainedSingleLineEditBox)},
	{"MultiLineEditBox", kContainedMultiLineEditBox, ARRAYSIZE(kContainedMultiLineEditBox)},
	{"EventHandler", kContainedEventHandler, ARRAYSIZE(kContainedEventHandler)},
	{"FileMgr", kContainedFileMgr, ARRAYSIZE(kContainedFileMgr)},
	{"FingerprintLayer", kContainedReleaseFingerprintLayer, ARRAYSIZE(kContainedReleaseFingerprintLayer)},
	{"GameEngine", kContainedGameEngine, ARRAYSIZE(kContainedGameEngine)},
	{"GameLayer", kContainedGameLayer, ARRAYSIZE(kContainedGameLayer)},
	{"ActionSkipper", kContainedActionSkipper, ARRAYSIZE(kContainedActionSkipper)},
	{"HandsOffControl", kContainedHandsOffControl, ARRAYSIZE(kContainedHandsOffControl)},
	{"GenericWaiter", kContainedGenericWaiter, ARRAYSIZE(kContainedGenericWaiter)},
	{"GenericWarper", kContainedGenericWarper, ARRAYSIZE(kContainedGenericWarper)},
	{"GenericActionWaiter", kContainedGenericActionWaiter, ARRAYSIZE(kContainedGenericActionWaiter)},
	{"LayerOpener", kContainedLayerOpener, ARRAYSIZE(kContainedLayerOpener)},
	{"LayerCloser", kContainedLayerCloser, ARRAYSIZE(kContainedLayerCloser)},
	{"GenericFSM", kContainedGenericFSM, ARRAYSIZE(kContainedGenericFSM)},
	{"GenericActionFSM", kContainedGenericActionFSM, ARRAYSIZE(kContainedGenericActionFSM)},
	{"GenericTimer", kContainedGenericTimer, ARRAYSIZE(kContainedGenericTimer)},
	{"Generics", kContainedGenerics, ARRAYSIZE(kContainedGenerics)},
	{"GizmoBase", kContainedReleaseGizmoBase, ARRAYSIZE(kContainedReleaseGizmoBase)},
	{"KillGizmo", kContainedReleaseKillGizmo, ARRAYSIZE(kContainedReleaseKillGizmo)},
	{"Gizmo", kContainedReleaseGizmo, ARRAYSIZE(kContainedReleaseGizmo)},
	{"PositionGizmo", kContainedReleasePositionGizmo, ARRAYSIZE(kContainedReleasePositionGizmo)},
	{"CameraAngleGizmo", kContainedReleaseCameraAngleGizmo, ARRAYSIZE(kContainedReleaseCameraAngleGizmo)},
	{"WalkerBoundaryGizmo", kContainedReleaseWalkerBoundaryGizmo, ARRAYSIZE(kContainedReleaseWalkerBoundaryGizmo)},
	{"GlobalLightGizmo", kContainedReleaseGlobalLightGizmo, ARRAYSIZE(kContainedReleaseGlobalLightGizmo)},
	{"HeadTurn", kContainedHeadTurn, ARRAYSIZE(kContainedHeadTurn)},
	{"HolyScene", kContainedReleaseHolyScene, ARRAYSIZE(kContainedReleaseHolyScene)},
	{"HookControl", kContainedHookControl, ARRAYSIZE(kContainedHookControl)},
	{"StackedHookControl", kContainedStackedHookControl, ARRAYSIZE(kContainedStackedHookControl)},
	{"Inset", kContainedInset, ARRAYSIZE(kContainedInset)},
	{"PrivateBottomLayer", kContainedPrivateBottomLayer, ARRAYSIZE(kContainedPrivateBottomLayer)},
	{"PauseCookie", kContainedPauseCookie, ARRAYSIZE(kContainedPauseCookie)},
	{"UITranslator", kContainedUITranslator, ARRAYSIZE(kContainedUITranslator)},
	{"InventoryLayer", kContainedReleaseInventoryLayer, ARRAYSIZE(kContainedReleaseInventoryLayer)},
	{"LangolierScene", kContainedReleaseLangolierScene, ARRAYSIZE(kContainedReleaseLangolierScene)},
	{"LaserScene", kContainedReleaseLaserScene, ARRAYSIZE(kContainedReleaseLaserScene)},
	{"Layer", kContainedLayer, ARRAYSIZE(kContainedLayer)},
	{"ListBox", kContainedListBox, ARRAYSIZE(kContainedListBox)},
	{"TextBox", kContainedTextBox, ARRAYSIZE(kContainedTextBox)},
	{"TitleBar", kContainedTitleBar, ARRAYSIZE(kContainedTitleBar)},
	{"LoadSaveLayer", kContainedReleaseLoadSaveLayer, ARRAYSIZE(kContainedReleaseLoadSaveLayer)},
	{"LoadGameLayer", kContainedReleaseLoadGameLayer, ARRAYSIZE(kContainedReleaseLoadGameLayer)},
	{"SaveGameLayer", kContainedReleaseSaveGameLayer, ARRAYSIZE(kContainedReleaseSaveGameLayer)},
	{"SaveGameEditControl", kContainedSaveGameEditControl, ARRAYSIZE(kContainedSaveGameEditControl)},
	{"LSRLayer", kContainedReleaseLSRLayer, ARRAYSIZE(kContainedReleaseLSRLayer)},
	{"Menu", kContainedMenu, ARRAYSIZE(kContainedMenu)},
	{"PauseLayer", kContainedPauseLayer, ARRAYSIZE(kContainedPauseLayer)},
	{"ConfirmQuitLayer", kContainedReleaseConfirmQuitLayer, ARRAYSIZE(kContainedReleaseConfirmQuitLayer)},
	{"ModalMessageLayer", kContainedReleaseModalMessageLayer, ARRAYSIZE(kContainedReleaseModalMessageLayer)},
	{"TimeBlockLayer", kContainedReleaseTimeBlockLayer, ARRAYSIZE(kContainedReleaseTimeBlockLayer)},
	{"DeathLayer", kContainedReleaseDeathLayer, ARRAYSIZE(kContainedReleaseDeathLayer)},
	{"FinishedLayer", kContainedFinishedLayer, ARRAYSIZE(kContainedFinishedLayer)},
	{"ModelObject", kContainedModelObject, ARRAYSIZE(kContainedModelObject)},
	{"MovieControl", kContainedMovieControl, ARRAYSIZE(kContainedMovieControl)},
	{"MovieLayer", kContainedReleaseMovieLayer, ARRAYSIZE(kContainedReleaseMovieLayer)},
	{"Observer", kContainedObserver, ARRAYSIZE(kContainedObserver)},
	{"Subject", kContainedSubject, ARRAYSIZE(kContainedSubject)},
	{"ParentControl", kContainedParentControl, ARRAYSIZE(kContainedParentControl)},
	{"PathFileMgr", kContainedPathFileMgr, ARRAYSIZE(kContainedPathFileMgr)},
	{"Plate", kContainedPlate, ARRAYSIZE(kContainedPlate)},
	{"Position", kContainedReleasePosition, ARRAYSIZE(kContainedReleasePosition)},
	{"PrimitiveMgr", kContainedReleasePrimitiveMgr, ARRAYSIZE(kContainedReleasePrimitiveMgr)},
	{"Thumbnail", kContainedReleaseThumbnail, ARRAYSIZE(kContainedReleaseThumbnail)},
	{"CameraBar", kContainedCameraBar, ARRAYSIZE(kContainedCameraBar)},
	{"SelectionDisplayBox", kContainedSelectionDisplayBox, ARRAYSIZE(kContainedSelectionDisplayBox)},
	{"SoundOptionsBar", kContainedSoundOptionsBar, ARRAYSIZE(kContainedSoundOptionsBar)},
	{"AdvancedGraphicsOptionsBar", kContainedAdvancedGraphicsOptionsBar, ARRAYSIZE(kContainedAdvancedGraphicsOptionsBar)},
	{"GraphicsOptionsBar", kContainedGraphicsOptionsBar, ARRAYSIZE(kContainedGraphicsOptionsBar)},
	{"GameOptionsBar", kContainedGameOptionsBar, ARRAYSIZE(kContainedGameOptionsBar)},
	{"AdvancedOptionsBar", kContainedAdvancedOptionsBar, ARRAYSIZE(kContainedAdvancedOptionsBar)},
	{"OptionsBar", kContainedOptionsBar, ARRAYSIZE(kContainedOptionsBar)},
	{"RCBar", kContainedRCBar, ARRAYSIZE(kContainedRCBar)},
	{"GameHelpText", kContainedGameHelpText, ARRAYSIZE(kContainedGameHelpText)},
	{"GameHelpLayer", kContainedReleaseGameHelpLayer, ARRAYSIZE(kContainedReleaseGameHelpLayer)},
	{"ConfigControlsLayer", kContainedReleaseConfigControlsLayer, ARRAYSIZE(kContainedReleaseConfigControlsLayer)},
	{"RCBarPopper", kContainedRCBarPopper, ARRAYSIZE(kContainedRCBarPopper)},
	{"ReportIndicator", kContainedReleaseReportIndicator, ARRAYSIZE(kContainedReleaseReportIndicator)},
	{"ReportGraph", kContainedReleaseReportGraph, ARRAYSIZE(kContainedReleaseReportGraph)},
	{"FrameDelayGraph", kContainedReleaseFrameDelayGraph, ARRAYSIZE(kContainedReleaseFrameDelayGraph)},
	{"PageFaultGraph", kContainedReleasePageFaultGraph, ARRAYSIZE(kContainedReleasePageFaultGraph)},
	{"ReportMgr", kContainedReportMgr, ARRAYSIZE(kContainedReportMgr)},
	{"Scene", kContainedReleaseScene, ARRAYSIZE(kContainedReleaseScene)},
	{"ScrollThumb", kContainedScrollThumb, ARRAYSIZE(kContainedScrollThumb)},
	{"ScrollBar", kContainedScrollBar, ARRAYSIZE(kContainedScrollBar)},
	{"AutoInputDialog", kContainedAutoInputDialog, ARRAYSIZE(kContainedAutoInputDialog)},
	{"ZoomWindow", kContainedZoomWindow, ARRAYSIZE(kContainedZoomWindow)},
	{"LanguageChooser", kContainedLanguageChooser, ARRAYSIZE(kContainedLanguageChooser)},
	{"AnalyseWindow", kContainedAnalyseWindow, ARRAYSIZE(kContainedAnalyseWindow)},
	{"AnagramWindow", kContainedAnagramWindow, ARRAYSIZE(kContainedAnagramWindow)},
	{"SidneyContentNodeImage", kContainedSidneyContentNodeImage, ARRAYSIZE(kContainedSidneyContentNodeImage)},
	{"SidneyContentNodeList", kContainedSidneyContentNodeList, ARRAYSIZE(kContainedSidneyContentNodeList)},
	{"SidneyContentNodeText", kContainedSidneyContentNodeText, ARRAYSIZE(kContainedSidneyContentNodeText)},
	{"SidneyContentNode", kContainedSidneyContentNode, ARRAYSIZE(kContainedSidneyContentNode)},
	{"SidneyContentNodeP", kContainedSidneyContentNodeP, ARRAYSIZE(kContainedSidneyContentNodeP)},
	{"SidneyEMailFile", kContainedSidneyEMailFile, ARRAYSIZE(kContainedSidneyEMailFile)},
	{"SidneyContentWindow", kContainedSidneyContentWindow, ARRAYSIZE(kContainedSidneyContentWindow)},
	{"SidneyEMailScreen", kContainedSidneyEMailScreen, ARRAYSIZE(kContainedSidneyEMailScreen)},
	{"EMailForm", kContainedEMailForm, ARRAYSIZE(kContainedEMailForm)},
	{"EMailInfo", kContainedEMailInfo, ARRAYSIZE(kContainedEMailInfo)},
	{"EMailText", kContainedEMailText, ARRAYSIZE(kContainedEMailText)},
	{"EMailButtons", kContainedEMailButtons, ARRAYSIZE(kContainedEMailButtons)},
	{"SolomonLayout", kContainedSolomonLayout, ARRAYSIZE(kContainedSolomonLayout)},
	{"HermeticalSymbols", kContainedHermeticalSymbols, ARRAYSIZE(kContainedHermeticalSymbols)},
	{"SidneyMainScreen", kContainedSidneyMainScreen, ARRAYSIZE(kContainedSidneyMainScreen)},
	{"SidneyMakeIDScreen", kContainedSidneyMakeIDScreen, ARRAYSIZE(kContainedSidneyMakeIDScreen)},
	{"IDMaker", kContainedIDMaker, ARRAYSIZE(kContainedIDMaker)},
	{"SidneyMapScreen", kContainedSidneyMapScreen, ARRAYSIZE(kContainedSidneyMapScreen)},
	{"SidneyMainMap", kContainedSidneyMainMap, ARRAYSIZE(kContainedSidneyMainMap)},
	{"SidneyScrollMap", kContainedSidneyScrollMap, ARRAYSIZE(kContainedSidneyScrollMap)},
	{"SidneyLine", kContainedSidneyLine, ARRAYSIZE(kContainedSidneyLine)},
	{"SidneyPoint", kContainedSidneyPoint, ARRAYSIZE(kContainedSidneyPoint)},
	{"SidneyCircle", kContainedSidneyCircle, ARRAYSIZE(kContainedSidneyCircle)},
	{"SidneyGrid", kContainedSidneyGrid, ARRAYSIZE(kContainedSidneyGrid)},
	{"SidneySquare", kContainedSidneySquare, ARRAYSIZE(kContainedSidneySquare)},
	{"SidneyHexagram", kContainedSidneyHexagram, ARRAYSIZE(kContainedSidneyHexagram)},
	{"SidneySerpent", kContainedSidneySerpent, ARRAYSIZE(kContainedSidneySerpent)},
	{"SidneyTheSite", kContainedSidneyTheSite, ARRAYSIZE(kContainedSidneyTheSite)},
	{"SidneyButton", kContainedSidneyButton, ARRAYSIZE(kContainedSidneyButton)},
	{"SidneyStickyButton", kContainedSidneyStickyButton, ARRAYSIZE(kContainedSidneyStickyButton)},
	{"SidneyMenu", kContainedSidneyMenu, ARRAYSIZE(kContainedSidneyMenu)},
	{"SidneyMenuName", kContainedSidneyMenuName, ARRAYSIZE(kContainedSidneyMenuName)},
	{"SidneyMessageBox", kContainedSidneyMessageBox, ARRAYSIZE(kContainedSidneyMessageBox)},
	{"SidneyListBoxData", kContainedSidneyListBoxData, ARRAYSIZE(kContainedSidneyListBoxData)},
	{"SidneyListBox", kContainedSidneyListBox, ARRAYSIZE(kContainedSidneyListBox)},
	{"SidneyTitleBar", kContainedSidneyTitleBar, ARRAYSIZE(kContainedSidneyTitleBar)},
	{"SidneyControl", kContainedSidneyControl, ARRAYSIZE(kContainedSidneyControl)},
	{"SidneyTextControl", kContainedSidneyTextControl, ARRAYSIZE(kContainedSidneyTextControl)},
	{"SidneyStatusMessage", kContainedSidneyStatusMessage, ARRAYSIZE(kContainedSidneyStatusMessage)},
	{"SidneyWindow", kContainedSidneyWindow, ARRAYSIZE(kContainedSidneyWindow)},
	{"SidneyMgr", kContainedReleaseSidneyMgr, ARRAYSIZE(kContainedReleaseSidneyMgr)},
	{"SidneyFingerprintFile", kContainedSidneyFingerprintFile, ARRAYSIZE(kContainedSidneyFingerprintFile)},
	{"SidneySearchScreen", kContainedReleaseSidneySearchScreen, ARRAYSIZE(kContainedReleaseSidneySearchScreen)},
	{"SidneySearchEditControl", kContainedSidneySearchEditControl, ARRAYSIZE(kContainedSidneySearchEditControl)},
	{"SearchWindow", kContainedReleaseSearchWindow, ARRAYSIZE(kContainedReleaseSearchWindow)},
	{"SidneySuspectsScreen", kContainedSidneySuspectsScreen, ARRAYSIZE(kContainedSidneySuspectsScreen)},
	{"LinkWindow", kContainedLinkWindow, ARRAYSIZE(kContainedLinkWindow)},
	{"MatchWindow", kContainedMatchWindow, ARRAYSIZE(kContainedMatchWindow)},
	{"SidneyTranslateScreen", kContainedSidneyTranslateScreen, ARRAYSIZE(kContainedSidneyTranslateScreen)},
	{"TranslateWindow", kContainedTranslateWindow, ARRAYSIZE(kContainedTranslateWindow)},
	{"ArcadiaYesNoBox", kContainedArcadiaYesNoBox, ARRAYSIZE(kContainedArcadiaYesNoBox)},
	{"ArcadiaInputBox", kContainedArcadiaInputBox, ARRAYSIZE(kContainedArcadiaInputBox)},
	{"ArcadiaEditControl", kContainedArcadiaEditControl, ARRAYSIZE(kContainedArcadiaEditControl)},
	{"SndTrack", kContainedSndTrack, ARRAYSIZE(kContainedSndTrack)},
	{"SoundTrackMgr", kContainedSoundTrackMgr, ARRAYSIZE(kContainedSoundTrackMgr)},
	{"StageCallback", kContainedStageCallback, ARRAYSIZE(kContainedStageCallback)},
	{"StageTimer", kContainedStageTimer, ARRAYSIZE(kContainedStageTimer)},
	{"StageMgr", kContainedStageMgr, ARRAYSIZE(kContainedStageMgr)},
	{"Timer", kContainedTimer, ARRAYSIZE(kContainedTimer)},
	{"TitleLayer", kContainedReleaseTitleLayer, ARRAYSIZE(kContainedReleaseTitleLayer)},
	{"ToolTip", kContainedToolTip, ARRAYSIZE(kContainedToolTip)},
	{"Trigger", kContainedTrigger, ARRAYSIZE(kContainedTrigger)},
	{"VerbChooser", kContainedVerbChooser, ARRAYSIZE(kContainedVerbChooser)},
	{"Viewport", kContainedViewport, ARRAYSIZE(kContainedViewport)},
	{"SpriteViewport", kContainedReleaseSpriteViewport, ARRAYSIZE(kContainedReleaseSpriteViewport)},
	{"GEngine", kContainedGEngine, ARRAYSIZE(kContainedGEngine)},
	{"GSimpleFileMgr", kContainedGSimpleFileMgr, ARRAYSIZE(kContainedGSimpleFileMgr)},
	{"GCacheCookie", kContainedGCacheCookie, ARRAYSIZE(kContainedGCacheCookie)},
	{"XSheepEngine", kContainedXSheepEngine, ARRAYSIZE(kContainedXSheepEngine)},
	{"XSheepMachine", kContainedXSheepMachine, ARRAYSIZE(kContainedXSheepMachine)},
	{"ZBasicReporter", kContainedZBasicReporter, ARRAYSIZE(kContainedZBasicReporter)},
};

void ClassInfo::registerProductionSizes() {
	struct ProductionSize {
		const char *className;
		int32 size;
	};

	static const ProductionSize sizes[] = {
		{"ActionMgr", 160}, {"ActorWalker", 888}, {"AngelScene", 244}, {"App", 104}, {"BarnFileMgr", 164}, {"BinocsController", 1688},
		{"BinocsLayer", 420}, {"BridgeScene", 356}, {"GlideController", 424}, {"InspectGlideController", 428}, {"Camera", 552},
		{"CameraAngle", 36}, {"ChessScene", 636}, {"CircleScene", 528}, {"CloseUpLayer", 548}, {"Collision", 116},
		{"CoordinateDeviceScene", 944}, {"DrivingLayer", 780}, {"FingerprintLayer", 1736}, {"FlagMgr", 7156}, {"GameEngine", 1368},
		{"GameLayer", 308}, {"HolyScene", 220}, {"PrivateBottomLayer", 304}, {"InventoryLayer", 628}, {"LangolierScene", 208},
		{"LaserScene", 568}, {"Layer", 304}, {"LoadSaveLayer", 828}, {"LoadGameLayer", 832}, {"SaveGameLayer", 992},
		{"LSRLayer", 656}, {"PauseLayer", 308}, {"ConfirmQuitLayer", 788}, {"ModalMessageLayer", 412}, {"TimeBlockLayer", 980},
		{"DeathLayer", 784}, {"FinishedLayer", 304}, {"MovieLayer", 364}, {"Position", 36}, {"Thumbnail", 120},
		{"GameHelpLayer", 992}, {"ConfigControlsLayer", 600}, {"ReportMgr", 216}, {"Scene", 208}, {"SidneyMgr", 1832},
		{"SidneySearchScreen", 3368}, {"SearchWindow", 2032}, {"TitleLayer", 372}, {"ToolTipSpec", 20}, {"ToolTip", 432},
		{"SpriteViewport", 112}, {"XSheepEngine", 124}
	};

	for (int32 i = 0; i < (int32)ARRAYSIZE(sizes); i++) {
		ClassInfo *info = findByName(sizes[i].className);

		if (!info) {
			if (!g_engine->isDemo())
				warning("ClassInfo::registerProductionSizes(): class '%s' is not registered", sizes[i].className);

			continue;
		}

		info->setInstanceSize(sizes[i].size);
	}
}

static const ContainedRecord kContainedChineseActorWalker[] = {
	{"GNotifyTarget", 0}, {"PathWalker", 376},
};

void ClassInfo::registerChineseEdition() {
	ClassInfo *info = findByName("FlagMgr");

	if (info)
		info->setVersion(4);

	info = findByName("ConfigFile");

	if (info)
		info->setVersion(1);

	info = findByName("IDMaker");

	if (info)
		info->setVersion(1);

	info = findByName("ActorWalker");

	if (info) {
		info->setInstanceSize(info->getInstanceSize() - 32);
		info->setContainedRecords(kContainedChineseActorWalker, ARRAYSIZE(kContainedChineseActorWalker));
	}
}

void ClassInfo::registerContainedRecords(bool developerMode) {
	const ContainedTable *tables = developerMode ? kReleaseTables : kProductionTables;
	int32 tableCount = developerMode ? ARRAYSIZE(kReleaseTables) : ARRAYSIZE(kProductionTables);

	for (int32 i = 0; i < tableCount; i++) {
		ClassInfo *info = findByName(tables[i].className);

		if (!info) {
			if (!g_engine->isDemo())
				warning("ClassInfo::registerContainedRecords(): class '%s' is not registered", tables[i].className);

			continue;
		}

		info->setContainedRecords(tables[i].records, tables[i].count);
	}
}

} // End of namespace Gk3
