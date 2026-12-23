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

#ifndef GK3_DEV_REPORT_SCOPE_H
#define GK3_DEV_REPORT_SCOPE_H

#include "common/scummsys.h"

namespace Gk3 {

class ReportScope {
public:
	ReportScope(const char *file, int32 line, int reportType, const ReportScope *parent);
	~ReportScope();

	void vprint(const char *format, va_list args);
	void print(const char *format, ...) GCC_PRINTF(2, 3);
	void writeRaw(const char *text, int32 length);

	void indent() { _indent++; }
	void unindent() { _indent--; }

private:
	int32 _indent;
	int _reportType;
	const char *_file;
	int32 _line;
};

} // End of namespace Gk3

#endif // GK3_DEV_REPORT_SCOPE_H
