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

#ifndef GK3_SHEEP_S_TOKEN_H
#define GK3_SHEEP_S_TOKEN_H

#include "common/scummsys.h"

namespace Gk3 {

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

} // End of namespace Gk3

#endif // GK3_SHEEP_S_TOKEN_H
