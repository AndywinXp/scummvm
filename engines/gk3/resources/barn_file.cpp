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

#include "gk3/resources/barn_file.h"

namespace Gk3 {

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

bool BarnFile::checkBarnMagic(const byte *header, uint32 available, int *headerSize, int *fileSize) {
	if (available < 24)
		return false;

	if (READ_LE_UINT32(header) == 0x21334B47 && READ_LE_UINT32(header + 4) == 0x6E726142) {
		uint32 tableOffset = READ_LE_UINT32(header + 20);
		if (tableOffset > available - 4) {
			warning("BarnFile::checkBarnMagic(): section table lies outside the header");
			return false;
		}

		if (headerSize)
			*headerSize = (int)(28 * READ_LE_UINT32(header + tableOffset) + tableOffset + 4);

		if (fileSize)
			*fileSize = (int)READ_LE_UINT32(header + 16);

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
		warning("BarnFile::getBarnName(): no barn name for key %d", (int)key);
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

			if ((int)READ_LE_UINT32(header + 8) == sectionId) {
				result = _dataSections[i];
				break;
			}
		}
	}

	return result;
}

bool BarnFile::connect(int *size) {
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

		if ((int)READ_LE_UINT32(_headerRef.header + 32) != _barnId) {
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
	if ((uint32)getSize() < 0x110)
		return false;

	byte firstBytes[0x110];
	if (!readMappedWindow(0, 0x110, firstBytes)) {
		warning("BarnFile::parseHeader(): failed to read barn file '%s'", getFullPath().c_str());
		return false;
	}

	int headerSize;
	int fileSize;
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
	_barnId = (int)READ_LE_UINT32(header + 32);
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
		uint32 viewOffset = READ_LE_UINT32(record + 0x14);

		if (tag == BarnSection::kTagDir || tag == BarnSection::kTagPath || tag == BarnSection::kTagSrtA) {
			sectionRecord.fileView.reset(new FileView());
			sectionRecord.fileView->connect(this, (int)viewOffset, (int)READ_LE_UINT32(record + 0x10));
		} else if (tag == BarnSection::kTagData) {
			int prefixSize = (int)(READ_LE_UINT32(record + 0x18) - viewOffset);
			if (prefixSize) {
				sectionRecord.fileView.reset(new FileView());
				sectionRecord.fileView->connect(this, (int)viewOffset, prefixSize);
			}
		} else {
			continue;
		}

		sectionRecord.tableIndex = (int)i;
		const byte *viewPointer = nullptr;
		const byte *firstEntry = nullptr;

		if (sectionRecord.fileView.get()) {
			viewPointer = sectionRecord.fileView->getPointer();
			if (!viewPointer) {
				warning("BarnFile::parseHeader(): failed to map a section of barn file '%s'", getFullPath().c_str());
				return false;
			}

			firstEntry = viewPointer + (int)(READ_LE_UINT32(record + 0x18) - viewOffset);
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
		int sectionCount = _srtASections[i]->getCount();

		for (uint j = 0; j < _dirSections.size(); j++) {
			if (sectionCount == (int)READ_LE_UINT32(_dirSections[j]->getHeader() + 8)) {
				_srtASections[i]->setLinkedDirSection(_dirSections[j].get());
				break;
			}
		}
	}

	_barnNames.clear();

	for (uint i = 0; i < _dirSections.size(); i++) {
		const byte *data = _dirSections[i]->getData();
		const char *text = (const char *)(data + 36);
		uint length = 0;
		while (length < 40 && text[length])
			length++;

		Common::String name(text, length);
		char key = (char)READ_LE_UINT32(data + 32);
		_barnNames.insert(Common::StableMap<char, Common::String>::value_type(key, name));
	}

	return true;
}

void BarnFile::insertSrtASection(const RefPtr<NamedBarnSection> &section) {
	int sectionCount = section->getCount();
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

} // End of namespace Gk3
