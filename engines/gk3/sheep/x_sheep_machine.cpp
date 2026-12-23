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

#include "common/debug.h"
#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/parent_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_blinker.h"
#include "gk3/sheep/sheep_call.h"
#include "gk3/sheep/sheep_opcode.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/x_sheep_engine.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

XSheepMachine::XSheepMachine() : BroadcastTarget(), _engine(nullptr), _owner(nullptr), _sheep(nullptr), _stack(20), _preloadOnly(false), _blocking(false), _waitBlockOpen(false), _state(kStateInactive), _notifyTarget(0), _notifyCode(0), _executing(false) {
	ClassInfo::registerObject("XSheepMachine", this);

	uint16 &nextMagic = g_engine->getSheepMachineMagicCounter();

	_magic = nextMagic++;

	if (!nextMagic)
		nextMagic = 1;

	_cursor.setMachine(this);
}

XSheepMachine::~XSheepMachine() {
	ClassInfo::unregisterObject("XSheepMachine", this);

	g_engine->getSheepMachineMagicCounter() = 0;
}

ClassInfo *XSheepMachine::initClassInfo() {
	static const char *const parents[] = {"BroadcastTarget"};

	return new ClassInfo("XSheepMachine", 1, 108, 500, nullptr, nullptr, nullptr, 1, parents);
}

void *XSheepMachine::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "XSheepMachine", kInstanceKindTransient);
}

void XSheepMachine::update(uint32 now) {
	run();
}

int XSheepMachine::run() {
	if (_sheep)
		_sheep->touch();
	else
		warning("XSheepMachine::run(): the machine has no sheep");

	bool executed = false;
	int result = kResultBlocked;

	if (_state == kStateRunning && (!_blocking || _preloadOnly)) {
		result = interpret();
		executed = true;
	}

	switch (result) {
	case kResultBlocked:
		if (XSheepEngine::isDebugFlagSet(28) && executed) {
			const char *functionName = getFunctionName();

			debug("Sheep %s:%s is blocked at line %d", getSheepName(), functionName ? functionName : "", getLine(-1));
		}

		break;
	case kResultDone:
		if (XSheepEngine::isDebugFlagSet(28)) {
			const char *functionName = getFunctionName();

			debug("Sheep %s:%s is exiting", getSheepName(), functionName ? functionName : "");
		}

		_state = kStateInactive;
		break;
	case kResultPaused:
		_state = kStatePaused;
		break;
	case kResultTerminated:
		if (XSheepEngine::isDebugFlagSet(28)) {
			const char *functionName = getFunctionName();

			debug("Sheep %s:%s was shut down while running", getSheepName(), functionName ? functionName : "");
		}

		_state = kStateInactive;
		break;
	default:
		_state = kStateInvalid;
		break;
	}

	if (_state == kStateInvalid)
		terminate();
	else if (result == kResultDone)
		detach();

	return result;
}

void XSheepMachine::terminate() {
	_cursor.clear();
	_stack.reset();

	int32 waitCount = getWaitCount();
	for (int32 i = 0; i < waitCount; i++) {
		NotifyLink *link = _engine->getNotifyLink(_waits[i].handle);
		if (link && link->isUsed())
			link->setMachine(nullptr);
	}

	_waits.clear();
	_waitBlockOpen = false;
	_blocking = false;
	_state = kStateInactive;
	detach();
}

int32 XSheepMachine::getWaitCount() const {
	return (int32)_waits.size();
}

void XSheepMachine::start(SObject *sheep, int functionIndex, const Notify *notify, ParentControl *owner) {
	_sheep = sheep;
	_cursor.setFunction(sheep, functionIndex);

	if (notify) {
		_notifyTarget = notify->getTarget();
		_notifyCode = notify->getCode();
	} else {
		_notifyTarget = 0;
		_notifyCode = 0;
	}

	_preloadOnly = false;
	_state = kStateRunning;
	attach(owner);

	if (XSheepEngine::isDebugFlagSet(28)) {
		const char *functionName = getFunctionName();

		debug("Sheep %s:%s created and starting", getSheepName(), functionName ? functionName : "");
	}
}

void XSheepMachine::setOwner(ParentControl *owner) {
	if (_owner == owner)
		return;

	if (_owner) {
		_owner->removeBroadcastTarget(this);
		_owner = nullptr;
	}

	if (owner) {
		owner->addBroadcastTargetFirst(this, true);
		_owner = owner;
	}
}

const char *XSheepMachine::getSheepName() const {
	if (!_sheep)
		return "<no data>";

	if (!_sheep->getData())
		return "";

	return _sheep->getData()->getName().c_str();
}

