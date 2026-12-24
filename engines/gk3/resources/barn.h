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

#ifndef GK3_RESOURCES_BARN_H
#define GK3_RESOURCES_BARN_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/ref_counted.h"
#include "gk3/ref_ptr.h"
#include "gk3/resources/data_source.h"

namespace Gk3 {

class BarnDirSection;
class BarnResource;
class RegExp;
class ReportScope;

class Decoder {
public:
	virtual ~Decoder() {}

	virtual int32 decodeUpTo(int32 target) = 0;
};

class RawDecoder : public Decoder {
public:
	RawDecoder(FileView *destination, FileView *source);

	int32 decodeUpTo(int32 target) override;

private:
	FileView *_destination;
	FileView *_source;
	int32 _decodedBytes;
};

class ZlibDecoder : public Decoder {
public:
	ZlibDecoder(FileView *outputView, FileView *inputView);

	int32 decodeUpTo(int32 target) override;

private:
	FileView *_outputView;
	FileView *_inputView;
	int32 _bytesProduced;
	int32 _bytesConsumed;
};

class BarnResourceView {
public:
	BarnResourceView(BarnResource *resource, int32 offset, int32 size);
	~BarnResourceView();

	void detach();
	void close();
	void dump(const ReportScope *parent);

	uint16 getViewId() const { return _viewId; }
	BarnResource *getResource() const { return _resource; }
	FileView *getFileView() { return &_fileView; }

private:
	BarnResourceView(const BarnResourceView &other);
	BarnResourceView &operator=(const BarnResourceView &other);

	uint16 _viewId;
	BarnResource *_resource;
	FileView _fileView;
};

class BarnResource : public RefCounted, public Releasable {
public:
	BarnResource(const RefPtr<DataSource> &source, const Common::String &name, const Common::String &path, int32 offset, int32 size);
	~BarnResource() override;

	bool releaseAll() override;

	RefPtr<DataSource> getSourceRef() const;
	bool startDecoding(int encoding, bool decodeNow, bool usePagefile = false);
	int32 read(void *dst, int32 size);
	byte *getReadPointer();
	static int write(int, int);
	int32 readLine(char *dst, int32 maxCount);
	int seek(int32 offset, int whence);
	RefPtr<BarnResourceView> createView(int32 offset, int32 size);
	void removeView(BarnResourceView *view);
	bool hasNoViews() const;
	bool ensureDecoded(int32 offset, int32 count);
	void dump(const ReportScope *parent);

	uint16 getResourceId() const { return _resourceId; }
	int getEncoding() const { return _encoding; }
	int32 getSize() const { return _fileView.getSize(); }
	int32 getSourceOffset() const { return _sourceOffset; }
	int32 getReadPosition() const { return _readPos; }
	int getRefCount() const { return _refCount; }
	const Common::String &getName() const { return _name; }
	const Common::String &getPath() const { return _path; }
	const Common::Array<RefPtr<BarnResourceView> > &getViews() const { return _views; }

private:
	BarnResource(const BarnResource &other);
	BarnResource &operator=(const BarnResource &other);

	static int32 lzoDecompress(void *dst, int32 dstCapacity, const void *src, int32 srcLen);
	static int lzo1xDecompress(const byte *in, uint32 inLen, byte *out, uint32 *outLen);
	static bool lzoReadCount(const byte *in, uint32 inLen, uint32 *ip, uint32 *count);
	static bool lzoCopyLiteral(const byte *in, uint32 inLen, uint32 *ip, byte *out, uint32 capacity, uint32 *op, uint32 count);
	static bool lzoCopyMatch(byte *out, uint32 capacity, uint32 *op, uint32 distance, uint32 count);

	uint16 _resourceId;
	int _encoding;
	RefPtr<DataSource> _sourceRef;
	Common::Array<RefPtr<BarnResourceView> > _views;
	FileView _fileView;
	Common::String _name;
	Common::String _path;
	int32 _sourceOffset;
	int32 _readPos;
	RefPtr<DataSource> _encodedSourceRef;
	FileView _encodedView;
	int32 _decodedBytes;
	Decoder *_decoder;
};

class BarnEntry {
public:
	BarnEntry() : _data(nullptr) {}
	explicit BarnEntry(const byte *data) : _data(data) {}

