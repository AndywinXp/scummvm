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
#include "common/textconsole.h"

#include "gk3/sheep/s_code_gen.h"
#include "gk3/sheep/s_compile_context.h"
#include "gk3/sheep/s_compiler.h"
#include "gk3/sheep/s_lexer.h"
#include "gk3/sheep/s_parser.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

SLexer::SLexer(int32 textSize) : _codeGen(nullptr), _source(nullptr), _tokenBufferSize(textSize), _startState(0), _bufferedChars(0), _previousChar(10), _line(1), _column(1), _tokenLength(0), _savedChar(0), _tokenText(nullptr), _stateHistory(nullptr) {
	clearContext();
	yyreset();
	_tokenText = new char[_tokenBufferSize + 1]();
	_stateHistory = new int32[_tokenBufferSize + 1]();
}

SLexer::~SLexer() {
	delete[] _stateHistory;
	delete[] _tokenText;
}

void SLexer::setContext(SCompileContext *context) {
	_context = context;

	if (context) {
		_codeGen = context->_codeGen;
		_source = context->_source;
	} else {
		clearContext();
	}
}

void SLexer::clearContext() {
	_codeGen = nullptr;
	_source = nullptr;
}

void SLexer::yyerror(int severity, const char *text, const char *where) {
	if (!_context)
		return;

	SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

	message->setSeverity(severity);
	message->appendPrefix(where);
	message->appendText("'");
	message->appendText(text);
	message->appendText("'");

	if (*_tokenText) {
		message->appendText(" at ");
		message->appendText("'");
		message->appendText(_tokenText);
		message->appendText("'");
	}

	_context->getReporter()->report(message);
}

void SLexer::updatePosition(int ch) {
	if (ch == 10) {
		_column = 1;
		_context->_codeGen->setLineStarted(false);
		_context->_codeGen->setCurrentLine(_line);
	} else {
		_column++;
	}
}

int SLexer::yyreset() {
	_bufferedChars = 0;
	_startState = 0;
	_previousChar = 10;
	_column = 1;
	_line = 1;
	_tokenLength = 0;
	return 1;
}

int SLexer::readSourceByte() {
	if (_source->pos() >= _source->size())
		return -1;

	return _source->readByte();
}

