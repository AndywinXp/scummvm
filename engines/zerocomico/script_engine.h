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

#ifndef ZEROCOMICO_SCRIPT_ENGINE_H
#define ZEROCOMICO_SCRIPT_ENGINE_H

#include "common/scummsys.h"

namespace ZeroComico {

class AnimSet;
class Character;
class Entity;
class Film;
class GameImage;
class GameObject;
class Layer;
class Room;
class ScriptArray;
class ScriptCode;
class ScriptCommand;
class ScriptInstruction;
class ScriptVariable;
class Sound;
class TextStream;
class World;
class ZeroComicoEngine;

typedef ScriptInstruction *(*ScriptHandler)(ScriptCode *script, ScriptInstruction *instr);

class NamedNode {
public:
	char _name[32];
	void *_payload;
	NamedNode *_prev;
	NamedNode *_next;

	NamedNode();
	virtual ~NamedNode() {}
	void setName(const char *source);
	static const char *namePrefix(const char *name);
	static char *nameAfterPrefix(char *name);
};

class NamedList {
public:
	int32 _count;
	NamedNode *_first;
	NamedNode *_last;

	NamedList();
	void clear();
	NamedNode *find(const char *name);
	void *append(NamedNode *node, const char *name);
	void remove(NamedNode *node);
	NamedNode *getWrapped(int index);
	void *addEntry(const char *name, void *payload);
};

union ScriptSlot {
	void *pointer;
	int32 integer;
	float number;
};

class ScriptInstructionArg {
public:
	ScriptSlot _primary;
	ScriptSlot _secondary;

	float getNumber() const;
	void setNumber(float value) const;
	ScriptVariable *getVariable() const;

	char *getString() const {
		return static_cast<char *>(_primary.pointer);
	}

	Character *getCharacter() const {
		return static_cast<Character *>(_primary.pointer);
	}

	Entity *getEntity() const {
		return static_cast<Entity *>(_primary.pointer);
	}

	Room *getRoom() const {
		return static_cast<Room *>(_primary.pointer);
	}

	GameObject *getObject() const {
		return static_cast<GameObject *>(_primary.pointer);
	}

	Sound *getSample() const {
		return static_cast<Sound *>(_primary.pointer);
	}

	ScriptInstruction *getLabel() const {
		return static_cast<ScriptInstruction *>(_primary.pointer);
	}

	ScriptArray *getArray() const {
		return static_cast<ScriptArray *>(_primary.pointer);
	}

	uint8 *getKey() const {
		return static_cast<uint8 *>(_primary.pointer);
	}

	int32 getInteger() const {
		return _primary.integer;
	}

	float getFloat() const {
		return _primary.number;
	}
};

class ScriptInstruction {
public:
	ScriptCommand *_command;
	Character *_character;
	World *_world;
	ScriptCode *_script;
	ScriptInstructionArg _args[8];
	ScriptInstruction *_prev;
	ScriptInstruction *_next;

	ScriptInstruction();
	~ScriptInstruction();
	void freeStringArgs();
	static void takeStringArg(ScriptInstruction *instr, int index, char *destination, uint32 destinationSize);
};

class ScriptCode {
public:
	enum {
		kWaitIdle = -2000
	};

	ZeroComicoEngine *_engine;
	ScriptInstruction *_first;
	ScriptInstruction *_last;
	ScriptInstruction *_current;
	Entity *_lastEntity;
	Character *_dialogCharacter;
	Film *_film;
	int _waitCounter;
	char *_sourceText;
	int _compileId;
	int _type;

	ScriptCode();
	~ScriptCode();
	void setType(int newType);
	void clear();
	void appendInstruction(ScriptInstruction *instr);
	int compile(TextStream *stream, World *world, Character *character, const char *endToken, int newType);
	int run();
};

class ScriptCommand {
public:
	ZeroComicoEngine *_engine;
	int _blockFlag;
	const char *_name;
	const char *_signature;
	const char *_extraText;
	ScriptCommand *_next;
	ScriptHandler _handler;

