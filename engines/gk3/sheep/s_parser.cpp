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

#include "common/array.h"
#include "common/textconsole.h"

#include "gk3/sheep/s_code_gen.h"
#include "gk3/sheep/s_compile_context.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_compiler.h"
#include "gk3/sheep/s_lexer.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/s_parser.h"
#include "gk3/sheep/sheep_opcode.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

SParser::SParser(int32 stackSize) : _lexer(nullptr), _codeGen(nullptr), _compiler(nullptr), _reporter(nullptr), _message(nullptr), _braceDepth(0), _stackSize(stackSize), _firstCall(true), _parseAction(0), _parseState(0), _stateStack(nullptr), _valueStack(nullptr), _statePointer(nullptr), _valuePointer(nullptr), _reduceTop(nullptr), _lookahead(0), _errorRecovery(0), _errorCount(0), _errorToken(256) {
	clearContext();
	_stateStack = new uint16[_stackSize + 1]();
	_valueStack = new SToken[_stackSize + 1];
}

SParser::~SParser() {
	delete[] _valueStack;
	delete[] _stateStack;
}

void SParser::setContext(SCompileContext *context) {
	_context = context;

	if (context) {
		_lexer = context->_lexer;
		_codeGen = context->_codeGen;
		_compiler = context->_compiler;
		_reporter = context->_reporter;
		_message = context->getMessage();
	} else {
		clearContext();
	}
}

void SParser::clearContext() {
	_lexer = nullptr;
	_codeGen = nullptr;
	_compiler = nullptr;
	_reporter = nullptr;
	_message = nullptr;
}

void SParser::yyerror(int severity, const char *text, const char *where) {
	_lexer->yyerror(severity, text, where);
}

void SParser::reportConstantAssignMismatch(int status, int varType, int varSymbol, const SToken *token) {
	if (status != 1 && status != 2)
		return;

	const char *name = _compiler->getSymbolTable()->getSymbol(varSymbol).text.c_str();
	SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

	if (status == 1) {
		message->setSeverity(SMessage::kSeverityWarning);
		message->appendText(SObjectData::getTypeName(SToken::constantTokenType(token->id)));
		message->appendText(" constant loses precision when assigned to ");
		message->appendText(SObjectData::getTypeName(varType));
		message->appendText(" variable '");
		message->appendText(name);
		message->appendText("'");
	} else {
		message->setSeverity(SMessage::kSeverityError);
		message->appendText("cannot assign ");
		message->appendText(SObjectData::getTypeName(SToken::constantTokenType(token->id)));
		message->appendText(" constant to ");
		message->appendText(SObjectData::getTypeName(varType));
		message->appendText(" variable '");
		message->appendText(name);
		message->appendText("'");
	}

	_reporter->report(message);
}

bool SParser::checkAssignExpression(const SToken *variableToken, const SToken *expressionToken) {
	int variableType = variableToken->valueType;
	int expressionType = expressionToken->valueType;

	if (variableType == expressionType)
		return true;

	const char *name = _compiler->getSymbolTable()->getSymbol(variableToken->symbolIndex).text.c_str();

	if (variableType == 3 || expressionType == 3 || !variableType || !expressionType) {
		SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("cannot assign ");
		message->appendText(SObjectData::getTypeName(expressionType));
		message->appendText(" expression to ");
		message->appendText(SObjectData::getTypeName(variableType));
		message->appendText(" variable '");
		message->appendText(name);
		message->appendText("'");
		_reporter->report(message);
		return false;
	}

	if (variableType == 1) {
		SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityWarning);
		message->appendText(SObjectData::getTypeName(expressionType));
		message->appendText(" expression loses precision when assigned to ");
		message->appendText(SObjectData::getTypeName(1));
		message->appendText(" variable '");
		message->appendText(name);
		message->appendText("'");
		_reporter->report(message);
		_codeGen->emitOpcode(kSheepOpFToI);
	} else {
		if (variableType != 2)
			return true;

		_codeGen->emitOpcode(kSheepOpIToF);
	}

	_codeGen->getCode()->appendInt(0);
	return true;
}

