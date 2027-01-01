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

#ifndef VIDEO_QUICKTIME_MODERN_ERRORS_H
#define VIDEO_QUICKTIME_MODERN_ERRORS_H

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The error numbers of the original headers that the modern engine reports.
 *
 * Callers compare against them, so the values are part of the contract. The
 * codes of the Component Manager (kCantOpenHandler, kBadComponentSelector...)
 * and of the codec protocol (kCodecConditionErr, kCodecNothingToBlitErr) are
 * in video/quicktime/component.h and codecs/codec_component.h.
 */
enum ModernError {
	kParamErr = -50,
	kMemFullErr = -108,
	kCouldNotResolveDataRef = -2000,
	kBadImageDescription = -2001,
	kBadPublicMovieAtom = -2002,
	kCantFindHandler = -2003,
	kNoMediaHandler = -2006,
	kNoDataHandler = -2007,
	kInvalidMedia = -2008,
	kInvalidTrack = -2009,
	kInvalidMovie = -2010,
	kInvalidSampleTable = -2011,
	kInvalidDataRef = -2012,
	kInvalidDuration = -2014,
	kInvalidTime = -2015,
	kBadEditList = -2017,
	kMovieToolboxUninitialized = -2020,
	kBadTrackIndex = -2028,
	kTrackIDNotFound = -2029,
	kTrackNotInMovie = -2030,
	kTimeNotInTrack = -2031,
	kTimeNotInMedia = -2032,
	kBadEditIndex = -2033,
	kInternalQuickTimeError = -2034,
	kCantEnableTrack = -2035,
	kInvalidRect = -2036,
	kInvalidSampleNum = -2037,
	kInvalidChunkNum = -2038,
	kInvalidSampleDescIndex = -2039,
	kInvalidSampleDescription = -2041,
	kDataNotOpenForRead = -2042,
	kEndOfDataReached = -2046,
	kNoMovieFound = -2048,
	kFeatureUnsupported = -2053,
	kNoVideoTrackInMovie = -2054,
	kNoSoundTrackInMovie = -2055,
	kCodecErr = -8960,
	kNoCodecErr = -8961,
	kCodecUnimpErr = -8962,
	kCodecSizeErr = -8963,
	kCodecBadDataErr = -8969,
	kCodecCantWhenErr = -8974,
	kCodecAbortErr = -8967,
	kCodecWouldOffscreenErr = -8968
};

} // End of namespace QuickTimeModern

#endif
