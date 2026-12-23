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
#include "gk3/base/string_tokenizer.h"
#include "gk3/persist/persist_text_reader.h"
#include "gk3/persist/persist_text_writer.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const int32 kBinaryChunkLimit = 98;
static const int32 kDecodedBufferSize = 100;

static const int32 kBinaryBytesPerLine = 48;
static const int32 kFormatLimit = 3000;
static const int32 kCommentLimit = 1999;
static const int32 kEscapeLimit = 993;

PersistTextReader::PersistTextReader(PersistLoadDb *owner, GStream *stream, const char *skipSection) : PersistReader(owner, true, stream), _configFile(this), _needsIndex(true), _indexOk(false), _instanceSerial(-1), _currentInstance(nullptr) {
	if (skipSection)
		_skipSection = skipSection;

	_unquoteBuffer[0] = '\0';
	_configFile.parse(stream);
}

PersistTextReader::~PersistTextReader() {
}

void PersistTextReader::enterState1(const char *name) {
	Persist::enterState1(name);
	_needsIndex = true;
	_groupName = name;
}

void PersistTextReader::leaveState1() {
	Persist::leaveState1();
	_needsIndex = true;
	_groupName.clear();
}

void PersistTextReader::enterState2(const char *name) {
	Persist::enterState2(name);
	_needsIndex = true;
	_className = name;
}

void PersistTextReader::leaveState2() {
	Persist::leaveState2();
	_needsIndex = true;
	_className.clear();
}

void PersistTextReader::enterState3(int32 serial) {
	Persist::enterState3(serial);
	_needsIndex = true;
	_instanceSerial = serial;
}

void PersistTextReader::leaveState3() {
	Persist::leaveState3();
	_needsIndex = true;
	_instanceSerial = -1;
}

void PersistTextReader::enterState4(const char *name) {
	Persist::enterState4(name);
	_needsIndex = true;
	_memberName = name;
}

void PersistTextReader::leaveState4() {
	Persist::leaveState4();
	_needsIndex = true;
	_memberName.clear();
}

void PersistTextReader::beginObject(const char *name) {
	Common::String text;

	if (persistString(name, &text, false) && !text.empty())
		_inlineParser.parse(text.c_str());
	else
		_inlineParser.parse(nullptr);

	Persist::beginObject(name);
}

void PersistTextReader::endObject() {
	Persist::endObject();
	_inlineParser.parse(nullptr);
}

bool PersistTextReader::persistString(const char *name, Common::String *value, bool multiLine) {
	if (multiLine) {
		_needsIndex = true;

		if (!locateSection(1, name))
			return false;

		value->clear();

		GConfigEntry *iterator = nullptr;
		bool first = true;

		while (true) {
			const char *line = first ? _configFile.getFirstKey(&iterator) : GConfigFile::getNextKey(&iterator);

			if (!line)
				break;

			first = false;

			if (*line == '"')
				line++;

			*value += line;

			if (value->lastChar() == '"')
				value->deleteLastChar();

			*value += "\r\n";
		}

		if (!first)
			value->erase(value->size() - 2);

		return true;
	}

	if (!ensureIndexed())
		return false;

	const char *text;
	bool doubleQuotes;

	if (isInObject()) {
		doubleQuotes = true;
		text = _inlineParser.getFieldValueByName(name, nullptr);
	} else {
		doubleQuotes = false;
		text = lookupKey(name, nullptr);
	}

	text = unquoteValue(text, doubleQuotes);

	if (!text)
		return false;

	*value = text;
	return true;
}

bool PersistTextReader::persistCString(const char *name, char **value, bool multiLine) {
	return readCString(name, value, -1, multiLine);
}

bool PersistTextReader::persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) {
	return readCString(name, &buffer, size, multiLine);
}

bool PersistTextReader::persistBinary(const char *name, void *data, int32 size) {
	if (size == 0)
		return true;

	_needsIndex = true;

	if (!locateSection(2, name))
		return false;

	byte *destination = (byte *)data;
	byte decoded[kDecodedBufferSize];
	GConfigEntry *iterator = nullptr;
	bool first = true;

	while (true) {
		const char *line = first ? _configFile.getFirstKey(&iterator) : GConfigFile::getNextKey(&iterator);

		if (!line)
			break;

		first = false;

		if (size <= 0) {
			warning("PersistTextReader::persistBinary(): more data than the %s buffer holds", name);
			break;
		}

		int32 maxBytes = (size <= kBinaryChunkLimit) ? size : kBinaryChunkLimit;
		int32 count = Gk3Engine::base64Decode(line, decoded, maxBytes);

		if (count > maxBytes) {
			warning("PersistTextReader::persistBinary(): line of %d bytes for key '%s' cut to %d", count, name, maxBytes);
			count = maxBytes;
		}

		memcpy(destination, decoded, count);
		destination += count;
		size -= count;
	}

	return true;
}