	bool isValid() const { return _data != nullptr; }
	const byte *getData() const { return _data; }

	int32 getSize() const;
	int32 getOffset() const;
	uint32 getCrc32() const;
	byte getKind() const;
	byte getEncoding() const;
	byte getNameLength() const;
	const char *getName() const;
	int32 getPathRefOffset() const;

private:
	const byte *_data;
};

struct BarnHeaderRef {
	const byte *header;
	const byte *sectionTable;

	BarnHeaderRef() : header(nullptr), sectionTable(nullptr) {}

	void attach(const byte *newHeader);
	void detach();
};

class BarnSection {
public:
	enum {
		kTagDir = 0x44446972,
		kTagData = 0x44617461,
		kTagPath = 0x50617468,
		kTagSrtA = 0x53727441
	};

	BarnSection(uint32 tag, uint32 version);
	virtual ~BarnSection();

	virtual void attach(const byte *header, const byte *data, const byte *dataEnd);
	virtual void detach();
	virtual bool isAttached();

	uint32 getTag() const { return _tag; }
	uint32 getVersion() const { return _version; }
	const byte *getHeader() const { return _header; }

protected:
	uint32 _tag;
	uint32 _version;
	const byte *_header;
};

class NamedBarnSection : public BarnSection {
public:
	NamedBarnSection(uint32 tag, uint32 version, int flag);
	~NamedBarnSection() override;

	virtual int32 lookupByName(const Common::String &name) = 0;
	virtual int32 getCount() = 0;
	virtual void collectNames(Common::Array<Common::String> *names, RegExp *regExp) = 0;

	int getPriority();
	int getDiscNumber();
	bool hasBarnId(int barnId);
	bool linkedDirHasEntryWithKind1();

	BarnDirSection *getLinkedDirSection() const { return _linkedDirSection; }
	void setLinkedDirSection(BarnDirSection *dirSection) { _linkedDirSection = dirSection; }
	int getFlag() const { return _flag; }
	const byte *getData() const { return _data; }

protected:
	BarnDirSection *_linkedDirSection;
	int _flag;
	const byte *_data;
};

class BarnSrtASection : public NamedBarnSection {
public:
	BarnSrtASection();
	~BarnSrtASection() override;

	void attach(const byte *header, const byte *data, const byte *dataEnd) override;
	void detach() override;
	int32 lookupByName(const Common::String &name) override;
	int32 getCount() override;
	void collectNames(Common::Array<Common::String> *names, RegExp *regExp) override;

	static int bsearchCompareName(const byte *base, const char *key, uint32 tableValue);
};

class BarnDirSection : public NamedBarnSection {
public:
	BarnDirSection();
	~BarnDirSection() override;

	void attach(const byte *header, const byte *data, const byte *dataEnd) override;
	void detach() override;
	int32 lookupByName(const Common::String &name) override;
	int32 getCount() override;
	void collectNames(Common::Array<Common::String> *names, RegExp *regExp) override;

	bool hasEntryWithKind1();
	const byte *getDiscInfo() const { return _discInfo; }

	static int bsearchCompareName(const byte *base, const char *key, uint32 tableValue);

private:
	const byte *_discInfo;
};

class BarnPathSection : public BarnSection {
public:
	BarnPathSection();
	~BarnPathSection() override;

	void attach(const byte *header, const byte *data, const byte *dataEnd) override;
	void detach() override;

	const byte *getData() const { return _data; }

private:
	const byte *_data;
};

class BarnDataSection : public BarnSection {
public:
	BarnDataSection();
	~BarnDataSection() override;

	void attach(const byte *header, const byte *data, const byte *dataEnd) override;
	void detach() override;
	bool isAttached() override;

private:
	const byte *_dataEnd;
};

struct BarnSectionRecord {
	RefPtr<BarnSection> section;
	RefPtr<FileView> fileView;
	int tableIndex;

