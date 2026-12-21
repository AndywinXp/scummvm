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

#ifndef GK3_REG_EXP_H
#define GK3_REG_EXP_H

#include "common/scummsys.h"

namespace Gk3 {

class RegExp {
public:
	explicit RegExp(int32 nsubexp);
	~RegExp();

	RegExp *compile(const char *pattern);
	int32 exec(const char *text);
	int32 matchLength();

private:
	enum Opcode {
		kEnd = 0,
		kBol = 1,
		kEol = 2,
		kAny = 3,
		kAnyOf = 4,
		kAnyBut = 5,
		kBranch = 6,
		kBack = 7,
		kExactly = 8,
		kNothing = 9,
		kStar = 10,
		kPlus = 11,
		kOpen = 20,
		kClose = 30
	};

	enum ParseFlags {
		kWorst = 0,
		kHasWidth = 1,
		kSimple = 2,
		kSpStart = 4
	};

	RegExp(const RegExp &);
	RegExp &operator=(const RegExp &);

	char *reg(int paren, int *flagp);
	char *regnode(char op);
	char *regbranch(int *flagp);
	char *regpiece(int *flagp);
	char *regatom(int *flagp);
	void reginsert(char op, char *opnd);
	void regtail(char *p, char *val);
	void regoptail(char *p, char *val);
	int regtry(const char *text);
	int regmatch(char *prog);
	uint32 regrepeat(char *node);
	char *regnext(char *p);

	int _emitPass;
	int _compiled;
	char *_matchedText;
	int32 _nsubexp;
	const char **_startp;
	const char **_endp;
	char _regstart;
	char _reganch;
	char *_regmust;
	int32 _regmlen;
	char *_program;
	const char *_regparse;
	int _regnpar;
	char *_regcode;
	char _regdummy[3];
	int32 _regsize;
	const char *_reginput;
	const char *_regbol;
};

} // End of namespace Gk3

#endif // GK3_REG_EXP_H