bool PersistTextReader::indexSection(const char *sectionName, GConfigSection *record) {
	if (!_skipSection.empty() && _skipSection.equals(sectionName))
		return false;

	if (*sectionName == '\0')
		return true;

	StringTokenizer tokenizer(":", sectionName, false);
	Common::String type;
	Common::String name;

	tokenizer.getToken(&type, false);

	if (!tokenizer.getToken(&name, false)) {
		_sectionMap[type] = record;
		return true;
	}

	int32 serial = 0;
	bool serialOk = false;
	Common::String member;
	bool hasSerial = tokenizer.getInt(&serial, &serialOk);

	if (hasSerial)
		tokenizer.getToken(&member, false);

	if (type.equalsIgnoreCase("Class")) {
		_classMap[name].record = record;
		return true;
	}

	if (!hasSerial || !serialOk) {
		warning("PersistTextReader::indexSection(): section '%s' has no instance serial", sectionName);
		serial = 0;
	}

	ReaderInstanceEntry &instance = _classMap[name].instanceMap[serial];

	if (type.equalsIgnoreCase("Instance")) {
		instance.records.push_back(record);
		instance.cursor = 0;
	} else if (type.equalsIgnoreCase("Member")) {
		instance.memberMap[member] = record;
	} else if (type.equalsIgnoreCase("String")) {
		instance.stringMap[member] = record;
	} else if (type.equalsIgnoreCase("Binary")) {
		instance.binaryMap[member] = record;
	}

	return true;
}

bool PersistTextReader::ensureIndexed() {
	if (!_needsIndex)
		return _indexOk;

	_needsIndex = false;
	_currentInstance = nullptr;
	_indexOk = locateSection(0, nullptr);
	return _indexOk;
}

bool PersistTextReader::locateSection(int32 what, const char *key) {
	int32 state = getState();

	if (state == 1) {
		ReaderSectionMap::iterator group = _sectionMap.find(_groupName);

		if (group == _sectionMap.end())
			return false;

		_configFile.restoreSection(&group->second);
		return true;
	}

	if (state <= 1 || state > 4)
		return false;

	ReaderClassMap::iterator classEntry = _classMap.find(_className);

	if (classEntry == _classMap.end())
		return false;

	if (state == 2) {
		_configFile.restoreSection(&classEntry->second.record);
		return true;
	}

	ReaderInstanceMap::iterator instanceEntry = classEntry->second.instanceMap.find(_instanceSerial);

	if (instanceEntry == classEntry->second.instanceMap.end())
		return false;

	ReaderInstanceEntry *instance = &instanceEntry->second;

	if (state != 3) {
		ReaderSectionMap::iterator member = instance->memberMap.find(_memberName);

		if (member == instance->memberMap.end())
			return false;

		_configFile.restoreSection(&member->second);
		return true;
	}

	if (what == 0) {
		if (instance->records.empty()) {
			warning("PersistTextReader::locateSection(): instance %d of class '%s' has no instance section", _instanceSerial, _className.c_str());
			return false;
		}

		_currentInstance = instance;
		_configFile.restoreSection(&instance->records[instance->cursor]);
		return true;
	}

	if (what == 1) {
		ReaderSectionMap::iterator textSection = instance->stringMap.find(Common::String(key));

		if (textSection == instance->stringMap.end())
			return false;

		_configFile.restoreSection(&textSection->second);
		return true;
	}

	if (what == 2) {
		ReaderSectionMap::iterator binary = instance->binaryMap.find(Common::String(key));

		if (binary == instance->binaryMap.end())
			return false;

		_configFile.restoreSection(&binary->second);
		return true;
	}

	return false;
}

