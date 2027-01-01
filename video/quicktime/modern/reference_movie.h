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

#ifndef VIDEO_QUICKTIME_MODERN_REFERENCE_MOVIE_H
#define VIDEO_QUICKTIME_MODERN_REFERENCE_MOVIE_H

#include "common/array.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

/**
 * The choice of the place to open for a reference movie.
 *
 * A reference movie ('rmra') lists several places where the movie is, each with what the machine
 * must have or be like to use it. The chooser keeps the list as the release reads it and hands the
 * places over one at a time, best first, until a place opens. The releases differ: 3.0 looks at the
 * connection speed, the data rate and the quality of each place; 4.1.2 and 5.02 also leave out the
 * places of another language, of a slower processor and (5.02) of another kind of network, and
 * prefer the place of a processor rating that suits the machine.
 */
class ReferenceChooser {
public:
	enum Choice {
		kNoChoice,       // every place was tried or is not for this machine
		kSelfReference,  // the place is the file that holds the reference: there is no movie to open
		kTarget          // a place to open
	};

	ReferenceChooser(const QuickTime::MovieInfo &info, QuickTime::Version version, const QuickTime::ReferenceSettings &settings,
			QuickTime::ComponentManager &components);

	/**
	 * Choose the best place that has not been chosen yet.
	 *
	 * @param target  receives the data reference of the place
	 */
	Choice next(const QuickTime::DataRefEntry *&target);

private:
	struct Candidate {
		const QuickTime::ReferenceMovieEntry *entry;
		bool eligible;
		bool attempted;
		bool networkMatched;
		uint32 dataRate;
		uint32 quality;
		uint16 language;
		uint16 cpuSpeed;
		uint16 cpuRating;
		uint16 cpuRatingFlags;
	};

	QuickTime::Version _version;
	const QuickTime::ReferenceSettings &_settings;
	QuickTime::ComponentManager &_components;

	// In the order that the releases keep them: the last 'rmda' of the file first
	Common::Array<Candidate> _candidates;

	uint32 connectionSpeed() const;
	bool gestalt(QuickTime::OSType selector, int32 &response) const;
	bool componentAvailable(const QuickTime::ReferenceCheck &check) const;
	void applyChecks(Candidate &candidate) const;
	void excludeByMachine();
	Candidate *pickByRate();
	Candidate *pickRanked();
};

} // End of namespace QuickTimeModern

#endif
