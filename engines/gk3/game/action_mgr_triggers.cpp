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

#include "gk3/gk3.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

static const int32 kTriggerLineBufferSize = 256;

void ActionMgr::setTriggerLogPath() {
	_triggerLogPath = Common::String("nvc-") + Gk3Engine::getComputerName() + ".log";
}

bool ActionMgr::loadTriggerLists(const char *nounFile, const char *verbFile) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int nounStorage = 0;
	int verbStorage = 0;
	int nounHandle = *fileMgr->open(&nounStorage, nounFile, 1);
	int verbHandle = *fileMgr->open(&verbStorage, verbFile, 1);
	char line[kTriggerLineBufferSize];

	if (nounHandle && verbHandle) {
		while (fileMgr->readLine(nounHandle, line, kTriggerLineBufferSize - 1)) {
			char *token = g_engine->splitTokens(line, " \t\r\n");
			int noun = Gk3Engine::parseNoun(token ? token : "");
			if (noun)
				_triggerNouns.push_back(noun);
			else if (Gk3Engine::isDeveloperMode())
				warning("ActionMgr::loadTriggerLists(): invalid noun %s in nounfile %s", line, nounFile);
		}

		while (fileMgr->readLine(verbHandle, line, kTriggerLineBufferSize - 1)) {
			char *token = g_engine->splitTokens(line, " \t\r\n");
			int verb = 0;

			Gk3Engine::stringToVerb(token ? token : "", &verb);

			if (verb)
				_triggerVerbs.push_back(verb);
			else if (Gk3Engine::isDeveloperMode())
				warning("ActionMgr::loadTriggerLists(): invalid verb %s in verbfile %s", line, verbFile);
		}

		_triggerNounIndex = 0;
		_triggerVerbIndex = 0;

		if (canPlayAction())
			runTriggers();
	}

	fileMgr->close(nounHandle);
	fileMgr->close(verbHandle);
	return false;
}

void ActionMgr::advanceTriggers() {
	_triggerVerbIndex++;

	if (_triggerVerbIndex == _triggerVerbs.size()) {
		_triggerNounIndex++;

		if (_triggerNounIndex == _triggerNouns.size()) {
			_triggerNouns.clear();
			_triggerNounIndex = 0;
			_triggerVerbs.clear();
		}

		_triggerVerbIndex = 0;
	}
}

void ActionMgr::runTriggers() {
	if (_triggerNouns.size() != 0 && _triggerVerbs.size() != 0) {
		g_engine->getApp()->getDialogueMgr()->deleteAllLines();

		while (!playAction(_triggerNouns[_triggerNounIndex], _triggerVerbs[_triggerVerbIndex], nullptr, false, false)) {
			advanceTriggers();

			if (_triggerNouns.size() == 0)
				return;
		}

		advanceTriggers();
	}
}

} // End of namespace Gk3
