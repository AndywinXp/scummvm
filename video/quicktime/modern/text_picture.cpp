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

#include "video/quicktime/modern/text.h"

#include "common/ptr.h"
#include "common/util.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModern {

using namespace QuickTime;

// A sample whose text is a picture: the picture is decoded into the box of the text, the rest of the track is the colour of
// the background, and the characters that a highlight covers are marked over the picture by the lines and the places of the
// characters that the sample gives, because the fonts cannot tell where the characters of a picture are.

namespace {

// The display flag that turns the highlight off
const uint32 kTextNoHighlight = 0x40000000u;

// The place of a character that the table gives; the table of a sample that is too short gives 0
int16 placeOf(const TextMetrics &metrics, int32 index) {
	if (index < 0 || index >= (int32)metrics.positions.size())
		return 0;

	return metrics.positions[index];
}

} // End of anonymous namespace

// The picture goes into the box of the text, scaled from its own size; what the box does not cover is the colour of the
// background that the track was filled with.
void TextMediaHandler::drawPicture(const TextPixels &pixels) {
	Compositor &compositor = host().compositor();
	IcmDestination destination;
	destination.surface = _image->surface().surfacePtr();
	destination.rect = trackRect();
	if (compositor.display().isIndexed()) {
		destination.palette = _image->palette();
		destination.paletteSize = compositor.display().paletteSize();
		destination.depth = compositor.display().depth;
	}

	SequenceSetup setup;
	matrixFromRects(setup.matrix, Common::Rect(0, 0, _pictureDescription.video.width, _pictureDescription.video.height), _state.textBounds);
	setup.mode.mode = kModeDitherCopy;
	setup.data = _sample.imageData.data();
	setup.dataSize = _sample.imageData.size();

	ComponentResult error = kNoErr;
	Common::ScopedPtr<DecompressionSequence> sequence(host().icm().beginSequence(_pictureDescription, destination, compositor, setup, error));
	if (sequence) {
		FrameOutcome outcome;
		sequence->decompressFrame(_sample.imageData.data(), _sample.imageData.size(), 0, outcome);
	}

	drawPictureHighlight(pixels);
}

// The highlight over a picture of text: a rectangle for each line that the characters touch, in the mode that swaps the
// colour of the picture and the colour of the highlight, or inverted when the display flags say so.
void TextMediaHandler::drawPictureHighlight(const TextPixels &pixels) {
	const uint32 flags = _description.displayFlags;
	const TextMetrics &metrics = _sample.metrics;
	if ((flags & kTextNoHighlight) || !metrics.present || metrics.lines.empty() || metrics.positions.empty())
		return;

	int32 highlightStart = _state.highlightStart;
	int32 highlightEnd = _state.highlightEnd;
	TextColor highlightColor = _state.hasHighlightColor ? _state.highlightColor : _defaultHighlight;
	if (!highlightRange(highlightStart, highlightEnd, highlightColor))
		return;

	if (flags & kTextContinuousKaraoke)
		highlightStart = 0;

	const bool inverse = (flags & kTextInverseHighlight) != 0;
	const bool vertical = metrics.layoutDirection == 2;
	const int32 lineCount = metrics.lines.size();
	const int32 start = (int16)highlightStart < 0 ? 0 : (int16)highlightStart;
	const int32 end = metrics.textLength < (int16)highlightEnd ? metrics.textLength : (int16)highlightEnd;

	// The first and the last line of the range: the lines that start after a character are not the line of it
	int32 startLine = 0;
	do {
		if (metrics.lines[startLine].firstChar > start)
			break;

		startLine++;
	} while (startLine < lineCount);

	startLine = MAX<int32>(startLine - 1, 0);
	int32 endLine = 0;
	do {
		if (metrics.lines[endLine].firstChar >= end)
			break;

		endLine++;
	} while (endLine < lineCount);

	endLine = MAX<int32>(endLine - 1, 0);

	const int32 startPosition = placeOf(metrics, start);
	int32 endPosition;
	if (lineCount - endLine == 1)
		endPosition = metrics.textLength == end ? metrics.lines[endLine].verticalExtent : placeOf(metrics, end);
	else if (metrics.lines[endLine + 1].firstChar == end)
		endPosition = metrics.lines[endLine].verticalExtent;
	else
		endPosition = placeOf(metrics, end);

	Common::Array<Common::Rect> rects;
	int32 lineStartPosition = startPosition;
	for (int32 line = startLine; line <= endLine; line++) {
		const TextMetricLine &current = metrics.lines[line];
		const int32 extent = vertical ? current.verticalExtent : current.horizontalExtent;
		int32 lineEndPosition;
		if (line != startLine)
			lineStartPosition = placeOf(metrics, current.firstChar);

		if (endLine == line) {
			lineEndPosition = endPosition;
		} else {
			// A line that goes on is highlighted up to its end, or up to the space that ends it
			const int32 nextStart = metrics.lines[line + 1].firstChar;
			const int32 before = nextStart - 1;
			const bool space = before >= 0 && before < (int32)_sample.text.size() && _sample.text[before] == ' ';
			lineEndPosition = space ? placeOf(metrics, before) : current.verticalExtent;
		}

		Common::Rect rect;
		if (vertical)
			rect = Common::Rect(current.origin, lineStartPosition, current.origin + extent, lineEndPosition);
		else
			rect = Common::Rect(lineStartPosition, current.origin, lineEndPosition, current.origin + extent);

		// The rectangle is a little wider than the characters at both ends
		rect.left -= 1;
		rect.right += 1;
		rects.push_back(rect);
	}

	Graphics::ManagedSurface &surface = _image->surface();
	if (inverse)
		invertRects(surface, rects, trackRect(), pixels);
	else
		hiliteRects(surface, rects, trackRect(), pixels.pixel(metrics.background), pixels.pixel(highlightColor));
}

} // End of namespace QuickTimeModern