bool SParser::checkCallArgument(int functionSymbol, int paramType, const SToken *argumentToken, int paramNumber, int stackIndex) {
	int argumentType = argumentToken->valueType;

	if (paramType == argumentType)
		return true;

	const char *name = _compiler->getSymbolTable()->getSymbol(functionSymbol).text.c_str();

	if (paramType == 3 || argumentType == 3 || !argumentType) {
		SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("cannot pass ");
		message->appendText(SObjectData::getTypeName(argumentType));
		message->appendText(" expression for ");
		message->appendText(SObjectData::getTypeName(paramType));
		message->appendText(" parameter ");
		message->appendInt(paramNumber + 1);
		message->appendText(" of function '");
		message->appendText(name);
		message->appendText("'");
		_reporter->report(message);
		return false;
	}

	if (paramType == 1) {
		SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityWarning);
		message->appendText(SObjectData::getTypeName(argumentType));
		message->appendText(" expression loses precision when passed for ");
		message->appendText(SObjectData::getTypeName(1));
		message->appendText(" parameter ");
		message->appendInt(paramNumber + 1);
		message->appendText(" of function '");
		message->appendText(name);
		message->appendText("'");
		_reporter->report(message);
		_codeGen->emitOpcode(kSheepOpFToI);
	} else {
		if (paramType != 2)
			return true;

		_codeGen->emitOpcode(kSheepOpIToF);
	}

	_codeGen->getCode()->appendInt(stackIndex);
	return true;
}

void SParser::declareVariable(int type, int symbolIndex, const SToken *constantToken) {
	if (!constantToken) {
		_compiler->defineVariable(type, symbolIndex, 0);
		return;
	}

	union {
		int32 intValue;
		float floatValue;
	} out;

	out.intValue = 0;

	int status = constantToken->getConstantAs(type, &out);

	if (status != 2)
		_compiler->defineVariable(type, symbolIndex, out.intValue);

	reportConstantAssignMismatch(status, type, symbolIndex, constantToken);
}

void SParser::defineFunction(int symbolIndex, int codeOffset, bool exported) {
	_compiler->defineFunction(symbolIndex, codeOffset, exported);
}

int SParser::compileCall(int symbolIndex, SToken *argumentTokens) {
	Common::Array<SToken *> arguments;

	for (SToken *token = argumentTokens; token; token = token->next)
		arguments.push_back(token);

	int32 count = (int32)arguments.size();
	int32 *paramTypes = nullptr;
	int32 returnType = 0;
	int32 importIndex = 0;

	if (count)
		paramTypes = new int32[count];

	if (_compiler->resolveCall(symbolIndex, count, paramTypes, &returnType, &importIndex)) {
		int32 stackIndex = count - 1;
		bool valid = true;

		for (int32 i = 0; i < count; i++) {
			if (!checkCallArgument(symbolIndex, paramTypes[i], arguments[i], i, stackIndex)) {
				valid = false;
				break;
			}

			stackIndex--;
		}

		if (valid) {
			byte opcode;

			_codeGen->emitOpcode(kSheepOpPushI);
			_codeGen->getCode()->appendInt(count);

			if (returnType == 0)
				opcode = kSheepOpCallSysFunctionV;
			else if (returnType == 1)
				opcode = kSheepOpCallSysFunctionI;
			else if (returnType == 2)
				opcode = kSheepOpCallSysFunctionF;
			else if (returnType == 3)
				opcode = kSheepOpCallSysFunctionS;
			else
				opcode = kSheepOpFatal;

			_codeGen->emitOpcode(opcode);
			_codeGen->getCode()->appendInt(importIndex);
		}
	}

	if (argumentTokens)
		argumentTokens->freeChain();

	delete[] paramTypes;
	return returnType;
}

void SParser::emitIntOperator(int leftType, int rightType, int opcode, const char *text) {
	if (leftType != 1 || rightType != 1) {
		const char *which = "right expression";

		if (leftType != 1)
			which = "both left and right expressions";

		SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("operator '");
		message->appendText(text);
		message->appendText("'");
		message->appendText("requires ");
		message->appendText(which);
		message->appendText(" be of integer type");
		_reporter->report(message);
	}

	_codeGen->emitOpcode((byte)opcode);
}

