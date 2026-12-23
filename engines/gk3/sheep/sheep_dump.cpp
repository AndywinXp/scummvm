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

#include "common/endian.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/dev/report_scope.h"
#include "gk3/interface/layer.h"
#include "gk3/sheep/notify_link.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_code_cursor.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sheep_opcode.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/x_sheep_engine.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

void NotifyLink::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	if (!_isUsed) {
		scope.print("<not used>\n");
		return;
	}

	if (!_machine) {
		scope.print("<used> - <not linked>\n");
		return;
	}

	int state = _machine->getState();
	SObject *sheep = (state == 1 || state == 2) ? _machine->getSheep() : nullptr;
	const char *name = "";

	if (sheep && sheep->getData())
		name = sheep->getData()->getName().c_str();

	scope.print("<used> - VM target = %s, VM signal index = %d\n", name, _signalIndex);
}

void XSheepMachine::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *layerName = "<no owner>";

	if (_owner)
		layerName = static_cast<Layer *>(_owner)->getLayerName().c_str();

	scope.print("owning layer: %s\n", layerName);
	scope.print("attached to sheep: %s\n", getSheepName());

	const char *stateText = "<UNKNOWN STATE>";
	bool active = false;

	switch (_state) {
	case kStateInactive:
		stateText = "inactive";
		break;
	case kStateRunning:
		stateText = "running";
		active = true;
		break;
	case kStatePaused:
		stateText = "paused";
		active = true;
		break;
	case kStateInvalid:
		stateText = "invalid";
		break;
	default:
		break;
	}

	scope.print("current state: %s\n", stateText);

	if (!active)
		return;

	if (_cursor.hasCode()) {
		scope.print("instruction pointer:");
		scope.indent();
		scope.print("code offset %d\n", (int)(_cursor._ip - _cursor._base));
		scope.print("function offset %d\n", (int)(_cursor._ip - _cursor._funcStart));
		const char *functionName = getFunctionName();

		scope.print("function is '%s'\n", functionName ? functionName : "");

		int line = getLine(-1);
		if (line == -1)
			scope.print("<debug info not available>\n");
		else
			scope.print("line number = %d\n", line);

		scope.unindent();
	} else {
		scope.print("instruction pointer: invalid\n");
	}

	scope.print("someone waiting on thread completion: %s\n", _notifyTarget ? "yes" : "no");
	scope.print("is preloading only: %s\n", _preloadOnly ? "no" : "yes");
	scope.print("is currently blocking: %s\n", _blocking ? "no" : "yes");
	scope.print("wait block currently open: %s\n", _waitBlockOpen ? "no" : "yes");
}

void XSheepMachine::dumpSummary(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *stateText = "<UNKNOWN STATE>";
	bool checkCode = false;

	switch (_state) {
	case kStateInactive:
		stateText = "inactive";
		break;
	case kStateRunning:
		stateText = "running";
		checkCode = true;
		break;
	case kStatePaused:
		stateText = "paused";
		checkCode = true;
		break;
	case kStateInvalid:
		stateText = "invalid";
		break;
	default:
		break;
	}

	const char *functionName = getFunctionName();
	if (!functionName)
		functionName = "";

	if (!checkCode || !_cursor.hasCode()) {
		scope.print("%s:%s (%s)", getSheepName(), functionName, stateText);
		return;
	}

	scope.print("%s:%s (%s) at func offset %d", getSheepName(), functionName, stateText, (int)(_cursor._ip - _cursor._funcStart));

	int line = getLine(-1);
	if (line == -1)
		scope.print(" (<no debug info>)");
	else
		scope.print(" (line %d)", line);
}

void SheepCodeCursor::disassemble(Common::String *out, uint32 indent) {
	const byte *functionEnd = _funcStart + _funcLength;
	while (_ip < functionEnd) {
		*out += Common::String::format("%*s", (int)indent, "");
		SComponent::appendHexField(out, (uint32)(_ip - _funcStart), 4, false);
		*out += ": ";

		int opcode = *_ip;

		_ip++;
		SComponent::appendHexField(out, (uint32)opcode, 2, false);
		*out += " ";

		int operandCount = XSheepMachine::getOpcodeOperandCount(opcode);
		int32 operand = 0;

		if (operandCount) {
			if (_ip + 4 > _base + _size) {
				warning("SheepCodeCursor::disassemble(): the operand is outside the code");
				return;
			}

			operand = READ_LE_INT32(_ip);

			for (int k = 0; k < 4 * operandCount; k++) {
				SComponent::appendHexField(out, _ip[k], 2, false);
				*out += " ";
			}

			_ip += 4;
			*out += " ";
		} else {
			*out += "             ";
		}

		*out += XSheepMachine::getOpcodeName(opcode);

		if (operandCount) {
			*out += ", ";

			if (opcode == kSheepOpBranch || opcode == kSheepOpBranchIfZero) {
				SComponent::appendHexField(out, (uint32)operand, 4, true);
			} else if (opcode == kSheepOpPushF) {
				float floatOperand;

				memcpy(&floatOperand, &operand, sizeof(floatOperand));
				*out += Common::String::format("%gf", (double)floatOperand);
			} else {
				*out += Common::String::format("%d", (int)operand);
			}
		}

		*out += "\n";
	}

	if (_ip > functionEnd)
		warning("SheepCodeCursor::disassemble(): an operand ran past the end of the function");
}

