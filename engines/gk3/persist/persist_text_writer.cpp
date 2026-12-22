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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/persist/persist_text_writer.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

static const int32 kBinaryBytesPerLine = 48;
static const int32 kFormatLimit = 3000;
static const int32 kCommentLimit = 1999;
static const int32 kEscapeLimit = 993;

PersistTextWriter::PersistTextWriter(PersistSaveDb *owner, GOutputStream *stream) : PersistWriter(owner, true, stream), _headerPending(true), _instanceSerial(-1), _inlineValueWritten(false) {
	_escapeBuffer[0] = '"';
	_escapeBuffer[1] = '\0';
}

PersistTextWriter::~PersistTextWriter() {
}

void PersistTextWriter::enterState1(const char *name) {
	Persist::enterState1(name);
	_headerPending = true;
	_groupName = name;
}

void PersistTextWriter::leaveState1() {
	Persist::leaveState1();
	_headerPending = true;
	_groupName.clear();
}

void PersistTextWriter::enterState2(const char *name) {
	Persist::enterState2(name);
	_headerPending = true;
	_className = name;
}

void PersistTextWriter::leaveState2() {
	Persist::leaveState2();
	_headerPending = true;
	_className.clear();
}

void PersistTextWriter::enterState3(int32 serial) {
	Persist::enterState3(serial);
	_headerPending = true;
	_instanceSerial = serial;
}

void PersistTextWriter::leaveState3() {
	Persist::leaveState3();
	_headerPending = true;
	_instanceSerial = -1;
}

void PersistTextWriter::enterState4(const char *name) {
	Persist::enterState4(name);
	_headerPending = true;
	_memberName = name;
}

void PersistTextWriter::leaveState4() {
	Persist::leaveState4();
	_headerPending = true;
	_memberName.clear();
}

void PersistTextWriter::beginObject(const char *name) {
	Persist::beginObject(name);
	writeContextHeader();
	writeFormatted(false, "%s = ", name);
	_inlineValueWritten = false;
}

void PersistTextWriter::endObject() {
	Persist::endObject();
	writeNewline();
	_inlineValueWritten = false;
}

void PersistTextWriter::comment(const char *format, ...) {
	if (Gk3Engine::getExecutableMode() == kExecutableModeProduction)
		return;

	va_list arguments;
	va_start(arguments, format);
	Common::String text = Common::String::vformat(format, arguments);
	va_end(arguments);

	if ((int32)text.size() > kCommentLimit) {
		warning("PersistTextWriter::comment(): comment of %u characters cut to %d", text.size(), kCommentLimit);
		text = Common::String(text.c_str(), kCommentLimit);
	}

	writeContextHeader();

	if (isInObject())
		writeFormatted(false, " /* %s */ ", text.c_str());
	else
		writeFormatted(true, "// %s", text.c_str());
}

void PersistTextWriter::rewind() {
}

bool PersistTextWriter::persistString(const char *name, Common::String *value, bool multiLine) {
	return writeValue(name, value->c_str(), multiLine);
}

bool PersistTextWriter::persistCString(const char *name, char **value, bool multiLine) {
	if (*value == nullptr) {
		warning("PersistTextWriter::persistCString(): null string for key '%s'", name);
		return writeValue(name, "", multiLine);
	}

	return writeValue(name, *value, multiLine);
}

bool PersistTextWriter::persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) {
	return writeValue(name, buffer, multiLine);
}

bool PersistTextWriter::persistBinary(const char *name, void *data, int32 size) {
	if (size == 0)
		return true;

	_headerPending = true;
	writeNewline();
	writeFormatted(true, "[Binary:%s:%d:%s]", _className.c_str(), _instanceSerial, name);

	const byte *bytes = (const byte *)data;
	char line[100];

	line[0] = '=';

	while (size > 0) {
		int32 chunk = (kBinaryBytesPerLine >= size) ? size : kBinaryBytesPerLine;
		int32 length = Gk3Engine::base64Encode(bytes, chunk, &line[1]);

		writeLine(line, length + 1);
		bytes += chunk;
		size -= chunk;
	}

	return true;
}

void PersistTextWriter::writeToStream(const char *text, int32 length) {
	if (getStreamError() != -1)
		return;

	if (_stream->write(text, length, 1) != 1)
		setStreamError(kPersistWriteError);
}

void PersistTextWriter::writeContextHeader() {
	if (!_headerPending)
		return;

	_headerPending = false;
	writeNewline();

	switch (getState()) {
	case 1:
		writeFormatted(true, "[%s]", _groupName.c_str());
		break;

	case 2:
		writeFormatted(true, "[Class:%s]", _className.c_str());
		break;

	case 3:
		writeFormatted(true, "[Instance:%s:%d]", _className.c_str(), _instanceSerial);
		break;

	case 4:
		writeFormatted(true, "[Member:%s:%d:%s]", _className.c_str(), _instanceSerial, _memberName.c_str());
		break;

	default:
		break;
	}
}