	ScriptCommand();
	ScriptCommand(const char *name, const char *signature, ScriptHandler handler, int blockFlag, const char *extraText);
	static int compareByName(const void *firstEntry, const void *secondEntry);
	int compileArguments(TextStream *stream, World *world, Character *character, ScriptInstruction *instr, ScriptCode *script);
	int resolveArguments(World *world, Character *character, ScriptInstruction *instr, ScriptCode *script);
	static void registerSayText(ScriptInstruction *instr, char *characterName, char *text);
};

class ScriptVariable : public NamedNode {
public:
	float _value;

	ScriptVariable();
	void set(const char *source, float newValue);
};

class ScriptArray : public NamedNode {
public:
	int32 _count;
	ScriptVariable *_elements;

	ScriptArray(const char *source, int32 elementCount);
	~ScriptArray() override;
};

class GenericArray : public NamedNode {
public:
	enum {
		kMaxValues = 2048
	};

	int32 _count;
	int32 _values[kMaxValues];

	GenericArray(const char *source);
};

class ScriptEngine {
public:
	enum {
		kMaxCommands = 1024,
		kMaxCompileIds = 1024,
		kMaxThreads = 64,
		kNamePrefixBufferSize = 160,
		kEmptySlotTextSize = 11,
		kMenuSlideTextSize = 136
	};

	ZeroComicoEngine *_engine;
	ScriptCommand *_commandListHead;
	ScriptCommand *_commandTable[kMaxCommands];
	int32 _commandCount;
	int _commandsSorted;
	int _compileId;
	ScriptCode *_compileIdTable[kMaxCompileIds];
	char *_scriptTextBuffer;
	int32 _scriptTextBufferSize;
	ScriptInstruction *_normalThreads[kMaxThreads];
	ScriptInstruction *_renderThreads[kMaxThreads];
	ScriptInstruction *_triggerThreads[kMaxThreads];
	NamedList _pendingScriptList;
	ScriptVariable _globalVariable1;
	ScriptVariable _globalVariable2;
	int _compileStateA;
	int _compileStateB;
	AnimSet *_lastResolvedAnimSet;
	char _namePrefixBuffer[kNamePrefixBufferSize];

	int _condition;
	int _prevCondition;
	int _conditionMode;
	GameObject *_takeObjectFirst;
	GameObject *_takeObjectSecond;
	int _takeState;
	int _chplaceCutStarted;
	int _savedCameraMode;
	int _portalsEnabledBeforeOff;
	int _portalsEnabledReserved;
	int _executReserved;
	Layer *_mapCursorOverlay;
	float _mapCursorOriginOffsetX;
	float _mapCursorOriginOffsetY;
	GameImage *_fixedImageObject;
	float _menuX;
	float _menuY;
	float _menuLineStep;
	int _menuTextColor;
	int _menuNormalColor;
	int _menuSelectedColor;
	char _menuSlideEmptyText[kMenuSlideTextSize];
	char _emptySlotText[kEmptySlotTextSize];
	Layer *_snapshotOverlayLayer;
	Layer *_screenOverlayLayer;
	Layer *_slotTextureLayer;
	Layer *_noSaveOverlayLayer;
	Layer *_optionsOverlayLayer;
	int _playCdFilmFrameDrawn;

	ScriptEngine(ZeroComicoEngine *engine);
	~ScriptEngine();
	void registerCommands();
	int loadScriptFiles(char **names, char *extension);
	int resolvePendingScripts(World *world);
	ScriptInstruction *forkThread(ScriptInstruction *instr, ScriptInstruction **threads, ScriptInstruction *endInstr);
	int runThreads(ScriptInstruction **threads);
	int runRenderThreads();
	int runNormalThreads();
	int runTriggerThreads();
};

class ScriptCommands {
public:
	static ScriptInstruction *skipBlock(ScriptInstruction *instr);
	static bool bindMenuLayers(ScriptCode *script);

