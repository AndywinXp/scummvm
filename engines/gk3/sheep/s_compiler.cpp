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

#include "gk3/sheep/s_code_gen.h"
#include "gk3/sheep/s_compile_context.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_compiler.h"
#include "gk3/sheep/s_lexer.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/s_parser.h"
#include "gk3/sheep/s_symbol.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

SCompiler::SCompiler(int mode, int functionSet, SysExports *sysExports) : _mode(mode), _functionSet(functionSet), _ownedSysExports(nullptr) {
	_lexer = new SLexer(100);
	_parser = new SParser(150);
	_codeGen = new SCodeGen(_mode);

	if (!sysExports) {
		_ownedSysExports = new SysExports();
		sysExports = _ownedSysExports;
	}

	_sysExports = sysExports;
}

SCompiler::~SCompiler() {
	delete _lexer;
	delete _parser;
	delete _codeGen;
	delete _ownedSysExports;
}

bool SCompiler::compile(const char *name, Common::MemoryReadStream *source, ZReporter *reporter) {
	SCompileContext context;

	context._name = name;
	context._source = source;
	context._lexer = _lexer;
	context._parser = _parser;
	context._codeGen = _codeGen;
	context._sysExports = _sysExports;
	context._compiler = this;
	context._reporter = reporter;
	context.bindComponents();
	_parser->yyparse();

	bool result = true;

	if (reporter->getErrors() <= 0 && reporter->getFatals() <= 0) {
		applyLabelFixups();
	} else {
		reporter->reset();
		_labelFixups.clear();
		_labelSlots.clear();
		result = false;
	}

	return result;
}

void SCompiler::writeOutput(Common::WriteStream *sink) {
	_codeGen->write(sink);
}

int32 SCompiler::getOutputSize() {
	return _codeGen->getSize();
}

void SCompiler::defineLabel(int32 symbolIndex, int32 codeOffset, int32 line, int32 column) {
	SSymbol &symbol = _symbolTable.getSymbol(symbolIndex);

	if (symbol.kind == kSymbolKindUserId) {
		symbol.kind = kSymbolKindLabel;
		symbol.value = codeOffset;
	} else if (symbol.kind != kSymbolKindLabel) {
		SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("label '");
		message->appendSymbol(symbol);
		message->appendText("' already being used as a ");
		message->appendText(SSymbol::getSymbolKindName(symbol.kind));
		_context->getReporter()->report(message);
	} else if (symbol.value != -1) {
		SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("label '");
		message->appendSymbol(symbol);
		message->appendText("' already exists at (line ");
		message->appendInt(symbol.line);
		message->appendText(", col ");
		message->appendInt(symbol.column);
		message->appendText(")");
		_context->getReporter()->report(message);
	} else {
		symbol.value = codeOffset;

		if (symbol.pendingFixup < 0 || (uint32)symbol.pendingFixup >= _labelSlots.size())
			warning("SCompiler::defineLabel(): label slot %d out of range", symbol.pendingFixup);
		else
			_labelSlots[symbol.pendingFixup] = codeOffset;

		symbol.pendingFixup = -1;
		symbol.line = line;
		symbol.column = column;
	}
}

int32 SCompiler::referenceLabel(int32 symbolIndex, int32 codeOffset) {
	int32 result = -1;
	SSymbol &symbol = _symbolTable.getSymbol(symbolIndex);

	if (symbol.kind == kSymbolKindUserId) {
		symbol.kind = kSymbolKindLabel;
		symbol.pendingFixup = addLabelFixup(codeOffset);
		symbol.references++;
		return result;
	}

	if (symbol.kind == kSymbolKindLabel) {
		if (symbol.value == -1)
			_labelFixups.push_back(Common::Pair<int32, int32>(codeOffset, symbol.pendingFixup));
		else
			result = symbol.value;

		symbol.references++;
		return result;
	}

	SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

	message->setSeverity(SMessage::kSeverityError);
	message->appendText("cannot goto '");
	message->appendSymbol(symbol);
	message->appendText("' (it's a ");
	message->appendText(SSymbol::getSymbolKindName(symbol.kind));
	message->appendText(")");
	_context->getReporter()->report(message);
	return result;
}

