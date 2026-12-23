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

#include "common/file.h"
#include "common/stablemap.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/callback_mgr.h"
#include "gk3/base/notify.h"
#include "gk3/config/g_config_file.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/dev/report_scope.h"
#include "gk3/dev/report_stream.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/interface/app.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_dump_callback.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

int Generics::qaReport() {
	App *app = g_engine->getApp();

	g_engine->getSoundMgr()->playSound2D(1, "flush", 100.0f, false, 1000, nullptr);

	Common::String screenShotPath = Gk3Engine::makeScreenShotPath();
	if (!screenShotPath.empty())
		screenShotX(false, screenShotPath.c_str());

	Common::String dumpPath = Gk3Engine::makeUniqueFilePath("dump_", ".log", 0, 1000);
	if (!dumpPath.empty()) {
		ReportStream *stream = app->getReportMgr()->getStream(7);
		bool outputWasOn = (stream->getOutput() & 1) == 1;
		bool hadFileFlag = (stream->getOutput() & 0x10) == 16;
		Common::String oldFilename = stream->getFilename();

		if (!outputWasOn)
			stream->setOutput(stream->getOutput() | 1);

		if (hadFileFlag)
			stream->setOutput(stream->getOutput() & ~0x10u);

		stream->setFilename(dumpPath.c_str());

		ReportScope scope(__FILE__, __LINE__, 7, nullptr);

		scope.print("\n\n--- QAReport() dump BEGIN ---\n\n");
		dumpBuildInfo();
		scope.print("\n\n");
		dumpDriverInfo();
		scope.print("\n\n");
		dumpLayerStack();
		scope.print("\n\n");
		dumpAnimator();
		scope.print("\n\n");
		dumpCamera();
		scope.print("\n\n");
		dumpCameraAngles();
		scope.print("\n\n");
		dumpActionManager();
		scope.print("\n\n");
		dumpDebugFlags();
		scope.print("\n\nDumping file mgr...\n\n");
		dumpFileMgr();
		scope.print("\n\nDumping file sys tracker...\n\n");
		dumpFileSysTracker();
		scope.print("\n\n");
		dumpUIStates();
		scope.print("\n\n");
		dumpUsedPaths();
		scope.print("\n\nDumping Sheep engine...\n\n");
		app->getSheepEngine()->dumpState(&scope);
		scope.print("\n\nDumping executable journal...\n\n");
		Gk3Engine::reportExecutableJournal(&scope);
		scope.print("\n\n");

		Scene *scene = g_engine->getCurrentScene();
		if (scene) {
			const StdDeque<Actor *> &actors = scene->getSceneData()->getActors();
			for (uint32 i = 0; i < actors.size(); i++) {
				scope.print("Dumping actor %s...\n\n", actors[i]->getName());
				actors[i]->dumpWalker(&scope);
			}
		} else {
			scope.print("\n--- No current scene ---\n\n");
		}

		stream->setFilename(oldFilename.c_str());

		if (!outputWasOn)
			stream->setOutput(stream->getOutput() & ~1u);

		if (hadFileFlag)
			stream->setOutput(stream->getOutput() | 0x10);

		scope.print("\n\n--- QAReport() dump END ---\n\n");
	}

	Common::String savePath = Gk3Engine::makeSaveGamePath();
	if (!savePath.empty()) {
		Common::String description = "QAReport() dump file [" + savePath + "]";

		saveGameText(savePath.c_str(), description.c_str());
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Reports have been dumped. Screen shot is at '%s', system dump is at '%s', and the save game is at '%s'", screenShotPath.c_str(), dumpPath.c_str(), savePath.c_str());

	return 0;
}

int Generics::removeTemplate(const char *templateName) {
	if (Gk3Engine::checkTemplateName(templateName)) {
		g_engine->getApp()->getDebugMgr()->removeTemplate(templateName);
		return 0;
	}

	return 1;
}

int Generics::setConsole(const char *command) {
	clearConsole();
	insertConsole(command);
	return 0;
}

int Generics::setDebugFlag(const char *flagName) {
	int debugMgrFlag;
	uint32 engineFlag;
	int crtFlag;
	bool flushSurfaceCache;
	bool refresh;

	if (Gk3Engine::parseDebugFlag(flagName, &debugMgrFlag, &engineFlag, &crtFlag, &flushSurfaceCache, &refresh)) {
		if (debugMgrFlag == -1) {
			if (engineFlag && (engineFlag & g_engine->getEngineFlags()) == 0) {
				g_engine->setEngineFlags(g_engine->getEngineFlags() | engineFlag);

				if (flushSurfaceCache)
					GSceneSW::flushSurfaceCache();

				if (refresh)
					g_engine->onSceneChanged(0);
			}
		} else {
			g_engine->getApp()->getDebugMgr()->setFlag(debugMgrFlag, true);
		}

		return 0;
	}

	return 1;
}

int Generics::setForceNativeLocal(int set) {
	BarnFileMgr *barnFileMgr = g_engine->getBarnFileMgr();
	if (barnFileMgr)
		barnFileMgr->setForceNativeLocal(set != 0);

	return 0;
}

int Generics::setFullReadOnOpen(int mgr, int set) {
	if (mgr == 0 || mgr == 2) {
		warning("Generics::setFullReadOnOpen(): the path file managers always read whole files into memory");
		return 0;
	}

	if (mgr != 1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: mgr %d is not valid, must be 0, 1, or 2", mgr);

		return 1;
	}

	BarnFileMgr *barnFileMgr = g_engine->getBarnFileMgr();
	if (barnFileMgr)
		barnFileMgr->setEagerDecode(set != 0);

	return 0;
}

int Generics::setTimeMultiplier(float multiplier) {
	if (!(multiplier > 0.0f)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Multiplier must be greater than 0.0 (value of %.2f is invalid)", multiplier);

		return 1;
	}

	g_engine->setTimeMultiplier(multiplier);
	return 0;
}

int Generics::toggleConsole() {
	g_engine->getApp()->getDebugMgr()->toggleConsole(false);
	return 0;
}

int Generics::toggleDebugFlag(const char *flagName) {
	int debugMgrFlag;
	uint32 engineFlag;
	int crtFlag;
	bool flushSurfaceCache;
	bool refresh;

	if (Gk3Engine::parseDebugFlag(flagName, &debugMgrFlag, &engineFlag, &crtFlag, &flushSurfaceCache, &refresh)) {
		if (debugMgrFlag == -1) {
			if (engineFlag) {
				if ((engineFlag & g_engine->getEngineFlags()) != 0)
					g_engine->setEngineFlags(g_engine->getEngineFlags() & ~engineFlag);
				else
					g_engine->setEngineFlags(g_engine->getEngineFlags() | engineFlag);

				if (flushSurfaceCache)
					GSceneSW::flushSurfaceCache();

				if (refresh)
					g_engine->onSceneChanged(0);
			}
		} else {
			DebugMgr *debugMgr = g_engine->getApp()->getDebugMgr();

			debugMgr->setFlag(debugMgrFlag, !debugMgr->getFlag(debugMgrFlag));
		}

		return 0;
	}

	return 1;
}

int Generics::unalias(const char *aliasName) {
	if (Gk3Engine::checkAliasName(aliasName)) {
		g_engine->getApp()->getDebugMgr()->removeAlias(aliasName);
		return 0;
	}

	return 1;
}

int Generics::unbindDebugKey(const char *keyName) {
	int key = Gk3Engine::getKeyByName(keyName);
	if (key) {
		g_engine->getApp()->getDebugMgr()->unbindDebugKey(key);
		return 0;
	}

	return 1;
}

int Generics::uuDecode(const char *inFile, const char *inSection, const char *outFile) {
	int result = 1;
	GConfigFile config(inFile);
	if (config.load(nullptr)) {
		Common::DumpFile output;

		if (output.open(Common::Path(outFile))) {
			config.setSection(inSection);

			bool first = true;
			bool found = false;
			GConfigEntry *iterator = nullptr;

			while (true) {
				const char *key = first ? config.getFirstKey(&iterator) : GConfigFile::getNextKey(&iterator);
				if (!key)
					break;

				first = false;
				found = true;

				byte buffer[100];
				int32 length = (int32)strlen(key);
				if (length > (int32)sizeof(buffer)) {
					warning("Generics::uuDecode(): the encoded line is longer than %d bytes", (int)sizeof(buffer));
					length = sizeof(buffer);
				}

				int32 decoded = Gk3Engine::base64Decode(key, buffer, length);

				output.write(buffer, decoded);
			}

			if (found)
				result = 0;
			else if (Gk3Engine::isDeveloperMode())
				warning("Error: nothing in section '%s' or it didn't exist...", inSection);
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Unable to create file '%s'", outFile);
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Unable to open file '%s'", inFile);
	}

	return result;
}

int Generics::dumpActiveSheepObjects() {
	CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
	Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(new SheepDumpCallback(0)));

	g_engine->postNotify(&notify);
	return 0;
}

int Generics::dumpActiveSheepThreads() {
	CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
	Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(new SheepDumpCallback(1)));

	g_engine->postNotify(&notify);
	return 0;
}

