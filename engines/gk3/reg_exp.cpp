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
#include "common/textconsole.h"

#include "gk3/reg_exp.h"

namespace Gk3 {

RegExp::RegExp(int nsubexp) {
	_emitPass = 0;
	_regstart = 0;
	_reganch = 0;
	_regmust = nullptr;
	_regmlen = 0;
	_regparse = nullptr;
	_regnpar = 0;
	_regcode = nullptr;
	_regdummy[0] = 0;
	_regdummy[1] = 0;
	_regdummy[2] = 0;
	_regsize = 0;
	_reginput = nullptr;
	_regbol = nullptr;

	if (nsubexp < 0) {
		warning("RegExp::RegExp(): negative subexpression count %d", nsubexp);
		nsubexp = 0;
	}

	_nsubexp = nsubexp;
	_compiled = 0;
	_program = nullptr;
	_matchedText = nullptr;
	_startp = new const char *[_nsubexp];
	_endp = new const char *[_nsubexp];

	for (int i = 0; i < _nsubexp; ++i) {
		_startp[i] = nullptr;
		_endp[i] = nullptr;
	}
}

RegExp::~RegExp() {
	delete[] _program;
	delete[] _matchedText;
	delete[] _startp;
	delete[] _endp;
}

RegExp *RegExp::compile(const char *pattern) {
	int flags;

	if (pattern == nullptr)
		return nullptr;

	_regparse = pattern;
	_regdummy[2] = 0;
	_regdummy[1] = 0;
	_regdummy[0] = kNothing;
	_regcode = _regdummy;
	_compiled = 1;
	_emitPass = 0;
	_regnpar = 1;
	_regsize = 0;

	if (reg(0, &flags) == nullptr)
		return nullptr;

	delete[] _program;
	_program = new char[_regsize];
	memset(_program, 0, _regsize * sizeof(char));

	if (_program == nullptr)
		return nullptr;

	_regcode = _program;
	_regparse = pattern;
	_emitPass = 1;
	_regnpar = 1;

	if (reg(0, &flags) == nullptr)
		return nullptr;

	_regstart = 0;
	_reganch = 0;
	_regmust = nullptr;
	_regmlen = 0;

	char *scan = _program;
	char *next = regnext(scan);
	if (next == nullptr) {
		warning("RegExp::compile(): program without end node");
		return nullptr;
	}

	if (*next == kEnd) {
		scan += 3;
		if (*scan == kExactly) {
			_regstart = scan[3];
		} else if (*scan == kBol) {
			_reganch = 1;
		}

		if ((flags & kSpStart) != 0) {
			char *longest = nullptr;
			size_t length = 0;

			while (scan != nullptr) {
				if (*scan == kExactly && strlen(scan + 3) >= length) {
					longest = scan + 3;
					length = strlen(scan + 3);
				}

				scan = regnext(scan);
			}

			_regmust = longest;
			_regmlen = (int)length;
		}
	}

	return this;
}

char *RegExp::reg(int paren, int *flagp) {
	char *ret = nullptr;
	char *branch;
	char *ender;
	char *scan;
	int parno = 0;
	int flags;

	*flagp = kHasWidth;

	if (paren) {
		if (_regnpar >= _nsubexp) {
			warning("RegExp::reg(): Too many (). NSUBEXP is set to %d", _nsubexp);
			return nullptr;
		}

		parno = _regnpar;
		_regnpar++;
		ret = regnode((char)(parno + kOpen));
	}

	branch = regbranch(&flags);
	if (branch == nullptr)
		return nullptr;

	if (paren)
		regtail(ret, branch);
	else
		ret = branch;

	for (;;) {
		if ((flags & kHasWidth) == 0)
			*flagp &= ~kHasWidth;

		*flagp |= flags & kSpStart;

		if (*_regparse != '|')
			break;

		_regparse++;
		branch = regbranch(&flags);
		if (branch == nullptr)
			return nullptr;

		regtail(ret, branch);
	}

	ender = regnode((char)(paren == 0 ? kEnd : parno + kClose));
	regtail(ret, ender);

	for (scan = ret; scan != nullptr; scan = regnext(scan))
		regoptail(scan, ender);

	if (paren) {
		char closing = *_regparse;
		_regparse++;

		if (closing != ')') {
			warning("RegExp::reg(): unterminated ()");
			return nullptr;
		}
	} else if (*_regparse != '\0') {
		if (*_regparse == ')')
			warning("RegExp::reg(): unmatched ()");
		else
			warning("RegExp::reg(): internal error: junk on end");

		return nullptr;
	}

	return ret;
}

char *RegExp::regnode(char op) {
	if (_emitPass) {
		*_regcode++ = op;
		*_regcode++ = 0;
		*_regcode++ = 0;
		return _regcode - 3;
	}

	_regsize += 3;
	return _regcode;
}

char *RegExp::regbranch(int *flagp) {
	char *ret;
	char *chain = nullptr;
	char *latest;
	int flags;

	*flagp = kWorst;

	ret = regnode(kBranch);

	while (*_regparse != '\0' && *_regparse != '|' && *_regparse != ')') {
		latest = regpiece(&flags);
		if (latest == nullptr)
			return nullptr;

		*flagp |= flags & kHasWidth;

		if (chain != nullptr)
			regtail(chain, latest);
		else
			*flagp |= flags & kSpStart;

		chain = latest;
	}

	if (chain == nullptr)
		regnode(kNothing);

	return ret;
}

char *RegExp::regpiece(int *flagp) {
	char *ret;
	char *next;
	char op;
	int flags;

	ret = regatom(&flags);
	if (ret == nullptr)
		return nullptr;

	op = *_regparse;
	if (op != '*' && op != '+' && op != '?') {
		*flagp = flags;
		return ret;
	}

	if ((flags & kHasWidth) == 0 && op != '?') {
		warning("RegExp::regpiece(): *+ operand could be empty");
		return nullptr;
	}

	switch (op) {
	case '*':
		*flagp = kSpStart;
		break;
	case '+':
		*flagp = kSpStart | kHasWidth;
		break;
	case '?':
		*flagp = kWorst;
		break;
	}

	if (op == '*') {
		if ((flags & kSimple) != 0) {
			reginsert(kStar, ret);
		} else {
			reginsert(kBranch, ret);
			next = regnode(kBack);
			regoptail(ret, next);
			regoptail(ret, ret);
			next = regnode(kBranch);
			regtail(ret, next);
			next = regnode(kNothing);
			regtail(ret, next);
		}
	} else if (op == '+') {
		if ((flags & kSimple) != 0) {
			reginsert(kPlus, ret);
		} else {
			char *branch = regnode(kBranch);
			regtail(ret, branch);
			next = regnode(kBack);
			regtail(next, ret);
			next = regnode(kBranch);
			regtail(branch, next);
			next = regnode(kNothing);
			regtail(ret, next);
		}
	} else {
		reginsert(kBranch, ret);
		next = regnode(kBranch);
		regtail(ret, next);
		next = regnode(kNothing);
		regtail(ret, next);
		regoptail(ret, next);
	}

	_regparse++;
	if (*_regparse == '*' || *_regparse == '+' || *_regparse == '?') {
		warning("RegExp::regpiece(): nested *?+");
		return nullptr;
	}

	return ret;
}

char *RegExp::regatom(int *flagp) {
	char *ret;
	int flags;
	int ch;

	*flagp = kWorst;

	ch = (int8)*_regparse;
	_regparse++;

	switch (ch) {
	case '^':
		return regnode(kBol);

	case '$':
		return regnode(kEol);

	case '.':
		ret = regnode(kAny);
		*flagp |= kHasWidth | kSimple;
		return ret;

	case '[': {
		if (*_regparse == '^') {
			ret = regnode(kAnyBut);
			_regparse++;
		} else {
			ret = regnode(kAnyOf);
		}

		int first = (int8)*_regparse;
		if (first == ']' || first == '-') {
			if (_emitPass)
				*_regcode++ = (char)first;
			else
				++_regsize;

			_regparse++;
		}

		int current;

		for (;;) {
			current = (int8)*_regparse;
			_regparse++;

			if (current == '\0' || current == ']')
				break;

			if (current == '-') {
				int rangeEnd = (int8)*_regparse;
				if (rangeEnd != ']' && rangeEnd != '\0') {
					int rangeStart = (int8)_regparse[-2];
					if (rangeStart > rangeEnd) {
						warning("RegExp::regatom(): invalid [] range");
						return nullptr;
					}

					while (++rangeStart <= rangeEnd) {
						if (_emitPass)
							*_regcode++ = (char)rangeStart;
						else
							++_regsize;
					}

					_regparse++;
				} else {
					if (_emitPass)
						*_regcode++ = '-';
					else
						++_regsize;
				}
			} else {
				if (_emitPass)
					*_regcode++ = (char)current;
				else
					++_regsize;
			}
		}

		if (_emitPass)
			*_regcode++ = 0;
		else
			++_regsize;

		if (current != ']') {
			warning("RegExp::regatom(): unmatched []");
			return nullptr;
		}

		*flagp |= kHasWidth | kSimple;
		return ret;
	}

	case '(':
		ret = reg(1, &flags);
		if (ret == nullptr)
			return nullptr;

		*flagp |= flags & (kHasWidth | kSpStart);
		return ret;

	case '\0':
	case '|':
	case ')':
		warning("RegExp::regatom(): internal error: \\0|) unexpected");
		return nullptr;

	case '?':
	case '+':
	case '*':
		warning("RegExp::regatom(): ?+* follows nothing");
		return nullptr;

	case '\\': {
		if (*_regparse == '\0') {
			warning("RegExp::regatom(): trailing \\");
			return nullptr;
		}

		ret = regnode(kExactly);
		char escaped = *_regparse;
		_regparse++;

		if (_emitPass)
			*_regcode++ = escaped;
		else
			++_regsize;

		if (_emitPass)
			*_regcode++ = 0;
		else
			++_regsize;

		*flagp |= kHasWidth | kSimple;
		return ret;
	}

	default: {
		const char *metaCharacters = "^$.[()|?+*\\";

		_regparse--;
		size_t length = strcspn(_regparse, metaCharacters);
		if (length == 0) {
			warning("RegExp::regatom(): internal error: strcspn 0");
			return nullptr;
		}

		char ender = _regparse[length];
		if (length > 1 && (ender == '*' || ender == '+' || ender == '?'))
			--length;

		*flagp |= kHasWidth;

		if (length == 1)
			*flagp |= kSimple;

		ret = regnode(kExactly);

		for (; length > 0; --length) {
			char literal = *_regparse;
			_regparse++;

			if (_emitPass)
				*_regcode++ = literal;
			else
				++_regsize;
		}

		if (_emitPass)
			*_regcode++ = 0;
		else
			++_regsize;

		return ret;
	}
	}
}

void RegExp::reginsert(char op, char *opnd) {
	if (_emitPass) {
		memmove(opnd + 3, opnd, _regcode - opnd);
		_regcode += 3;
		*opnd = op;
		opnd[1] = 0;
		opnd[2] = 0;
	} else {
		_regsize += 3;
	}
}

void RegExp::regtail(char *p, char *val) {
	if (_emitPass) {
		char *scan = p;
		char *temp;
		for (temp = regnext(p); temp != nullptr; temp = regnext(temp))
			scan = temp;

		int offset;

		if (*scan == kBack)
			offset = (int)(scan - val);
		else
			offset = (int)(val - scan);

		if (offset != (int16)offset)
			warning("RegExp::regtail(): jump offset %d does not fit in 16 bits", offset);

		WRITE_LE_INT16(scan + 1, (int16)offset);
	}
}

void RegExp::regoptail(char *p, char *val) {
	if (_emitPass) {
		if (*p == kBranch)
			regtail(p + 3, val);
	}
}

int RegExp::exec(const char *text) {
	delete[] _matchedText;
	_matchedText = nullptr;

	if (text == nullptr) {
		warning("RegExp::exec(): NULL argument to regexec");
		return -1;
	}

	if (!_compiled) {
		warning("RegExp::exec(): No regular expression provided yet");
		return -1;
	}

	if (_regmust != nullptr && strstr(text, _regmust) == nullptr)
		return -1;

	_regbol = text;

	if (_reganch == 0) {
		const char *scan = text;

		if (_regstart != 0) {
			while (!regtry(scan)) {
				if (*scan == '\0') {
					warning("RegExp::exec(): no match in an empty text");
					return -1;
				}

				scan = strchr(scan + 1, _regstart);
				if (scan == nullptr)
					return -1;
			}
		} else {
			while (!regtry(scan)) {
				if (*scan == '\0')
					return -1;
				++scan;
			}
		}

		int length = matchLength();
		_matchedText = new char[length + 1];
		_matchedText[matchLength()] = 0;
		strncpy(_matchedText, scan, matchLength());
		return (int)(scan - text);
	}

	if (!regtry(text))
		return -1;

	int length = matchLength();
	_matchedText = new char[length + 1];
	_matchedText[matchLength()] = 0;
	strncpy(_matchedText, text, matchLength());
	return 0;
}

int RegExp::matchLength() {
	if (_nsubexp < 1) {
		warning("RegExp::matchLength(): no subexpression slots");
		return 0;
	}

	const char *start = *_startp;
	if (start != nullptr && *_endp != nullptr)
		return (int)(*_endp - start);

	return 0;
}

int RegExp::regtry(const char *text) {
	_reginput = text;

	for (int i = 0; i < _nsubexp; ++i) {
		_startp[i] = nullptr;
		_endp[i] = nullptr;
	}

	if (!regmatch(_program))
		return 0;

	if (_nsubexp < 1) {
		warning("RegExp::regtry(): no subexpression slots");
		return 1;
	}

	*_startp = text;
	*_endp = _reginput;
	return 1;
}

int RegExp::regmatch(char *prog) {
	char *next;
	int op;

	for (;;) {
		if (prog == nullptr) {
			warning("RegExp::regmatch(): corrupted pointers");
			return 0;
		}

		next = regnext(prog);
		op = *prog;

		switch (op) {
		case kEnd:
			return 1;

		case kBol:
			if (_reginput != _regbol)
				return 0;

			break;

		case kEol:
			if (*_reginput != '\0')
				return 0;

			break;

		case kAny:
			if (*_reginput == '\0')
				return 0;

			++_reginput;
			break;

		case kAnyOf: {
			char current = *_reginput;
			if (current == '\0' || strchr(prog + 3, current) == nullptr)
				return 0;

			++_reginput;
			break;
		}

		case kAnyBut: {
			char current = *_reginput;
			if (current == '\0' || strchr(prog + 3, current) != nullptr)
				return 0;

			++_reginput;
			break;
		}

		case kBranch: {
			const char *save = _reginput;

			if (next == nullptr) {
				warning("RegExp::regmatch(): branch without a next node");
				return 0;
			}

			if (*next != kBranch) {
				next = prog + 3;
				break;
			}

			while (prog != nullptr && *prog == kBranch) {
				if (regmatch(prog + 3))
					return 1;

				_reginput = save;
				prog = regnext(prog);
			}

			if (prog == nullptr)
				warning("RegExp::regmatch(): corrupted pointers");

			return 0;
		}

		case kBack:
		case kNothing:
			break;

		case kExactly: {
			const char *operand = prog + 3;
			if (*operand != *_reginput)
				return 0;

			size_t length = strlen(operand);
			if (length > 1) {
				if (strncmp(operand, _reginput, length) != 0)
					return 0;
			}

			_reginput += length;
			break;
		}

		case kStar:
		case kPlus: {
			char nextChar;

			if (next == nullptr) {
				warning("RegExp::regmatch(): repeat without a next node");
				return 0;
			}

			if (*next == kExactly)
				nextChar = next[3];
			else
				nextChar = 0;

			const char *save = _reginput;
			unsigned int minCount = (op != kStar) ? 1 : 0;
			for (unsigned int i = regrepeat(prog + 3) + 1; i > minCount; --i) {
				_reginput = save + (i - 1);
				if ((nextChar == 0 || *_reginput == nextChar) && regmatch(next))
					return 1;
			}

			return 0;
		}

		default:
			if (op >= kOpen + 1 && op <= kOpen + 9) {
				const char *save = _reginput;
				int index = op - kOpen;

				if (!regmatch(next))
					return 0;

				if (_startp[index] == nullptr)
					_startp[index] = save;

				return 1;
			}

			if (op >= kClose + 1 && op <= kClose + 9) {
				const char *save = _reginput;
				int index = op - kClose;

				if (!regmatch(next))
					return 0;

				if (_endp[index] == nullptr)
					_endp[index] = save;

				return 1;
			}

			warning("RegExp::regmatch(): regexp corruption");
			return 0;
		}

		prog = next;
	}
}

unsigned int RegExp::regrepeat(char *node) {
	unsigned int count;
	const char *scan;

	switch (*node) {
	case kAny:
		return strlen(_reginput);

	case kAnyOf:
		return strspn(_reginput, node + 3);

	case kAnyBut:
		return strcspn(_reginput, node + 3);

	case kExactly:
		scan = _reginput;
		count = 0;

		while (*scan == node[3]) {
			++count;
			++scan;
		}

		return count;

	default:
		warning("RegExp::regrepeat(): internal error: bad call of regrepeat");
		return 0;
	}
}

char *RegExp::regnext(char *p) {
	int16 offset = READ_LE_INT16(p + 1);
	if (offset == 0)
		return nullptr;

	if (*p == kBack)
		return &p[-offset];

	return &p[offset];
}

} // End of namespace Gk3
