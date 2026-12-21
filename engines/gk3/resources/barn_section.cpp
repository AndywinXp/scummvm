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

#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/reg_exp.h"
#include "gk3/resources/barn_section.h"
#include "gk3/resources/file_view.h"

namespace Gk3 {

uint32 BarnEntry::getSize() const {
	return READ_LE_UINT32(_data);
}

uint32 BarnEntry::getOffset() const {
	return READ_LE_UINT32(_data + 4);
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

int BarnEntry::getPathRefOffset() const {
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

	return (int)READ_LE_UINT32(_linkedDirSection->getData() + 32) == barnId;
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

int BarnSrtASection::getCount() {
	if (!_data) {
		warning("BarnSrtASection::getCount(): section is not attached");
		return 0;
	}

	return (int)READ_LE_UINT32(_data);
}

int BarnSrtASection::bsearchCompareName(const byte *base, const char *key, uint32 tableValue) {
	return strcmp(key, (const char *)(base + tableValue + 5));
}

int BarnSrtASection::lookupByName(const Common::String &name) {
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
	int remaining = (int)count;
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
				return (int)READ_LE_UINT32(_data + tableValue);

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
					return (int)READ_LE_UINT32(_data + tableValue);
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

int BarnDirSection::getCount() {
	if (!_header) {
		warning("BarnDirSection::getCount(): section is not attached");
		return 0;
	}

	return (int)READ_LE_UINT32(_header + 8);
}

int BarnDirSection::bsearchCompareName(const byte *base, const char *key, uint32 tableValue) {
	return strcmp(key, (const char *)(base + tableValue + 15));
}

int BarnDirSection::lookupByName(const Common::String &name) {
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
	int remaining = (int)count;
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
				return (int)tableValue;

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
					return (int)tableValue;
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

} // End of namespace Gk3