	static void registerCmdTest();
	static ScriptInstruction *cmdTest(ScriptCode *script, ScriptInstruction *instr);
	static void combineCondition(ScriptCode *script);
	static void registerCmdTestEq();
	static ScriptInstruction *cmdTestEq(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdTestNotEq();
	static ScriptInstruction *cmdTestNotEq(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdTestLess();
	static ScriptInstruction *cmdTestLess(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdTestGreater();
	static ScriptInstruction *cmdTestGreater(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdAnd();
	static ScriptInstruction *cmdAnd(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOr();
	static ScriptInstruction *cmdOr(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfTest();
	static ScriptInstruction *cmdIfTest(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdGetMouse();
	static ScriptInstruction *cmdGetMouse(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSelMouse();
	static ScriptInstruction *cmdSelMouse(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayOpenCut();
	static ScriptInstruction *cmdPlayOpenCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetOpenCut();
	static ScriptInstruction *cmdSetOpenCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayCut();
	static ScriptInstruction *cmdPlayCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayOpenCutS();
	static ScriptInstruction *cmdPlayOpenCutS(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayCutS();
	static ScriptInstruction *cmdPlayCutS(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdLoopCut();
	static ScriptInstruction *cmdLoopCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHideCut();
	static ScriptInstruction *cmdHideCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPauseCut();
	static ScriptInstruction *cmdPauseCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUnhideCut();
	static ScriptInstruction *cmdUnhideCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitCut();
	static ScriptInstruction *cmdWaitCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdRunCut();
	static ScriptInstruction *cmdRunCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdStopCut();
	static ScriptInstruction *cmdStopCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdGiveLifeToChar();
	static ScriptInstruction *cmdGiveLifeToChar(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdBreakLifeToChar();
	static ScriptInstruction *cmdBreakLifeToChar(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSubEnergy();
	static ScriptInstruction *cmdSubEnergy(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdResetEnergy();
	static ScriptInstruction *cmdResetEnergy(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHitPlay();
	static ScriptInstruction *cmdHitPlay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetState();
	static ScriptInstruction *cmdSetState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCSetState();
	static ScriptInstruction *cmdCSetState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetNextState();
	static ScriptInstruction *cmdSetNextState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWalkTo();
	static ScriptInstruction *cmdWalkTo(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfLastHitInFront();
	static ScriptInstruction *cmdIfLastHitInFront(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfCharInFigthState();
	static ScriptInstruction *cmdIfCharInFigthState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdContextSdef();
	static ScriptInstruction *cmdContextSdef(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfMainCharDistance();
	static ScriptInstruction *cmdIfMainCharDistance(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetAnimSet();
	static ScriptInstruction *cmdSetAnimSet(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfCurrentAnimSet();
	static ScriptInstruction *cmdIfCurrentAnimSet(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOperateOnObject();
	static ScriptInstruction *cmdOperateOnObject(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHitSample();
	static ScriptInstruction *cmdHitSample(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMsAudioClass();
	static ScriptInstruction *cmdMsAudioClass(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMsSetMusicVolume();
	static ScriptInstruction *cmdMsSetMusicVolume(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMsPushMusic();
	static ScriptInstruction *cmdMsPushMusic(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMsPopMusic();
	static ScriptInstruction *cmdMsPopMusic(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMchShutup();
	static ScriptInstruction *cmdMchShutup(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMchPushMasterVolume();
	static ScriptInstruction *cmdMchPushMasterVolume(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMchPopMasterVolume();
	static ScriptInstruction *cmdMchPopMasterVolume(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMsSmpDefault();
	static ScriptInstruction *cmdMsSmpDefault(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSmpLoad();
	static ScriptInstruction *cmdSmpLoad(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSmpPlay();
	static ScriptInstruction *cmdSmpPlay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSmpStop();
	static ScriptInstruction *cmdSmpStop(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSmpUnload();
	static ScriptInstruction *cmdSmpUnload(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSmpVolume();
	static ScriptInstruction *cmdSmpVolume(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSmpShutup();
	static ScriptInstruction *cmdSmpShutup(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSmpMasterVolume();
	static ScriptInstruction *cmdSmpMasterVolume(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdEnvsoundState();
	static ScriptInstruction *cmdEnvsoundState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSmpParam();
	static ScriptInstruction *cmdSmpParam(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorActang();
	static ScriptInstruction *cmdOpendoorActang(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorChang();
	static ScriptInstruction *cmdOpendoorChang(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorDDX();
	static ScriptInstruction *cmdOpendoorDDX(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorDDZ();
	static ScriptInstruction *cmdOpendoorDDZ(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorDDA();
	static ScriptInstruction *cmdOpendoorDDA(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorASA();
	static ScriptInstruction *cmdOpendoorASA(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorDDAA();
	static ScriptInstruction *cmdOpendoorDDAA(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorDDS01();
	static ScriptInstruction *cmdOpendoorDDS01(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorDDS02();
	static ScriptInstruction *cmdOpendoorDDS02(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoor();
	static ScriptInstruction *cmdOpendoor(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorSl();
	static ScriptInstruction *cmdOpendoorSl(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorSr();
	static ScriptInstruction *cmdOpendoorSr(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorSu();
	static ScriptInstruction *cmdOpendoorSu(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdOpendoorSd();
	static ScriptInstruction *cmdOpendoorSd(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdNocrOpendoor();
	static ScriptInstruction *cmdNocrOpendoor(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdNocrOpendoorSl();
	static ScriptInstruction *cmdNocrOpendoorSl(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdNocrOpendoorSr();
	static ScriptInstruction *cmdNocrOpendoorSr(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdNocrOpendoorSu();
	static ScriptInstruction *cmdNocrOpendoorSu(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdNocrOpendoorSd();
	static ScriptInstruction *cmdNocrOpendoorSd(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdChplace();
	static ScriptInstruction *cmdChplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdTake();
	static ScriptInstruction *cmdTake(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitTake();
	static ScriptInstruction *cmdWaitTake(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfCutisfinished();
	static ScriptInstruction *cmdIfCutisfinished(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdE3dModifySubMaterial();
	static ScriptInstruction *cmdE3dModifySubMaterial(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdE3dModifySubMaterialByIndex();
	static ScriptInstruction *cmdE3dModifySubMaterialByIndex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayByIndex();
	static ScriptInstruction *cmdPlayByIndex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitPlayByIndex();
	static ScriptInstruction *cmdWaitPlayByIndex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetHidingByRange();
	static ScriptInstruction *cmdSetHidingByRange(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetPosByIndex();
	static ScriptInstruction *cmdSetPosByIndex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdFog();
	static ScriptInstruction *cmdFog(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDcue();
	static ScriptInstruction *cmdDcue(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDcueSingle();
	static ScriptInstruction *cmdDcueSingle(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDcueRanges();
	static ScriptInstruction *cmdDcueRanges(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDcueState();
	static ScriptInstruction *cmdDcueState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDcueAll();
	static ScriptInstruction *cmdDcueAll(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdAmbient256();
	static ScriptInstruction *cmdAmbient256(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdAddsingle();
	static ScriptInstruction *cmdAddsingle(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdRemsingle();
	static ScriptInstruction *cmdRemsingle(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHideSubobj();
	static ScriptInstruction *cmdHideSubobj(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUnhideSubobj();
	static ScriptInstruction *cmdUnhideSubobj(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdGetEntityPos();
	static ScriptInstruction *cmdGetEntityPos(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetEntityPos();
	static ScriptInstruction *cmdSetEntityPos(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdShowImage();
	static ScriptInstruction *cmdShowImage(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHideImage();
	static ScriptInstruction *cmdHideImage(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMapCursorstate();
	static ScriptInstruction *cmdMapCursorstate(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetposX();
	static ScriptInstruction *cmdSetposX(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetposY();
	static ScriptInstruction *cmdSetposY(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetposZ();
	static ScriptInstruction *cmdSetposZ(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCharacterPosX();
	static ScriptInstruction *cmdSetCharacterPosX(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdGetCharacterPos();
	static ScriptInstruction *cmdGetCharacterPos(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetposZByIndex();
	static ScriptInstruction *cmdSetposZByIndex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHideByIndex();
	static ScriptInstruction *cmdHideByIndex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSwapEntityPosByindex();
	static ScriptInstruction *cmdSwapEntityPosByindex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetposOnEntityByindex();
	static ScriptInstruction *cmdSetposOnEntityByindex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdLoadFiximage();
	static ScriptInstruction *cmdLoadFiximage(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdShowFiximage();
	static ScriptInstruction *cmdShowFiximage(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdReleaseFiximage();
	static ScriptInstruction *cmdReleaseFiximage(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCursor();
	static ScriptInstruction *cmdSetCursor(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdShowCursor();
	static ScriptInstruction *cmdShowCursor(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdVariable();
	static ScriptInstruction *cmdVariable(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetIfEqarray();
	static ScriptInstruction *cmdSetIfEqarray(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdArray();
	static ScriptInstruction *cmdArray(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdLabel();
	static ScriptInstruction *cmdLabel(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdJmp();
	static ScriptInstruction *cmdJmp(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWjmp();
	static ScriptInstruction *cmdWjmp(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdJmpIfNz();
	static ScriptInstruction *cmdJmpIfNz(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdJmpIfZ();
	static ScriptInstruction *cmdJmpIfZ(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdJmpIfE();
	static ScriptInstruction *cmdJmpIfE(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdJmpIfNe();
	static ScriptInstruction *cmdJmpIfNe(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdJmpIfL();
	static ScriptInstruction *cmdJmpIfL(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdJmpIfG();
	static ScriptInstruction *cmdJmpIfG(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWjmpIfNz();
	static ScriptInstruction *cmdWjmpIfNz(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWjmpIfZ();
	static ScriptInstruction *cmdWjmpIfZ(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWjmpIfL();
	static ScriptInstruction *cmdWjmpIfL(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdJmpIfKey();
	static ScriptInstruction *cmdJmpIfKey(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdBlock();
	static ScriptInstruction *cmdBlock(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfKey();
	static ScriptInstruction *cmdIfKey(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdEndif();
	static ScriptInstruction *cmdEndif(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdElse();
	static ScriptInstruction *cmdElse(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdEndThread();
	static ScriptInstruction *cmdEndThread(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdBeginThread();
	static ScriptInstruction *cmdBeginThread(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdBeginRthread();
	static ScriptInstruction *cmdBeginRthread(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfG();
	static ScriptInstruction *cmdIfG(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfL();
	static ScriptInstruction *cmdIfL(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfGe();
	static ScriptInstruction *cmdIfGe(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfLe();
	static ScriptInstruction *cmdIfLe(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfE();
	static ScriptInstruction *cmdIfE(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfNe();
	static ScriptInstruction *cmdIfNe(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfNz();
	static ScriptInstruction *cmdIfNz(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfZ();
	static ScriptInstruction *cmdIfZ(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfInrange();
	static ScriptInstruction *cmdIfInrange(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfOutrange();
	static ScriptInstruction *cmdIfOutrange(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSwitch();
	static ScriptInstruction *cmdSwitch(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdModifySentence();
	static ScriptInstruction *cmdModifySentence(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdGetLastChoisePos();
	static ScriptInstruction *cmdGetLastChoisePos(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetChoise();
	static ScriptInstruction *cmdSetChoise(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdRnd();
	static ScriptInstruction *cmdRnd(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMov();
	static ScriptInstruction *cmdMov(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdAdd();
	static ScriptInstruction *cmdAdd(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDec();
	static ScriptInstruction *cmdDec(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdInc();
	static ScriptInstruction *cmdInc(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSub();
	static ScriptInstruction *cmdSub(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMul();
	static ScriptInstruction *cmdMul(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDiv();
	static ScriptInstruction *cmdDiv(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPrintn();
	static ScriptInstruction *cmdPrintn(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPrintnXy();
	static ScriptInstruction *cmdPrintnXy(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPrintXy();
	static ScriptInstruction *cmdPrintXy(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdScale();
	static ScriptInstruction *cmdScale(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlay();
	static ScriptInstruction *cmdPlay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayl();
	static ScriptInstruction *cmdPlayl(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetSpecialAction();
	static ScriptInstruction *cmdSetSpecialAction(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitPlay();
	static ScriptInstruction *cmdWaitPlay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitLastPlay();
	static ScriptInstruction *cmdWaitLastPlay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetpos();
	static ScriptInstruction *cmdSetpos(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetp();
	static ScriptInstruction *cmdSetp(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCopyrtEeafAbs();
	static ScriptInstruction *cmdCopyrtEeafAbs(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCopyrtOffset();
	static ScriptInstruction *cmdCopyrtOffset(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCopyrtEef();
	static ScriptInstruction *cmdCopyrtEef(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCharPosEntity();
	static ScriptInstruction *cmdSetCharPosEntity(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCharPos2DEntity();
	static ScriptInstruction *cmdSetCharPos2DEntity(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCharPosCoords();
	static ScriptInstruction *cmdSetCharPosCoords(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUpdateCharScale();
	static ScriptInstruction *cmdUpdateCharScale(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCharPosVector();
	static ScriptInstruction *cmdSetCharPosVector(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetYInterpVector();
	static ScriptInstruction *cmdSetYInterpVector(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetYVector();
	static ScriptInstruction *cmdSetYVector(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetEntityPosVector();
	static ScriptInstruction *cmdSetEntityPosVector(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCloneEntity();
	static ScriptInstruction *cmdCloneEntity(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdInsertInBackground();
	static ScriptInstruction *cmdInsertInBackground(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCharRotationVector();
	static ScriptInstruction *cmdSetCharRotationVector(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCameraMode();
	static ScriptInstruction *cmdSetCameraMode(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdLockCameraMode();
	static ScriptInstruction *cmdLockCameraMode(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUnLockCameraMode();
	static ScriptInstruction *cmdUnLockCameraMode(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdFakeCutScene();
	static ScriptInstruction *cmdFakeCutScene(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdFakeDialog();
	static ScriptInstruction *cmdFakeDialog(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetSpotCameraParameters();
	static ScriptInstruction *cmdSetSpotCameraParameters(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetcamera();
	static ScriptInstruction *cmdSetcamera(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetEntityRotation();
	static ScriptInstruction *cmdSetEntityRotation(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetfocus();
	static ScriptInstruction *cmdSetfocus(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetfocusOffsetEaef();
	static ScriptInstruction *cmdSetfocusOffsetEaef(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdResetcamera();
	static ScriptInstruction *cmdResetcamera(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetplace();
	static ScriptInstruction *cmdSetplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCsetplace();
	static ScriptInstruction *cmdCsetplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetmap();
	static ScriptInstruction *cmdSetmap(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPortalsOff();
	static ScriptInstruction *cmdPortalsOff(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPortalsOn();
	static ScriptInstruction *cmdPortalsOn(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayMusic();
	static ScriptInstruction *cmdPlayMusic(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetNextMpCode();
	static ScriptInstruction *cmdSetNextMpCode(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfplace();
	static ScriptInstruction *cmdIfplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfcplace();
	static ScriptInstruction *cmdIfcplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfCharInDialog();
	static ScriptInstruction *cmdIfCharInDialog(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfIsPlayingCut();
	static ScriptInstruction *cmdIfIsPlayingCut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfIsOpenMenuInterface();
	static ScriptInstruction *cmdIfIsOpenMenuInterface(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfNoKeyPressed();
	static ScriptInstruction *cmdIfNoKeyPressed(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfIsOpenInterface();
	static ScriptInstruction *cmdIfIsOpenInterface(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfobjstate();
	static ScriptInstruction *cmdIfobjstate(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfCobjstate();
	static ScriptInstruction *cmdIfCobjstate(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetobj();
	static ScriptInstruction *cmdSetobj(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCsetobj();
	static ScriptInstruction *cmdCsetobj(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdLinkentity();
	static ScriptInstruction *cmdLinkentity(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdLinksubobj();
	static ScriptInstruction *cmdLinksubobj(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHide();
	static ScriptInstruction *cmdHide(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUnhide();
	static ScriptInstruction *cmdUnhide(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdE3DHide();
	static ScriptInstruction *cmdE3DHide(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdE3DUnhide();
	static ScriptInstruction *cmdE3DUnhide(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdE3DParse();
	static ScriptInstruction *cmdE3DParse(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetLightState();
	static ScriptInstruction *cmdSetLightState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdShowIFace();
	static ScriptInstruction *cmdShowIFace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdShowData();
	static ScriptInstruction *cmdShowData(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetStartPosition();
	static ScriptInstruction *cmdSetStartPosition(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUnlinkentity();
	static ScriptInstruction *cmdUnlinkentity(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSay();
	static ScriptInstruction *cmdSay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSayn();
	static ScriptInstruction *cmdSayn(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCsay();
	static ScriptInstruction *cmdCsay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCsayTextable();
	static ScriptInstruction *cmdCsayTextable(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCsayFromTextable();
	static ScriptInstruction *cmdCsayFromTextable(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitSay();
	static ScriptInstruction *cmdWaitSay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCwaitSay();
	static ScriptInstruction *cmdCwaitSay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetDialogCameras();
	static ScriptInstruction *cmdSetDialogCameras(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCharon();
	static ScriptInstruction *cmdCharon(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdStartDialog();
	static ScriptInstruction *cmdStartDialog(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdStartWork();
	static ScriptInstruction *cmdStartWork(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitLastDialog();
	static ScriptInstruction *cmdWaitLastDialog(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetNoCameraReset();
	static ScriptInstruction *cmdSetNoCameraReset(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetCurrentAnimSet();
	static ScriptInstruction *cmdSetCurrentAnimSet(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUpdateInventory();
	static ScriptInstruction *cmdUpdateInventory(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfobjselected();
	static ScriptInstruction *cmdIfobjselected(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfobjininv();
	static ScriptInstruction *cmdIfobjininv(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfallobjnoselected();
	static ScriptInstruction *cmdIfallobjnoselected(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDeSelectObj();
	static ScriptInstruction *cmdDeSelectObj(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetsample();
	static ScriptInstruction *cmdSetsample(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdAddobjininv();
	static ScriptInstruction *cmdAddobjininv(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSubobjininv();
	static ScriptInstruction *cmdSubobjininv(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSelectObjInInv();
	static ScriptInstruction *cmdSelectObjInInv(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfHeHasMoney();
	static ScriptInstruction *cmdIfHeHasMoney(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfInDialog();
	static ScriptInstruction *cmdIfInDialog(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfcombine();
	static ScriptInstruction *cmdIfcombine(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdAddmoney();
	static ScriptInstruction *cmdAddmoney(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayFilm();
	static ScriptInstruction *cmdPlayFilm(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlayCDFilm();
	static ScriptInstruction *cmdPlayCDFilm(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitLastFilm();
	static ScriptInstruction *cmdWaitLastFilm(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdLastframeFilm();
	static ScriptInstruction *cmdLastframeFilm(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHide3d();
	static ScriptInstruction *cmdHide3d(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUnhide3d();
	static ScriptInstruction *cmdUnhide3d(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDisable3d();
	static ScriptInstruction *cmdDisable3d(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdEnable3d();
	static ScriptInstruction *cmdEnable3d(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlaysample();
	static ScriptInstruction *cmdPlaysample(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdPlaysampleByIndex();
	static ScriptInstruction *cmdPlaysampleByIndex(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitTime();
	static ScriptInstruction *cmdWaitTime(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitFrames();
	static ScriptInstruction *cmdWaitFrames(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHideDialog();
	static ScriptInstruction *cmdHideDialog(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUnhideDialog();
	static ScriptInstruction *cmdUnhideDialog(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdQuitGame();
	static ScriptInstruction *cmdQuitGame(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdRestoreMainplace();
	static ScriptInstruction *cmdRestoreMainplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdGetSavedMainplace();
	static ScriptInstruction *cmdGetSavedMainplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSaveMainplace();
	static ScriptInstruction *cmdSaveMainplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdChangeMainplace();
	static ScriptInstruction *cmdChangeMainplace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdChangeMainplaceTTable();
	static ScriptInstruction *cmdChangeMainplaceTTable(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdFacefilm();
	static ScriptInstruction *cmdFacefilm(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdCopymat();
	static ScriptInstruction *cmdCopymat(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdStartchat();
	static ScriptInstruction *cmdStartchat(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfvargreat();
	static ScriptInstruction *cmdIfvargreat(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfvarless();
	static ScriptInstruction *cmdIfvarless(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfvargreateq();
	static ScriptInstruction *cmdIfvargreateq(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfvarlesseq();
	static ScriptInstruction *cmdIfvarlesseq(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfvareq();
	static ScriptInstruction *cmdIfvareq(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfvarnoteq();
	static ScriptInstruction *cmdIfvarnoteq(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfvartrue();
	static ScriptInstruction *cmdIfvartrue(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfvarfalse();
	static ScriptInstruction *cmdIfvarfalse(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdVarset();
	static ScriptInstruction *cmdVarset(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdVaradd();
	static ScriptInstruction *cmdVaradd(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdVarsub();
	static ScriptInstruction *cmdVarsub(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdVarmultiply();
	static ScriptInstruction *cmdVarmultiply(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdVardivide();
	static ScriptInstruction *cmdVardivide(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetchGhostfx();
	static ScriptInstruction *cmdSetchGhostfx(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetWaitState();
	static ScriptInstruction *cmdSetWaitState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetchar();
	static ScriptInstruction *cmdSetchar(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfcharstate();
	static ScriptInstruction *cmdIfcharstate(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdShutup();
	static ScriptInstruction *cmdShutup(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdShutupAll();
	static ScriptInstruction *cmdShutupAll(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdShutupAllNPG();
	static ScriptInstruction *cmdShutupAllNPG(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdWaitNoCollide();
	static ScriptInstruction *cmdWaitNoCollide(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetAttackDelay();
	static ScriptInstruction *cmdSetAttackDelay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetAttackPauseLength();
	static ScriptInstruction *cmdSetAttackPauseLength(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetAttackPauseStat();
	static ScriptInstruction *cmdSetAttackPauseStat(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetJumpAttack();
	static ScriptInstruction *cmdSetJumpAttack(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetHandicap();
	static ScriptInstruction *cmdSetHandicap(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdForceCharStay();
	static ScriptInstruction *cmdForceCharStay(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuOff();
	static ScriptInstruction *cmdMenuOff(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDisableInterface();
	static ScriptInstruction *cmdDisableInterface(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDisableMenuInterface();
	static ScriptInstruction *cmdDisableMenuInterface(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDisableChangeOfWeapon();
	static ScriptInstruction *cmdDisableChangeOfWeapon(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDisableCollision();
	static ScriptInstruction *cmdDisableCollision(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdDisableCombatMusic();
	static ScriptInstruction *cmdDisableCombatMusic(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdReserveExecut();
	static ScriptInstruction *cmdReserveExecut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdFreeExecut();
	static ScriptInstruction *cmdFreeExecut(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdClearAll();
	static ScriptInstruction *cmdClearAll(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdResetPngPosition();
	static ScriptInstruction *cmdResetPngPosition(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHideCharacter();
	static ScriptInstruction *cmdHideCharacter(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdUnhideCharacter();
	static ScriptInstruction *cmdUnhideCharacter(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetMainPlayer();
	static ScriptInstruction *cmdSetMainPlayer(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfIsMainChar();
	static ScriptInstruction *cmdIfIsMainChar(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetClassVolume();
	static ScriptInstruction *cmdSetClassVolume(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetGlobalMasterVolume();
	static ScriptInstruction *cmdSetGlobalMasterVolume(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdHitfx();
	static ScriptInstruction *cmdHitfx(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSpecialSet();
	static ScriptInstruction *cmdSpecialSet(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdResetparticles();
	static ScriptInstruction *cmdResetparticles(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuGetSnapshot();
	static ScriptInstruction *cmdMenuGetSnapshot(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuSaveSnapshot();
	static ScriptInstruction *cmdMenuSaveSnapshot(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuLoadSnapshot();
	static ScriptInstruction *cmdMenuLoadSnapshot(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuState();
	static ScriptInstruction *cmdMenuState(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuClear();
	static ScriptInstruction *cmdMenuClear(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuBegin();
	static ScriptInstruction *cmdMenuBegin(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuCtext();
	static ScriptInstruction *cmdMenuCtext(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuText();
	static ScriptInstruction *cmdMenuText(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuSetEmptyFiletext();
	static ScriptInstruction *cmdMenuSetEmptyFiletext(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuDisplayFiles();
	static ScriptInstruction *cmdMenuDisplayFiles(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdIfEmptyFile();
	static ScriptInstruction *cmdIfEmptyFile(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetLoadFile();
	static ScriptInstruction *cmdSetLoadFile(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdSetSaveFile();
	static ScriptInstruction *cmdSetSaveFile(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuSetColors();
	static ScriptInstruction *cmdMenuSetColors(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuSpace();
	static ScriptInstruction *cmdMenuSpace(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuButton();
	static ScriptInstruction *cmdMenuButton(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuSlide();
	static ScriptInstruction *cmdMenuSlide(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuList();
	static ScriptInstruction *cmdMenuList(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuHandler();
	static ScriptInstruction *cmdMenuHandler(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuSetShadows();
	static ScriptInstruction *cmdMenuSetShadows(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdMenuSetMusicVolume();
	static ScriptInstruction *cmdMenuSetMusicVolume(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdE3dAntialias();
	static ScriptInstruction *cmdE3dAntialias(ScriptCode *script, ScriptInstruction *instr);
	static void registerCmdResetMaterialFilm();
	static ScriptInstruction *cmdResetMaterialFilm(ScriptCode *script, ScriptInstruction *instr);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_SCRIPT_ENGINE_H