bool PersistTextReader::readCString(const char *name, char **buffer, int32 size, bool multiLine) {
	if (size != -1 && size <= 0) {
		warning("PersistTextReader::readCString(): buffer size %d for key '%s'", size, name);
		return false;
	}

	if (multiLine) {
		_needsIndex = true;

		if (!locateSection(1, name))
			return false;

		struct TextSpan {
			const char *start;
			int32 length;
		};

		Common::Array<TextSpan> spans;
		GConfigEntry *iterator = nullptr;
		bool first = true;
		int32 total = 0;

		while (true) {
			const char *line = first ? _configFile.getFirstKey(&iterator) : GConfigFile::getNextKey(&iterator);

			if (!line)
				break;

			first = false;

			int32 length = (int32)strlen(line);
			bool quoted = (*line == '"');

			if (quoted) {
				length--;
				line++;
			}

			if (length > 0) {
				if (line[length - 1] == '"')
					length--;
			} else if (quoted) {
				warning("PersistTextReader::readCString(): line of key '%s' holds only a quote", name);
			}

			TextSpan span;

			span.start = line;
			span.length = length;
			spans.push_back(span);
			total += length + 2;
		}

		if (!first)
			total -= 2;

		if (size == -1) {
			delete[] *buffer;
			*buffer = new char[total + 1];
		} else if (total > size - 1) {
			total = size - 1;
		}

		char *destination = *buffer;
		int32 remaining = total;

		for (uint32 i = 0; i < spans.size(); i++) {
			if (spans[i].length + 2 >= remaining)
				break;

			memcpy(destination, spans[i].start, spans[i].length);
			destination += spans[i].length;
			*destination++ = '\r';
			*destination++ = '\n';
			remaining -= spans[i].length + 2;
		}

		*destination = '\0';
		return true;
	}

	if (!ensureIndexed())
		return false;

	const char *text;

	if (isInObject())
		text = unquoteValue(_inlineParser.getFieldValueByName(name, nullptr), true);
	else
		text = unquoteValue(lookupKey(name, nullptr), false);

	if (!text) {
		if (*buffer)
			**buffer = '\0';
		else
			warning("PersistTextReader::readCString(): null string for key '%s'", name);

		return false;
	}

	int32 length = (int32)strlen(text);

	if (size == -1) {
		delete[] *buffer;
		*buffer = new char[length + 1];
	} else if (length > size - 1) {
		length = size - 1;
	}

	memcpy(*buffer, text, length);
	(*buffer)[length] = '\0';
	return true;
}

const char *PersistTextReader::lookupKey(const char *key, const char *defaultValue) {
	const char *result = _configFile.getString(key, nullptr);

	if (result)
		return result;

	if (getState() != 3)
		return defaultValue;

	ReaderInstanceEntry *instance = _currentInstance;

	if (!instance)
		return defaultValue;

	int32 count = (int32)instance->records.size();

	instance->cursor++;

	if (instance->cursor == count)
		instance->cursor = 0;

	if (count == 1)
		return defaultValue;

	for (int32 tried = 0; tried < count - 1; tried++) {
		_configFile.restoreSection(&instance->records[instance->cursor]);
		result = _configFile.getString(key, nullptr);

		if (result)
			return result;

		instance->cursor++;

		if (instance->cursor == count)
			instance->cursor = 0;
	}

	return defaultValue;
}

const char *PersistTextReader::unquoteValue(const char *text, bool doubleQuotes) {
	if (!text || *text != '"')
		return text;

	const char *source = text + 1;
	char *out = _unquoteBuffer;
	char *limit = _unquoteBuffer + kUnquoteBufferSize;
	char current = *source;

	while (current != '\0' && out < limit) {
		if (current == '"' && doubleQuotes) {
			source++;

			if (*source == '"')
				source++;

			*out++ = '"';
		} else if (current == '\\') {
			source++;
			current = *source;

			if (current == '\0') {
				*out++ = '\0';
				break;
			}

			if (current == 'n')
				*out++ = '\n';
			else if (current == 'r')
				*out++ = '\r';
			else if (current == 't')
				*out++ = '\t';
			else
				*out++ = current;

			source++;
		} else {
			*out++ = current;
			source++;
		}

		current = *source;
	}

	if (out == _unquoteBuffer) {
		warning("PersistTextReader::unquoteValue(): value '%s' holds only a quote", text);
		_unquoteBuffer[0] = '\0';
		return _unquoteBuffer;
	}

	out[-1] = '\0';
	return _unquoteBuffer;
}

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