const char *XSheepMachine::getFunctionName() const {
	if (_state != kStateRunning && _state != kStatePaused)
		return "<no function>";

	if (!_cursor.hasCode())
		return "<no function>";

	const byte *record = _sheep->getData()->getFunctions().getFunctionAtOffset((int32)(_cursor._ip - _cursor._base));
	if (!record || READ_LE_UINT16(record) == 0)
		return nullptr;

	return (const char *)(record + 2);
}

int XSheepMachine::getLine(int delta) const {
	int offset = delta + (int)(_cursor._ip - _cursor._base);
	if (offset <= 0)
		offset = 0;

	if (!_sheep || !_sheep->getData())
		return -1;

	return _sheep->getData()->getLineForOffset(offset);
}

void XSheepMachine::reportError(const char *text) {
	warning("virtual machine error: '%s'", text);
}

void XSheepMachine::reportDivideByZero() {
	reportError("divide by zero error");
}

void XSheepMachine::reportInternalFatal() {
	reportError("internal fatal error");
}

const char *XSheepMachine::getOpcodeName(int opcode) {
	static const char *const kOpcodeNames[53] = {
		"SitnSpin", "Yield", "CallSysFunctionV", "CallSysFunctionI", "CallSysFunctionF", "CallSysFunctionS",
		"Branch", "BranchGoto", "BranchIfZero", "BeginWait", "EndWait", "ReturnV", "Fatal",
		"StoreI", "StoreF", "StoreS", "LoadI", "LoadF", "LoadS", "PushI", "PushF", "PushS", "Pop",
		"AddI", "AddF", "SubtractI", "SubtractF", "MultiplyI", "MultiplyF", "DivideI", "DivideF",
		"NegateI", "NegateF", "IsEqualI", "IsEqualF", "IsNotEqualI", "IsNotEqualF",
		"IsGreaterI", "IsGreaterF", "IsLessI", "IsLessF", "IsGreaterEqualI", "IsGreaterEqualF",
		"IsLessEqualI", "IsLessEqualF", "IToF", "FToI", "Modulo", "And", "Or", "Not", "GetString",
		"DebugBreakpoint"
	};

	if (opcode < 0 || opcode > kSheepOpDebugBreakpoint) {
		warning("XSheepMachine::getOpcodeName(): opcode %d out of range", opcode);
		return "";
	}

	return kOpcodeNames[opcode];
}

int XSheepMachine::getOpcodeOperandCount(int opcode) {
	if (opcode < 0 || opcode > kSheepOpDebugBreakpoint) {
		warning("XSheepMachine::getOpcodeOperandCount(): opcode %d out of range", opcode);
		return 0;
	}

	if (opcode >= kSheepOpCallSysFunctionV && opcode <= kSheepOpBranchIfZero)
		return 1;

	if (opcode >= kSheepOpStoreI && opcode <= kSheepOpPushS)
		return 1;

	if (opcode == kSheepOpIToF || opcode == kSheepOpFToI)
		return 1;

	return 0;
}

void XSheepMachine::setWaitDone(int index) {
	if (index < 0 || index >= getWaitCount()) {
		warning("XSheepMachine::setWaitDone(): wait index %d out of range", index);
		return;
	}

	_waits[index].done = true;
}

bool XSheepMachine::fetchOperand(int32 *operand) {
	if (_cursor._ip + 4 > _cursor._base + _cursor._size) {
		warning("XSheepMachine::fetchOperand(): the operand is outside the code");
		return false;
	}

	*operand = READ_LE_INT32(_cursor._ip);
	_cursor._ip += 4;
	return true;
}

bool XSheepMachine::branchTo(int32 target) {
	if (target < 0 || target >= _cursor._size) {
		warning("XSheepMachine::branchTo(): the target %d is outside the code", target);
		return false;
	}

	_cursor._ip = _cursor._base + target;
	return true;
}

int XSheepMachine::finishInterpret(int result) {
	SheepBlinker *blinker = _engine->getBlinker();
	if (blinker)
		blinker->setState(false);

	_executing = false;
	return result;
}

