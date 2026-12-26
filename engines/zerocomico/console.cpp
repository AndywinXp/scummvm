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

#include "common/str.h"

#include "zerocomico/console.h"
#include "zerocomico/interface.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

Console::Console(ZeroComicoEngine *engine) : GUI::Debugger(), _engine(engine) {
	registerCmd("load", WRAP_METHOD(Console, cmdLoad));
	registerCmd("save", WRAP_METHOD(Console, cmdSave));
	registerCmd("collision", WRAP_METHOD(Console, cmdCollision));
}

Console::~Console() {
}

bool Console::cmdLoad(int argc, const char **argv) {
	if (argc != 2) {
		debugPrintf("Usage: %s <slot>\n", argv[0]);

		return true;
	}

	int slot = atoi(argv[1]);

	if (!_engine->canLoadGameStateCurrently()) {
		debugPrintf("The game cannot be loaded now\n");

		return true;
	}

	if (_engine->loadGameState(slot).getCode() != Common::kNoError) {
		debugPrintf("Cannot load slot %d\n", slot);

		return true;
	}

	return false;
}

bool Console::cmdSave(int argc, const char **argv) {
	if (argc != 2) {
		debugPrintf("Usage: %s <slot>\n", argv[0]);

		return true;
	}

	int slot = atoi(argv[1]);

	if (!_engine->canSaveGameStateCurrently()) {
		debugPrintf("The game cannot be saved now\n");

		return true;
	}

	if (_engine->saveGameState(slot, Common::String::format("Console %d", slot), false).getCode() != Common::kNoError) {
		debugPrintf("Cannot save slot %d\n", slot);
	}

	return true;
}

bool Console::cmdCollision(int argc, const char **argv) {
	if (argc != 2) {
		debugPrintf("Usage: %s <true|false>\n", argv[0]);

		return true;
	}

	char command[64];

	snprintf(command, sizeof(command), "Collision %s", argv[1]);
	_engine->_console.parseCommand(command);

	return true;
}

} // End of namespace ZeroComico
