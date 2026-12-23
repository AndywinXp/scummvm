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

#ifndef GK3_SIDNEY_YY_PARSE_H
#define GK3_SIDNEY_YY_PARSE_H

#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

class YyScan;

class YyParse {
public:
	explicit YyParse(int32 size);
	~YyParse();

	int yyParse(YyScan *scanner);

private:
	enum ParseStep {
		kStepPush,
		kStepDecide,
		kStepReduce,
		kStepGoto,
		kStepError,
		kStepRecover
	};

	YyScan *_scanner;
	int32 _stackSize;
	bool _firstTime;
	bool _ownsStacks;
	int16 *_stateStackBase;
	int16 *_stateStackTop;
	intptr *_valueStackBase;
	intptr *_valueStackTop;
	intptr *_rhsValues;
	int32 _lookahead;
	intptr _lookaheadValue;
	intptr _reducedValue;
	int32 _errorCount;
	int32 _errorState;
	int32 _state;
	int32 _currentSymbol;
	Common::String _attrText;
	Common::String _nameText;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_YY_PARSE_H