int XSheepMachine::interpret() {
	SheepBlinker *blinker = _engine->getBlinker();

	_executing = true;

	if (blinker) {
		blinker->setPreloading(_preloadOnly);
		blinker->setState(true);
	}

	for (;;) {
		if (blinker)
			blinker->update(1);

		if (!_cursor._ip || _cursor._ip < _cursor._base || _cursor._ip >= _cursor._base + _cursor._size) {
			warning("XSheepMachine::interpret(): the instruction pointer left the code");
			return finishInterpret(kResultError);
		}

		int opcode = *_cursor._ip;

		_cursor._ip++;

		if (XSheepEngine::isDebugFlagSet(29)) {
			const char *functionName = getFunctionName();

			debug("%s:%s - opcode: %s", getSheepName(), functionName ? functionName : "", getOpcodeName(opcode));
		}

		int32 operand = 0;
		int32 divisor = 0;
		SheepValue value;

		value.slotValue = 0;

		SheepValue *slot = nullptr;
		SheepValue *variables = nullptr;

		switch (opcode) {
		case kSheepOpSitnSpin:
			break;
		case kSheepOpYield:
			return finishInterpret(kResultBlocked);
		case kSheepOpCallSysFunctionV:
			callSysFunction(false);

			if (!_state)
				return finishInterpret(kResultTerminated);

			break;
		case kSheepOpCallSysFunctionI:
		case kSheepOpCallSysFunctionF:
		case kSheepOpCallSysFunctionS:
			callSysFunction(true);

			if (!_state)
				return finishInterpret(kResultTerminated);

			break;
		case kSheepOpBranch:
			if (!fetchOperand(&operand) || !branchTo(operand))
				return finishInterpret(kResultError);

			break;
		case kSheepOpBranchGoto:
			if (!fetchOperand(&operand))
				return finishInterpret(kResultError);

			if (_preloadOnly)
				break;

			if (!branchTo(operand))
				return finishInterpret(kResultError);

			break;
		case kSheepOpBranchIfZero:
			value = _stack.pop();

			if (!fetchOperand(&operand))
				return finishInterpret(kResultError);

			if (!value.intValue && !branchTo(operand))
				return finishInterpret(kResultError);

			break;
		case kSheepOpBeginWait:
			_waitBlockOpen = true;
			break;
		case kSheepOpEndWait:
			_waitBlockOpen = false;

			if (_blocking)
				return finishInterpret(kResultBlocked);

			break;
		case kSheepOpReturnV:
			return finishInterpret(kResultDone);
		case kSheepOpFatal:
			reportInternalFatal();
			return finishInterpret(kResultError);
		case kSheepOpStoreI:
		case kSheepOpStoreF:
		case kSheepOpStoreS:
			if (!fetchOperand(&operand))
				return finishInterpret(kResultError);

			variables = _sheep->getVariables();

			if (operand < 0 || operand >= _sheep->getVariableCount()) {
				warning("XSheepMachine::interpret(): variable %d out of range", operand);
				return finishInterpret(kResultError);
			}

			variables[operand] = _stack.pop();
			break;
		case kSheepOpLoadI:
		case kSheepOpLoadF:
		case kSheepOpLoadS:
			if (!fetchOperand(&operand))
				return finishInterpret(kResultError);

			variables = _sheep->getVariables();

			if (operand < 0 || operand >= _sheep->getVariableCount()) {
				warning("XSheepMachine::interpret(): variable %d out of range", operand);
				return finishInterpret(kResultError);
			}

			_stack.push(variables[operand]);
			break;
		case kSheepOpPushI:
		case kSheepOpPushF:
		case kSheepOpPushS:
			if (!fetchOperand(&operand))
				return finishInterpret(kResultError);

			value.slotValue = 0;
			value.intValue = operand;
			_stack.push(value);
			break;
		case kSheepOpPop:
			_stack.drop();
			break;
		case kSheepOpAddI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = (int32)((uint32)slot->intValue + (uint32)operand);
			break;
		case kSheepOpAddF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->floatValue = chopAdd(slot->floatValue, value.floatValue);
			break;
		case kSheepOpSubtractI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = (int32)((uint32)slot->intValue - (uint32)operand);
			break;
		case kSheepOpSubtractF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->floatValue = chopSub(slot->floatValue, value.floatValue);
			break;
		case kSheepOpMultiplyI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = (int32)((uint32)slot->intValue * (uint32)operand);
			break;
		case kSheepOpMultiplyF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->floatValue = chopMul(slot->floatValue, value.floatValue);
			break;
		case kSheepOpDivideI:
			divisor = _stack.pop().intValue;
			if (!divisor) {
				reportDivideByZero();
				return finishInterpret(kResultError);
			}

			slot = _stack.getTop();
			if (divisor == -1 && slot->intValue == (int32)0x80000000) {
				warning("XSheepMachine::interpret(): integer overflow in DivideI");
				break;
			}

			slot->intValue = slot->intValue / divisor;
			break;
		case kSheepOpDivideF:
			value = _stack.pop();
			if (!(value.floatValue > 0.0f) && !(value.floatValue < 0.0f)) {
				reportDivideByZero();
				return finishInterpret(kResultError);
			}

			slot = _stack.getTop();
			slot->floatValue = chopDiv(slot->floatValue, value.floatValue);
			break;
		case kSheepOpNegateI:
			slot = _stack.getTop();
			slot->intValue = (int32)(0 - (uint32)slot->intValue);
			break;
		case kSheepOpNegateF:
			slot = _stack.getTop();
			slot->floatValue = -slot->floatValue;
			break;
		case kSheepOpIsEqualI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = slot->intValue == operand ? 1 : 0;
			break;
		case kSheepOpIsEqualF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->intValue = (!(slot->floatValue < value.floatValue) && !(slot->floatValue > value.floatValue)) ? 1 : 0;
			break;
		case kSheepOpIsNotEqualI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = slot->intValue != operand ? 1 : 0;
			break;
		case kSheepOpIsNotEqualF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->intValue = (slot->floatValue < value.floatValue || slot->floatValue > value.floatValue) ? 1 : 0;
			break;
		case kSheepOpIsGreaterI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = slot->intValue > operand ? 1 : 0;
			break;
		case kSheepOpIsGreaterF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->intValue = !(slot->floatValue <= value.floatValue) ? 1 : 0;
			break;
		case kSheepOpIsLessI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = slot->intValue < operand ? 1 : 0;
			break;
		case kSheepOpIsLessF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->intValue = slot->floatValue < value.floatValue ? 1 : 0;
			break;
		case kSheepOpIsGreaterEqualI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = slot->intValue >= operand ? 1 : 0;
			break;
		case kSheepOpIsGreaterEqualF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->intValue = !(slot->floatValue < value.floatValue) ? 1 : 0;
			break;
		case kSheepOpIsLessEqualI:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = slot->intValue <= operand ? 1 : 0;
			break;
		case kSheepOpIsLessEqualF:
			value = _stack.pop();
			slot = _stack.getTop();
			slot->intValue = slot->floatValue <= value.floatValue ? 1 : 0;
			break;
		case kSheepOpIToF:
			if (!fetchOperand(&operand))
				return finishInterpret(kResultError);

			slot = _stack.getAt(operand);
			slot->floatValue = chopFromInt(slot->intValue);
			break;
		case kSheepOpFToI:
			if (!fetchOperand(&operand))
				return finishInterpret(kResultError);

			slot = _stack.getAt(operand);
			if (slot->floatValue != slot->floatValue || slot->floatValue >= 9.2233720368547758e18f || slot->floatValue < -9.2233720368547758e18f) {
				warning("XSheepMachine::interpret(): FToI of a float outside the 64 bit range");
				slot->intValue = 0;
			} else {
				slot->intValue = (int32)(int64)slot->floatValue;
			}

			break;
		case kSheepOpModulo:
			divisor = _stack.pop().intValue;
			if (!divisor) {
				reportDivideByZero();
				return finishInterpret(kResultError);
			}

			slot = _stack.getTop();
			if (divisor == -1 && slot->intValue == (int32)0x80000000) {
				warning("XSheepMachine::interpret(): integer overflow in Modulo");
				slot->intValue = 0;
				break;
			}

			slot->intValue = slot->intValue % divisor;
			break;
		case kSheepOpAnd:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = (slot->intValue != 0 && operand != 0) ? 1 : 0;
			break;
		case kSheepOpOr:
			operand = _stack.pop().intValue;
			slot = _stack.getTop();
			slot->intValue = (slot->intValue != 0 || operand != 0) ? 1 : 0;
			break;
		case kSheepOpNot:
			slot = _stack.getTop();
			slot->intValue = slot->intValue == 0 ? 1 : 0;
			break;
		case kSheepOpGetString:
			slot = _stack.getTop();
			slot->stringValue = _sheep->getStringConstant(slot->intValue);
			break;
		default:
			return finishInterpret(kResultError);
		}
	}
}