void SCompiler::defineFunction(int32 symbolIndex, int32 codeOffset, bool exported) {
	SSymbol &symbol = _symbolTable.getSymbol(symbolIndex);

	if (symbol.kind == kSymbolKindUserId) {
		SFunctionEntry record;
		int32 outOffset;
		int32 outIndex;

		record.setName(symbol.text.c_str());
		record.setReturnType(0);
		record.setCodeOffset(codeOffset);
		_context->_codeGen->getFunctions()->addRecord(record, &outOffset, &outIndex);

		if (exported)
			addExport(outOffset);

		symbol.references++;
		symbol.value = codeOffset;
		symbol.kind = kSymbolKindFunction;
	} else if (symbol.kind == kSymbolKindFunction) {
		SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("function '");
		message->appendSymbol(symbol);
		message->appendText("' already exists at (line ");
		message->appendInt(symbol.line);
		message->appendText(", col ");
		message->appendInt(symbol.column);
		message->appendText(")");
		_context->getReporter()->report(message);
	} else {
		SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("function '");
		message->appendSymbol(symbol);
		message->appendText("' already being used as a ");
		message->appendText(SSymbol::getSymbolKindName(symbol.kind));
		_context->getReporter()->report(message);
	}
}

void SCompiler::addExport(int32 functionOffset) {
	SExportEntry record(functionOffset);
	int32 outOffset;
	int32 outIndex;

	_context->_codeGen->getExports()->addRecord(record, &outOffset, &outIndex);
}

void SCompiler::defineVariable(int32 type, int32 symbolIndex, int32 value) {
	SSymbol &symbol = _symbolTable.getSymbol(symbolIndex);

	if (symbol.kind == kSymbolKindUserId) {
		if (type == 3)
			value = internString(value);

		SVariableEntry record;
		int32 outOffset;
		int32 outIndex;

		record.setName(symbol.text.c_str());
		record.setType(type);
		record.setValue(value);
		_context->_codeGen->getVariables()->addRecord(record, &outOffset, &outIndex);
		symbol.kind = kSymbolKindVariable;
		symbol.value = outIndex;
	} else if (symbol.kind == kSymbolKindVariable) {
		SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("variable '");
		message->appendSymbol(symbol);
		message->appendText("' already exists at (line ");
		message->appendInt(symbol.line);
		message->appendText(", col ");
		message->appendInt(symbol.column);
		message->appendText(")");
		_context->getReporter()->report(message);
	} else {
		SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("variable '");
		message->appendSymbol(symbol);
		message->appendText("' already being used as a ");
		message->appendText(SSymbol::getSymbolKindName(symbol.kind));
		_context->getReporter()->report(message);
	}
}

bool SCompiler::getVariableInfo(int32 symbolIndex, int32 *outType, int32 *outIndex) {
	SSymbol &symbol = _symbolTable.getSymbol(symbolIndex);

	if (symbol.kind == kSymbolKindVariable) {
		*outIndex = symbol.value;
		*outType = _context->_codeGen->getVariables()->getEntry(symbol.value).getType();
		return true;
	}

	SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

	message->setSeverity(SMessage::kSeverityError);

	if (symbol.kind == kSymbolKindUserId) {
		message->appendText("user identifier '");
		message->appendSymbol(symbol);
		message->appendText("' not found in symbol definitions");
	} else {
		message->appendText("variable '");
		message->appendSymbol(symbol);
		message->appendText("' already being used as a ");
		message->appendText(SSymbol::getSymbolKindName(symbol.kind));
	}

	_context->getReporter()->report(message);
	return false;
}

int32 SCompiler::internString(int32 symbolIndex) {
	SSymbol &symbol = _symbolTable.getSymbol(symbolIndex);

	if (symbol.value == -1) {
		Common::String stripped;

		if (symbol.text.size() >= 2)
			stripped = Common::String(symbol.text.c_str() + 1, symbol.text.size() - 2);
		else
			warning("SCompiler::internString(): string constant '%s' has no quotes", symbol.text.c_str());

		symbol.value = _context->_codeGen->addStringConstant(stripped.c_str());
	}

	symbol.references++;
	return symbol.value;
}

bool SCompiler::resolveCall(int32 symbolIndex, int32 argumentCount, int32 *paramTypes, int32 *returnType, int32 *importIndex) {
	SSymbol &symbol = _symbolTable.getSymbol(symbolIndex);
	SImportEntry record;
	int32 paramCount = 0;

	if (symbol.kind == kSymbolKindImport) {
		record = _context->_codeGen->getSysImports()->getEntry(symbol.value);
		paramCount = record.getParamCount();
	} else {
		const SysExport *found = _context->_sysExports->findExport(symbol.text.c_str(), (uint32)symbol.text.size());

		if (!found) {
			SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

			message->setSeverity(SMessage::kSeverityError);
			message->appendText("system function '");
			message->appendSymbol(symbol);
			message->appendText("' not found in export table");
			_context->getReporter()->report(message);
			return false;
		}

		if (found->level > _functionSet) {
			SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

			message->setSeverity(SMessage::kSeverityError);
			message->appendText("system function '");
			message->appendText(found->name);
			message->appendText("' is an illegal call in this build mode");
			_context->getReporter()->report(message);
		}

		paramCount = found->getParamCount();
		record.setReturnType(found->returnType);
		record.setName(found->name);

		for (int32 i = 0; i < paramCount; i++)
			record.addParamType(found->paramTypes[i]);

		int32 outOffset;
		int32 outIndex;

		symbol.kind = kSymbolKindImport;
		_context->_codeGen->getSysImports()->addRecord(record, &outOffset, &outIndex);
		symbol.value = outIndex;
	}

	if (argumentCount != paramCount) {
		SMessage *message = _context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);

		if (argumentCount >= paramCount)
			message->appendText("too many parameters in call to function '");
		else
			message->appendText("too few parameters in call to function '");

		message->appendSymbol(symbol);
		message->appendText("' (function takes ");
		message->appendInt(paramCount);
		message->appendText(" parameters)");
		_context->getReporter()->report(message);
		return false;
	}

	symbol.references++;
	*importIndex = symbol.value;

	SImportEntry imported = _context->_codeGen->getSysImports()->getEntry(*importIndex);

	*returnType = imported.getReturnType();

	if (argumentCount)
		memcpy(paramTypes, imported.getParamTypes(), sizeof(int32) * argumentCount);

	return true;
}

