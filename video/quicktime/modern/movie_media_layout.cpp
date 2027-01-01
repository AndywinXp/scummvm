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

#include "video/quicktime/modern/movie_media.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The ways that a movie fits in the rectangle that the sample gives it
const OSType kFitHidden = MKTAG('h', 'i', 'd', 'd');
const OSType kFitMeet = MKTAG('m', 'e', 'e', 't');
const OSType kFitScroll = MKTAG('s', 'c', 'r', 'o');
const OSType kFitSlice = MKTAG('s', 'l', 'i', 'c');

// The types of the matrices that turn or have a perspective part
const MatrixType kFirstTurningMatrix = kMatrixRotate;
const MatrixType kLastTurningMatrix = kMatrixRotateTranslate;

} // End of anonymous namespace

// The rectangle of the track in its own coordinates
Common::Rect MovieMediaHandler::trackRectangle() const {
	return Common::Rect(0, 0, fixRound(host().trackWidth()), fixRound(host().trackHeight()));
}

// The movie is as large as the track: its picture is drawn through the matrix of the track, which puts it where the
// track is
void MovieMediaHandler::updateChildBox(MovieChild &child) {
	_box = trackRectangle();

	if (child.movie && !_box.isEmpty() && _box.isValidRect())
		child.movie->setBox(_box);
}

// Put the track where the sample says the movie goes, and make it as large as the movie is when it is there: the size of
// the track and its matrix move, and the part of the movie that shows is cut to the size that the sample gives when the
// movie is larger
void MovieMediaHandler::applySpatialAdjustment(MovieChild &child, bool hasMovie) {
	// The rectangle that the track has now, moved by its own matrix
	Common::Rect rect(0, 0, fixRound(host().trackWidth()), fixRound(host().trackHeight()));
	transformRect(host().trackMatrix(), rect);

	Common::Rect naturalBounds;
	if (hasMovie && child.movie) {
		naturalBounds = child.movie->naturalBounds();
		naturalBounds.moveTo(0, 0);
	} else {
		naturalBounds = Common::Rect(0, 0, 160, 120);
	}

	Common::Rect placed = naturalBounds;
	if (child.hasPosition)
		placed.translate((int16)child.layoutLeft, (int16)child.layoutTop);
	else
		placed.translate(rect.left, rect.top);

	const int16 layoutWidth = (int16)child.layoutWidth;
	const int16 layoutHeight = (int16)child.layoutHeight;
	bool fitted = false;
	bool clipToLayout = false;

	if (child.loadState >= kMovieLoadPlayable && child.hasSize) {
		switch (child.fit) {
		case kFitScroll:
		case kFitHidden:
			placed.right = (int16)(naturalBounds.right + placed.left);
			placed.bottom = (int16)(naturalBounds.bottom + placed.top);
			fitted = true;
			clipToLayout = true;
			break;
		case kFitMeet:
			if (fixRatio(layoutWidth, layoutHeight) < fixRatio((int16)naturalBounds.right, (int16)naturalBounds.bottom)) {
				placed.right = (int16)(layoutWidth + placed.left);
				placed.bottom = (int16)(fixMul(fixRatio((int16)naturalBounds.bottom, (int16)naturalBounds.right), child.layoutWidth) + placed.top);
			} else {
				placed.right = (int16)(fixMul(fixRatio((int16)naturalBounds.right, (int16)naturalBounds.bottom), child.layoutHeight) + placed.left);
				placed.bottom = (int16)(placed.top + layoutHeight);
			}

			fitted = true;
			break;
		case kFitSlice:
			if (naturalBounds.right < naturalBounds.bottom) {
				placed.right = (int16)(layoutWidth + placed.left);
				placed.bottom = (int16)(fixMul(fixRatio((int16)naturalBounds.bottom, (int16)naturalBounds.right), child.layoutWidth) + placed.top);
			} else {
				placed.right = (int16)(fixMul(fixRatio((int16)naturalBounds.right, (int16)naturalBounds.bottom), child.layoutHeight) + placed.left);
				placed.bottom = (int16)(placed.top + layoutHeight);
			}

			fitted = true;
			clipToLayout = true;
			break;
		default:
			break;
		}
	}

	if (!fitted) {
		if (child.hasSize) {
			placed.right = (int16)(layoutWidth + placed.left);
			placed.bottom = (int16)(layoutHeight + placed.top);
		} else {
			placed.right = (int16)(placed.left - rect.left + rect.right);
			placed.bottom = (int16)(placed.top - rect.top + rect.bottom);
		}
	}

	Region clip;
	if (clipToLayout)
		clip = Region(Common::Rect(0, 0, layoutWidth, layoutHeight));

	// From 5.02 a track that a matrix turns keeps its size and its matrix
	bool keepsMatrix = false;
	if (_version >= kVersion5_02) {
		const MatrixType type = matrixType(host().trackMatrix());
		keepsMatrix = type >= kFirstTurningMatrix && type <= kLastTurningMatrix;
	}

	if (!keepsMatrix) {
		const Fixed newWidth = fixRatio((int16)(placed.right - placed.left), 1);
		const Fixed newHeight = fixRatio((int16)(placed.bottom - placed.top), 1);

		if (newWidth != host().trackWidth() || newHeight != host().trackHeight())
			host().setTrackSize(newWidth, newHeight);

		Matrix translation;
		matrixIdentity(translation);
		matrixTranslate(translation, fixRatio(placed.left, 1), fixRatio(placed.top, 1));

		if (!matrixEqual(translation, host().trackMatrix()))
			host().setTrackMatrix(translation);
	}

	host().setTrackClip(clipToLayout ? &clip : nullptr);
}

} // End of namespace QuickTimeModern