int SParser::emitArithOperator(int leftType, int rightType, int intOpcode, int floatOpcode, const char *text) {
	int result = 0;

	if (!leftType || !rightType) {
		SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("cannot use void return with operator '");
		message->appendText(text);
		message->appendText("'");
		_reporter->report(message);
		return result;
	}

	if (leftType == 3 || rightType == 3) {
		SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityError);
		message->appendText("string types not allowed for operator '");
		message->appendText(text);
		message->appendText("'");
		_reporter->report(message);
		return result;
	}

	if (leftType == rightType) {
		result = leftType;

		if (leftType != 1)
			_codeGen->emitOpcode((byte)floatOpcode);
		else
			_codeGen->emitOpcode((byte)intOpcode);
	} else {
		if (leftType == 1) {
			_codeGen->emitOpcode(kSheepOpIToF);
			_codeGen->getCode()->appendInt(1);
		} else if (leftType == 2) {
			_codeGen->emitOpcode(kSheepOpIToF);
			_codeGen->getCode()->appendInt(0);
		}

		result = 2;
		_codeGen->emitOpcode((byte)floatOpcode);
	}

	return result;
}

int SParser::nextToken() {
	return _lexer->yylex();
}

SToken *SParser::getTokenValue() {
	return _lexer->getTokenValue();
}