int SLexer::yylex() {
	enum ScanExit {
		kScanExitEnd,
		kScanExitLast,
		kScanExitDead
	};

	int32 tokenLength = _tokenLength;
	bool endReached = false;

	_tokenText[tokenLength] = (char)_savedChar;

	while (true) {
		_tokenLength = tokenLength;

		if (tokenLength > 0) {
			_previousChar = _tokenText[tokenLength - 1];

			do {
				tokenLength--;

				if (_tokenText[tokenLength] == 10)
					_line++;
			} while (tokenLength > 0);
		}

		int32 consumed = _tokenLength;

		_bufferedChars -= consumed;

		if (_bufferedChars > 0)
			memmove(_tokenText, _tokenText + consumed, _bufferedChars);

		int32 length = 0;
		int32 state = kLexTable2[_startState + (_previousChar == 10 ? 1 : 0)];
		ScanExit scanExit = kScanExitEnd;

		_stateHistory[0] = state;

		while (true) {
			int ch;

			if (length >= _tokenBufferSize) {
				yyerror(3, "token buffer overflow", nullptr);
				scanExit = kScanExitDead;
				break;
			}

			if (length >= _bufferedChars) {
				ch = -1;

				if (!endReached)
					ch = readSourceByte();

				if (ch == -1) {
					scanExit = kScanExitEnd;
					break;
				}

				_bufferedChars = length + 1;
				_tokenText[length] = (char)ch;
			} else {
				ch = (byte)_tokenText[length];
			}

			int32 index;

			while (true) {
				index = (ch & 0xFF) + kLexTable6[state];

				if (index <= 481 && kLexTable4[index] == state) {
					state = kLexTable3[index];
					break;
				}

				if (state == 121)
					break;

				state = kLexTable5[state];
			}

			_stateHistory[++length] = state;

			if (state == 121) {
				scanExit = kScanExitDead;
				break;
			}

			if (kLexTable6[state] > 481 && kLexTable5[state] == 121) {
				scanExit = kScanExitLast;
				break;
			}
		}

		if (scanExit == kScanExitEnd) {
			_tokenText[length] = 0;

			if (!length)
				return 0;

			endReached = true;
		}

		if (scanExit != kScanExitDead && state != 121)
			length++;

		int32 back = length - 1;
		int32 rule = -1;

		while (back > 0) {
			int32 historyState = _stateHistory[back];
			int32 first = kLexTable1[historyState];

			if (first < kLexTable1[historyState + 1]) {
				rule = kLexTable0[first] & 0x1FF;
				break;
			}

			back--;
		}

		if (rule < 0) {
			tokenLength = 1;
			continue;
		}

		_tokenLength = back;
		_savedChar = (byte)_tokenText[back];
		_tokenText[back] = 0;

		switch (rule) {
		case 0:
			skipUntil("*/");
			break;
		case 1:
			skipUntil("\n");
			break;
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
		case 9:
		case 10:
		case 11:
		case 12:
		case 13:
		case 14:
		case 15: {
			int32 startColumn = consumeToken(nullptr);
			return _tokenValue.set(260 + rule, _line, startColumn, _codeGen->getCodeSize());
		}
		case 16: {
			int32 startColumn = consumeToken(nullptr);

			_context->_parser->_braceDepth++;
			return _tokenValue.set(123, _line, startColumn, _codeGen->getCodeSize());
		}
		case 17: {
			int32 startColumn = consumeToken(nullptr);

			_context->_parser->_braceDepth--;
			return _tokenValue.set(125, _line, startColumn, _codeGen->getCodeSize());
		}
		case 18: {
			int32 startColumn = consumeToken(nullptr);
			return _tokenValue.set(276, _line, startColumn, _codeGen->getCodeSize());
		}
		case 19: {
			int32 startColumn = consumeToken(nullptr);
			return _tokenValue.set(277, _line, startColumn, _codeGen->getCodeSize());
		}
		case 20: {
			int32 startColumn = consumeToken(nullptr);
			return _tokenValue.set(278, _line, startColumn, _codeGen->getCodeSize());
		}
		case 21:
		case 22: {
			int32 startColumn = consumeToken(nullptr);
			return _tokenValue.set(279, _line, startColumn, _codeGen->getCodeSize());
		}
		case 23: {
			int32 startColumn = consumeToken(nullptr);
			return _tokenValue.set(280, _line, startColumn, _codeGen->getCodeSize());
		}
		case 24: {
			int32 startColumn = consumeToken(nullptr);
			return _tokenValue.set(281, _line, startColumn, _codeGen->getCodeSize());
		}
		case 25: {
			int32 startColumn = consumeToken(nullptr);
			return _tokenValue.set((int8)_tokenText[0], _line, startColumn, _codeGen->getCodeSize());
		}
		case 26: {
			int32 startColumn = consumeToken(nullptr);
			int32 symbolColumn = _column;
			int32 symbolLine = _line;

			_tokenValue.symbolIndex = _context->_compiler->getSymbolTable()->addSymbol(kSymbolKindSystemId, _tokenText, symbolLine, symbolColumn);
			return _tokenValue.set(260, _line, startColumn, _codeGen->getCodeSize());
		}
		case 27: {
			int32 startColumn = consumeToken(nullptr);
			int32 symbolColumn = _column;
			int32 symbolLine = _line;

			_tokenValue.symbolIndex = _context->_compiler->getSymbolTable()->addSymbol(kSymbolKindUserId, _tokenText, symbolLine, symbolColumn);
			return _tokenValue.set(261, _line, startColumn, _codeGen->getCodeSize());
		}
		case 28:
		case 29: {
			int32 startColumn = consumeToken(nullptr);
			int64 parsed = strtoll(_tokenText, nullptr, 0);

			if (parsed > 2147483647 || parsed < -2147483647 - 1) {
				yyerror(1, "integer constant is out of range, using 0 instead", nullptr);
				parsed = 0;
			}

			_tokenValue.value = (int32)parsed;
			return _tokenValue.set(257, _line, startColumn, _codeGen->getCodeSize());
		}
		case 30:
		case 31:
		case 32: {
			int32 startColumn = consumeToken(nullptr);
			double parsed = strtod(_tokenText, nullptr);
			float floatValue = (float)parsed;

			if (parsed > 1.7976931348623157e308 || parsed < -1.7976931348623157e308) {
				yyerror(1, "float constant is out of range, using 0.0 instead", nullptr);
				floatValue = 0.0f;
			}

			memcpy(&_tokenValue.value, &floatValue, sizeof(floatValue));
			return _tokenValue.set(258, _line, startColumn, _codeGen->getCodeSize());
		}
		case 33: {
			char buffer[512];
			Common::String accumulated;
			int32 startColumn = _column + 1;
			int32 startLine = _line;
			char *cursor = buffer + 1;
			int32 count = 1;
			bool flushed = false;
			int result;

			buffer[0] = '"';
			buffer[511] = 0;

			while (true) {
				result = readStringChar('"', '\\');

				if (result < 0)
					break;

				*cursor = (char)result;

				if (count < 0x1FE) {
					cursor++;
					count++;
				} else {
					accumulated += buffer;
					count = 0;
					cursor = buffer;
					flushed = true;
				}
			}

			*cursor = '"';
			cursor[1] = 0;

			if (result == -2) {
				memcpy(_tokenText, "<end-of-line/file>", 19);
				yyerror(1, Common::String::format("string started on (%d,%d) has no closing quote on this line", (int)startLine, (int)startColumn).c_str(), nullptr);
			}

			int32 symbolIndex;

			if (flushed) {
				accumulated += buffer;
				symbolIndex = _context->_compiler->getSymbolTable()->addSymbol(kSymbolKindString, accumulated.c_str(), _line, _column);
			} else {
				symbolIndex = _context->_compiler->getSymbolTable()->addSymbol(kSymbolKindString, buffer, _line, _column);
			}

			_tokenValue.symbolIndex = symbolIndex;
			return _tokenValue.set(259, _line, _column, _codeGen->getCodeSize());
		}
		case 34: {
			char buffer[512];
			Common::String accumulated;
			int32 startColumn = _column + 2;
			int32 startLine = _line;
			char *cursor = buffer + 1;
			int32 count = 1;
			bool flushed = false;
			int depth = 0;
			int previous = 0;

			buffer[0] = '"';
			buffer[511] = 0;

			while (true) {
				previous = readNestedChar(previous, &depth);

				if (previous < 0)
					break;

				*cursor = (char)previous;

				if (count < 0x1FE) {
					cursor++;
					count++;
				} else {
					accumulated += buffer;
					cursor = buffer;
					count = 0;
					flushed = true;
				}
			}

			if (previous == -2) {
				*cursor = '"';
				cursor[1] = 0;
				memcpy(_tokenText, "<end-of-line/file>", 19);
				yyerror(1, Common::String::format("string started on (%d,%d) has no closing quote on this line", (int)startLine, (int)startColumn).c_str(), nullptr);
			} else {
				if (cursor == buffer) {
					if (!accumulated.empty())
						accumulated.setChar('"', accumulated.size() - 1);
				} else {
					*(cursor - 1) = '"';
				}

				*cursor = 0;
			}

			int32 symbolIndex;

			if (flushed) {
				accumulated += buffer;
				symbolIndex = _context->_compiler->getSymbolTable()->addSymbol(kSymbolKindString, accumulated.c_str(), _line, _column);
			} else {
				symbolIndex = _context->_compiler->getSymbolTable()->addSymbol(kSymbolKindString, buffer, _line, _column);
			}

			_tokenValue.symbolIndex = symbolIndex;
			return _tokenValue.set(259, _line, _column, _codeGen->getCodeSize());
		}
		case 35:
			consumeToken(nullptr);
			break;
		case 36:
			yyerror(1, "found a null in stream", nullptr);
			break;
		case 37:
			yyerror(1, "unrecognized token", nullptr);
			break;
		default:
			break;
		}

		_tokenText[_tokenLength] = (char)_savedChar;
		tokenLength = _tokenLength;
	}
}