int Generics::dumpSheepEngine() {
	CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
	Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(new SheepDumpCallback(2)));

	g_engine->postNotify(&notify);
	return 0;
}

int Generics::dumpCommands() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping commands...\n\n");
	g_engine->getApp()->getSheepEngine()->dumpCommands(&scope);
	return 0;
}

int Generics::dumpRawSheep(const char *sheepName) {
	int result = 1;
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	int sheep = Gk3Engine::loadSheepFile(sheepName);
	if (sheep != kInvalidSheepHandle) {
		Common::String text;

		scope.print("Dumping sheep '%s'...\n\n", sheepName);
		g_engine->getApp()->getSheepEngine()->getSheep(sheep)->getData()->dump(&text);
		scope.writeRaw(text.c_str(), text.size());
		result = 0;
	}

	return result;
}

int Generics::findCommand(const char *commandGuess) {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Finding commands like '%s'...\n", commandGuess);
	g_engine->getApp()->getSheepEngine()->dumpCommandsMatching(commandGuess, &scope);
	return 0;
}

int Generics::findHelp(const char *helpGuess) {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Finding commands with '%s' for help...\n", helpGuess);
	g_engine->getApp()->getSheepEngine()->dumpCommandsMatching(helpGuess, &scope);
	return 0;
}

