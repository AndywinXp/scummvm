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

#ifndef GK3_SHEEP_NOTIFY_LINK_H
#define GK3_SHEEP_NOTIFY_LINK_H

#include "common/scummsys.h"

namespace Gk3 {

class Persist;
class ReportScope;
class XSheepMachine;

class NotifyLink {
public:
	NotifyLink();
	explicit NotifyLink(uint16 magic);
	NotifyLink(uint16 magic, XSheepMachine *machine, int signalIndex);

	void signal();
	bool persist(Persist *persist, const char *name);
	void dump(const ReportScope *parent) const;

	uint16 getMagic() const { return _magic; }
	bool isUsed() const { return _isUsed; }
	void setUsed(bool used) { _isUsed = used; }
	XSheepMachine *getMachine() const { return _machine; }
	void setMachine(XSheepMachine *machine) { _machine = machine; }
	int getSignalIndex() const { return _signalIndex; }
	void setSignalIndex(int signalIndex) { _signalIndex = signalIndex; }

	static uint16 takeNextMagic() { return _nextMagic++; }

private:
	static uint16 _nextMagic;

	uint16 _magic;
	bool _isUsed;
	XSheepMachine *_machine;
	int _signalIndex;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_NOTIFY_LINK_H
