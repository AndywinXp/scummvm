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

#ifndef GK3_SHEEP_COMPILER_H
#define GK3_SHEEP_COMPILER_H

#include "common/array.h"
#include "common/memstream.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"
#include "common/util.h"

#include "gk3/sheep/object.h"

namespace Gk3 {

class SCompileContext;
class SCompiler;
class SLexer;
class SParser;
class SysExports;
class ZReporter;

class SCompilerBase {
public:
	SCompilerBase();
	virtual ~SCompilerBase();

	virtual void setContext(SCompileContext *context);
	virtual void attach(SCompileContext *context);
	virtual bool isAttached();

protected:
	SCompileContext *_context;
};

class SCodeGen : public SSection, public SCompilerBase {
public:
	explicit SCodeGen(int mode);
	~SCodeGen() override;

	void write(Common::WriteStream *stream) override;
	int32 getSize() override;
	int32 getHeaderSize() override;
	void writeHeader(Common::WriteStream *stream) override;
	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	void emitOpcode(byte opcode);
	int32 getCodeSize() const;
	int32 addStringConstant(const char *text);
	void updateActiveSections();

	void setCurrentLine(int32 line) { _currentLine = line; }
	void setLineStarted(bool lineStarted) { _lineStarted = lineStarted; }
	SSysImportSection *getSysImports() { return &_sysImports; }
	SVariableSection *getVariables() { return &_variables; }
	SFunctionSection *getFunctions() { return &_functions; }
	SExportSection *getExports() { return &_exports; }
	SCodeSection *getCode() { return &_code; }

private:
	SObjectHeader _header;
	SSysImportSection _sysImports;
	SSheepImportSection _sheepImports;
	SExportSection _exports;
	SStringSection _strings;
	SVariableSection _variables;
	SFunctionSection _functions;
	SCodeSection _code;
	SDebugSection _debug;
	int _mode;
	bool _lineStarted;
	int32 _currentLine;
	SSection *_sectionPtrs[8];
	SSection *_activeSections[8];
	int32 _activeCount;
};

class SCompileMessage : public SMessage, public SCompilerBase {
public:
	SCompileMessage();
	~SCompileMessage() override;

	void beginMessage() override;
};

class SCompileContext {
public:
	SCompileContext();
	virtual ~SCompileContext();

	void bindComponents();
	bool hasAllComponents();

	SCompileMessage *getMessage() { return &_message; }
	ZReporter *getReporter() const { return _reporter; }

private:
	friend class SCompileMessage;
	friend class SCompiler;
	friend class SLexer;
	friend class SParser;

	SCompileMessage _message;
	char _contextText[13];
	const char *_name;
	Common::MemoryReadStream *_source;
	SLexer *_lexer;
	SParser *_parser;
	SCodeGen *_codeGen;
	SysExports *_sysExports;
	SCompiler *_compiler;
	ZReporter *_reporter;
};

enum SymbolKind {
	kSymbolKindAny = 0,
	kSymbolKindUserId = 1,
	kSymbolKindSystemId = 2,
	kSymbolKindString = 3,
	kSymbolKindLabel = 4,
	kSymbolKindFunction = 5,
	kSymbolKindVariable = 6,
	kSymbolKindImport = 7
};

struct SSymbol {
	SSymbol();
	SSymbol(int32 symbolKind, const char *symbolText, int32 symbolLine, int32 symbolColumn);
	SSymbol(const SSymbol &other) = default;

	SSymbol &operator=(const SSymbol &other);

	bool matches(const SSymbol *other) const;
	static const char *getSymbolKindName(int32 kind);

	Common::String text;
	int32 kind;
	int32 occurrences;
	int32 references;
	int32 value;
	int32 pendingFixup;
	int32 line;
	int32 column;
};

class SSymbolTable {
public:
	SSymbolTable();
	virtual ~SSymbolTable();

	int32 addSymbol(int32 kind, const char *text, int32 line, int32 column);
	SSymbol &getSymbol(int32 index);

private:
	Common::Array<SSymbol> _symbols;
};

class SCompiler : public SCompilerBase {
public:
	SCompiler(int mode, int functionSet, SysExports *sysExports);
	~SCompiler() override;

	bool compile(const char *name, Common::MemoryReadStream *source, ZReporter *reporter);
	void writeOutput(Common::WriteStream *sink);
	int32 getOutputSize();

	void defineLabel(int32 symbolIndex, int32 codeOffset, int32 line, int32 column);
	int32 referenceLabel(int32 symbolIndex, int32 codeOffset);
	void defineFunction(int32 symbolIndex, int32 codeOffset, bool exported);
	void addExport(int32 functionOffset);
	void defineVariable(int32 type, int32 symbolIndex, int32 value);
	bool getVariableInfo(int32 symbolIndex, int32 *outType, int32 *outIndex);
	int32 internString(int32 symbolIndex);
	bool resolveCall(int32 symbolIndex, int32 argumentCount, int32 *paramTypes, int32 *returnType, int32 *importIndex);
	int32 addLabelFixup(int32 codeOffset);
	void applyLabelFixups();

	SSymbolTable *getSymbolTable() { return &_symbolTable; }

private:
	int _mode;
	int _functionSet;
	Common::Array<Common::Pair<int32, int32> > _labelFixups;
	Common::Array<int32> _labelSlots;
	SSymbolTable _symbolTable;
	SLexer *_lexer;
	SParser *_parser;
	SCodeGen *_codeGen;
	SysExports *_sysExports;
	SysExports *_ownedSysExports;
};

struct SToken {
	SToken();

	int32 getConstantAs(int32 type, void *out) const;
	int32 getConstantAsInt(int32 *out) const;
	int32 getConstantAsFloat(float *out) const;
	int32 getConstantAsString(int32 *out) const;
	int32 set(int32 tokenId, int32 tokenLine, int32 tokenColumn, int32 tokenCodeOffset);
	void linkCopy(const SToken *source);
	void appendCopy(const SToken *source);
	void freeChain();

	static int32 constantTokenType(int32 tokenId);
	static int32 typeKeywordTokenType(int32 tokenId);
	static bool isConstantToken(int32 tokenId);

	int32 id;
	int32 line;
	int32 column;
	int32 symbolIndex;
	int32 codeOffset;
	SToken *next;
	int32 valueType;
	int32 value;
};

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

#endif // GK3_SHEEP_COMPILER_H
