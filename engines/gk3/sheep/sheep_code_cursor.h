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

#ifndef GK3_SHEEP_SHEEP_CODE_CURSOR_H
#define GK3_SHEEP_SHEEP_CODE_CURSOR_H

#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

class SObject;
class XSheepMachine;

class SheepCodeCursor {
public:
	SheepCodeCursor();

	int32 setFunction(SObject *sheep, int functionIndex);
	void setCode(const byte *functionStart, int32 length);
	bool hasCode() const;
	void clear();
	bool isValid() const;
	void disassemble(Common::String *out, uint32 indent);

	const byte *getBase() const { return _base; }
	const byte *getFunctionStart() const { return _funcStart; }
	const byte *getIp() const { return _ip; }
	int32 getCodeSize() const { return _size; }
	int32 getFunctionLength() const { return _funcLength; }
	XSheepMachine *getMachine() const { return _machine; }
	SObject *getSheep() const { return _sheep; }
	void setMachine(XSheepMachine *machine) { _machine = machine; }

private:
	friend class XSheepMachine;

	const byte *_base;
	int32 _size;
	const byte *_funcStart;
	int32 _funcLength;
	const byte *_ip;
	XSheepMachine *_machine;
	SObject *_sheep;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_SHEEP_CODE_CURSOR_H