int Generics::helpCommand(const char *commandName) {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	g_engine->getApp()->getSheepEngine()->dumpCommandHelp(commandName, &scope);
	return 0;
}

int Generics::helpConsole() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.writeRaw(
		"** Help for using the console **\n"
		"\n"
		"COMMAND LINE: The command line accepts common Windows editing keys. Try LEFT and RIGHT to move the cursor a character at a time, CTRL-LEFT and CTRL-RIGHT to move the cursor a word at a time, HOME and END to move to the beginning or end of the line. CTRL-C, CTRL-X, CTRL-V will copy, cut, and paste the entire line, respectively. The UP and DOWN keys will scroll backwards and forwards through the command history. The mouse pointer can also be used to place the cursor.\n"
		"\n"
		"SHEEP COMMANDS: You can type Sheep commands into the command line just by entering them and hitting ENTER. To enter an entire Sheep script into the console, prefix it with the '#' character. For a list of all available Sheep functions, type DumpCommands() and hit ENTER. To find a specific command, use the FindCommand() function. To find a specific command by searching the help for functions, use the FindHelp() function. To get help on a particular command, use the HelpCommand() function. To have the console fill out a Sheep function call with some default parameters for you, type the name of the function and then hit SPACE, then fill in the parameters.\n"
		"\n"
		"CONSOLE WINDOW MOTION: To move the entire console up and down, hold down the ALT key and then press the UP, DOWN, HOME, END, PAGEUP, or PAGEDOWN keys.\n"
		"\n"
		"CONSOLE SCROLLBACK TEXT: To scroll through the text in the console, hold down the CTRL key and then press the UP, DOWN, HOME, END, PAGEUP, or PAGEDOWN keys. Use the I-bar mouse pointer to drag and select text, which can be copied to the clipboard with the CTRL-ALT-C key combination.\n"
		"\n"
		"** Hold down the CTRL key and hit the UP key to see the above text **\n",
		-1);
	return 0;
}

