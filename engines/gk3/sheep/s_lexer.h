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

#ifndef GK3_SHEEP_S_LEXER_H
#define GK3_SHEEP_S_LEXER_H

#include "common/memstream.h"
#include "common/scummsys.h"

#include "gk3/sheep/s_compiler_base.h"
#include "gk3/sheep/s_token.h"

namespace Gk3 {

class SCodeGen;

class SLexer : public SCompilerBase {
public:
	explicit SLexer(int32 textSize);
	~SLexer() override;

	void setContext(SCompileContext *context) override;
	void clearContext();

	void yyerror(int severity, const char *text, const char *where);
	void updatePosition(int ch);
	int yyreset();
	int yylex();
	int yyinput();
	void terminateToken();
	int yyunput(int ch);
	void skipUntil(const char *terminator);
	int readStringChar(int quote, int escape);
	int readNestedChar(int previous, int *depth);
	void yyless(int length);
	int consumeToken(const char *text);

	SToken *getTokenValue() { return &_tokenValue; }
	int32 getLine() const { return _line; }
	int32 getColumn() const { return _column; }

private:
	friend class SParser;

	static const int32 kLexTable0[152];
	static const int32 kLexTable1[122];
	static const int32 kLexTable2[3];
	static const int32 kLexTable3[483];
	static const int32 kLexTable4[483];
	static const int32 kLexTable5[122];
	static const int32 kLexTable6[123];

	int readSourceByte();

	SCodeGen *_codeGen;
	Common::MemoryReadStream *_source;
	SToken _tokenValue;
	int32 _tokenBufferSize;
	int _startState;
	int32 _bufferedChars;
	int _previousChar;
	int _line;
	int _column;
	int32 _tokenLength;
	byte _savedChar;
	char *_tokenText;
	int32 *_stateHistory;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_LEXER_H