int SLexer::yyinput() {
	int ch;

	if (_bufferedChars <= _tokenLength) {
		ch = readSourceByte();
	} else {
		_bufferedChars--;
		memmove(&_tokenText[_tokenLength], &_tokenText[_tokenLength + 1], _bufferedChars - _tokenLength);
		ch = (int)(int8)_savedChar;
		terminateToken();
	}

	_previousChar = ch;

	if (ch == 10)
		_line++;

	return ch;
}

void SLexer::terminateToken() {
	_savedChar = (byte)_tokenText[_tokenLength];
	_tokenText[_tokenLength] = 0;
}

int SLexer::yyunput(int ch) {
	if (_bufferedChars < _tokenBufferSize) {
		if (_bufferedChars > _tokenLength) {
			_tokenText[_tokenLength] = (char)_savedChar;
			memmove(&_tokenText[_tokenLength + 1], &_tokenText[_tokenLength], _bufferedChars - _tokenLength);
			_tokenText[_tokenLength] = 0;
		}

		_bufferedChars++;
		_savedChar = (byte)ch;

		if (ch == 10)
			_line--;
	} else {
		yyerror(3, "push-back buffer overflow", nullptr);
	}

	return ch;
}

void SLexer::skipUntil(const char *terminator) {
	const char *cursor = terminator;

	if (!*terminator)
		return;

	while (true) {
		int ch = yyinput();

		updatePosition(ch);

		if (ch == -1)
			break;

		int expected = *cursor++;

		if (ch != expected) {
			cursor = terminator;

			if (ch == *terminator)
				cursor = terminator + 1;
		}

		if (!*cursor)
			return;
	}

	if (*terminator != 10 || terminator[1])
		yyerror(1, "end of file in comment", nullptr);
}

