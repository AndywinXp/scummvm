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

#include "gk3/sheep/s_symbol.h"

namespace Gk3 {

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
