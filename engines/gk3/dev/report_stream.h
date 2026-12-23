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

#ifndef GK3_DEV_REPORT_STREAM_H
#define GK3_DEV_REPORT_STREAM_H

#include "common/file.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

class ClassInfo;
class Persist;

struct ReportFile {
	Common::String path;
	Common::DumpFile file;
	int users;

	ReportFile() : users(0) {}
};

class ReportStream {
public:
	enum {
		kActionLog = 0,
		kActionWarning = 1,
		kActionError = 2,
		kActionFatal = 3,
		kActionResTrack = 4,
		kActionPrompt = 5
	};

	enum {
		kOutputFile = 1,
		kOutputDialog = 2,
		kOutputDebugger = 4,
		kOutputSharedMemory = 8,
		kOutputConsole = 0x10
	};

	enum {
		kContentBegin = 1,
		kContentContent = 2,
		kContentEnd = 4,
		kContentCategory = 8,
		kContentDate = 0x10,
		kContentTime = 0x20,
		kContentUser = 0x40,
		kContentMachine = 0x80,
		kContentTimeblock = 0x100,
		kContentLocation = 0x200,
		kContentDebugInfo = 0x400
	};

	explicit ReportStream(const char *name);
	explicit ReportStream(int dynamicCtor);
	virtual ~ReportStream();

	static bool isValidAction(int action);

	void setOutput(uint32 output);
	void setFilename(const char *filename);
	int beginReport(const char *file, int32 line);
	void endReport();
	void reportV(const char *file, int32 line, int indent, const char *format, va_list args);
	void reportRaw(const char *file, int32 line, int indent, const char *text, int32 length);
	void write(const char *text, int32 length);
	void writeChunk(const char *text, int32 length);
	bool openFile();
	void disableFileOutput(const char *operation);

	const Common::String &getName() const { return _name; }
	int getAction() const { return _action; }
	void setAction(int action) { _action = action; }
	uint32 getOutput() const { return _output; }
	uint32 getContent() const { return _content; }
	void setContent(uint32 content) { _content = content; }
	const Common::String &getFilename() const { return _filename; }
	bool getFileTruncate() const { return _fileTruncate; }
	void setFileTruncate(bool truncate) { _fileTruncate = truncate; }
	bool isEnabled() const { return _enabled; }
	void setEnabled(bool enabled) { _enabled = enabled; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ReportStream *object, Persist *persist, int version);
	static ReportStream *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	ReportFile *acquireFile(const Common::String &path) const;
	void releaseFile();
	static Common::String makeAbsoluteReportPath(const Common::String &path);

	Common::String _name;
	int _action;
	uint32 _output;
	uint32 _content;
	Common::String _filename;
	ReportFile *_file;
	bool _fileTruncate;
	Common::String _buffer;
	int _blockLevel;
	bool _enabled;
	bool _reporting;
};

} // End of namespace Gk3

#endif // GK3_DEV_REPORT_STREAM_H
