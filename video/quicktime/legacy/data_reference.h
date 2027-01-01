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

#ifndef VIDEO_QUICKTIME_LEGACY_DATA_REFERENCE_H
#define VIDEO_QUICKTIME_LEGACY_DATA_REFERENCE_H

#include "common/array.h"
#include "common/fs.h"
#include "common/str.h"

#include "video/quicktime/runtime.h"

namespace QuickTimeLegacy {

/**
 * The names under which a file that a data reference points to is looked for.
 *
 * A reference holds the path of the file on the machine that made the movie: a Macintosh alias
 * ("Disk:Folder:clip.bin"), a Windows path ("C:\\movies\\clip.bin") or an address. The names are
 * the path with the separators of ScummVM and then its tails, the longest first, so that a file is
 * found in the folder of the movie whatever the folders above it were.
 *
 * @param reference  The reference.
 * @param names      Receives the names; none for a reference that has no path.
 */
void dataReferenceNames(const QuickTime::DataRef &reference, Common::Array<Common::String> &names);

/**
 * The resolver that a host does not have to write: it finds the file of a data reference by its
 * name, first in a folder (the folder of the movie, when the host says which it is) and then in
 * the files that ScummVM knows (the search manager).
 */
class FileDataRefResolver : public QuickTime::DataRefResolver {
public:
	FileDataRefResolver();

	/**
	 * @param folder  The folder that the movie lies in.
	 */
	explicit FileDataRefResolver(const Common::FSNode &folder);

	Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override;

private:
	Common::SeekableReadStream *openIn(const Common::FSNode &folder, const Common::String &name) const;

	Common::FSNode _folder;
	bool _hasFolder;
};

} // End of namespace QuickTimeLegacy

#endif