int SLexer::readStringChar(int quote, int escape) {
	int ch = yyinput();

	if (ch == quote) {
		updatePosition(ch);
		return -1;
	}

	while (true) {
		if (ch <= 0 || ch == 10) {
			yyunput(ch);
			return -2;
		}

		if (ch != escape) {
			updatePosition(ch);
			return ch;
		}

		updatePosition(ch);

		int next = yyinput();
		int result = next;

		if (next > 102) {
			if (next == 'n') {
				result = 10;
			} else if (next == 'r') {
				result = 13;
			} else if (next == 't') {
				result = 9;
			} else if (next == 'v') {
				result = 11;
			} else if (next == 120) {
				updatePosition(120);

				int value = 0;
				int digits = 1;
				int digit;

				while (true) {
					int hexChar = yyinput();

					digit = hexChar;

					if (hexChar >= 48 && hexChar <= 57) {
						updatePosition(hexChar);
						digit -= 48;
					} else if (hexChar >= 97 && hexChar <= 102) {
						updatePosition(hexChar);
						digit -= 87;
					} else if (hexChar >= 65 && hexChar <= 70) {
						updatePosition(hexChar);
						digit -= 55;
					} else {
						break;
					}

					value = digit + 16 * value;
					digits++;

					if (digits > 3)
						break;
				}

				yyunput(digit);

				if (digits == 1)
					return 120;

				if (value > 255) {
					yyerror(1, "hex character constant too large, clamping to 0xFF", nullptr);
					return 255;
				}

				return value;
			}

			updatePosition(result);
			return result;
		}

		if (next == 102) {
			updatePosition(12);
			return 12;
		}

		if (next != 10) {
			if (next != 13) {
				if (next <= 47) {
					updatePosition(result);
					return result;
				}

				if (next <= 55) {
					updatePosition(next);

					int value = next - 48;
					int digits = 1;
					int octalChar;

					while (true) {
						octalChar = yyinput();

						if (octalChar < 48 || octalChar > 55 || digits > 3)
							break;

						updatePosition(octalChar);
						value = octalChar + 8 * value - 48;
						digits++;
					}

					yyunput(octalChar);

					if (value > 255) {
						yyerror(1, "octal character constant too large, clamping to 0513 (0xFF)", nullptr);
						return 255;
					}

					return value;
				}

				if (next != 97) {
					if (next == 98) {
						updatePosition(8);
						return 8;
					}

					updatePosition(result);
					return result;
				}

				updatePosition(7);
				return 7;
			}

			yyinput();
		}

		updatePosition(10);
		ch = yyinput();

		if (ch == quote) {
			updatePosition(ch);
			return -1;
		}
	}
}

int SLexer::readNestedChar(int previous, int *depth) {
	int ch = yyinput();

	if (ch <= 0) {
		yyunput(ch);
		return -2;
	}

	updatePosition(ch);

	if (previous == 124) {
		if (ch != 60)
			return ch;

		(*depth)++;
	}

	if (previous == 62 && ch == 124) {
		if (!*depth)
			return -1;

		(*depth)--;
	}

	return ch;
}

void SLexer::yyless(int length) {
	if (length >= 0 && length <= _bufferedChars) {
		_tokenText[_tokenLength] = (char)_savedChar;
		_tokenLength = length;
		terminateToken();
	}
}

int SLexer::consumeToken(const char *text) {
	const char *cursor = text;

	if (!text)
		cursor = _tokenText;

	int column = _column;

	while (*cursor) {
		updatePosition(*cursor);
		cursor++;
	}

	return column;
}

} // End of namespace Gk3