int SParser::yyparse() {
	enum Step {
		kStepPush,
		kStepDispatch,
		kStepReduce,
		kStepGoto,
		kStepError,
		kStepRecover
	};

	int step;

	if (_firstCall) {
		_lookahead = -1;
		_statePointer = _stateStack;
		_errorCount = 0;
		_errorRecovery = 0;
		_valuePointer = _valueStack;
		_parseState = 0;
		_firstCall = false;
		step = kStepPush;
	} else {
		step = kStepGoto;
	}

	while (true) {
		switch (step) {
		case kStepGoto: {
			const int16 *base = kYaccTable4 + kYaccTable5[(int16)_parseAction];
			int16 state = (int16)*_statePointer;
			const int16 *cursor = base + 2;
			int16 next;

			_parseAction = (uint16)state;

			if (state < base[1]) {
				int16 value;

				do {
					value = *cursor++;
				} while ((int16)_parseAction < value);
			}

			const int16 *found = cursor - 1;

			if ((int16)_parseAction == *found)
				next = base[base - found];
			else
				next = *base;

			_parseState = (int16)(-1 - next);
			step = kStepPush;
			break;
		}
		case kStepPush:
			_statePointer++;

			if (_statePointer > &_stateStack[_stackSize]) {
				yyerror(3, "parser stack overflow", nullptr);
				return 1;
			}

			*_statePointer = (uint16)_parseState;
			_valuePointer++;
			*_valuePointer = _resultValue;
			step = kStepDispatch;
			break;
		case kStepDispatch: {
			int16 state = _parseState;

			if (state >= 85) {
				_parseAction = (uint16)(state - 70);
				step = kStepReduce;
				break;
			}

			const int16 *row = kYaccTable2 + kYaccTable3[state];

			if (*row >= 0) {
				if (_lookahead < 0) {
					int token = nextToken();

					_lookahead = token;

					if (token < 0) {
						if (token == -2)
							return 1;

						_lookahead = 0;
					}

					_lookaheadValue = *getTokenValue();
				}

				_parseAction = (uint16)_lookahead;

				int16 first = *row;
				const int16 *cursor = row + 1;

				if ((int16)_lookahead < first) {
					int16 value;

					do {
						value = *cursor++;
					} while ((int16)_parseAction < value);
				}

				if ((int16)_parseAction == *(cursor - 1)) {
					_parseState = (int16)(-1 - row[row - cursor]);
					_resultValue = _lookaheadValue;

					if (_errorRecovery)
						_errorRecovery--;

					_lookahead = -1;
					step = kStepPush;
					break;
				}
			}

			if (state < 19) {
				int16 action = kYaccTable0[state];

				_parseAction = (uint16)action;

				if (action < 0) {
					const int16 *list = kYaccTable1 + (-action - 1);

					if (_lookahead < 0) {
						int token = nextToken();

						_lookahead = token;

						if (token < 0) {
							if (token == -2)
								return 1;

							_lookahead = 0;
						}

						_lookaheadValue = *getTokenValue();
					}

					int16 entry = *list;

					_parseAction = (uint16)entry;

					if (entry >= 0) {
						int lookahead = _lookahead;

						do {
							if (entry == lookahead)
								break;

							entry = list[2];
							list += 2;
							_parseAction = (uint16)entry;
						} while (entry >= 0);
					}

					_parseAction = (uint16)list[1];
				}

				step = kStepReduce;
				break;
			}

			step = kStepError;
			break;
		}
		case kStepError:
			if (_errorRecovery == 0) {
				_errorCount++;
				_parseAction = (uint16)_lookahead;

				if (_lexer->_source->pos() >= _lexer->_source->size())
					yyerror(2, "unexpected end of file", nullptr);
				else
					yyerror(2, "syntax error", nullptr);

				if ((int16)_parseAction == _lookahead) {
					step = kStepRecover;
					break;
				}

				_errorRecovery++;
				step = kStepDispatch;
				break;
			}

			if (_errorRecovery <= 0)
				return 1;

			if (_errorRecovery <= 2) {
				step = kStepRecover;
				break;
			}

			if (_errorRecovery != 3 || !_lookahead)
				return 1;

			_lookahead = -1;
			step = kStepDispatch;
			break;
		case kStepRecover: {
			_errorRecovery = 3;

			while (true) {
				uint16 *statePointer = _statePointer;

				if (statePointer <= _stateStack)
					return 1;

				int16 state = (int16)*statePointer;

				if (state < 85) {
					const int16 *row = kYaccTable2 + kYaccTable3[state];
					const int16 *cursor = row;
					int16 value;

					do {
						value = *cursor++;
					} while (_errorToken < value);

					if (_errorToken == *(cursor - 1)) {
						_parseState = (int16)(-1 - row[row - cursor]);
						break;
					}
				}

				_valuePointer--;
				_statePointer = statePointer - 1;
			}

			step = kStepPush;
			break;
		}
		case kStepReduce: {
			int32 length = (int16)kYaccTable6[(int16)_parseAction];

			_statePointer -= length;
			_reduceTop = _valuePointer;
			_valuePointer -= length;
			_resultValue = _valuePointer[1];

			SToken *top = _reduceTop;

			step = kStepGoto;

			switch (_parseAction) {
			case 0:
				return 0;
			case 1:
				step = kStepError;
				break;
			case 3:
			case 0x1E:
			case 0x1F:
				_codeGen->getCode()->patchInt(top[-1].codeOffset, _codeGen->getCodeSize());
				_resultValue = top[-1];
				break;
			case 4:
				top[-2].valueType = emitArithOperator(top[-2].valueType, top->valueType, kSheepOpAddI, kSheepOpAddF, "+");
				_resultValue = top[-2];
				break;
			case 5:
				top[-2].valueType = emitArithOperator(top[-2].valueType, top->valueType, kSheepOpSubtractI, kSheepOpSubtractF, "-");
				_resultValue = top[-2];
				break;
			case 6:
				emitArithOperator(top[-2].valueType, top->valueType, kSheepOpIsLessI, kSheepOpIsLessF, "<");
				top[-2].valueType = 1;
				_resultValue = top[-2];
				break;
			case 7:
				emitArithOperator(top[-2].valueType, top->valueType, kSheepOpIsLessEqualI, kSheepOpIsLessEqualF, "<=");
				top[-2].valueType = 1;
				_resultValue = top[-2];
				break;
			case 8:
				emitArithOperator(top[-2].valueType, top->valueType, kSheepOpIsGreaterI, kSheepOpIsGreaterF, ">");
				top[-2].valueType = 1;
				_resultValue = top[-2];
				break;
			case 9:
				emitArithOperator(top[-2].valueType, top->valueType, kSheepOpIsGreaterEqualI, kSheepOpIsGreaterEqualF, ">=");
				top[-2].valueType = 1;
				_resultValue = top[-2];
				break;
			case 10:
				emitArithOperator(top[-2].valueType, top->valueType, kSheepOpIsEqualI, kSheepOpIsEqualF, "==");
				top[-2].valueType = 1;
				_resultValue = top[-2];
				break;
			case 11:
				emitArithOperator(top[-2].valueType, top->valueType, kSheepOpIsNotEqualI, kSheepOpIsNotEqualF, "!=");
				top[-2].valueType = 1;
				_resultValue = top[-2];
				break;
			case 12:
				emitIntOperator(top[-2].valueType, top->valueType, kSheepOpOr, "||");
				_resultValue = top[-2];
				break;
			case 13:
				emitIntOperator(top[-2].valueType, top->valueType, kSheepOpAnd, "&&");
				_resultValue = top[-2];
				break;
			case 14:
			case 0x36:
				top[-2].appendCopy(top);
				_resultValue = top[-2];
				break;
			case 15:
				emitIntOperator(top[-2].valueType, top->valueType, kSheepOpModulo, "%");
				_resultValue = top[-2];
				break;
			case 16:
				top[-2].valueType = emitArithOperator(top[-2].valueType, top->valueType, kSheepOpMultiplyI, kSheepOpMultiplyF, "*");
				_resultValue = top[-2];
				break;
			case 17:
				top[-2].valueType = emitArithOperator(top[-2].valueType, top->valueType, kSheepOpDivideI, kSheepOpDivideF, "/");
				_resultValue = top[-2];
				break;
			case 0x12:
				if (top->valueType == 1) {
					_codeGen->emitOpcode(kSheepOpNot);
				} else {
					SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

					message->setSeverity(SMessage::kSeverityError);
					message->appendText("'!' operator only valid for int expressions");
					_reporter->report(message);
				}

				_resultValue = *top;
				break;
			case 0x13:
				if (top->valueType == 1) {
					_codeGen->emitOpcode(kSheepOpNegateI);
				} else if (top->valueType == 2) {
					_codeGen->emitOpcode(kSheepOpNegateF);
				} else if (top->valueType == 3) {
					SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

					message->setSeverity(SMessage::kSeverityError);
					message->appendText("'-' operator not allowed on string expressions");
					_reporter->report(message);
				} else if (top->valueType == 0) {
					SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

					message->setSeverity(SMessage::kSeverityError);
					message->appendText("'-' operator not allowed on void expressions");
					_reporter->report(message);
				}

				_resultValue = *top;
				break;
			case 0x14:
				_resultValue = top[-1];
				break;
			case 0x15:
				_codeGen->emitOpcode(kSheepOpPushS);
				_codeGen->getCode()->appendInt(_compiler->internString(top->symbolIndex));
				_codeGen->emitOpcode(kSheepOpGetString);
				top->valueType = 3;
				_resultValue = *top;
				break;
			case 0x16:
				_codeGen->emitOpcode(kSheepOpPushF);
				_codeGen->getCode()->appendInt(top->value);
				top->valueType = 2;
				_resultValue = *top;
				break;
			case 0x17:
				_codeGen->emitOpcode(kSheepOpPushI);
				_codeGen->getCode()->appendInt(top->value);
				top->valueType = 1;
				_resultValue = *top;
				break;
			case 0x18: {
				int32 variableType;
				int32 variableIndex;

				if (_compiler->getVariableInfo(top->symbolIndex, &variableType, &variableIndex)) {
					if (variableType == 1)
						_codeGen->emitOpcode(kSheepOpLoadI);
					else if (variableType == 2)
						_codeGen->emitOpcode(kSheepOpLoadF);
					else if (variableType == 3)
						_codeGen->emitOpcode(kSheepOpLoadS);

					top->valueType = variableType;
					_codeGen->getCode()->appendInt(variableIndex);
				}

				_resultValue = *top;
				break;
			}
			case 0x19:
				top[-3].valueType = compileCall(top[-3].symbolIndex, &top[-1]);
				_resultValue = top[-3];
				break;
			case 0x1A:
				top[-2].valueType = compileCall(top[-2].symbolIndex, nullptr);
				_resultValue = top[-2];
				break;
			case 0x1B:
			case 0x23:
			case 0x24:
				_codeGen->emitOpcode(kSheepOpPop);
				_resultValue = top[-1];
				break;
			case 0x1C: {
				int32 variableType;
				int32 variableIndex;
				bool found = _compiler->getVariableInfo(top[-3].symbolIndex, &variableType, &variableIndex);

				if (!found) {
					top[-3].valueType = 1;
				} else {
					top[-3].valueType = variableType;

					if (checkAssignExpression(&top[-3], &top[-1])) {
						if (variableType == 1)
							_codeGen->emitOpcode(kSheepOpStoreI);
						else if (variableType == 2)
							_codeGen->emitOpcode(kSheepOpStoreF);
						else if (variableType == 3)
							_codeGen->emitOpcode(kSheepOpStoreS);

						top[-1].valueType = variableType;
						_codeGen->getCode()->appendInt(variableIndex);
					}
				}

				_resultValue = top[-3];
				break;
			}
			case 0x1D:
				_codeGen->emitOpcode(kSheepOpBranch);
				top->codeOffset = _codeGen->getCodeSize();
				_codeGen->getCode()->appendInt(-1);
				_resultValue = *top;
				break;
			case 0x20:
				if (top[-1].valueType == 1) {
					_codeGen->emitOpcode(kSheepOpBranchIfZero);
					top[-3].codeOffset = _codeGen->getCodeSize();
					_codeGen->getCode()->appendInt(-1);
				} else {
					SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

					message->setSeverity(SMessage::kSeverityError);
					message->appendText("expression for if-statement must be of type int - ");
					message->appendText(SObjectData::getTypeName(top[-1].valueType));
					message->appendText(" not allowed");
					_reporter->report(message);
				}

				_resultValue = top[-3];
				break;
			case 0x21:
				_codeGen->getCode()->patchInt(top[-2].codeOffset, top->codeOffset + 4);
				_resultValue = top[-2];
				break;
			case 0x22:
				_codeGen->emitOpcode(kSheepOpPop);
				_resultValue = top[-2];
				break;
			case 0x25:
				_codeGen->emitOpcode(kSheepOpBeginWait);
				_resultValue = *top;
				break;
			case 0x26:
				_codeGen->emitOpcode(kSheepOpEndWait);
				_resultValue = top[-1];
				break;
			case 0x27:
			case 0x29: {
				SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

				message->setSeverity(SMessage::kSeverityError);
				message->appendText("expecting user identifier, got '");
				message->appendText(_compiler->getSymbolTable()->getSymbol(top[-1].symbolIndex).text.c_str());
				message->appendText("' (did you forget a '$'?)");
				_reporter->report(message);

				if (_parseAction == 0x27)
					_resultValue = top[-1];
				else
					_resultValue = top[-2];

				break;
			}
			case 0x28:
				_compiler->defineLabel(top[-1].symbolIndex, top[-1].codeOffset, top[-1].line, top[-1].column);
				_resultValue = top[-1];
				break;
			case 0x2A:
				_codeGen->emitOpcode(kSheepOpBranchGoto);
				_codeGen->getCode()->appendInt(_compiler->referenceLabel(top[-1].symbolIndex, _codeGen->getCodeSize()));
				_resultValue = top[-2];
				break;
			case 0x2B:
				_codeGen->emitOpcode(kSheepOpYield);
				_resultValue = top[-1];
				break;
			case 0x2C:
				_codeGen->emitOpcode(kSheepOpSitnSpin);
				_resultValue = top[-1];
				break;
			case 0x2D:
				_codeGen->emitOpcode(kSheepOpDebugBreakpoint);
				_resultValue = top[-1];
				break;
			case 0x2E:
				_codeGen->emitOpcode(kSheepOpReturnV);
				_resultValue = top[-1];
				break;
			case 0x2F:
				defineFunction(top[-3].symbolIndex, top[-3].codeOffset, true);
				_resultValue = top[-4];
				break;
			case 0x30:
				defineFunction(top[-3].symbolIndex, top[-3].codeOffset, false);
				_resultValue = top[-3];
				break;
			case 0x31:
				_codeGen->emitOpcode(kSheepOpReturnV);
				_codeGen->getCode()->appendInt(0);
				_resultValue = top[-1];
				break;
			case 0x32:
				_codeGen->emitOpcode(kSheepOpReturnV);
				_codeGen->getCode()->appendInt(0);
				_resultValue = top[-2];
				break;
			case 0x33:
			case 0x38:
				if (_braceDepth == 1) {
					int componentIndex = 7;
					const char *progress = "compiling code...";

					if (_parseAction == 0x38) {
						componentIndex = 5;
						progress = "compiling symbols...";
					}

					SComponent::setName((byte *)_context->_contextText, SObjectData::getComponentName(componentIndex));
					_context->_contextText[12] = 0;

					SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

					message->setSeverity(SMessage::kSeverityInfo);
					message->appendText(progress);
					_reporter->report(message);
				}

				break;
			case 0x34:
				top[-2].linkCopy(top);
				_resultValue = top[-2];
				break;
			case 0x35:
				if (top->id == 257) {
					top->value = -top->value;
				} else if (top->id == 258) {
					float floatValue;

					memcpy(&floatValue, &top->value, sizeof(floatValue));
					floatValue = -floatValue;
					memcpy(&top->value, &floatValue, sizeof(floatValue));
				} else {
					SMessage *message = _message->applyManipulator(SMessage::kManipulatorBegin);

					message->setSeverity(SMessage::kSeverityError);
					message->appendText("cannot use '-' operator with non-numeric constants");
					_reporter->report(message);
				}

				top[-3].linkCopy(top);
				_resultValue = top[-3];
				break;
			case 0x37: {
				SToken *node = top - 1;

				do {
					SToken *constant = node->next;
					SToken *current = node;

					if (constant && SToken::isConstantToken(constant->id))
						node = node->next;
					else
						constant = nullptr;

					declareVariable(SToken::typeKeywordTokenType(top[-2].id), current->symbolIndex, constant);
					node = node->next;
				} while (node);

				top[-1].freeChain();
				break;
			}
			default:
				break;
			}

			break;
		}
		}
	}
}