	BarnSectionRecord() : tableIndex(0) {}
	BarnSectionRecord(const BarnSectionRecord &other);
	~BarnSectionRecord();

	BarnSectionRecord &operator=(const BarnSectionRecord &other);
};

class BarnFile : public FileDataSource {
public:
	struct BuildTime {
		uint16 year;
		uint16 month;
		uint16 dayOfWeek;
		uint16 day;
		uint16 hour;
		uint16 minute;
		uint16 second;
		uint16 milliseconds;
	};

	explicit BarnFile(const Common::FSNode &node);
	~BarnFile() override;

	bool connect(int32 *size) override;
	bool disconnect() override;

	static bool checkBarnMagic(const byte *header, uint32 available, int32 *headerSize, int32 *fileSize);
	static bool buildTimeGreaterOrEqual(const BuildTime &first, const BuildTime &second);

	void removeSection(const RefPtr<NamedBarnSection> &section);
	bool hasBarnName(char key);
	Common::String getBarnName(char key);
	bool isNewerThan(const BarnFile *other) const;
	RefPtr<NamedBarnSection> findSrtASection(int barnId);
	RefPtr<BarnPathSection> getFirstPathSection();
	RefPtr<BarnDataSection> findDataSection(int sectionId);
	bool parseHeader();
	void insertSrtASection(const RefPtr<NamedBarnSection> &section);
	bool attachSections();
	void detachSections();

	int getBarnId() const { return _barnId; }
	uint32 getRevision() const { return _revision; }
	const BuildTime &getBuildTime() const { return _buildTime; }
	const Common::Array<RefPtr<NamedBarnSection> > &getSrtASections() const { return _srtASections; }

private:
	FileView _fileView;
	BarnHeaderRef _headerRef;
	int _barnId;
	uint32 _revision;
	BuildTime _buildTime;
	Common::StableMap<char, Common::String> _barnNames;
	Common::Array<BarnSectionRecord> _sectionRecords;
	Common::Array<RefPtr<NamedBarnSection> > _srtASections;
	Common::Array<RefPtr<BarnPathSection> > _pathSections;
	Common::Array<RefPtr<BarnDirSection> > _dirSections;
	Common::Array<RefPtr<BarnDataSection> > _dataSections;
};

class BarnSectionSet : public Releasable {
public:
	BarnSectionSet(const RefPtr<BarnFile> &indexBarn, const RefPtr<NamedBarnSection> &srtASection);
	~BarnSectionSet() override;

	bool releaseAll() override;

	static bool compareBarnPreference(const RefPtr<BarnFile> &first, const RefPtr<BarnFile> &second);

	void setDataBarn(const RefPtr<BarnFile> &dataBarn);
	bool resolveSrtASection();
	bool resolveDataSection();
	BarnEntry findEntry(const Common::String &name, Common::String *path);
	RefPtr<BarnFile> getDirSection(int32 *offset);
	void collectNames(Common::Array<Common::String> *names, RegExp *regExp);
	bool isPreferredOver(const BarnSectionSet *other) const;
	bool isAvailable(Common::String *path);
	bool resolveBoth();
	RefPtr<BarnFile> getIndexBarn() const;
	RefPtr<NamedBarnSection> getSrtASectionRef() const;
	RefPtr<BarnFile> getDataBarn() const;

	int getBarnId() const { return _barnId; }
	const Common::String &getBarnName() const { return _barnName; }
	int getDiscNumber() const { return _discNumber; }
	int getPriority() const { return _priority; }
	const Common::String &getDataBarnName() const { return _dataBarnName; }
	int getDataSectionId() const { return _dataSectionId; }
	bool hasKind1Entries() const { return _hasKind1Entries; }

private:
	int _barnId;
	Common::String _barnName;
	int _discNumber;
	int _priority;
	Common::String _dataBarnName;
	int _dataSectionId;
	RefPtr<BarnFile> _indexBarn;
	RefPtr<NamedBarnSection> _srtASection;
	RefPtr<BarnPathSection> _pathSection;
	RefPtr<BarnFile> _dataBarn;
	RefPtr<BarnDataSection> _dataSection;
	bool _hasKind1Entries;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_BARN_H