void XSheepMachine::callSysFunction(bool hasResult) {
	int32 importIndex;

	if (!fetchOperand(&importIndex)) {
		terminate();
		return;
	}

	const SysExport *command = _sheep->getImport(importIndex);
	if (!command) {
		warning("XSheepMachine::callSysFunction(): the import %d is not available", importIndex);
		terminate();
		return;
	}

	if (command->level == 2 && !XSheepEngine::isDeveloperMode()) {
		SheepValue zero;

		zero.slotValue = 0;
		_stack.push(zero);
		return;
	}

	if (XSheepEngine::isDebugFlagSet(32)) {
		const char *functionName = getFunctionName();

		debug("Call from sheep %s:%s line %d to sys function '%s'", getSheepName(), functionName ? functionName : "", getLine(-1), command->name);
	}

	if (XSheepEngine::isDebugFlagSet(14) && command->level) {
		const char *functionName = getFunctionName();

		debug("Error: illegal call of nonproduction sheep export %s in %s:%s.", command->name, getSheepName(), functionName ? functionName : "");
	}

	bool waitFlag = (command->flags & 1) != 0;
	Notify waitNotify(0, 0);
	const Notify *wait = nullptr;

	if (waitFlag && _waitBlockOpen && !_preloadOnly) {
		int linkHandle = addWait();

		waitNotify.setTarget(_engine->getHandle());
		waitNotify.setCode(linkHandle);
		wait = &waitNotify;
	}

	int32 count = _stack.pop().intValue;
	if (count < 0 || count > _stack.getTopIndex() + 1) {
		warning("XSheepMachine::callSysFunction(): argument count %d does not fit the stack (top %d)", count, _stack.getTopIndex());
		count = count < 0 ? 0 : _stack.getTopIndex() + 1;
	}

	Common::Array<SheepValue> args;

	args.resize(count);

	for (int32 i = 0; i < count; i++)
		args[i] = *_stack.getAt(count - 1 - i);

	if (count)
		_stack.popCount(count);

	SheepValue result;

	result.slotValue = 0;

	int returnCode = 0;

	if (!_preloadOnly || (command->flags & 4) != 0) {
		SheepCall call;

		call.preload = _preloadOnly;
		call.wait = wait;
		call.thread = &_cursor;
		call.result = &result;
		call.args = args.empty() ? nullptr : &args[0];
		call.argCount = count;
		call.command = command;

		if (command->wrapper)
			returnCode = command->wrapper(&call);
		else
			warning("XSheepMachine::callSysFunction(): the command '%s' has no function", command->name);
	}

	if (!_state)
		return;

	if (hasResult) {
		_stack.push(result);
	} else {
		SheepValue marker;

		marker.slotValue = 0;
		marker.intValue = 0x564F4944;
		_stack.push(marker);
	}

	if (returnCode == 1) {
		if (Notify::isValid(wait))
			g_engine->postNotify(wait);
	} else if (returnCode != 2) {
		if (returnCode == 3) {
			const char *functionName = getFunctionName();

			warning("A fatal occurred while executing %s:%s", getSheepName(), functionName ? functionName : "");
			terminate();
		}

		return;
	}

	const char *functionName = getFunctionName();

	warning("An error occurred while executing %s:%s", getSheepName(), functionName ? functionName : "");
}