int32 SCompiler::addLabelFixup(int32 codeOffset) {
	int32 slot = (int32)_labelSlots.size();

	_labelSlots.push_back(-1);
	_labelFixups.push_back(Common::Pair<int32, int32>(codeOffset, slot));
	return slot;
}

void SCompiler::applyLabelFixups() {
	SCodeSection *code = _context->_codeGen->getCode();

	for (uint32 i = 0; i < _labelFixups.size(); i++) {
		int32 slot = _labelFixups[i].second;

		if (slot < 0 || (uint32)slot >= _labelSlots.size()) {
			warning("SCompiler::applyLabelFixups(): label slot %d out of range", slot);
			continue;
		}

		code->patchInt(_labelFixups[i].first, _labelSlots[slot]);
	}

	_labelFixups.clear();
	_labelSlots.clear();
}

SCompilerBase::SCompilerBase() : _context(nullptr) {
}

SCompilerBase::~SCompilerBase() {
}

void SCompilerBase::setContext(SCompileContext *context) {
	_context = context;
}

void SCompilerBase::attach(SCompileContext *context) {
	setContext(context);
}

bool SCompilerBase::isAttached() {
	return _context && _context->hasAllComponents();
}

SCompileMessage::SCompileMessage() {
}

SCompileMessage::~SCompileMessage() {
}

void SCompileMessage::beginMessage() {
	reset();
	_origin = kOriginCompiler;

	int32 line = _context->_lexer->getLine();
	int32 column = _context->_lexer->getColumn();

	applyManipulator(kManipulatorLocation);
	appendText("'");
	appendText(_context->_name);
	appendText("' (line ");
	appendInt(line);
	appendText(", col ");
	appendInt(column);
	appendText(") <");
	appendText(_context->_contextText);
	appendText(">");
	applyManipulator(kManipulatorText);
}

SCompileContext::SCompileContext() : _name(nullptr), _source(nullptr), _lexer(nullptr), _parser(nullptr), _codeGen(nullptr), _sysExports(nullptr), _compiler(nullptr), _reporter(nullptr) {
	memset(_contextText, 0, sizeof(_contextText));
}

SCompileContext::~SCompileContext() {
	if (_lexer)
		_lexer->setContext(nullptr);

	if (_parser)
		_parser->setContext(nullptr);

	if (_codeGen)
		_codeGen->setContext(nullptr);

	if (_compiler)
		_compiler->setContext(nullptr);
}

void SCompileContext::bindComponents() {
	_message.setContext(this);
	_lexer->attach(this);
	_parser->attach(this);
	_codeGen->attach(this);
	_compiler->attach(this);
}

bool SCompileContext::hasAllComponents() {
	return _name && *_name && _source && _lexer && _parser && _codeGen && _sysExports && _compiler && _reporter;
}

SCodeGen::SCodeGen(int mode) : _mode(mode), _lineStarted(false), _currentLine(1), _activeCount(0) {
	SComponent::setName(_tag, SObjectData::getComponentName(0));

	_sectionPtrs[0] = &_sysImports;
	_sectionPtrs[1] = &_sheepImports;
	_sectionPtrs[2] = &_exports;
	_sectionPtrs[3] = &_strings;
	_sectionPtrs[4] = &_variables;
	_sectionPtrs[5] = &_functions;
	_sectionPtrs[6] = &_code;

	if (mode)
		_sectionPtrs[7] = nullptr;
	else
		_sectionPtrs[7] = &_debug;

	memset(_activeSections, 0, sizeof(_activeSections));

	SStringEntry record("");
	int32 outOffset;
	int32 outIndex;

	_strings.addRecord(record, &outOffset, &outIndex);
}

