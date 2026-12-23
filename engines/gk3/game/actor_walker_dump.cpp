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

#include "gk3/anim/g_anim.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/character_data.h"

namespace Gk3 {

static const float kRadiansToDegrees = 57.295776f;
static const float kUnsetHeading = 2147483648.0f;

void ActorWalker::dumpWalkToInfo(ReportScope *dump, const WalkToInfo *info) {
	dump->print("   Destination Pos:       (%5.1f, %5.1f, %5.1f)\n", info->destPos.x, info->destPos.y, info->destPos.z);

	if (info->destHeading == kUnsetHeading)
		dump->print("Destination Dir:       any\n");
	else
		dump->print("   Destination Dir:       %5.1f)\n", info->destHeading * kRadiansToDegrees);

	dump->print("   User walk:             %d\n", info->userWalk);
	dump->print("   Auto Script walk:      %d\n", info->autoScriptWalk);
	dump->print("   Dest must be exact:    %d\n", info->destPosMustBeExact);

	if (info->stopType == 1)
		dump->print("   Stop when we can see model(%s) at(%5.1f, %5.1f, %5.1f)\n", info->modelName, info->modelPos.x, info->modelPos.y, info->modelPos.z);
}

void ActorWalker::dump(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("Actor(%s) Pos(%5.1f, %5.1f, %5.1f) Dir(%5.1f)\n", _characterData->modelName.c_str(), _curPos.x, _curPos.y, _curPos.z, _curHeading * kRadiansToDegrees);
	scope.print("State: %s\n", walkStateToString(_curWalkState));

	if (_modelAnimFlag) {
		scope.print("Currently morphing\n");
	} else {
		int frame = 0;

		if (_curWalkAnim)
			frame = _curWalkAnim->getCurFrame();

		scope.print("Current Animation(frame): %s(%d)\n", walkAnimTypeToString(_curWalkAnimType), frame);
	}

	scope.print("Start          WalkAnim(%s)\n", _characterData->startAnim.c_str());
	scope.print("Continue       WalkAnim(%s)\n", _characterData->contAnim.c_str());
	scope.print("StartTurnLeft  WalkAnim(%s)\n", _characterData->startTurnLeftAnim.c_str());
	scope.print("StartTurnRight WalkAnim(%s)\n", _characterData->startTurnRightAnim.c_str());
	scope.print("Standing on floor type(%s)\n", _curFloorName.c_str());
	scope.print("Collision radius %5.1f\n", _collisionRadius);

	if (_curWalkState != kWalkStateDone) {
		scope.print("Currently walking:\n");
		dumpWalkToInfo(&scope, &_currWalkToInfo);
	}

	if (_havePendingWalkTo) {
		scope.print("Pending:\n");
		dumpWalkToInfo(&scope, &_pendingWalkToInfo);
	}

	if (_fidgetWaitWalkInfo.waiting) {
		scope.print("Waiting for fidgeter:\n");
		dumpWalkToInfo(&scope, &_fidgetWaitWalkInfo);
	}
}

} // End of namespace Gk3
