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

#ifndef GK3_ENGINE_ENGINE_MESSAGE_H
#define GK3_ENGINE_ENGINE_MESSAGE_H

#include "common/scummsys.h"

#include "gk3/base/point.h"

namespace Gk3 {

enum EngineMessageId {
	kMessageActivate = 0x06,
	kMessageClose = 0x10,
	kMessageActivateApp = 0x1C,
	kMessageKeyDown = 0x100,
	kMessageKeyUp = 0x101,
	kMessageChar = 0x102,
	kMessageSysKeyDown = 0x104,
	kMessageSysKeyUp = 0x105,
	kMessageSysChar = 0x106,
	kMessageKeyLast = 0x107,
	kMessageCommand = 0x111,
	kMessageMouseMove = 0x200,
	kMessageLeftDown = 0x201,
	kMessageLeftUp = 0x202,
	kMessageLeftDoubleClick = 0x203,
	kMessageRightDown = 0x204,
	kMessageRightUp = 0x205,
	kMessageRightDoubleClick = 0x206,
	kMessageMiddleDown = 0x207,
	kMessageMiddleUp = 0x208,
	kMessageMiddleDoubleClick = 0x209,
	kMessageMouseLast = 0x209,
	kMessageStartup = 0x401,
	kMessageLoadPending = 0x402,
	kMessageRestart = 0x403
};

enum EngineCommandId {
	kCommandRequestClose = 40001
};

struct EngineMessage {
	EngineMessage() : message(0), wParam(0), lParam(0), point(0, 0) {}

	uint32 message;
	int32 wParam;
	int32 lParam;
	Point point;
};

} // End of namespace Gk3

#endif // GK3_ENGINE_ENGINE_MESSAGE_H
