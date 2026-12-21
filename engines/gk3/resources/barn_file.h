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

#ifndef GK3_RESOURCES_BARN_FILE_H
#define GK3_RESOURCES_BARN_FILE_H

#include "common/array.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/ref_ptr.h"
#include "gk3/resources/barn_section.h"
#include "gk3/resources/data_source.h"
#include "gk3/resources/file_view.h"

namespace Gk3 {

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

} // End of namespace Gk3

#endif // GK3_RESOURCES_BARN_FILE_H