const int16 SParser::kYaccTable0[19] = {
	-1, -7, -11, 89, 90, 24, 3, 13, 12, 11, 10, 9,
	8, 7, 6, 5, 4, 87, 14
};

const int16 SParser::kYaccTable1[14] = {
	0, 91, 263, 91, -1, 1, 0, 88, -1, 1, 0, 0,
	-1, 1
};

const int16 SParser::kYaccTable2[535] = {
	-85, 262, -127, 123, -83, 263, -135, -81, -132, -133, -134, 270,
	269, 268, 256, 125, -122, 123, -139, -78, -79, 271, 261, 125,
	-138, 59, -4, 261, -74, 261, -73, 40, -72, -70, -71, -153,
	-63, -120, -62, -94, -93, -92, -65, -6, -68, -64, -58, -59,
	-60, -108, -61, 275, 274, 273, 272, 267, 266, 264, 261, 260,
	259, 258, 257, 256, 125, 123, 59, 45, 40, 33, -140, -78,
	-79, 271, 261, 125, -56, 61, -55, 44, -126, 59, -54, 40,
	-53, 41, -72, -70, -71, -94, -93, -92, -52, -95, 261, 260,
	259, 258, 257, 45, 40, 33, -48, -41, -38, -39, -40, -98,
	-42, -44, -43, -45, -46, -47, -49, -50, 281, 280, 279, 278,
	277, 276, 62, 60, 59, 47, 45, 43, 42, 37, -37, 40,
	-153, -63, 123, 59, -36, -52, 260, 123, -34, -110, 58, 40,
	-111, -33, 61, 58, -32, -31, 261, 260, -72, -70, -71, -153,
	-63, -151, -62, -94, -93, -92, -65, -6, -68, -64, -58, -59,
	-60, -108, -61, 275, 274, 273, 272, 267, 266, 264, 261, 260,
	259, 258, 257, 256, 125, 123, 59, 45, 40, 33, -150, 59,
	-114, 59, -115, 59, -116, 59, -117, 59, -72, -70, -71, -153,
	-63, -121, -62, -94, -93, -92, -65, -6, -68, -64, -58, -59,
	-60, -108, -61, 275, 274, 273, 272, 267, 266, 264, 261, 260,
	259, 258, 257, 256, 125, 123, 59, 45, 40, 33, -29, -129,
	-130, -131, 259, 258, 257, 45, -28, 41, -119, 123, -34, 40,
	-48, -91, -41, -38, -39, -40, -42, -44, -43, -45, -46, -47,
	-49, -50, 281, 280, 279, 278, 277, 276, 62, 60, 47, 45,
	43, 42, 41, 37, -100, 265, -52, 260, -107, 59, -72, -70,
	-97, -71, -94, -93, -92, -52, -95, 261, 260, 259, 258, 257,
	45, 41, 40, 33, -112, 59, -113, 59, -72, -70, -71, -153,
	-63, -152, -62, -94, -93, -92, -65, -6, -68, -64, -58, -59,
	-60, -108, -61, 275, 274, 273, 272, 267, 266, 264, 261, 260,
	259, 258, 257, 256, 125, 123, 59, 45, 40, 33, -129, -130,
	-131, 259, 258, 257, -118, 123, -48, -41, -38, -39, -40, -42,
	-44, -43, -45, -46, -47, 279, 278, 277, 276, 62, 60, 47,
	45, 43, 42, 37, -48, -41, -38, -39, -40, -42, -44, -43,
	-45, -46, -47, -50, 281, 279, 278, 277, 276, 62, 60, 47,
	45, 43, 42, 37, -48, -41, -38, -39, -40, -42, -44, -43,
	-45, 277, 276, 62, 60, 47, 45, 43, 42, 37, -48, -41,
	-38, -39, -40, 47, 45, 43, 42, 37, -48, -41, -40, 47,
	42, 37, -48, -103, -41, -38, -39, -40, -42, -44, -43, -45,
	-46, -47, -49, -50, 281, 280, 279, 278, 277, 276, 62, 60,
	47, 45, 43, 42, 41, 37, -153, -63, -68, 264, 123, 59,
	-106, 59, -154, -52, 260, 125, -48, -41, -38, -39, -40, -42,
	-44, -43, -45, -46, -47, -49, -50, 281, 280, 279, 278, 277,
	276, 62, 60, 47, 45, 43, 42, 37, -96, -20, 44, 41,
	-48, -41, -38, -39, -40, -99, -42, -44, -43, -45, -46, -47,
	-49, -50, 281, 280, 279, 278, 277, 276, 62, 60, 59, 47,
	45, 43, 42, 37, -105, 59, -1
};

