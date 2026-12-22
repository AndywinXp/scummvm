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

#ifndef GK3_SHEEP_S_PARSER_H
#define GK3_SHEEP_S_PARSER_H

#include "common/scummsys.h"

#include "gk3/sheep/s_compiler_base.h"
#include "gk3/sheep/s_token.h"

namespace Gk3 {

class SCodeGen;
class SCompiler;
class SLexer;
class SMessage;
class ZReporter;

class SParser : public SCompilerBase {
public:
	explicit SParser(int32 stackSize);
	~SParser() override;

	void setContext(SCompileContext *context) override;
	void clearContext();

	void yyerror(int severity, const char *text, const char *where);
	void reportConstantAssignMismatch(int status, int varType, int varSymbol, const SToken *token);
	bool checkAssignExpression(const SToken *variableToken, const SToken *expressionToken);
	bool checkCallArgument(int functionSymbol, int paramType, const SToken *argumentToken, int paramNumber, int stackIndex);
	void declareVariable(int type, int symbolIndex, const SToken *constantToken);
	void defineFunction(int symbolIndex, int codeOffset, bool exported);
	int compileCall(int symbolIndex, SToken *argumentTokens);
	void emitIntOperator(int leftType, int rightType, int opcode, const char *text);
	int emitArithOperator(int leftType, int rightType, int intOpcode, int floatOpcode, const char *text);
	int yyparse();
	int nextToken();
	SToken *getTokenValue();

private:
	friend class SLexer;

	static const int16 kYaccTable0[19];
	static const int16 kYaccTable1[14];
	static const int16 kYaccTable2[535];
	static const int16 kYaccTable3[85];
	static const int16 kYaccTable4[97];
	static const int16 kYaccTable5[93];
	static const int16 kYaccTable6[94];

	SLexer *_lexer;
	SCodeGen *_codeGen;
	SCompiler *_compiler;
	ZReporter *_reporter;
	SMessage *_message;
	int _braceDepth;
	int32 _stackSize;
	bool _firstCall;
	uint16 _parseAction;
	int16 _parseState;
	uint16 *_stateStack;
	SToken *_valueStack;
	uint16 *_statePointer;
	SToken *_valuePointer;
	SToken _lookaheadValue;
	SToken _resultValue;
	SToken *_reduceTop;
	int _lookahead;
	int _errorRecovery;
	int _errorCount;
	int _errorToken;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_PARSER_H