SCodeGen::~SCodeGen() {
}

void SCodeGen::write(Common::WriteStream *stream) {
	updateActiveSections();
	SSection::write(stream);
}

int32 SCodeGen::getSize() {
	updateActiveSections();
	return SSection::getSize();
}

int32 SCodeGen::getHeaderSize() {
	if (_mode == 2)
		return 0;

	return _header.getSize();
}

void SCodeGen::writeHeader(Common::WriteStream *stream) {
	if (_mode != 2)
		_header.write(stream);
}

void SCodeGen::emitOpcode(byte opcode) {
	if (!_lineStarted) {
		_debug.addLineEntry(getCodeSize(), _currentLine + 1);
		_lineStarted = true;
	}

	_code.appendByte(opcode);
}

int32 SCodeGen::getCodeSize() const {
	return _code.getCodeSize();
}

int32 SCodeGen::getEntryCount() {
	return _activeCount;
}

int32 SCodeGen::getEntriesSize() {
	int32 size = 0;

	for (int32 i = 0; i < _activeCount; i++)
		size += _activeSections[i]->getSize();

	return size;
}

int32 SCodeGen::getEntrySize(int32 index) {
	return _activeSections[index]->getSize();
}

void SCodeGen::writeEntries(Common::WriteStream *stream) {
	for (int32 i = 0; i < _activeCount; i++)
		_activeSections[i]->write(stream);
}

void SCodeGen::updateActiveSections() {
	_activeCount = 0;

	for (int32 i = 0; i < 8; i++) {
		if (_sectionPtrs[i] && _sectionPtrs[i]->getSize())
			_activeSections[_activeCount++] = _sectionPtrs[i];
	}
}

int32 SCodeGen::addStringConstant(const char *text) {
	SStringEntry record(text);
	int32 outOffset;
	int32 outIndex;

	_strings.addRecord(record, &outOffset, &outIndex);
	return outOffset;
}

SSymbol::SSymbol() : kind(0), occurrences(0), references(0), value(0), pendingFixup(0), line(0), column(0) {
}

SSymbol::SSymbol(int32 symbolKind, const char *symbolText, int32 symbolLine, int32 symbolColumn) : text(symbolText), kind(symbolKind), occurrences(1), references(0), value(-1), pendingFixup(-1), line(symbolLine), column(symbolColumn) {
}

SSymbol &SSymbol::operator=(const SSymbol &other) {
	if (this != &other) {
		text = other.text;
		kind = other.kind;
		occurrences = other.occurrences;
		references = other.references;
		value = other.value;
		pendingFixup = other.pendingFixup;
		line = other.line;
		column = other.column;
	}

	return *this;
}

bool SSymbol::matches(const SSymbol *other) const {
	if (strcmp(text.c_str(), other->text.c_str()) != 0)
		return false;

	if (kind == 0)
		return true;

	if (other->kind == 0 || kind == other->kind)
		return true;

	return false;
}

const char *SSymbol::getSymbolKindName(int32 kind) {
	static const char *const kSymbolKindNames[8] = {
		"<any>", "user identifier", "system identifier", "string constant", "label", "function", "variable", "system import"
	};

	if (kind < 0 || kind > 7) {
		warning("SSymbol::getSymbolKindName(): kind %d out of range", kind);
		return "";
	}

	return kSymbolKindNames[kind];
}

SSymbolTable::SSymbolTable() {
	SSymbol empty;

	empty.value = 0;
	empty.pendingFixup = -1;
	empty.line = -1;
	empty.column = -1;
	empty.kind = kSymbolKindString;
	empty.occurrences = 1;
	empty.references = 1;
	_symbols.push_back(empty);
}

SSymbolTable::~SSymbolTable() {
}

int32 SSymbolTable::addSymbol(int32 kind, const char *text, int32 line, int32 column) {
	SSymbol symbol(0, text, line, column);
	uint32 index = 0;

	if (kind == kSymbolKindSystemId || kind == kSymbolKindUserId) {
		while (index < _symbols.size()) {
			if (scumm_stricmp(_symbols[index].text.c_str(), symbol.text.c_str()) == 0)
				break;

			index++;
		}
	} else {
		while (index < _symbols.size() && !_symbols[index].matches(&symbol))
			index++;
	}

	symbol.kind = kind;

	if (index == _symbols.size()) {
		_symbols.push_back(symbol);
		return (int32)index;
	}

	_symbols[index].occurrences++;
	return (int32)index;
}

SSymbol &SSymbolTable::getSymbol(int32 index) {
	if (index < 0 || (uint32)index >= _symbols.size()) {
		warning("SSymbolTable::getSymbol(): index %d out of range", index);
		return _symbols[0];
	}

	return _symbols[index];
}

} // End of namespace Gk3
