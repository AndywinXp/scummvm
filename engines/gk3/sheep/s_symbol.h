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

#ifndef GK3_SHEEP_S_SYMBOL_H
#define GK3_SHEEP_S_SYMBOL_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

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

} // End of namespace Gk3

#endif // GK3_SHEEP_S_SYMBOL_H