void XSheepEngine::dumpState(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	int32 objectCount = _objectCode.getCount();
	if (objectCount) {
		scope.print("Object code (%d elements):\n", objectCount);
		scope.indent();

		for (int32 i = 0; i < objectCount; i++) {
			scope.print("Object code %d (0x%X):\n", i, (uint32)(uintptr)getSheepAt(i));
			scope.indent();
			getSheepAt(i)->dump(&scope);
			scope.unindent();
		}

		scope.unindent();
	} else {
		scope.print("Object code: <none currently allocated>\n");
	}

	int32 threadCount = _threads.getCount();
	if (threadCount) {
		scope.print("Threads (%d elements):\n", threadCount);
		scope.indent();

		for (int32 i = 0; i < threadCount; i++) {
			scope.print("Thread %d (0x%X):\n", i, (uint32)(uintptr)getThreadAt(i));
			scope.indent();
			getThreadAt(i)->dump(&scope);
			scope.unindent();
		}

		scope.unindent();
	} else {
		scope.print("Threads: <none currently allocated>\n");
	}

	int32 linkCount = (int32)_notifies.size();
	if (linkCount) {
		scope.print("Notify links (%d elements):\n", linkCount);
		scope.indent();

		for (int32 i = 0; i < linkCount; i++) {
			scope.print("Notify link %d (0x%X):\n", i, (uint32)(uintptr)&_notifies[i]);
			scope.indent();
			_notifies[i].dump(&scope);
			scope.unindent();
		}

		scope.unindent();
	} else {
		scope.print("Notify links: <none currently in queue>\n");
	}

	scope.print("Global sheep caching %s enabled\n", _disableCaching ? "is not" : "is");
}

void XSheepEngine::dumpSheep(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	int32 count = _objectCode.getCount();
	if (!count) {
		scope.print("<none currently allocated>\n");
		return;
	}

	for (int32 i = 0; i < count; i++) {
		SObject *sheep = getSheepAt(i);
		if (!sheep->getRefCount())
			continue;

		scope.print("%d (0x%X): ", i, (uint32)(uintptr)sheep);
		sheep->dumpBrief(&scope);
		scope.print("\n");
	}
}

void XSheepEngine::dumpThreads(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	int32 count = _threads.getCount();
	if (!count) {
		scope.print("<none currently allocated>\n");
		return;
	}

	for (int32 i = 0; i < count; i++) {
		XSheepMachine *machine = getThreadAt(i);
		if (!machine->getState())
			continue;

		scope.print("%d (0x%X): ", i, (uint32)(uintptr)machine);
		machine->dumpSummary(&scope);
		scope.print("\n");
	}
}

void XSheepEngine::dumpCommandsMatching(const char *text, const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_sysExports->dumpNamesContaining(text, &scope);
}

void XSheepEngine::dumpCommandsMatchingAny(const char *text, const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_sysExports->dumpHelpContaining(text, &scope);
}

void XSheepEngine::dumpCommands(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_sysExports->dumpAll(&scope);
}

void XSheepEngine::dumpCommandHelp(const char *name, const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_sysExports->dumpHelp(name, &scope);
}

void SheepEngine::dumpState(const ReportScope *parent) {
	_engine->dumpState(parent);
}

void SheepEngine::dumpSheep(const ReportScope *parent) {
	_engine->dumpSheep(parent);
}

void SheepEngine::dumpThreads(const ReportScope *parent) {
	_engine->dumpThreads(parent);
}

void SheepEngine::dumpCommandsMatching(const char *text, const ReportScope *parent) {
	_engine->dumpCommandsMatching(text, parent);
}

void SheepEngine::dumpCommandsMatchingAny(const char *text, const ReportScope *parent) {
	_engine->dumpCommandsMatchingAny(text, parent);
}

void SheepEngine::dumpCommands(const ReportScope *parent) {
	_engine->dumpCommands(parent);
}

void SheepEngine::dumpCommandHelp(const char *name, const ReportScope *parent) {
	_engine->dumpCommandHelp(name, parent);
}

} // End of namespace Gk3
