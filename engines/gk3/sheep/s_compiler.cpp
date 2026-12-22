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
#include "gk3/sheep/s_compiler.h"
#include "gk3/sheep/s_lexer.h"
#include "gk3/sheep/s_parser.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

SCompiler::SCompiler(int mode, int functionSet, SysExports *sysExports) : _mode(mode), _functionSet(functionSet), _ownedSysExports(nullptr) {
	_lexer = new SLexer(100);
	_parser = new SParser(150);
	_codeGen = new SCodeGen(_mode);

	if (!sysExports) {
		warning("SCompiler::SCompiler(): no export table given, using an empty one");
		_ownedSysExports = new SysExports(0, nullptr);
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

		paramCount = found->paramCount;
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

} // End of namespace Gk3
