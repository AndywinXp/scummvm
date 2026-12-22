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

#ifndef GK3_SHEEP_S_MESSAGE_H
#define GK3_SHEEP_S_MESSAGE_H

#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

struct SSymbol;

class SMessage {
public:
	enum Manipulator {
		kManipulatorBegin = 0,
		kManipulatorLocation = 2,
		kManipulatorText = 3
	};

	enum Origin {
		kOriginGeneric = 0,
		kOriginCompiler = 1,
		kOriginLoader = 2,
		kOriginMachine = 3
	};

	enum Severity {
		kSeverityInfo = 0,
		kSeverityWarning = 1,
		kSeverityError = 2,
		kSeverityFatal = 3
	};

	SMessage();
	virtual ~SMessage();

	virtual void beginMessage();

	void reset();
	void terminateStreams();
	SMessage *applyManipulator(int manipulator);
	Common::String format();

	SMessage *appendText(const char *text);
	SMessage *appendUShort(uint16 value);
	SMessage *appendInt(int32 value);
	SMessage *appendSymbol(const SSymbol &symbol);
	SMessage *appendIndirectText(const char *const *text);
	SMessage *appendPrefix(const char *where);

	static const char *getSeverityName(int severity);
	static const char *getOriginName(int origin);

	int getOrigin() const { return _origin; }
	int getSeverity() const { return _severity; }
	void setOrigin(int origin) { _origin = origin; }
	void setSeverity(int severity) { _severity = severity; }

protected:
	int _currentStream;
	int _origin;
	int _severity;
	Common::String _location;
	Common::String _text;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_MESSAGE_H
