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

#include "gk3/gk3.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/dev/report_scope.h"
#include "gk3/interface/app.h"

namespace Gk3 {

ReportScope::ReportScope(const char *file, int32 line, int reportType, const ReportScope *parent) : _indent(0), _reportType(reportType), _file(file), _line(line) {
	if (parent)
		*this = *parent;

	if (Gk3Engine::hasReportMgr())
		g_engine->getApp()->getReportMgr()->beginReport(file, line, _reportType);
}

ReportScope::~ReportScope() {
	if (Gk3Engine::hasReportMgr())
		g_engine->getApp()->getReportMgr()->endReport(_reportType);
}

void ReportScope::vprint(const char *format, va_list args) {
	Gk3Engine::reportV(_file, _line, _reportType, _indent, format, args);
}

void ReportScope::print(const char *format, ...) {
	va_list args;

	va_start(args, format);
	vprint(format, args);
	va_end(args);
}

void ReportScope::writeRaw(const char *text, int32 length) {
	Gk3Engine::reportRaw(_file, _line, _reportType, _indent, text, length);
}

} // End of namespace Gk3
