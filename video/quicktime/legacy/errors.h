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

#ifndef VIDEO_QUICKTIME_LEGACY_ERRORS_H
#define VIDEO_QUICKTIME_LEGACY_ERRORS_H

#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

/** Error numbers of the original headers that the legacy engine reports. */
enum LegacyError {
	kParamErr = -50,
	kInsufficientMemory = -108,
	kInvalidTrack = -2009,
	kInvalidMovie = -2010,
	kInvalidDataRef = -2012,
	kInvalidDuration = -2014,
	kInvalidTime = -2015,
	kInternalQuickTimeError = -2034,
	kInvalidRect = -2036,
	kEndOfDataReached = -2046,
	kNoMovieInDataFork = -2048,
	kFeatureUnsupported = -2053,
	kNoVideoTrackInMovie = -2054,
	kNoSoundTrackInMovie = -2055,
	kQT1InsufficientMemory = -2059, // 1.1 only: the other releases answer kInsufficientMemory
	kBadTrackIndex = -2028,
	kSoundSupportNotAvailable = -2150, // 1.1 answers -2056
	kNoMusicTrackInMovie = -2159,
	kNoTextTrackInMovie = -2160,
	kNoMPEGTrackInMovie = -2161,
	kNoCodecErr = -8961,
	kCodecNothingToBlit = -8976
};

} // End of namespace QuickTimeLegacy

#endif
