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
#include "gk3/dev/report_scope.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/camera.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/script_record.h"
#include "gk3/interface/app.h"
#include "gk3/interface/counted_progress_screen.h"
#include "gk3/resources/barn_file_mgr.h"

namespace Gk3 {

void ActionMgr::dumpState(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *stateName = "<unknown>";

	scope.print("Current Action ID: %d\n", (int)_actionId);

	switch (_currentState) {
	case 0:
		stateName = "kActionNone";
		break;

	case 2:
		stateName = "kActionApproach";
		break;

	case 3:
		stateName = "kActionPlay";
		break;

	case 4:
		stateName = "kActionCleanup";
		break;

	default:
		break;
	}

	scope.print("current state is %s\n", stateName);

	if (_currentAction.hasNoNoun())
		scope.print("no current action\n");
	else
		scope.print("Action is - Noun: %s, Verb: %s, Case: %s\n", Gk3Engine::nounToString(_currentAction.noun).c_str(), Gk3Engine::verbToString(_currentAction.verb), Gk3Engine::getCaseName(_currentAction.caseId));

	if (g_engine->getApp()->getCamera()->getTargetAngle().spec.getEffectiveFov() != _snapshot.cameraFov)
		scope.print("saved snapshot angle: %f\n", _snapshot.cameraFov);

	if (_actionLock)
		scope.print("action currently playing (action lock enabled)\n");

	if (_skipLock)
		scope.print("action currently skipping (skip lock enabled)\n");

	if (_currentObject)
		scope.print("current noun object: %s\n", _currentObject->getName());
}

void ActionMgr::verifyActions() {
	g_engine->getBarnFileMgr()->setDiscPromptEnabled(false);

	CountedProgressScreen progress;
	ScriptRecordMap scripts;
	int32 total = 0;

	for (uint32 i = 0; i < _currentNouns.size(); i++)
		total += _currentNouns[i]->collectScripts(&scripts);

	scripts.clear();
	progress.setTotal(total);

	for (uint32 i = 0; i < _currentNouns.size(); i++)
		_currentNouns[i]->verifyScripts(&progress, &scripts);

	g_engine->getBarnFileMgr()->setDiscPromptEnabled(true);
}

} // End of namespace Gk3