int Generics::dumpCaseCode() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping case evaluation logic...\n\n");
	g_engine->getApp()->getFlagMgr()->printCaseLogic(&scope);
	return 0;
}

int Generics::dumpFlags() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping game flags...\n\n");

	for (int flag = -1; flag <= 185; flag++) {
		if (Gk3Engine::isValidFlag(flag) && flag != -1)
			scope.print("flag \"%s\" is %s\n", Gk3Engine::getFlagName(flag), Gk3Engine::toString(g_engine->getApp()->getFlagMgr()->isFlagSet(flag)));
	}

	return 0;
}

int Generics::dumpNouns() {
	int result = 1;
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	Common::StableMap<Common::String, int, StringLessNoCase> names;

	scope.print("Dumping current nouns...\n\n");

	NounList *nounList = g_engine->getApp()->getActionMgr()->getTopNounList();
	if (nounList) {
		nounList->resetCursor();

		for (int32 count = nounList->getCount(); count > 0; count--) {
			Common::String name = Gk3Engine::nounToString(nounList->getCurrentNounId());
			if (names.find(name) == names.end())
				names[name] = 0;

			nounList->nextNoun();
		}

		for (Common::StableMap<Common::String, int, StringLessNoCase>::iterator it = names.begin(); it != names.end(); ++it)
			scope.print("%s\n", it->first.c_str());

		result = 0;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Error: no noun list found!");
	}

	return result;
}

int Generics::execNounVerbFiles(const char *nounFile, const char *verbFile) {
	if (g_engine->getFileMgr()->fileExists(nounFile) && g_engine->getFileMgr()->fileExists(verbFile))
		return !g_engine->getApp()->getActionMgr()->loadTriggerLists(nounFile, verbFile);

	if (Gk3Engine::isDeveloperMode())
		warning("Error: unable to load noun and verb files: %s, %s", nounFile, verbFile);

	return 1;
}

int Generics::addStreamContent(const char *streamName, const char *content) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		uint32 mask = Gk3Engine::getStreamContentByName(content);
		if (mask) {
			stream->setContent(stream->getContent() | mask);
			return 0;
		}
	}

	return 1;
}

int Generics::addStreamOutput(const char *streamName, const char *output) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		uint32 mask = Gk3Engine::getStreamOutputByName(output);
		if (mask) {
			stream->setOutput(mask | stream->getOutput());
			return 0;
		}
	}

	return 1;
}

int Generics::clearStreamContent(const char *streamName) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setContent(0);
		return 0;
	}

	return 1;
}

int Generics::clearStreamOutput(const char *streamName) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setOutput(0);
		return 0;
	}

	return 1;
}

int Generics::disableStream(const char *streamName) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setEnabled(false);
		return 0;
	}

	return 1;
}

int Generics::enableStream(const char *streamName) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setEnabled(true);
		return 0;
	}

	return 1;
}

int Generics::removeStreamContent(const char *streamName, const char *content) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		uint32 mask = Gk3Engine::getStreamContentByName(content);
		if (mask) {
			stream->setContent(stream->getContent() & ~mask);
			return 0;
		}
	}

	return 1;
}

int Generics::removeStreamOutput(const char *streamName, const char *output) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		uint32 mask = Gk3Engine::getStreamOutputByName(output);
		if (mask) {
			stream->setOutput(~mask & stream->getOutput());
			return 0;
		}
	}

	return 1;
}

int Generics::setStreamAction(const char *streamName, const char *action) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		int actionId = Gk3Engine::getStreamActionByName(action);
		if (actionId != -1) {
			stream->setAction(actionId);
			return 0;
		}
	}

	return 1;
}

int Generics::setStreamFilename(const char *streamName, const char *filename) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setFilename(filename);
		return 0;
	}

	return 1;
}

int Generics::setStreamFileTruncate(const char *streamName, int truncate) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setFileTruncate(truncate != 0);
		return 0;
	}

	return 1;
}

int Generics::setReportGraphShown(const char *graphType, int shown) {
	int graph = Gk3Engine::getReportGraphByName(graphType);
	if (graph != -1) {
		g_engine->getApp()->getReportMgr()->setGraphShown(graph, shown != 0);
		return 0;
	}

	return 1;
}

} // End of namespace Gk3
