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

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/movie_media.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

enum ChildMovieAction {
	kActionAddChildMovie = 11264,               // Give the track a reference to a movie under an ID.
	kActionLoadChildMovie = 11265,              // Load the movie that a reference names.
	kActionLoadChildMovieWithQuery = 11266      // The same for an address, with a query added to it (5.02).
};

// What a track that does not play movies answers
const ComponentResult kMediaTypesDontMatch = -2018;

// The handler of the actions that give a track of movies the movies that it plays
class ChildMovieActions : public WiredActionHandler {
public:
	ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override {
		ModernTrack *track = context.resolveTrack(actions, action);
		if (!track)
			return kTrackNotInMovie;

		if (track->mediaType() != kMovieMediaType)
			return kMediaTypesDontMatch;

		MediaHandler *handler = track->handler();
		if (!handler)
			return kNoMediaHandler;

		MovieMediaHandler &movies = *static_cast<MovieMediaHandler *>(handler);
		int32 id = 0;

		WiredParameters parameters(context, actions, action);

		switch (command) {
		case kActionLoadChildMovie: {
			ComponentResult result = parameters.readLong(1, id);
			if (result != QuickTime::kNoErr)
				return result;

			return movies.loadFromDataReference(id);
		}
		case kActionLoadChildMovieWithQuery: {
			if (context.movie().runtime().version() < QuickTime::kVersion5_02)
				return kParamErr;

			Common::Array<byte> query;
			ComponentResult result = parameters.readLong(1, id);
			if (result == QuickTime::kNoErr)
				result = parameters.readBytes(2, query);

			if (result != QuickTime::kNoErr)
				return result;

			// The query is a text that ends at its zero byte
			Common::String text;
			for (uint i = 0; i < query.size() && query[i]; i++)
				text += (char)query[i];

			return movies.loadFromDataReferenceWithQuery(id, text);
		}
		case kActionAddChildMovie: {
			Common::Array<byte> reference;
			ComponentResult result = parameters.readLong(1, id);
			if (result == QuickTime::kNoErr)
				result = parameters.readBytes(2, reference);

			if (result != QuickTime::kNoErr)
				return result;

			return movies.setDataReference(id, MKTAG('u', 'r', 'l', ' '), reference);
		}
		default:
			return kParamErr;
		}
	}
};

} // End of anonymous namespace

void createWiredChildMovieActions(WiredEngine &engine) {
	ChildMovieActions *actions = new ChildMovieActions();
	engine.adoptActionHandler(actions);
	engine.registerActions(kActionAddChildMovie, kActionLoadChildMovieWithQuery, actions);
}

} // End of namespace QuickTimeModern
