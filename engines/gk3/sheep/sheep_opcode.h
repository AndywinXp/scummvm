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

#ifndef GK3_SHEEP_SHEEP_OPCODE_H
#define GK3_SHEEP_SHEEP_OPCODE_H

namespace Gk3 {

enum SheepOpcode {
	kSheepOpSitnSpin = 0,
	kSheepOpYield = 1,
	kSheepOpCallSysFunctionV = 2,
	kSheepOpCallSysFunctionI = 3,
	kSheepOpCallSysFunctionF = 4,
	kSheepOpCallSysFunctionS = 5,
	kSheepOpBranch = 6,
	kSheepOpBranchGoto = 7,
	kSheepOpBranchIfZero = 8,
	kSheepOpBeginWait = 9,
	kSheepOpEndWait = 10,
	kSheepOpReturnV = 11,
	kSheepOpFatal = 12,
	kSheepOpStoreI = 13,
	kSheepOpStoreF = 14,
	kSheepOpStoreS = 15,
	kSheepOpLoadI = 16,
	kSheepOpLoadF = 17,
	kSheepOpLoadS = 18,
	kSheepOpPushI = 19,
	kSheepOpPushF = 20,
	kSheepOpPushS = 21,
	kSheepOpPop = 22,
	kSheepOpAddI = 23,
	kSheepOpAddF = 24,
	kSheepOpSubtractI = 25,
	kSheepOpSubtractF = 26,
	kSheepOpMultiplyI = 27,
	kSheepOpMultiplyF = 28,
	kSheepOpDivideI = 29,
	kSheepOpDivideF = 30,
	kSheepOpNegateI = 31,
	kSheepOpNegateF = 32,
	kSheepOpIsEqualI = 33,
	kSheepOpIsEqualF = 34,
	kSheepOpIsNotEqualI = 35,
	kSheepOpIsNotEqualF = 36,
	kSheepOpIsGreaterI = 37,
	kSheepOpIsGreaterF = 38,
	kSheepOpIsLessI = 39,
	kSheepOpIsLessF = 40,
	kSheepOpIsGreaterEqualI = 41,
	kSheepOpIsGreaterEqualF = 42,
	kSheepOpIsLessEqualI = 43,
	kSheepOpIsLessEqualF = 44,
	kSheepOpIToF = 45,
	kSheepOpFToI = 46,
	kSheepOpModulo = 47,
	kSheepOpAnd = 48,
	kSheepOpOr = 49,
	kSheepOpNot = 50,
	kSheepOpGetString = 51,
	kSheepOpDebugBreakpoint = 52
};

} // End of namespace Gk3

#endif // GK3_SHEEP_SHEEP_OPCODE_H
