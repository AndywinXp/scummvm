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
#include "gk3/sidney/cow.h"
#include "gk3/sidney/yy_parse.h"
#include "gk3/sidney/yy_scan.h"

namespace Gk3 {

static const int32 kParseLastStateWithActions = 0x46;
static const int32 kParseLastStateWithDefaults = 0x14;

static const int16 kParseDefaultReductions[20] = {
	117, 116, -1, -7, 7, 6, 5, 4, 3, 13, 12, 11, 10, 9, -11, -15, 16, 15, 14, 8
};

static const int16 kParseLookaheadReductions[18] = {
	261, 117, 264, 117, -1, 1, 0, 0, -1, 1, 276, 114, -1, 1, 276, 115, -1, 1
};

static const int16 kParseActions[400] = {
	-3, -70, 262, 260, -129, 258, -67, 264, -70, 262, -58, -154, -61, -60, -64, -62, -63, -65, 314, 307,
	306, 305, 304, 303, 302, 275, -130, 263, -52, -53, -147, -145, -146, -54, -55, -56, 274, 273, 271, 270,
	269, 268, 267, 266, -132, 261, -5, 257, -6, 257, -7, 257, -8, 257, -128, 259, -9, 257, -160, -120,
	-129, -128, -46, -99, -98, -97, -96, -41, -101, -42, -92, -91, -119, -83, -44, -81, -45, -14, -13, -12,
	-11, -10, -47, -48, -49, -154, -61, -60, -64, -62, -63, -112, -116, -115, -114, -113, -43, -65, 314, 313,
	312, 311, 310, 309, 308, 307, 306, 305, 304, 303, 302, 301, 300, 299, 298, 296, 295, 294, 293, 292,
	291, 290, 289, 288, 287, 286, 285, 282, 281, 280, 279, 278, 277, 265, 259, 258, 257, 256, -160, -120,
	-129, -128, -46, -99, -98, -97, -96, -41, -101, -42, -92, -91, -119, -83, -44, -81, -45, -14, -13, -12,
	-11, -10, -47, -48, -49, -112, -116, -115, -114, -113, -43, 313, 312, 311, 310, 309, 308, 301, 300, 299,
	298, 296, 295, 294, 293, 292, 291, 290, 289, 288, 287, 286, 285, 282, 281, 280, 279, 278, 277, 265,
	259, 258, 257, 256, -151, 276, -150, 257, -149, 257, -40, 257, -143, 257, -127, -52, -53, -147, -145, -146,
	-54, -55, -56, 274, 273, 271, 270, 269, 268, 267, 266, 62, -121, 62, -122, 62, -123, 62, -124, 62,
	-125, 62, -126, 62, -17, 257, -18, 257, -19, 257, -74, 62, -75, 62, -76, 62, -77, 62, -78, 62,
	-53, 267, -35, -34, -36, -37, 315, 297, 296, 295, -32, -31, -33, 297, 296, 295, -30, -29, 284, 283,
	-166, -103, -129, -128, -46, -99, -98, -97, -96, -41, -101, -42, -92, -91, -104, -83, -44, -81, -45, -14,
	-13, -12, -11, -10, -47, -48, -49, -105, -109, -108, -107, -106, -43, 313, 312, 311, 310, 309, 308, 301,
	300, 299, 298, 296, 295, 294, 293, 292, 291, 290, 289, 288, 287, 286, 285, 282, 281, 280, 279, 278,
	277, 265, 259, 258, 257, 256, -28, 32, -71, 62, -72, 62, -73, 62, -79, 62, -27, 62, -82, 62,
	-87, 62, -88, -26, 315, 62, -89, -25, 315, 62, -90, -24, 315, 62, -93, 62, -94, 62, -95, 62,
	-22, 257, -21, 272, -167, 291, -84, 62, -85, 62, -86, 62, -100, 62, -102, 62, -148, 257, -1, 0
};

static const int16 kParseActionIndex[70] = {
	2, 7, 9, 26, 233, 235, 237, 239, 243, 251, 253, 255, 257, 259, 313, 313, 349, 351, 353, 355,
	397, 395, 393, 391, 389, 387, 385, 383, 381, 55, 379, 377, 375, 372, 368, 364, 361, 359, 357, 347,
	278, 273, 266, 55, 55, 261, 249, 247, 245, 241, 223, 213, 55, 211, 209, 207, 205, 171, 98, 57,
	55, 53, 51, 49, 47, 45, 36, 27, 18, 5
};

static const int16 kParseGotoTable[78] = {
	-111, -111, -68, -118, 69, 15, 14, -110, -110, -23, -38, -39, -144, -50, -117, 60, 52, 44, 43, 29,
	15, 14, -4, -69, -131, -66, -133, 2, -2, -134, -51, -136, -135, 50, -137, -138, -139, -140, -141, -20,
	-142, 45, -57, -16, -15, 57, -59, -153, -152, 58, -161, -161, -155, 15, 14, -162, -162, -156, 15, 14,
	-163, -163, -157, 15, 14, -164, -164, -158, 15, 14, -165, -165, -159, 15, 14, -80, -1, 0
};

static const int16 kParseGotoIndex[120] = {
	0, 0, 0, 48, 48, 48, 48, 48, 72, 72, 72, 72, 72, 72, 72, 72, 72, 72, 72, 72,
	72, 72, 72, 72, 72, 72, 67, 67, 67, 62, 62, 62, 62, 62, 62, 62, 62, 57, 57, 57,
	57, 57, 52, 52, 52, 52, 52, 52, 52, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44,
	44, 44, 44, 44, 44, 44, 44, 48, 48, 48, 48, 48, 48, 29, 14, 3, 28, 22, 23, 23,
	26, 30, 30, 32, 32, 32, 32, 32, 32, 34, 40, 35, 35, 35, 36, 37, 38, 24, 46, 46,
	48, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 44, 75, 42, 42, 29, 28, 0, 0
};

static const int16 kParseProductionLengths[118] = {
	0, 0, 0, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3,
	2, 2, 2, 2, 2, 3, 1, 1, 3, 1, 4, 4, 4, 3, 3, 3, 3, 1, 1, 3,
	3, 3, 1, 1, 1, 1, 4, 1, 4, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3, 3, 1, 1, 3, 2, 3, 1,
	2, 1, 2, 1, 1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 5, 2, 2, 2, 1, 2,
	1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 4, 2, 2, 0, 0
};

YyParse::YyParse(int32 size) : _scanner(nullptr), _stackSize(size), _firstTime(true), _ownsStacks(true), _stateStackBase(nullptr), _stateStackTop(nullptr), _valueStackBase(nullptr), _valueStackTop(nullptr), _rhsValues(nullptr), _lookahead(0), _lookaheadValue(0), _reducedValue(0), _errorCount(0), _errorState(0), _state(0), _currentSymbol(0) {
	_stateStackBase = new int16[size + 1];
	_valueStackBase = new intptr[size + 1];
}

YyParse::~YyParse() {
	if (_ownsStacks) {
		delete[] _stateStackBase;
		delete[] _valueStackBase;
	}

	_stateStackBase = nullptr;
}

int YyParse::yyParse(YyScan *scanner) {
	_scanner = scanner;

	if (!scanner)
		error("YyParse::yyParse(): No scanner");

	Cow *cow = g_engine->getSidneyContentParser();

	if (!cow) {
		warning("YyParse::yyParse(): there is no content parser");
		return 1;
	}

	ParseStep step;

	if (_firstTime) {
		_lookahead = -1;
		_stateStackTop = _stateStackBase;
		_errorCount = 0;
		_errorState = 0;
		_valueStackTop = _valueStackBase;
		_state = 0;
		_firstTime = false;
		step = kStepPush;
	} else {
		step = kStepGoto;
	}

	for (;;) {
		switch (step) {
		case kStepPush:
			++_stateStackTop;

			if (_stateStackTop > &_stateStackBase[_stackSize]) {
				_scanner->yyError("Parser stack overflow");
				return 1;
			}

			*_stateStackTop = _state;
			*++_valueStackTop = _reducedValue;
			step = kStepDecide;

			break;
		case kStepDecide: {
			int32 state = _state;

			if ((uint16)state >= kParseLastStateWithActions) {
				_currentSymbol = state - 53;
				step = kStepReduce;

				break;
			}

			const int16 *row = &kParseActions[kParseActionIndex[state]];

			if (*row >= 0) {
				if (_lookahead < 0) {
					_lookahead = _scanner->yyLex();

					if (_lookahead < 0) {
						if (_lookahead == -2)
							return 1;

						_lookahead = 0;
					}

					_lookaheadValue = _scanner->getLval();
				}

				_currentSymbol = _lookahead;

				const int16 *key = row + 1;

				if (_lookahead < *row) {
					int16 value;

					do {
						value = *key;
						key++;
					} while (_currentSymbol < value);
				}

				if (_currentSymbol == *(key - 1)) {
					_state = -1 - row[row - key];
					_reducedValue = _lookaheadValue;
					_lookahead = -1;

					if (_errorState)
						_errorState = _errorState - 1;

					step = kStepPush;

					break;
				}
			}

			if ((uint16)_state < kParseLastStateWithDefaults) {
				int32 production = kParseDefaultReductions[_state];

				_currentSymbol = production;

				if (production >= 0) {
					step = kStepReduce;

					break;
				}

				const int16 *lookaheadRow = &kParseLookaheadReductions[-production - 1];

				if (_lookahead < 0) {
					_lookahead = _scanner->yyLex();

					if (_lookahead < 0) {
						if (_lookahead == -2)
							return 1;

						_lookahead = 0;
					}

					_lookaheadValue = _scanner->getLval();
				}

				int16 symbol = *lookaheadRow;

				_currentSymbol = symbol;

				if (symbol >= 0) {
					int32 lookahead = _lookahead;

					do {
						if (symbol == lookahead)
							break;

						symbol = lookaheadRow[2];
						lookaheadRow += 2;
						_currentSymbol = symbol;
					} while (symbol >= 0);
				}

				_currentSymbol = lookaheadRow[1];
				step = kStepReduce;

				break;
			}

			step = kStepError;

			break;
		}
		case kStepReduce: {
			int32 length = kParseProductionLengths[_currentSymbol];

			_stateStackTop -= length;
			_rhsValues = _valueStackTop;
			_valueStackTop = &_valueStackTop[-length];
			_reducedValue = _valueStackTop[1];
			step = kStepGoto;

			intptr *rhs = _rhsValues;
			Common::String text;

			switch (_currentSymbol) {
			case 0:
				return 0;
			case 1:
				step = kStepError;

				break;
			case 3:
				cow->setBodyColor(1, (int)rhs[0]);

				break;
			case 4:
				cow->setBodyColor(5, (int)rhs[0]);

				break;
			case 5:
				cow->setBodyColor(4, (int)rhs[0]);

				break;
			case 6:
				cow->setBodyColor(2, (int)rhs[0]);

				break;
			case 7:
				cow->setBodyColor(3, (int)rhs[0]);

				break;
			case 8:
			case 0x19:
				text = _nameText;
				cow->addImage(text);
				_nameText.clear();

				break;
			case 9:
				cow->modifyImageAlignment(6, false);

				break;
			case 0xA:
				cow->modifyImageAlignment(5, false);

				break;
			case 0xB:
				cow->modifyImageAlignment(2, false);

				break;
			case 0xC:
				cow->modifyImageAlignment(1, false);

				break;
			case 0xD:
				cow->modifyImageAlignment(4, false);

				break;
			case 0xE:
				cow->modifyImageValue(7, (int)rhs[0], false);

				break;
			case 0xF:
				cow->modifyImageValue(8, (int)rhs[0], false);

				break;
			case 0x10:
				cow->modifyImageValue(9, (int)rhs[0], false);

				break;
			case 0x11:
				cow->modifyImageValue(9, (int)rhs[-1], false);

				break;
			case 0x12:
				cow->modifyImageValue(8, (int)rhs[-1], true);

				break;
			case 0x13:
				cow->modifyImageValue(7, (int)rhs[-1], true);

				break;
			case 0x14:
				cow->modifyImageAlignment(4, true);

				break;
			case 0x15:
				cow->modifyImageAlignment(1, true);

				break;
			case 0x16:
				cow->modifyImageAlignment(2, true);

				break;
			case 0x17:
				cow->modifyImageAlignment(5, true);

				break;
			case 0x18:
				cow->modifyImageAlignment(6, true);

				break;
			case 0x1A:
				text = _nameText;
				cow->addNameLink(text);
				_nameText.clear();
				cow->endLink();

				break;
			case 0x1B:
				cow->endLink();

				break;
			case 0x1C:
				text = _nameText;
				cow->startLink(text);
				_nameText.clear();

				break;
			case 0x1D:
				cow->addHorizontalRule(0, 0);

				break;
			case 0x1E:
				cow->addHorizontalRule(3, (int)rhs[-1]);

				break;
			case 0x1F:
				cow->addHorizontalRule(2, (int)rhs[-1]);

				break;
			case 0x20:
				cow->addHorizontalRule(1, (int)rhs[-1]);

				break;
			case 0x21:
				cow->addHorizontalRule(0, (int)rhs[-1]);

				break;
			case 0x22:
				cow->addHorizontalRule(3, 0);

				break;
			case 0x23:
				cow->addHorizontalRule(2, 0);

				break;
			case 0x24:
				cow->addHorizontalRule(1, 0);

				break;
			case 0x25:
				cow->setParagraph(false, 0);

				break;
			case 0x26:
				cow->setParagraph(true, 0);

				break;
			case 0x27:
				cow->setParagraph(true, 3);

				break;
			case 0x28:
				cow->setParagraph(true, 2);

				break;
			case 0x29:
				cow->setParagraph(true, 1);

				break;
			case 0x2A:
				cow->setItalic(false);

				break;
			case 0x2B:
				cow->setItalic(true);

				break;
			case 0x2C:
				cow->setBold(false);

				break;
			case 0x2D:
				cow->setBold(true);

				break;
			case 0x2E:
				text = _nameText;
				cow->setFont(text);
				_nameText.clear();

				break;
			case 0x2F:
				cow->endFont();

				break;
			case 0x30:
				cow->setFontSize((int)rhs[-1]);

				break;
			case 0x31:
			case 0x42:
				cow->addNumber((int)rhs[0]);

				break;
			case 0x32:
			case 0x41:
				cow->addLineBreak();

				break;
			case 0x33:
			case 0x3A:
				cow->addListItem();

				break;
			case 0x34:
			case 0x3B:
				cow->setList(false, false);

				break;
			case 0x35:
			case 0x3C:
				cow->setList(true, false);

				break;
			case 0x36:
			case 0x3D:
				cow->setList(false, true);

				break;
			case 0x37:
			case 0x3E:
				cow->setList(true, true);

				break;
			case 0x38:
			case 0x3F:
				text = _nameText;
				cow->addText(text);
				_nameText.clear();

				break;
			case 0x39:
			case 0x40:
				text = _attrText;
				cow->addText(text);
				_attrText.clear();

				break;
			case 0x43:
				cow->setBodyColor(3, (int)rhs[-1]);

				break;
			case 0x44:
				cow->setBodyColor(2, (int)rhs[-1]);

				break;
			case 0x45:
				cow->setBodyColor(4, (int)rhs[-1]);

				break;
			case 0x46:
				cow->setBodyColor(5, (int)rhs[-1]);

				break;
			case 0x47:
				text = _nameText;
				cow->setBodyBackground(6, text);
				_nameText.clear();

				break;
			case 0x48:
				cow->setBodyColor(1, (int)rhs[-1]);

				break;
			case 0x49:
				cow->finishBody();

				break;
			case 0x4A:
				_nameText += (const char *)rhs[0];

				break;
			case 0x4B:
				_attrText += (const char *)rhs[0];

				break;
			case 0x4C:
				text = _attrText;
				cow->setTitle(text);
				_attrText.clear();

				break;
			default:
				break;
			}

			break;
		}
		case kStepGoto: {
			int16 top = *_stateStackTop;
			const int16 *first = &kParseGotoTable[kParseGotoIndex[_currentSymbol]];

			_currentSymbol = top;

			const int16 *second = first + 1;
			int16 secondValue = *second;
			const int16 *cursor = second + 1;

			if (top < secondValue) {
				int16 value;

				do {
					value = *cursor;
					cursor++;
				} while (_currentSymbol < value);
			}

			const int16 *found = cursor - 1;
			int16 target;

			if (_currentSymbol == *found)
				target = first[first - found];
			else
				target = *first;

			_state = -1 - target;
			step = kStepPush;

			break;
		}
		case kStepError: {
			int32 errorState = _errorState;

			if (!errorState) {
				++_errorCount;
				_currentSymbol = _lookahead;
				_scanner->yyError("Syntax error");

				if (_currentSymbol == _lookahead) {
					step = kStepRecover;
				} else {
					++_errorState;
					step = kStepDecide;
				}

				break;
			}

			if (errorState <= 0)
				return 1;

			if (errorState <= 2) {
				step = kStepRecover;

				break;
			}

			if (errorState != 3 || !_lookahead)
				return 1;

			_lookahead = -1;
			step = kStepDecide;

			break;
		}
		case kStepRecover: {
			_errorState = 3;

			for (;;) {
				int16 *top = _stateStackTop;

				if (top <= _stateStackBase)
					return 1;

				if ((uint16)*top < kParseLastStateWithActions) {
					const int16 *start = &kParseActions[kParseActionIndex[*top]];
					const int16 *cursor = start;
					int16 value;

					do {
						value = *cursor;
						cursor++;
					} while (value > 256);

					if (*(cursor - 1) == 256) {
						_state = -1 - start[start - cursor];
						step = kStepPush;

						break;
					}
				}

				--_valueStackTop;
				_stateStackTop = top - 1;
			}

			break;
		}
		}
	}
}

} // End of namespace Gk3
