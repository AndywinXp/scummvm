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

#ifndef VIDEO_QUICKTIME_COMMON_IMPORTER_H
#define VIDEO_QUICKTIME_COMMON_IMPORTER_H

#include "common/array.h"
#include "common/stream.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

/**
 * @file
 * Movies from files that are not QuickTime movies.
 *
 * QuickTime opens a file of another format by letting an importer build a
 * movie from it: the tracks, their media and the tables of their samples,
 * which refer to the bytes of the file itself. A runtime keeps a registry
 * of the importers that its release has and asks it when the file it is
 * given is not a QuickTime movie. From the table of the movie on, everything
 * is as for a movie of a QuickTime file: the data reference of every media is
 * the file, the handlers read the samples where the table says.
 *
 * To add a format, derive a MovieImporter, build it for the
 * release and add it to the registry of the runtime when that release has the
 * importer.
 */

namespace QuickTime {

class MovieImporter {
public:
	virtual ~MovieImporter() {}

	/** The name of the format, for messages. */
	virtual const char *name() const = 0;

	/**
	 * Check whether the file is one that the importer reads.
	 *
	 * Only the start of the file is looked at, and the position of the stream
	 * is not kept.
	 */
	virtual bool recognizes(Common::SeekableReadStream *stream) = 0;

	/**
	 * Build the movie of the file.
	 *
	 * The tables of the media hold positions in the stream, which the movie reads
	 * its samples from afterwards: the stream stays owned by the caller and has
	 * to outlive the movie. The importer sets the time scale and the duration of
	 * the movie, its tracks and what else the movie of a QuickTime file has in
	 * its header; the fields that it does not fill keep the values that a new
	 * MovieInfo has.
	 *
	 * @param stream  The file, as far as recognizes() said it is one.
	 * @param info    Receives the movie; it is empty when the call starts.
	 * @return kNoErr, or the number of the error that makes the file unusable:
	 *         the movie is then not made
	 */
	virtual ComponentResult import(Common::SeekableReadStream *stream, MovieInfo &info) = 0;
};

/**
 * The importers that a runtime has, in the order that they are asked.
 */
class ImporterRegistry {
public:
	ImporterRegistry();
	~ImporterRegistry();

	/** Add an importer, which the registry owns from now on. */
	void add(MovieImporter *importer);

	uint count() const { return _importers.size(); }

	MovieImporter *at(uint index) const { return index < _importers.size() ? _importers[index] : nullptr; }

	/**
	 * Find the first importer that recognizes a file.
	 *
	 * @return the importer, or 0 when the file is one of no known format
	 */
	MovieImporter *find(Common::SeekableReadStream *stream) const;

private:
	// the registry owns its importers and so is not copied
	ImporterRegistry(const ImporterRegistry &);
	ImporterRegistry &operator=(const ImporterRegistry &);

	Common::Array<MovieImporter *> _importers;
};

} // End of namespace QuickTime

#endif
