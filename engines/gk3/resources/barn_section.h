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

#ifndef GK3_RESOURCES_BARN_SECTION_H
#define GK3_RESOURCES_BARN_SECTION_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/ref_ptr.h"
#include "gk3/resources/file_view.h"

namespace Gk3 {

class BarnDirSection;
class RegExp;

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

} // End of namespace Gk3

#endif // GK3_RESOURCES_BARN_SECTION_H
