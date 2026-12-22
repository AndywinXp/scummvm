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

#ifndef GK3_PERSIST_PERSIST_TEXT_WRITER_H
#define GK3_PERSIST_PERSIST_TEXT_WRITER_H

#include "common/str.h"

#include "gk3/persist/persist_writer.h"

namespace Gk3 {

class PersistTextWriter : public PersistWriter {
public:
	PersistTextWriter(PersistSaveDb *owner, GOutputStream *stream);
	~PersistTextWriter() override;

	void enterState1(const char *name) override;
	void leaveState1() override;
	void enterState2(const char *name) override;
	void leaveState2() override;
	void enterState3(int32 serial) override;
	void leaveState3() override;
	void enterState4(const char *name) override;
	void leaveState4() override;
	void beginObject(const char *name) override;
	void endObject() override;
	void comment(const char *format, ...) override;
	void rewind() override;
	bool persistString(const char *name, Common::String *value, bool multiLine) override;
	bool persistCString(const char *name, char **value, bool multiLine) override;
	bool persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) override;
	bool persistBinary(const char *name, void *data, int32 size) override;

	void writeFormatted(bool newline, const char *format, ...);

private:
	static const int32 kEscapeBufferSize = 999;

	void writeToStream(const char *text, int32 length);
	void writeContextHeader();
	void writeLine(const char *text, int32 length);
	void writeNewline();
	bool writeValue(const char *name, const char *value, bool multiLine);
	const char *escapeValue(const char *text, bool inlineValue);

	bool _headerPending;
	Common::String _groupName;
	Common::String _className;
	int32 _instanceSerial;
	Common::String _memberName;
	bool _inlineValueWritten;
	char _escapeBuffer[kEscapeBufferSize];
};

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_TEXT_WRITER_H