void XSheepMachine::attach(ParentControl *owner) {
	_sheep->setRefCount(_sheep->getRefCount() + 1);
	_sheep->touch();

	if (!owner)
		owner = InterfaceMgr::getTopOrPendingLayer();

	setOwner(owner);
}

void XSheepMachine::detach() {
	postFinishedNotify();

	if (_sheep) {
		_sheep->setRefCount(_sheep->getRefCount() - 1);
		_sheep = nullptr;
	} else {
		warning("XSheepMachine::detach(): the machine has no sheep");
	}

	setOwner(nullptr);
}

void XSheepMachine::postFinishedNotify() {
	Notify notify(_notifyTarget, _notifyCode);

	g_engine->postNotify(&notify);
	_notifyTarget = 0;
	_notifyCode = 0;
}

int XSheepMachine::addWait() {
	int linkHandle = _engine->addNotifyLink(this, getWaitCount());
	MachineWait wait;

	wait.handle = linkHandle;
	wait.done = false;
	_waits.push_back(wait);
	updateBlocking();
	return linkHandle;
}

bool XSheepMachine::updateBlocking() {
	bool blocking = false;

	for (uint32 i = 0; i < _waits.size(); i++) {
		if (!_waits[i].done) {
			blocking = true;
			break;
		}
	}

	if (!blocking && _blocking) {
		_waits.clear();

		if (XSheepEngine::isDebugFlagSet(28)) {
			const char *functionName = getFunctionName();

			debug("Sheep %s:%s released at line %d", getSheepName(), functionName ? functionName : "", getLine(-1));
		}
	}

	_blocking = blocking;
	return blocking;
}

} // End of namespace Gk3
