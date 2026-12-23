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

#include "common/debug.h"
#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/reg_exp.h"
#include "gk3/resources/barn_file.h"
#include "gk3/resources/barn_section.h"
#include "gk3/resources/barn_section_set.h"
#include "gk3/resources/file_view.h"

namespace Gk3 {

int32 BarnEntry::getSize() const {
	return READ_LE_INT32(_data);
}

int32 BarnEntry::getOffset() const {
	return READ_LE_INT32(_data + 4);
}

uint32 BarnEntry::getCrc32() const {
	return READ_LE_UINT32(_data + 8);
}

byte BarnEntry::getKind() const {
	return _data[12];
}

byte BarnEntry::getEncoding() const {
	return _data[13];
}

byte BarnEntry::getNameLength() const {
	return _data[14];
}

const char *BarnEntry::getName() const {
	return (const char *)(_data + 15);
}

int32 BarnEntry::getPathRefOffset() const {
	return getNameLength() + 16;
}

void BarnHeaderRef::attach(const byte *newHeader) {
	header = newHeader;
	sectionTable = newHeader + READ_LE_UINT32(newHeader + 20);
}

void BarnHeaderRef::detach() {
	header = nullptr;
	sectionTable = nullptr;
}

BarnSection::BarnSection(uint32 tag, uint32 version) : _tag(tag), _version(version), _header(nullptr) {
}

BarnSection::~BarnSection() {
}

void BarnSection::attach(const byte *header, const byte * /*data*/, const byte * /*dataEnd*/) {
	_header = header;
}

void BarnSection::detach() {
	_header = nullptr;
}

bool BarnSection::isAttached() {
	return _header != nullptr;
}

NamedBarnSection::NamedBarnSection(uint32 tag, uint32 version, int flag) : BarnSection(tag, version) {
	_linkedDirSection = nullptr;
	_flag = flag;
	_data = nullptr;
}

NamedBarnSection::~NamedBarnSection() {
}

int NamedBarnSection::getPriority() {
	if (!_linkedDirSection) {
		warning("NamedBarnSection::getPriority(): no linked directory section");
		return 0;
	}

	const byte *discInfo = _linkedDirSection->getDiscInfo();
	if (discInfo)
		return READ_LE_UINT32(discInfo + 4);

	return 0;
}

int NamedBarnSection::getDiscNumber() {
	if (!_linkedDirSection) {
		warning("NamedBarnSection::getDiscNumber(): no linked directory section");
		return 0;
	}

	const byte *discInfo = _linkedDirSection->getDiscInfo();
	if (discInfo)
		return READ_LE_UINT32(discInfo);

	return 0;
}

bool NamedBarnSection::hasBarnId(int barnId) {
	if (!_linkedDirSection || !_linkedDirSection->getData()) {
		warning("NamedBarnSection::hasBarnId(): no linked directory section");
		return false;
	}

	return READ_LE_INT32(_linkedDirSection->getData() + 32) == barnId;
}

bool NamedBarnSection::linkedDirHasEntryWithKind1() {
	if (_linkedDirSection)
		return _linkedDirSection->hasEntryWithKind1();

	return false;
}

BarnSrtASection::BarnSrtASection() : NamedBarnSection(kTagSrtA, 65537, 1) {
}

BarnSrtASection::~BarnSrtASection() {
}

void BarnSrtASection::attach(const byte *header, const byte *data, const byte * /*dataEnd*/) {
	_header = header;
	_data = data;
}

void BarnSrtASection::detach() {
	_header = nullptr;
	_data = nullptr;
}

int32 BarnSrtASection::getCount() {
	if (!_data) {
		warning("BarnSrtASection::getCount(): section is not attached");
		return 0;
	}

	return READ_LE_INT32(_data);
}

int BarnSrtASection::bsearchCompareName(const byte *base, const char *key, uint32 tableValue) {
	return strcmp(key, (const char *)(base + tableValue + 5));
}

int32 BarnSrtASection::lookupByName(const Common::String &name) {
	if (!_data || !_header) {
		warning("BarnSrtASection::lookupByName(): section is not attached");
		return -1;
	}

	uint32 sectionSize = READ_LE_UINT32(_header + 16);
	uint32 count = READ_LE_UINT32(_data + 4);
	if (count > (sectionSize / 4) || 12 + 4 * count > sectionSize) {
		warning("BarnSrtASection::lookupByName(): name table is larger than the section");
		return -1;
	}

	const char *key = name.c_str();
	int32 remaining = count;
	int low = 0;
	int high = remaining - 1;
	while (low <= high) {
		int half = remaining >> 1;
		if (half != 0) {
			int middle = low + ((remaining & 1) ? half : half - 1);
			uint32 tableValue = READ_LE_UINT32(_data + 12 + 4 * middle);
			if (tableValue > sectionSize || sectionSize - tableValue < 6) {
				warning("BarnSrtASection::lookupByName(): name offset is outside the section");
				return -1;
			}

			int result = bsearchCompareName(_data, key, tableValue);
			if (result == 0)
				return READ_LE_INT32(_data + tableValue);

			if (result < 0) {
				high = middle - 1;
				remaining = (remaining & 1) ? half : half - 1;
			} else {
				low = middle + 1;
				remaining = half;
			}
		} else {
			if (remaining) {
				uint32 tableValue = READ_LE_UINT32(_data + 12 + 4 * low);
				if (tableValue > sectionSize || sectionSize - tableValue < 6) {
					warning("BarnSrtASection::lookupByName(): name offset is outside the section");
					return -1;
				}

				if (bsearchCompareName(_data, key, tableValue) == 0)
					return READ_LE_INT32(_data + tableValue);
			}

			break;
		}
	}

	return -1;
}

void BarnSrtASection::collectNames(Common::Array<Common::String> *names, RegExp *regExp) {
	if (!_data) {
		warning("BarnSrtASection::collectNames(): section is not attached");
		return;
	}

	uint32 count = READ_LE_UINT32(_data + 4);
	for (uint32 i = 0; i < count; i++) {
		const char *text = (const char *)(_data + READ_LE_UINT32(_data + 12 + 4 * i) + 5);
		if (regExp->exec(text) != -1)
			names->push_back(Common::String(text));
	}
}

BarnDirSection::BarnDirSection() : NamedBarnSection(kTagDir, 65538, 0) {
	_discInfo = nullptr;
}

BarnDirSection::~BarnDirSection() {
}

void BarnDirSection::attach(const byte *header, const byte *data, const byte * /*dataEnd*/) {
	_header = header;
	_data = data;

	if (READ_LE_UINT16(header + 4) > 1)
		_discInfo = data + 4 * READ_LE_UINT32(data + 80) + 84;
}

void BarnDirSection::detach() {
	_header = nullptr;
	_data = nullptr;
	_discInfo = nullptr;
}

int32 BarnDirSection::getCount() {
	if (!_header) {
		warning("BarnDirSection::getCount(): section is not attached");
		return 0;
	}

	return READ_LE_INT32(_header + 8);
}

int BarnDirSection::bsearchCompareName(const byte *base, const char *key, uint32 tableValue) {
	return strcmp(key, (const char *)(base + tableValue + 15));
}

int32 BarnDirSection::lookupByName(const Common::String &name) {
	if (!_data || !_header) {
		warning("BarnDirSection::lookupByName(): section is not attached");
		return -1;
	}

	uint32 sectionSize = READ_LE_UINT32(_header + 16);
	uint32 count = READ_LE_UINT32(_data + 80);
	if (count > (sectionSize / 4) || 84 + 4 * count > sectionSize) {
		warning("BarnDirSection::lookupByName(): entry table is larger than the section");
		return -1;
	}

	const char *key = name.c_str();
	int32 remaining = count;
	int low = 0;
	int high = remaining - 1;
	while (low <= high) {
		int half = remaining >> 1;
		if (half != 0) {
			int middle = low + ((remaining & 1) ? half : half - 1);
			uint32 tableValue = READ_LE_UINT32(_data + 84 + 4 * middle);
			if (tableValue > sectionSize || sectionSize - tableValue < 16) {
				warning("BarnDirSection::lookupByName(): entry offset is outside the section");
				return -1;
			}

			int result = bsearchCompareName(_data, key, tableValue);
			if (result == 0)
				return tableValue;

			if (result < 0) {
				high = middle - 1;
				remaining = (remaining & 1) ? half : half - 1;
			} else {
				low = middle + 1;
				remaining = half;
			}
		} else {
			if (remaining) {
				uint32 tableValue = READ_LE_UINT32(_data + 84 + 4 * low);
				if (tableValue > sectionSize || sectionSize - tableValue < 16) {
					warning("BarnDirSection::lookupByName(): entry offset is outside the section");
					return -1;
				}

				if (bsearchCompareName(_data, key, tableValue) == 0)
					return tableValue;
			}

			break;
		}
	}

	return -1;
}

void BarnDirSection::collectNames(Common::Array<Common::String> *names, RegExp *regExp) {
	if (!_data) {
		warning("BarnDirSection::collectNames(): section is not attached");
		return;
	}

	uint32 count = READ_LE_UINT32(_data + 80);
	for (uint32 i = 0; i < count; i++) {
		const char *text = (const char *)(_data + READ_LE_UINT32(_data + 84 + 4 * i) + 15);
		if (regExp->exec(text) != -1)
			names->push_back(Common::String(text));
	}
}

bool BarnDirSection::hasEntryWithKind1() {
	if (isAttached() && _data) {
		if (!*_data)
			return true;

		uint32 count = READ_LE_UINT32(_data + 80);
		for (uint32 i = 0; i < count; i++) {
			if (_data[READ_LE_UINT32(_data + 84 + 4 * i) + 12] == 1)
				return true;
		}
	}

	return false;
}

BarnPathSection::BarnPathSection() : BarnSection(kTagPath, 0x10000) {
	_data = nullptr;
}

BarnPathSection::~BarnPathSection() {
}

void BarnPathSection::attach(const byte *header, const byte *data, const byte * /*dataEnd*/) {
	_header = header;
	_data = data;
}

void BarnPathSection::detach() {
	_header = nullptr;
	_data = nullptr;
}

BarnDataSection::BarnDataSection() : BarnSection(kTagData, 0x10000) {
	_dataEnd = nullptr;
}

BarnDataSection::~BarnDataSection() {
}

void BarnDataSection::attach(const byte *header, const byte * /*data*/, const byte *dataEnd) {
	_header = header;
	_dataEnd = dataEnd;
}

void BarnDataSection::detach() {
	_header = nullptr;
	_dataEnd = nullptr;
}

bool BarnDataSection::isAttached() {
	return _dataEnd != nullptr;
}

BarnSectionRecord::BarnSectionRecord(const BarnSectionRecord &other) : section(other.section), fileView(other.fileView), tableIndex(other.tableIndex) {
}

BarnSectionRecord::~BarnSectionRecord() {
}

BarnSectionRecord &BarnSectionRecord::operator=(const BarnSectionRecord &other) {
	section = other.section;
	fileView = other.fileView;
	tableIndex = other.tableIndex;
	return *this;
}

BarnFile::BarnFile(const Common::FSNode &node) : FileDataSource(node) {
	_barnId = 0;
	_revision = 0;
	_buildTime.year = 0;
	_buildTime.month = 0;
	_buildTime.dayOfWeek = 0;
	_buildTime.day = 0;
	_buildTime.hour = 0;
	_buildTime.minute = 0;
	_buildTime.second = 0;
	_buildTime.milliseconds = 0;
}

BarnFile::~BarnFile() {
	if (_barnId) {
		detachSections();

		for (uint i = 0; i < _sectionRecords.size(); i++) {
			if (_sectionRecords[i].fileView.get())
				_sectionRecords[i].fileView->disconnect();
		}

		_fileView.disconnect();
	}
}

bool BarnFile::checkBarnMagic(const byte *header, uint32 available, int32 *headerSize, int32 *fileSize) {
	if (available < 24)
		return false;

	if (READ_LE_UINT32(header) == 0x21334B47 && READ_LE_UINT32(header + 4) == 0x6E726142) {
		uint32 tableOffset = READ_LE_UINT32(header + 20);
		if (tableOffset > available - 4) {
			warning("BarnFile::checkBarnMagic(): section table lies outside the header");
			return false;
		}

		if (headerSize)
			*headerSize = (int32)(28 * READ_LE_UINT32(header + tableOffset) + tableOffset + 4);

		if (fileSize)
			*fileSize = READ_LE_INT32(header + 16);

		return true;
	}

	return false;
}

bool BarnFile::buildTimeGreaterOrEqual(const BuildTime &first, const BuildTime &second) {
	if (first.year > second.year)
		return true;

	if (first.year < second.year)
		return false;

	if (first.month > second.month)
		return true;

	if (first.month < second.month)
		return false;

	if (first.day > second.day)
		return true;

	if (first.day < second.day)
		return false;

	if (first.hour > second.hour)
		return true;

	if (first.hour < second.hour)
		return false;

	if (first.minute > second.minute)
		return true;

	if (first.minute < second.minute)
		return false;

	if (first.second > second.second)
		return true;

	if (first.second < second.second)
		return false;

	if (first.milliseconds > second.milliseconds)
		return true;

	return first.milliseconds >= second.milliseconds;
}

void BarnFile::removeSection(const RefPtr<NamedBarnSection> &section) {
	uint index = 0;
	while (index < _srtASections.size() && _srtASections[index].get() != section.get())
		index++;

	if (index != _srtASections.size())
		_srtASections.remove_at(index);

	index = 0;
	while (index < _sectionRecords.size() && _sectionRecords[index].section.get() != static_cast<BarnSection *>(section.get()))
		index++;

	if (index != _sectionRecords.size())
		_sectionRecords.remove_at(index);
}

bool BarnFile::hasBarnName(char key) {
	return _barnNames.find(key) != _barnNames.end();
}

Common::String BarnFile::getBarnName(char key) {
	Common::StableMap<char, Common::String>::iterator it = _barnNames.find(key);
	if (it == _barnNames.end()) {
		warning("BarnFile::getBarnName(): no barn name for key %d", key);
		return Common::String();
	}

	return it->second;
}

bool BarnFile::isNewerThan(const BarnFile *other) const {
	if (_revision > other->_revision)
		return true;

	if (_revision >= other->_revision)
		return buildTimeGreaterOrEqual(_buildTime, other->_buildTime);

	return false;
}

RefPtr<NamedBarnSection> BarnFile::findSrtASection(int barnId) {
	RefPtr<NamedBarnSection> result;

	if (ensureConnected()) {
		for (uint i = 0; i < _srtASections.size(); i++) {
			if (_srtASections[i]->hasBarnId(barnId)) {
				result = _srtASections[i];
				break;
			}
		}
	}

	return result;
}

RefPtr<BarnPathSection> BarnFile::getFirstPathSection() {
	RefPtr<BarnPathSection> result;

	if (ensureConnected()) {
		if (!_pathSections.empty())
			result = _pathSections[0];
	}

	return result;
}

RefPtr<BarnDataSection> BarnFile::findDataSection(int sectionId) {
	RefPtr<BarnDataSection> result;

	if (ensureConnected()) {
		for (uint i = 0; i < _dataSections.size(); i++) {
			const byte *header = _dataSections[i]->getHeader();
			if (!header) {
				warning("BarnFile::findDataSection(): section is not attached");
				continue;
			}

			if (READ_LE_INT32(header + 8) == sectionId) {
				result = _dataSections[i];
				break;
			}
		}
	}

	return result;
}

bool BarnFile::connect(int32 *size) {
	bool result = FileDataSource::connect(size);
	if (!result) {
		debug(1, "Unable to connect to barn file '%s'", getFullPath().c_str());
		return result;
	}

	debug(1, "Successfully connected to barn file '%s'", getFullPath().c_str());

	if (_barnId || parseHeader()) {
		if (!attachSections()) {
			detachSections();
			result = false;
		}

		if (!_headerRef.header)
			return false;

		if (READ_LE_INT32(_headerRef.header + 32) != _barnId) {
			detachSections();
			return false;
		}

		return result;
	}

	if (_connected)
		closeMapping();

	if (_file.isOpen())
		_file.close();

	return false;
}

bool BarnFile::disconnect() {
	debug(1, "Disconnecting from barn file '%s'", getFullPath().c_str());
	detachSections();

	if (_file.isOpen())
		_file.close();

	return true;
}

bool BarnFile::parseHeader() {
	if (getSize() < 0x110)
		return false;

	byte firstBytes[0x110];
	if (!readMappedWindow(0, 0x110, firstBytes)) {
		warning("BarnFile::parseHeader(): failed to read barn file '%s'", getFullPath().c_str());
		return false;
	}

	int32 headerSize;
	int32 fileSize;
	if (!checkBarnMagic(firstBytes, 0x110, &headerSize, &fileSize)) {
		warning("BarnFile::parseHeader(): scan failed: file '%s' is not a barn", getFullPath().c_str());
		return false;
	}

	if (getSize() < fileSize)
		return false;

	_fileView.connect(this, 0, headerSize);
	const byte *pointer = _fileView.getPointer();
	if (!pointer)
		return false;

	_headerRef.attach(pointer);
	const byte *header = _headerRef.header;
	_barnId = READ_LE_INT32(header + 32);
	_revision = READ_LE_UINT32(header + 28);
	_buildTime.year = READ_LE_UINT16(header + 36);
	_buildTime.month = READ_LE_UINT16(header + 38);
	_buildTime.dayOfWeek = READ_LE_UINT16(header + 40);
	_buildTime.day = READ_LE_UINT16(header + 42);
	_buildTime.hour = READ_LE_UINT16(header + 44);
	_buildTime.minute = READ_LE_UINT16(header + 46);
	_buildTime.second = READ_LE_UINT16(header + 48);
	_buildTime.milliseconds = READ_LE_UINT16(header + 50);

	const byte *sectionTable = _headerRef.sectionTable;
	uint32 count = READ_LE_UINT32(sectionTable);
	const byte *records = sectionTable + 4;

	for (uint32 i = 0; i < count; i++) {
		const byte *record = records + 28 * i;
		BarnSectionRecord sectionRecord;
		uint32 tag = READ_LE_UINT32(record);
		int32 viewOffset = READ_LE_INT32(record + 0x14);

		if (tag == BarnSection::kTagDir || tag == BarnSection::kTagPath || tag == BarnSection::kTagSrtA) {
			sectionRecord.fileView.reset(new FileView());
			sectionRecord.fileView->connect(this, viewOffset, READ_LE_INT32(record + 0x10));
		} else if (tag == BarnSection::kTagData) {
			int32 prefixSize = READ_LE_INT32(record + 0x18) - viewOffset;
			if (prefixSize) {
				sectionRecord.fileView.reset(new FileView());
				sectionRecord.fileView->connect(this, viewOffset, prefixSize);
			}
		} else {
			continue;
		}

		sectionRecord.tableIndex = i;
		const byte *viewPointer = nullptr;
		const byte *firstEntry = nullptr;

		if (sectionRecord.fileView.get()) {
			viewPointer = sectionRecord.fileView->getPointer();
			if (!viewPointer) {
				warning("BarnFile::parseHeader(): failed to map a section of barn file '%s'", getFullPath().c_str());
				return false;
			}

			firstEntry = viewPointer + READ_LE_INT32(record + 0x18) - viewOffset;
		}

		if (tag == BarnSection::kTagDir) {
			RefPtr<BarnDirSection> dirSection(new BarnDirSection());
			sectionRecord.section = dirSection;
			dirSection->attach(record, viewPointer, firstEntry);
			_dirSections.push_back(dirSection);
			insertSrtASection(RefPtr<NamedBarnSection>(dirSection));
		} else if (tag == BarnSection::kTagData) {
			RefPtr<BarnDataSection> dataSection(new BarnDataSection());
			sectionRecord.section = dataSection;
			dataSection->attach(record, viewPointer, firstEntry);
			_dataSections.push_back(dataSection);
		} else if (tag == BarnSection::kTagPath) {
			RefPtr<BarnPathSection> pathSection(new BarnPathSection());
			sectionRecord.section = pathSection;
			pathSection->attach(record, viewPointer, firstEntry);
			_pathSections.push_back(pathSection);
		} else {
			RefPtr<BarnSrtASection> srtASection(new BarnSrtASection());
			sectionRecord.section = srtASection;
			srtASection->attach(record, viewPointer, firstEntry);
			insertSrtASection(RefPtr<NamedBarnSection>(srtASection));
		}

		_sectionRecords.push_back(sectionRecord);
	}

	for (uint i = 0; i < _srtASections.size(); i++) {
		int32 sectionCount = _srtASections[i]->getCount();

		for (uint j = 0; j < _dirSections.size(); j++) {
			if (sectionCount == READ_LE_INT32(_dirSections[j]->getHeader() + 8)) {
				_srtASections[i]->setLinkedDirSection(_dirSections[j].get());
				break;
			}
		}
	}

	_barnNames.clear();

	for (uint i = 0; i < _dirSections.size(); i++) {
		const byte *data = _dirSections[i]->getData();
		const char *text = (const char *)(data + 36);
		uint32 length = 0;
		while (length < 40 && text[length])
			length++;

		Common::String name(text, length);
		char key = (char)READ_LE_UINT32(data + 32);
		_barnNames.insert(Common::StableMap<char, Common::String>::value_type(key, name));
	}

	return true;
}

void BarnFile::insertSrtASection(const RefPtr<NamedBarnSection> &section) {
	int32 sectionCount = section->getCount();
	int sectionFlag = section->getFlag();

	for (uint i = 0; i < _srtASections.size(); i++) {
		if (_srtASections[i]->getCount() == sectionCount) {
			if (_srtASections[i]->getFlag() < sectionFlag)
				_srtASections[i] = section;

			return;
		}
	}

	_srtASections.push_back(section);
}

bool BarnFile::attachSections() {
	bool result = true;
	const byte *pointer = _fileView.getPointer();
	if (!pointer)
		return false;

	_headerRef.attach(pointer);
	const byte *records = _headerRef.sectionTable + 4;

	for (uint i = 0; i < _sectionRecords.size(); i++) {
		BarnSectionRecord &sectionRecord = _sectionRecords[i];
		const byte *record = records + 28 * sectionRecord.tableIndex;

		if (sectionRecord.fileView.get()) {
			if (!sectionRecord.fileView->map())
				return false;

			const byte *viewPointer = sectionRecord.fileView->getPointer();
			sectionRecord.section->attach(record, viewPointer, viewPointer + sectionRecord.fileView->getSize());
		} else {
			sectionRecord.section->attach(record, nullptr, nullptr);
		}
	}

	return result;
}

void BarnFile::detachSections() {
	_headerRef.detach();

	for (uint i = 0; i < _sectionRecords.size(); i++)
		_sectionRecords[i].section->detach();
}

BarnSectionSet::BarnSectionSet(const RefPtr<BarnFile> &indexBarn, const RefPtr<NamedBarnSection> &srtASection)
	: _barnId(0), _discNumber(0), _priority(0), _dataSectionId(0), _indexBarn(indexBarn), _srtASection(srtASection),
	  _hasKind1Entries(false) {
	if (!_indexBarn.get() || !_srtASection.get() || !_srtASection->getLinkedDirSection() || !_srtASection->getLinkedDirSection()->getData()) {
		warning("BarnSectionSet::BarnSectionSet(): index barn or index section is missing");
		return;
	}

	_indexBarn->registerView(this);
	_pathSection = _indexBarn->getFirstPathSection();

	const byte *data = _srtASection->getLinkedDirSection()->getData();
	_barnId = READ_LE_INT32(data + 32);

	const char *text = (const char *)(data + 36);
	uint32 length = 0;
	while (length < 40 && text[length])
		length++;

	_barnName = Common::String(text, length);

	_discNumber = _srtASection->getDiscNumber();
	_priority = _srtASection->getPriority();
	_dataSectionId = READ_LE_INT32(data + 76);

	text = (const char *)data;
	length = 0;
	while (length < 32 && text[length])
		length++;

	_dataBarnName = Common::String(text, length);

	_hasKind1Entries = false;

	if (_srtASection.get()) {
		if (_pathSection.get())
			_hasKind1Entries = _srtASection->linkedDirHasEntryWithKind1();
	}

	if (_dataBarnName.empty()) {
		RefPtr<BarnDataSection> dataSection = indexBarn->findDataSection(_dataSectionId);
		if (dataSection.get()) {
			_dataBarn = indexBarn;
			_dataSection = dataSection;
			_dataBarn->registerView(this);
		}
	}
}

BarnSectionSet::~BarnSectionSet() {
	if (_indexBarn.get())
		_indexBarn->unregisterView(this);

	if (_dataBarn.get())
		_dataBarn->unregisterView(this);
}

bool BarnSectionSet::releaseAll() {
	_srtASection.reset();
	_pathSection.reset();
	_dataSection.reset();
	return true;
}

void BarnSectionSet::setDataBarn(const RefPtr<BarnFile> &dataBarn) {
	if (_dataBarn.get())
		_dataBarn->unregisterView(this);

	_dataBarn = dataBarn;
	if (_dataBarn.get())
		_dataBarn->registerView(this);
	else
		warning("BarnSectionSet::setDataBarn(): no data barn");

	_dataSection.reset();
}

bool BarnSectionSet::resolveSrtASection() {
	if (_srtASection.get())
		return true;

	if (_indexBarn.get() && _indexBarn->ensureConnected())
		_srtASection = _indexBarn->findSrtASection(_barnId);

	return _srtASection.get() != nullptr;
}

bool BarnSectionSet::resolveDataSection() {
	if (!_dataBarn.get())
		return false;

	if (_hasKind1Entries)
		return true;

	if (_dataSection.get())
		return true;

	if (_dataBarn->ensureConnected())
		_dataSection = _dataBarn->findDataSection(_dataSectionId);

	bool result = true;

	if (!_hasKind1Entries) {
		if (!_dataSection.get())
			return false;
	}

	return result;
}

BarnEntry BarnSectionSet::findEntry(const Common::String &name, Common::String *path) {
	if (!resolveSrtASection())
		return BarnEntry();

	int32 offset = _srtASection->lookupByName(name);
	if (offset == -1)
		return BarnEntry();

	BarnDirSection *dirSection = _srtASection->getLinkedDirSection();
	if (!dirSection || !dirSection->getData()) {
		warning("BarnSectionSet::findEntry(): index section has no directory");
		return BarnEntry();
	}

	BarnEntry entry(dirSection->getData() + offset);

	if (path) {
		if (entry.getKind() == 1) {
			if (!_pathSection.get() || !_pathSection->getData()) {
				warning("BarnSectionSet::findEntry(): no path section for an external entry");
				path->clear();
			} else {
				const byte *pathData = _pathSection->getData();
				uint32 pathOffset = READ_LE_UINT32(entry.getData() + entry.getPathRefOffset());
				*path = Common::String((const char *)(pathData + pathOffset + 1));
			}
		} else {
			path->clear();
		}
	}

	return entry;
}

RefPtr<BarnFile> BarnSectionSet::getDirSection(int32 *offset) {
	if (_hasKind1Entries || _dataSection.get()) {
		if (!_dataSection.get() || !_dataSection->getHeader()) {
			warning("BarnSectionSet::getDirSection(): no data section");
			return RefPtr<BarnFile>();
		}

		*offset += READ_LE_INT32(_dataSection->getHeader() + 20);
		return _dataBarn;
	}

	return RefPtr<BarnFile>();
}

void BarnSectionSet::collectNames(Common::Array<Common::String> *names, RegExp *regExp) {
	if (_srtASection.get())
		_srtASection->collectNames(names, regExp);
}

bool BarnSectionSet::compareBarnPreference(const RefPtr<BarnFile> &first, const RefPtr<BarnFile> &second) {
	if (!first.get() || !second.get()) {
		warning("BarnSectionSet::compareBarnPreference(): missing barn");
		return false;
	}

	bool result = first->isNewerThan(second.get());
	if (result == second->isNewerThan(first.get())) {
		// Neither barn is ever on a disc drive, so the first one wins a tie
		result = true;
	}

	return result;
}

bool BarnSectionSet::isPreferredOver(const BarnSectionSet *other) const {
	if (_dataBarn.get() && other->_dataBarn.get())
		return compareBarnPreference(_dataBarn, other->_dataBarn);

	return compareBarnPreference(_indexBarn, other->_indexBarn);
}

bool BarnSectionSet::isAvailable(Common::String *path) {
	if (!resolveSrtASection() || _discNumber)
		return true;

	bool available = true;

	if (!resolveDataSection()) {
		available = false;

		if (path) {
			if (_dataBarn.get())
				*path = _dataBarn->getFullPath();
			else
				warning("BarnSectionSet::isAvailable(): no data barn");
		}
	}

	return available;
}

bool BarnSectionSet::resolveBoth() {
	return resolveSrtASection() && resolveDataSection();
}

RefPtr<BarnFile> BarnSectionSet::getIndexBarn() const {
	return _indexBarn;
}

RefPtr<NamedBarnSection> BarnSectionSet::getSrtASectionRef() const {
	return _srtASection;
}

RefPtr<BarnFile> BarnSectionSet::getDataBarn() const {
	return _dataBarn;
}

} // End of namespace Gk3