void PersistTextWriter::writeLine(const char *text, int32 length) {
	if (length == -1)
		length = (int32)strlen(text);

	writeToStream(text, length);
	writeNewline();
}

void PersistTextWriter::writeFormatted(bool newline, const char *format, ...) {
	va_list arguments;
	va_start(arguments, format);
	Common::String text = Common::String::vformat(format, arguments);
	va_end(arguments);

	if ((int32)text.size() > kFormatLimit)
		text = Common::String(text.c_str(), kFormatLimit);

	writeToStream(text.c_str(), (int32)text.size());

	if (newline)
		writeNewline();
}

void PersistTextWriter::writeNewline() {
	writeToStream("\r\n", 2);
}

bool PersistTextWriter::writeValue(const char *name, const char *value, bool multiLine) {
	if (multiLine) {
		_headerPending = true;
		writeNewline();
		writeFormatted(true, "[String:%s:%d:%s]", _className.c_str(), _instanceSerial, name);

		const char *lineStart = value;
		const char *lineEnd = strchr(lineStart, '\n');

		while (lineEnd) {
			const char *nextLine = lineEnd + 1;

			if (lineEnd > lineStart && lineEnd[-1] == '\r')
				lineEnd--;

			writeToStream("=\"", 2);
			writeToStream(lineStart, (int32)(lineEnd - lineStart));
			writeToStream("\"", 1);
			writeNewline();
			lineStart = nextLine;
			lineEnd = strchr(lineStart, '\n');
		}

		if (*lineStart != '\0' || (lineStart > value && lineStart[-1] == '\n')) {
			writeToStream("=\"", 2);
			writeToStream(lineStart, (int32)strlen(lineStart));
			writeToStream("\"", 1);
			writeNewline();
		}

		return true;
	}

	writeContextHeader();

	if (!isInObject()) {
		const char *text = escapeValue(value, false);

		writeFormatted(true, "%s = %s", name, text);
		return true;
	}

	if (_inlineValueWritten)
		writeToStream(";", 1);
	else
		_inlineValueWritten = true;

	const char *text = escapeValue(value, true);

	writeFormatted(false, "%s=%s", name, text);
	return true;
}

const char *PersistTextWriter::escapeValue(const char *text, bool inlineValue) {
	bool needsQuote = false;

	if (*text == '\0' || Common::isSpace(*text))
		needsQuote = true;

	const char *source = text;
	char *buffer = &_escapeBuffer[1];
	char *limit = buffer + kEscapeLimit;
	char *out = buffer;

	if (*source != '\0') {
		do {
			if (out >= limit)
				break;

			char current = *source;

			if (current == '\t') {
				*out++ = '\\';
				*out++ = 't';
				needsQuote = true;
				source++;
			} else if (current == '\n') {
				*out++ = '\\';
				*out++ = 'n';
				needsQuote = true;
				source++;
			} else if (current == '\r') {
				*out++ = '\\';
				*out++ = 'r';
				needsQuote = true;
				source++;
			} else if (current == '"' && inlineValue) {
				*out++ = '"';
				*out++ = '"';
				needsQuote = true;
				source++;
			} else if (current == '*' && inlineValue && source[1] == '/') {
				*out++ = '\\';
				*out++ = '*';
				*out++ = '\\';
				*out++ = '/';
				needsQuote = true;
				source += 2;
			} else if (current == '/' && inlineValue && source[1] == '/') {
				*out++ = '\\';
				*out++ = '/';
				*out++ = '\\';
				*out++ = '/';
				needsQuote = true;
				source += 2;
			} else if (current == '/' && inlineValue && source[1] == '*') {
				*out++ = '\\';
				*out++ = '/';
				*out++ = '\\';
				*out++ = '*';
				needsQuote = true;
				source += 2;
			} else if (current == ';') {
				if (inlineValue)
					needsQuote = true;

				*out++ = ';';
				source++;
			} else if (current == '\\') {
				*out++ = '\\';
				*out++ = '\\';
				needsQuote = true;
				source++;
			} else {
				*out++ = current;
				source++;
			}
		} while (*source != '\0');

		if (source > text && Common::isSpace(source[-1]))
			needsQuote = true;
	}

	if (needsQuote)
		*out++ = '"';

	*out = '\0';

	if (needsQuote)
		return &_escapeBuffer[0];

	return buffer;
}

} // End of namespace Gk3
