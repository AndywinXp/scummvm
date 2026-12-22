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
#include "gk3/persist/persist.h"
#include "gk3/sheep/notify_link.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

uint16 NotifyLink::takeNextMagic() {
	return g_engine->getNotifyLinkMagicCounter()++;
}

NotifyLink::NotifyLink() : _magic(0), _isUsed(false), _machine(nullptr), _signalIndex(-1) {
}

NotifyLink::NotifyLink(uint16 magic) : _magic(magic), _isUsed(false), _machine(nullptr), _signalIndex(-1) {
}

NotifyLink::NotifyLink(uint16 magic, XSheepMachine *machine, int signalIndex) : _magic(magic), _isUsed(true), _machine(machine), _signalIndex(signalIndex) {
}

void NotifyLink::signal() {
	_isUsed = false;

	if (!_machine)
		return;

	XSheepMachine *machine = _machine;

	_machine = nullptr;
	machine->setWaitDone(_signalIndex);
	machine->updateBlocking();
	machine->run();
}

bool NotifyLink::persist(Persist *archive, const char *name) {
	const uint16 defaultZeroWord = 0;
	const bool defaultFalse = false;

	archive->beginObject(name);

	bool result = Persist::persistValue(archive, "mMagic", &_magic, &defaultZeroWord);

	if (!Persist::persistBool(archive, "mIsUsed", &_isUsed, &defaultFalse))
		result = false;

	archive->endObject();

	if (!archive->isSaving()) {
		_machine = nullptr;
		_signalIndex = -1;

		uint16 &nextMagic = g_engine->getNotifyLinkMagicCounter();

		if (nextMagic <= _magic)
			nextMagic = (uint16)(_magic + 1);
	}

	return result;
}

} // End of namespace Gk3