const int16 SParser::kYaccTable3[85] = {
	1, 5, 6, 77, 79, 146, 281, 365, 388, 409, 409, 423,
	423, 423, 423, 431, 431, 487, 487, 94, 533, 518, 502, 472,
	469, 465, 448, 353, 349, 327, 307, 305, 94, 295, 285, 283,
	94, 94, 94, 94, 94, 94, 94, 94, 94, 94, 94, 94,
	94, 94, 266, 251, 249, 247, 27, 242, 219, 199, 197, 195,
	193, 191, 171, 150, 142, 138, 134, 131, 116, 94, 94, 94,
	85, 83, 81, 73, 51, 31, 29, 27, 25, 21, 17, 11,
	3
};

const int16 SParser::kYaccTable4[97] = {
	-3, -2, -128, -124, -123, 28, -80, -137, -84, -136, -125, -75,
	54, -5, -82, -76, -142, -141, 75, -77, -30, -57, 62, -144,
	-144, -143, 56, 29, -101, -145, 25, -146, -147, -148, -102, -7,
	-149, 66, 25, -66, -109, -21, -25, -35, -157, 65, 35, 23,
	-24, -67, -104, -19, -22, -18, -27, -17, -16, -88, -87, -15,
	-14, -13, -12, -11, -10, -86, -9, -8, -51, -90, -89, -69,
	71, 70, 69, 49, 48, 47, 46, 45, 44, 43, 42, 41,
	40, 39, 38, 37, 36, 33, 32, 19, -26, -155, -156, -23,
	-1
};

const int16 SParser::kYaccTable5[93] = {
	0, 0, 0, 29, 94, 94, 94, 94, 94, 94, 94, 94,
	94, 94, 95, 94, 94, 94, 93, 93, 93, 93, 93, 93,
	93, 44, 44, 31, 31, 92, 50, 50, 49, 29, 48, 48,
	40, 39, 33, 32, 32, 32, 32, 25, 25, 25, 25, 19,
	19, 17, 17, 14, 13, 13, 11, 9, 7, 0, 4, 4,
	4, 6, 6, 6, 1, 8, 8, 9, 2, 2, 15, 15,
	21, 21, 25, 25, 25, 25, 25, 25, 36, 36, 36, 40,
	71, 71, 93, 95, 2, 13, 11, 1, 0
};

const int16 SParser::kYaccTable6[94] = {
	0, 0, 0, 2, 3, 3, 3, 3, 3, 3, 3, 3,
	3, 3, 3, 3, 3, 3, 2, 2, 3, 1, 1, 1,
	1, 4, 3, 2, 4, 1, 2, 2, 4, 3, 3, 2,
	2, 1, 2, 2, 2, 3, 3, 2, 2, 2, 2, 5,
	4, 2, 3, 2, 3, 4, 3, 3, 2, 2, 1, 1,
	1, 1, 1, 1, 3, 2, 0, 2, 2, 3, 1, 2,
	1, 2, 1, 1, 1, 1, 1, 2, 2, 3, 1, 3,
	1, 1, 1, 1, 0, 1, 1, 0, 2, 0
};

} // End of namespace Gk3
