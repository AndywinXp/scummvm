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

#include "common/util.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/image_import.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The size of the text of a description that gives none
const int16 kDefaultTextSize = 12;

// The width of the box of a text that scrolls sideways and does not flow: wide enough that it never
// wraps
const int kUnwrappedWidth = 4096;

// The size that a track of text has when it has none (4.1.2)
const int32 kDefaultTrackWidth = 300;
const int32 kDefaultTrackHeight = 100;

// The face and the colour of a link before its own style
const uint8 kLinkFace = kFaceUnderline;

// A few pixels are added to the width of the widest line of a text that scrolls sideways
const int kSidewaysMargin = 3;

// Whether the track shows only the box of its text: a text that is shown, clipped to its box and
// told to shrink to it
bool shrinksToBox(uint32 displayFlags) {
	const uint32 mask = kTextDontDisplay | kTextClipToTextBox | kTextShrinkBoxToFit;
	return (displayFlags & mask) == (kTextClipToTextBox | kTextShrinkBoxToFit);
}

// What the handler answers when a text cannot be found or shown
const ComponentResult kTextFailed = -1;

// The most pixels that the picture of a track may have: a track that is larger is not drawn
const int64 kMaxImagePixels = 16 * 1024 * 1024;

// Intersect two rectangles that may be empty or upside down
Common::Rect intersect(const Common::Rect &a, const Common::Rect &b) {
	const int left = MAX(a.left, b.left);
	const int top = MAX(a.top, b.top);
	const int right = MIN(a.right, b.right);
	const int bottom = MIN(a.bottom, b.bottom);
	if (right < left || bottom < top)
		return Common::Rect(0, 0, 0, 0);

	return Common::Rect(left, top, right, bottom);
}

bool isEmptyRect(const Common::Rect &rect) {
	return rect.right <= rect.left || rect.bottom <= rect.top;
}

} // End of anonymous namespace

TextState::TextState() : sampleNumber(-1), sampleTime(-1), sampleDuration(-1), scrollDelay(0), displayFlags(0), scrollsVertically(false),
		scrollsSideways(false), reverse(false), continuous(false), scrollVertical(0), scrollHorizontal(0), textHeight(0), textWidth(0),
		highlightStart(-1), highlightEnd(-1), hasHighlightColor(false), karaokeCount(0), karaokeIndex(-2), justification(0), shadowVertical(1),
		shadowHorizontal(1), shadowTranslucency(127), historyCount(0), linkCount(0) {
}

TextMediaHandler::TextMediaHandler(const TextFontSource *fonts) : _fonts(fonts), _width(0), _height(0), _forceUpdate(true), _hasExtraSource(false),
		_extraValue(0), _hasSample(false), _keyed(false), _hasOpaqueImage(false), _karaokeNext(-1), _defaultHighlight(0x3333, 0xFFFF, 0xFFFF), _image(nullptr),
		_selectionStart(0), _selectionEnd(0), _editState(0), _hasActions(false), _keyEntryEnabled(false), _keyFocus(false), _caretVisible(false), _caretTime(0), _geometryChanged(false), _idleFrequency(-1), _nextIdleTime(0),
		_inIdleEvent(false), _redrawRequested(false), _hasOverrides(false), _overrideFlags(0), _overrideHiliteStart(0), _overrideHiliteEnd(0),
		_hiliteSample(-1), _hiliteStart(-1), _hiliteEnd(-1), _hasHiliteColor(false), _hiliteSeed(false), _hasLinkBehaviors(false), _linkBehaviorFlags(0),
		_clickedLink(0), _activeLink(0), _activeBehaviorLink(0), _linkMouseInside(false), _linkMouseDown(false), _wiredSink(nullptr) {
}

TextMediaHandler::~TextMediaHandler() {
	releaseImage();
}

ComponentResult TextMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	// The pictures of the text are drawn in the movie with the graphics mode of the track, over
	// what is behind it
	setCapabilities(kHandlerHasSpatial | kHandlerCanTransferMode | kHandlerWantsDestinationPixels, 0xFFFFFFFFu);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	_media = init;
	_width = init.width >> 16;
	_height = init.height >> 16;

	// A track that has no size is given one (4.1.2); before, it has no text at all
	if (host.version() >= kVersion4_12) {
		if (!init.width)
			_width = kDefaultTrackWidth;

		if (!init.height)
			_height = kDefaultTrackHeight;
	}

	_state = TextState();
	_forceUpdate = true;
	_hasExtraSource = false;
	_extraValue = 0;
	_hasSample = false;
	_keyed = false;
	_hasOpaqueImage = false;
	_karaokeNext = -1;
	_history.clear();

	_selectionStart = _selectionEnd = 0;
	_editState = 0;
	_hasActions = false;
	_keyEntryEnabled = false;
	_keyFocus = false;
	_caretVisible = false;
	_caretTime = 0;
	_geometryChanged = false;
	_idleFrequency = -1;
	_nextIdleTime = 0;
	_inIdleEvent = false;
	_redrawRequested = false;
	_hasOverrides = false;
	_overrideFlags = 0;
	_overrideHiliteStart = _overrideHiliteEnd = 0;
	_overrideHiliteColor = TextColor();
	_hiliteSample = -1;
	_hiliteStart = _hiliteEnd = -1;
	_hasHiliteColor = false;
	_hiliteSeed = false;
	_hasLinkBehaviors = false;
	_linkBehaviorFlags = 0;
	_clickedLink = _activeLink = _activeBehaviorLink = 0;
	_linkMouseInside = _linkMouseDown = false;
	_pendingEvents.clear();
	_eventLists.clear();

	if (host.version() >= kVersion5_02)
		loadTrackProperties();

	return kNoErr;
}

// QuickTime 5 keeps what a modifier gives a text track of two kinds of input and shows the text
// again; nothing in the picture of the text depends on them. The other kinds, and these in the
// older releases, go to the generic handler.
ComponentResult TextMediaHandler::setInputData(int32 inputIndex, const byte *data, uint32 size) {
	if (host().version() >= kVersion5_02 && inputIndex) {
		const uint32 kind = inputKindOf(inputIndex);
		if (kind == kTextInputSource && data && size == sizeof(_extraSource)) {
			memcpy(_extraSource, data, sizeof(_extraSource));
			_hasExtraSource = true;
			_forceUpdate = true;
			invalidate();
			return kNoErr;
		}

		if (kind == kTextInputValue && data && size == sizeof(_extraValue)) {
			memcpy(&_extraValue, data, sizeof(_extraValue));
			_forceUpdate = true;
			invalidate();
			return kNoErr;
		}
	}

	return GenericMediaHandler::setInputData(inputIndex, data, size);
}

void TextMediaHandler::displayStateChanged(bool matrix, bool clip) {
	GenericMediaHandler::displayStateChanged(matrix, clip);

	// A new matrix makes the text again, and from 5.02 only places it again; a new clip only shows it again
	if (matrix) {
		_forceUpdate = true;
		if (host().version() >= kVersion5_02)
			_geometryChanged = true;
	}
}

void TextMediaHandler::graphicsModeChanged() {
	GenericMediaHandler::graphicsModeChanged();
	_forceUpdate = true;
}

void TextMediaHandler::trackEdited() {
	GenericMediaHandler::trackEdited();
	_forceUpdate = true;
}

void TextMediaHandler::setPlayHints(uint32 hints, uint32 mask) {
	const bool highQuality = (playHints() & kHintHighQuality) != 0;
	GenericMediaHandler::setPlayHints(hints, mask);

	// The hint of high quality makes the text smooth; the fonts of the host draw the text as they
	// do, but the picture is made again when the hint changes
	if (highQuality != ((playHints() & kHintHighQuality) != 0))
		_forceUpdate = true;
}

void TextMediaHandler::getTrackOpaque(bool &opaque, bool &usesComposite) const {
	GenericMediaHandler::getTrackOpaque(opaque, usesComposite);
	if (!opaque)
		return;

	// A text with a shadow, a smooth edge or a key leaves what is behind it to show, unless a
	// picture was put under it. The movie asks before the first task has read a sample, and does
	// not ask again until the next sample, so the description of the sample at the time of the
	// movie speaks for the text that is about to show. A track that shrinks to its box does not
	// cover the rest of its area: what is behind it is drawn there.
	uint32 flags = _hasSample ? _state.displayFlags : displayFlagsNow();
	if (host().version() >= kVersion4_12 && _hasOverrides)
		flags = _overrideFlags;

	opaque = !shrinksToBox(flags) && ((_hasSample && _hasOpaqueImage) || (flags & kTextNotOpaqueMask) == 0);
}

uint32 TextMediaHandler::displayFlagsNow() const {
	MediaHost &mediaHost = host();
	const TimeValue movieTime = mediaHost.timeBase().getTime(mediaHost.movieTimeScale());
	const TimeValue mediaTime = mediaHost.movieToMediaTime(movieTime);
	int32 sample = mediaTime < 0 ? -1 : sampleAt(mediaTime);
	if (sample < 0)
		sample = 0;

	TextDescription description;
	const SampleDescription *entry = mediaHost.samples().description((uint32)sample);
	if (!entry || !description.parse(*entry))
		return 0;

	return description.displayFlags;
}

bool TextMediaHandler::hasCharacteristic(OSType characteristic) const {
	if (characteristic == MKTAG('t', 'e', 'x', 't'))
		return true;

	// The text that has links can be acted on, and from 5.02 the text that has actions of its own; a text that takes keys can be given
	// the focus of the keyboard
	if (characteristic == MKTAG('a', 'c', 't', 'n') && host().version() >= kVersion4_12)
		return !_sample.hyperText.empty() || (host().version() >= kVersion5_02 && _hasActions);

	if (characteristic == MKTAG('k', 'e', 'y', 'f') && host().version() >= kVersion5_02 && _hasActions && (_editState & 1))
		return true;

	return GenericMediaHandler::hasCharacteristic(characteristic);
}

Common::Rect TextMediaHandler::textBoxOf(const TextSample &sample, const TextDescription &description) const {
	// The box that a sample gives is taken as it is; the one of the description is the whole track
	// where it has no size
	if (sample.hasTextBox)
		return sample.textBox;

	Common::Rect box = description.defaultBox;
	if (box.right - box.left <= 0)
		box.right = (int16)_width;

	if (box.bottom - box.top <= 0)
		box.bottom = (int16)_height;

	return box;
}

// The font of the text that has no styles of its own, when the description names one: that name if
// the fonts have it, else the first of the alternate names of the sample that they have, and the
// font of the application when none is there
void TextMediaHandler::chooseDefaultFont(const TextSample &sample, const TextDescription &description, TextStyle &style,
		Common::Array<TextSample::FontName> &names) const {
	if (description.fontName.empty())
		return;

	Common::String chosen;
	if (_fonts->hasFont(description.fontName)) {
		chosen = description.fontName;
	} else {
		for (uint i = 0; i < sample.alternateFonts.size() && chosen.empty(); i++) {
			if (_fonts->hasFont(sample.alternateFonts[i]))
				chosen = sample.alternateFonts[i];
		}
	}

	if (chosen.empty()) {
		style.font = kApplicationFont;
		return;
	}

	TextSample::FontName name;
	name.id = style.font;
	name.name = chosen;
	names.push_back(name);
}

void TextMediaHandler::buildStyles(const TextSample &sample, const TextDescription &description, Common::Array<TextStyle> &styles,
		Common::Array<TextSample::FontName> &names) const {
	styles = sample.styles;
	names = sample.fonts;

	if (styles.empty()) {
		// The style of the description applies to all the text
		TextStyle style = description.defaultStyle;
		style.startChar = 0;
		chooseDefaultFont(sample, description, style, names);
		styles.push_back(style);
	}

	for (uint i = 0; i < styles.size(); i++) {
		if (styles[i].size <= 0)
			styles[i].size = kDefaultTextSize;
	}

	if (host().version() >= kVersion4_12)
		applyLinkStyles(sample, styles);
}

// The links are written in blue and underlined (the style of the link where the release reads it)
void TextMediaHandler::applyLinkStyles(const TextSample &sample, Common::Array<TextStyle> &styles) const {
	const bool fromAtoms = host().version() >= kVersion5_02;
	for (uint l = 0; l < sample.links.size(); l++) {
		const TextLink &link = sample.links[l];
		if (link.end <= link.start)
			continue;

		// Cut the runs at the two ends of the link, then restyle the runs that are inside it
		for (int pass = 0; pass < 2; pass++) {
			const int32 cut = pass == 0 ? link.start : link.end;
			uint index = 0;
			for (uint i = 0; i < styles.size(); i++) {
				if (styles[i].startChar <= cut)
					index = i;
			}

			if (styles[index].startChar != cut) {
				TextStyle piece = styles[index];
				piece.startChar = cut;
				styles.insert_at(index + 1, piece);
			}
		}

		for (uint i = 0; i < styles.size(); i++) {
			if (styles[i].startChar >= link.start && styles[i].startChar < link.end) {
				styles[i].face = fromAtoms && link.hasFace ? link.face : kLinkFace;
				styles[i].color = fromAtoms && link.hasColor ? link.color : TextColor(0, 0, 0xFFFF);
			}
		}
	}
}

void TextMediaHandler::lay(const TextSample &sample, const TextDescription &description, const Common::Array<TextStyle> &styles,
		const Common::Array<TextSample::FontName> &names, TextLayout &layout, Common::Rect &box) const {
	box = textBoxOf(sample, description);

	// A text that scrolls sideways is laid out in a box that is too wide to wrap, at the left,
	// unless it was made to flow in the box
	const bool unwrapped = description.scrollsSideways() && !(description.displayFlags & kTextFlowHorizontally);
	const int wrapWidth = unwrapped ? kUnwrappedWidth : box.width();
	const int alignment = unwrapped ? (int)kTextJustifyLeft : (int)description.justification;
	layout.layout(*_fonts, sample.textUnicode(), styles, names, wrapWidth > 0 ? wrapWidth : 0, alignment);
}

bool TextMediaHandler::loadSample(int32 sample, TextSample &parsed, TextDescription &description, bool withHyper) {
	if (sample < 0)
		return false;

	SampleSource &samples = host().samples();
	const SampleDescription *entry = samples.description((uint32)sample);
	if (!entry || !description.parse(*entry))
		return false;

	if (description.defaultStyle.size <= 0)
		description.defaultStyle.size = kDefaultTextSize;

	Common::Array<byte> bytes;
	if (samples.read((uint32)sample, bytes) != kNoErr)
		return false;

	int16 shadow = (int16)(description.defaultStyle.size / 10);
	if (shadow <= 1)
		shadow = 1;

	if (!parsed.parse(bytes, entry->format, withHyper, host().version() >= kVersion4_12, shadow, host().version() >= kVersion5_02))
		return false;

	// A sample that has atoms takes the picture of its description when it brings only the data of one
	if (parsed.hasExtensions && !parsed.hasImage && description.hasImage) {
		parsed.hasImage = true;
		parsed.imageDescription = description.imageDescription;
	}

	return true;
}

// The description of the picture that a sample carries in the place of its text, when it has one. The picture is there when
// the sample has its data, and the flag of the description does not say that the text is over the picture.
bool TextMediaHandler::preparePicture(const TextDescription &description) {
	_hasOpaqueImage = false;
	_pictureDescription = SampleDescription();
	if (!_sample.hasExtensions || !_sample.hasImage)
		return true;

	uint32 recordSize = 0;
	if (!readImageDescription(_sample.imageDescription.data(), _sample.imageDescription.size(), true, _pictureDescription, recordSize))
		return false;

	_hasOpaqueImage = !_sample.imageData.empty() && !(description.displayFlags & 0x20000000u);
	return true;
}

ComponentResult TextMediaHandler::prepare(TimeValue mediaTime, int32 sample) {
	SampleSource &samples = host().samples();
	const bool hyper = host().version() >= kVersion4_12;

	TextDescription description;
	const SampleDescription *entry = samples.description((uint32)sample);
	if (!entry || !description.parse(*entry))
		return kNoErr;

	if (description.defaultStyle.size <= 0)
		description.defaultStyle.size = kDefaultTextSize;

	// Only a text that scrolls is served at every task (and a karaoke, below)
	setCapabilities(description.scrolls() ? kHandlerWantsTime : 0, kHandlerWantsTime);
	_state.sampleNumber = sample;

	if (host().version() < kVersion4_12 && (_width == 0 || _height == 0))
		return kTextFailed;

	// A sample that is not a sync sample is a highlight sample: it goes with the text of the sample
	// before it that is
	bool display = true;
	int32 baseSample = sample;
	int32 highlightSample = -1;
	TimeValue baseTime = 0;
	TimeValue sampleStart = 0;
	TimeValue sampleLength = 0;
	samples.sampleTiming((uint32)sample, sampleStart, sampleLength);
	baseTime = sampleStart;

	if (!samples.isSync((uint32)sample)) {
		const TimeValue previous = GenericMediaHandler::nextInterestingTime(kNextTimeEdgeOK | kNextTimeSyncSample, mediaTime, -1, nullptr);
		if (previous < 0)
			return kTextFailed;

		if (previous == _state.sampleTime && !_forceUpdate) {
			display = false;
		} else {
			uint32 base = 0;
			if (!samples.sampleAtTime(previous, base, &baseTime))
				return kInternalQuickTimeError;

			highlightSample = sample;
			baseSample = (int32)base;

			// The text is read again at the sample that it belongs to, with its description
			const SampleDescription *baseEntry = samples.description(base);
			if (!baseEntry)
				return kInternalQuickTimeError;

			description = TextDescription();
			if (!description.parse(*baseEntry))
				return kNoErr;

			if (description.defaultStyle.size <= 0)
				description.defaultStyle.size = kDefaultTextSize;
		}
	}

	TextSample base;
	if (display) {
		if (!loadSample(baseSample, base, description, hyper))
			return kInternalQuickTimeError;

		_state.sampleTime = baseTime;
		_description = description;
		_sample = base;
		_keyed = (description.displayFlags & kTextKeyedText) != 0;
		if (!preparePicture(description))
			return kMemFullErr;

		_state.displayFlags = description.displayFlags;
		_state.scrollsVertically = description.scrollsVertically();
		_state.scrollsSideways = description.scrollsSideways();
		_state.reverse = (description.displayFlags & kTextReverseScroll) != 0;
		_state.continuous = (description.displayFlags & kTextContinuousScroll) != 0;
		_state.justification = description.justification;
		_state.background = description.background;
		_state.scrollDelay = (TimeValue)_sample.scrollDelay;
		_state.trackBounds = trackRect();
		_hasSample = true;

		// The text is a new one: what the actions did to the text before is gone
		_selectionStart = _selectionEnd = 0;
		_hasLinkBehaviors = false;
		_linkBehaviorFlags = 0;
		_clickedLink = 0;
		_activeBehaviorLink = 0;
		_linkMouseDown = false;
		_linkMouseInside = false;
		if (host().version() >= kVersion5_02) {
			_editState = _keyEntryEnabled ? 1 : 0;
			_linkBehaviorActions.clear();
			activateEditor(false);
		}

		relayout();
		if (host().version() >= kVersion5_02)
			loadLinkBehaviors();

		if (_sample.hasKaraoke) {
			_state.karaokeCount = _sample.karaoke.size();
			_state.karaokeIndex = -2;
			_karaokeNext = 0;
		}

		if (description.scrolls() || _sample.hasKaraoke) {
			setCapabilities(kHandlerWantsTime, kHandlerWantsTime);
			TimeValue next = GenericMediaHandler::nextInterestingTime(kNextTimeSyncSample, mediaTime, 0x10000, nullptr);
			if (next == -1)
				next = _media.mediaDuration;

			if (description.scrolls())
				_state.sampleDuration = next - _state.sampleTime;
		}
	} else {
		// The text of the sample before is on show: the description is the one that it came with
		description = _description;
	}

	_state.highlightStart = _sample.highlightStart;
	_state.highlightEnd = _sample.highlightEnd;
	_state.hasHighlightColor = _sample.hasHighlightColor;
	_state.highlightColor = _sample.highlightColor;
	_state.shadowVertical = _sample.shadowOffsetV;
	_state.shadowHorizontal = _sample.shadowOffsetH;

	if (highlightSample >= 0 || !display) {
		// The highlight sample says which characters are highlighted, and its karaoke and links
		// replace the ones of the text
		TextSample highlight;
		TextDescription highlightDescription;
		if (!loadSample(sample, highlight, highlightDescription, hyper))
			return kInternalQuickTimeError;

		_sample.highlightStart = highlight.highlightStart;
		_sample.highlightEnd = highlight.highlightEnd;
		_sample.hasHighlightColor = highlight.hasHighlightColor;
		_sample.highlightColor = highlight.highlightColor;
		_sample.shadowOffsetV = highlight.shadowOffsetV;
		_sample.shadowOffsetH = highlight.shadowOffsetH;
		_sample.shadowTranslucency = highlight.shadowTranslucency;
		_sample.karaoke = highlight.karaoke;
		_sample.hasKaraoke = highlight.hasKaraoke;
		if (highlight.hasKaraoke) {
			_state.karaokeCount = highlight.karaoke.size();
			_state.karaokeIndex = -2;
			_karaokeNext = 0;
		}

		if (hyper) {
			// The links of the highlight sample are the ones that are on show, and they dress the
			// text
			const bool restyle = !_sample.links.empty() || !highlight.links.empty();
			_sample.hyperText = highlight.hyperText;
			_sample.links = highlight.links;
			_state.linkCount = _sample.links.size();
			if (restyle) {
				Common::Rect box;
				buildStyles(_sample, _description, _styles, _fontNames);
				lay(_sample, _description, _styles, _fontNames, _layout, box);
			}

			if (host().version() >= kVersion5_02)
				loadLinkBehaviors();
		}

		_state.highlightStart = _sample.highlightStart;
		_state.highlightEnd = _sample.highlightEnd;
		_state.hasHighlightColor = _sample.hasHighlightColor;
		_state.highlightColor = _sample.highlightColor;
		_state.shadowVertical = _sample.shadowOffsetV;
		_state.shadowHorizontal = _sample.shadowOffsetH;
	}

	_state.shadowTranslucency = _sample.shadowTranslucency;
	return kNoErr;
}

bool TextMediaHandler::updateKaraoke(TimeValue mediaTime) {
	if (!_sample.hasKaraoke || _sample.karaoke.empty())
		return false;

	// The highlight that a sample came with stays at the very start of the media (4.1.2)
	if (host().version() >= kVersion4_12 && mediaTime == 0)
		return false;

	const int step = karaokeStepAt(_sample.karaoke, mediaTime - _state.sampleTime);
	_karaokeNext = step;
	if (step == _state.karaokeIndex)
		return false;

	// After the last step there is nothing to highlight
	const bool inside = step < (int)_sample.karaoke.size();
	_state.highlightStart = inside ? _sample.karaoke[step].startChar : 0;
	_state.highlightEnd = inside ? _sample.karaoke[step].endChar : 0;
	_state.karaokeIndex = step;
	return true;
}

// Lay out the text of the sample again: after the text, its styles, its box or its links changed
void TextMediaHandler::relayout() {
	buildStyles(_sample, _description, _styles, _fontNames);
	Common::Rect box;
	lay(_sample, _description, _styles, _fontNames, _layout, box);
	_state.textBounds = box;
	_state.textHeight = _layout.height();
	_state.textWidth = _description.scrollsSideways() ? _layout.widestLine() + kSidewaysMargin : box.width();
	_state.linkCount = _sample.links.size();
}

int32 TextMediaHandler::scrollOffsetAt(TimeValue mediaTime) const {
	const Common::Rect visible = intersect(_state.textBounds, trackRect());
	if (isEmptyRect(visible))
		return 0;

	TextScrollInput input;
	input.displayFlags = _state.displayFlags;
	input.sideways = _state.scrollsSideways;
	input.reverse = _state.reverse;
	input.continuous = _state.continuous;
	input.justification = _state.justification;
	input.elapsed = mediaTime - _state.sampleTime;
	input.sampleDuration = _state.sampleDuration;
	input.delay = _state.scrollDelay;
	input.visibleExtent = _state.scrollsSideways ? visible.width() : visible.height();
	input.textExtent = _state.scrollsSideways ? _state.textWidth : _state.textHeight;
	return textScrollOffset(input);
}

void TextMediaHandler::ensureImage() {
	if (_image && _image->bounds().width() == _width && _image->bounds().height() == _height)
		return;

	releaseImage();
	Compositor &compositor = host().compositor();
	// the fonts do not draw into pixels of three bytes: the text is made in 32 bits and converted when it is drawn
	Graphics::PixelFormat format = compositor.display().frameFormat();
	if (format.bytesPerPixel == 3)
		format = Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);

	_image = compositor.newLayer(Common::Rect(_width, _height), format);
	if (compositor.display().isIndexed())
		_image->setPalette(compositor.palette(), 256, 0);
}

void TextMediaHandler::releaseImage() {
	if (_image && isInitialized())
		host().compositor().releaseLayer(_image);

	_image = nullptr;
}

// The samples before the one on show that are still on their way out of the box, from the nearest
// to the farthest
void TextMediaHandler::loadHistory(TimeValue mediaTime) {
	_history.clear();
	_state.historyCount = 0;
	if (!_state.continuous || (!_state.scrollsVertically && !_state.scrollsSideways))
		return;

	const Common::Rect visible = intersect(_state.textBounds, trackRect());
	const int32 offset = _state.scrollsVertically ? (int16)_state.scrollVertical : (int16)_state.scrollHorizontal;
	int32 remaining;
	if (_state.reverse)
		remaining = (_state.scrollsVertically ? visible.height() - _state.textHeight : visible.width() - _state.textWidth) - offset;
	else
		remaining = offset;

	TimeValue current = mediaTime;
	const bool hyper = host().version() >= kVersion4_12;
	while (remaining > 0) {
		const TimeValue previous = GenericMediaHandler::nextInterestingTime(kNextTimeSyncSample, current, -0x10000, nullptr);
		if (previous < 0)
			break;

		uint32 sample = 0;
		if (!host().samples().sampleAtTime(previous, sample))
			break;

		Common::SharedPtr<History> entry(new History());
		if (!loadSample((int32)sample, entry->sample, entry->description, hyper))
			break;

		// A text that scrolls out by itself is not drawn again
		if (entry->description.displayFlags & kTextScrollOut)
			break;

		buildStyles(entry->sample, entry->description, entry->styles, entry->names);
		Common::Rect box;
		lay(entry->sample, entry->description, entry->styles, entry->names, entry->layout, box);
		entry->extent = _state.scrollsVertically ? entry->layout.height() : entry->layout.widestLine() + kSidewaysMargin;
		remaining -= entry->extent;
		_history.push_back(entry);
		current = previous;
	}

	_state.historyCount = _history.size();
}

void TextMediaHandler::paintSample(const TextPixels &pixels, const TextLayout &layout, const TextSample &sample, const TextDescription &description,
		const Common::Rect &box, int originX, int originY, bool primary) {
	Graphics::ManagedSurface &surface = _image->surface();

	TextPaint paint;
	paint.image = &surface;
	paint.pixels = &pixels;
	paint.clip = intersect(box, trackRect());
	paint.originX = originX;
	paint.originY = originY;

	if (_keyed)
		paint.mask = &_mask;

	if (isEmptyRect(paint.clip) || (description.displayFlags & kTextDontDisplay))
		return;

	int32 highlightStart = primary ? _state.highlightStart : -1;
	int32 highlightEnd = primary ? _state.highlightEnd : -1;
	TextColor highlightColor = _state.hasHighlightColor ? _state.highlightColor : _defaultHighlight;
	bool highlighted;
	if (primary && (description.displayFlags & kTextColorHighlight)) {
		// The highlight changes the colour of the characters and leaves nothing under them
		int32 rangeStart = 0;
		int32 rangeEnd = 0;
		TextColor rangeColor;
		if (colorHighlightRange((description.displayFlags & kTextContinuousKaraoke) != 0, rangeStart, rangeEnd, rangeColor)) {
			paint.colorRange = true;
			paint.colorStart = (uint32)rangeStart;
			paint.colorEnd = (uint32)rangeEnd;
			paint.rangeColor = rangeColor;
		}

		highlighted = false;
	} else {
		if (primary)
			highlightRange(highlightStart, highlightEnd, highlightColor);

		if (description.displayFlags & kTextContinuousKaraoke)
			highlightStart = 0;

		highlighted = primary && highlightStart != -1 && highlightEnd != highlightStart;
	}

	const bool inverse = (description.displayFlags & kTextInverseHighlight) != 0;
	if (highlighted && !inverse)
		layout.paintRange(paint, highlightStart, highlightEnd, highlightColor, false);

	// A shadow is the text again, a few pixels away, in grey
	if (description.displayFlags & kTextDropShadow) {
		TextPaint shadow = paint;
		shadow.originX = originX + _state.shadowHorizontal;
		shadow.originY = originY + _state.shadowVertical;
		shadow.overrideColor = true;
		const uint16 grey = (uint16)(0xFFFF - ((uint16)MIN<int16>(sample.shadowTranslucency, 256) << 8));
		shadow.color = TextColor(grey, grey, grey);
		layout.paint(shadow);
	}

	layout.paint(paint);

	if (highlighted && inverse)
		layout.paintRange(paint, highlightStart, highlightEnd, highlightColor, true);
}

void TextMediaHandler::render(const TextPixels &pixels, int32 offsetVertical, int32 offsetHorizontal) {
	Graphics::ManagedSurface &surface = _image->surface();
	QuickTimeModern::fillRect(TransferTarget(*surface.surfacePtr()), Common::Rect(surface.w, surface.h), pixels.pixel(_state.background));
	if (_keyed) {
		if (_mask.w != surface.w || _mask.h != surface.h)
			_mask.create(surface.w, surface.h, Graphics::PixelFormat::createFormatCLUT8());

		_mask.clear(0);
	}

	// A sample that carries its text as a picture shows the picture alone, with its highlight
	if (_hasOpaqueImage) {
		drawPicture(pixels);
		return;
	}

	const Common::Rect box = _state.textBounds;
	const int originX = box.left + offsetHorizontal;
	const int originY = box.top + offsetVertical;
	paintSample(pixels, _layout, _sample, _description, box, originX, originY, true);

	for (uint i = 0; i < _history.size(); i++) {
		const History &history = *_history[i];
		int accumulated = 0;
		for (uint j = 0; j <= i; j++)
			accumulated += _history[j]->extent;

		const int distance = _state.reverse ? -accumulated : accumulated;
		const int x = _state.scrollsSideways ? box.left + offsetHorizontal - distance : box.left;
		const int y = _state.scrollsVertically ? box.top + offsetVertical - distance : box.top;
		paintSample(pixels, history.layout, history.sample, history.description, box, x, y, false);
	}

	if (host().version() >= kVersion5_02 && _keyFocus)
		drawEditor(pixels, originX, originY);
}

bool TextMediaHandler::draw(TimeValue mediaTime, Layer *target) {
	if (_width <= 0 || _height <= 0 || (int64)_width * _height > kMaxImagePixels)
		return false;

	ensureImage();
	Compositor &compositor = host().compositor();
	const bool indexed = compositor.display().isIndexed();
	const TextPixels pixels(_image->surface().format, indexed ? _image->palette() : nullptr, indexed ? compositor.display().paletteSize() : 0,
		host().version());

	int32 offsetVertical = 0;
	int32 offsetHorizontal = 0;
	if (_state.scrollsVertically || _state.scrollsSideways) {
		const int16 offset = (int16)scrollOffsetAt(mediaTime);
		if (_state.scrollsVertically)
			offsetVertical = offset;
		else
			offsetHorizontal = offset;

		_state.scrollVertical = (uint16)offsetVertical;
		_state.scrollHorizontal = (uint16)offsetHorizontal;
		loadHistory(mediaTime);
	} else {
		_state.scrollVertical = 0;
		_state.scrollHorizontal = 0;
		_history.clear();
		_state.historyCount = 0;
	}

	render(pixels, offsetVertical, offsetHorizontal);

	const bool ownLayer = target && target != compositor.composite();
	const Common::Rect image(_width, _height);
	Common::Rect source = image;
	if (shrinksToBox(_state.displayFlags))
		source = intersect(_state.textBounds, image);

	if (indexed)
		_image->setPalette(compositor.palette(), 256, 0);

	GraphicsMode mode = host().graphicsMode();
	if (_keyed || ownLayer)
		mode = GraphicsMode();

	// Text that is keyed leaves out what its characters do not cover. So does a track whose
	// graphics mode is to leave out a colour: the pixels of the background are the colour that it
	// names, and the picture is drawn without the mode, through a mask that tells which pixels are
	// left out.
	Matte key;
	bool masked = _keyed;
	if (_keyed) {
		key.bounds = image;
		key.alpha.resize(_width * _height);
		for (int y = 0; y < _height; y++)
			memcpy(&key.alpha[y * _width], _mask.getBasePtr(0, y), _width);
	} else if ((mode.mode & ~(uint32)kModeDitherCopy) == kModeTransparent) {
		const uint32 keyPixel = pixels.pixel(TextColor(mode.opColor[0], mode.opColor[1], mode.opColor[2]));
		key.bounds = image;
		key.alpha.resize(_width * _height);
		const Graphics::ManagedSurface &picture = _image->surface();
		for (int y = 0; y < _height; y++) {
			for (int x = 0; x < _width; x++) {
				const void *where = picture.getBasePtr(x, y);
				uint32 pixel;
				if (picture.format.bytesPerPixel == 1)
					pixel = *(const byte *)where;
				else if (picture.format.bytesPerPixel == 2)
					pixel = *(const uint16 *)where;
				else
					pixel = *(const uint32 *)where;

				key.alpha[y * _width + x] = pixel == keyPixel ? 0 : 255;
			}
		}

		mode.mode = kModeSrcCopy;
		masked = true;
	}

	if (!isEmptyRect(source))
		compositor.draw(*_image, source, drawMatrix(), ownLayer ? nullptr : host().displayClip(), masked ? &key : nullptr, mode, target);

	return true;
}

ComponentResult TextMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;
	const bool hasEvents = host().version() >= kVersion5_02;

	// 5.02 can be asked to bring the events up to date and to draw nothing
	bool reachedEnd = true;
	ComponentResult error = kNoErr;
	if (!hasEvents || !(flags & kTaskNoDraw))
		error = idleDraw(mediaTime, flags, target, result, reachedEnd);

	if (reachedEnd && hasEvents)
		idleEvents(result);

	return error;
}

// The drawing part of a task. reachedEnd says whether the events that the text has to make come after it: a task
// that leaves early (a time before the media, a task that only reports, an error) does not make them.
ComponentResult TextMediaHandler::idleDraw(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result, bool &reachedEnd) {
	bool redraw = (flags & kTaskForce) != 0 || _redrawRequested;

	// A movie that stands only draws what it was told to draw again. The editor of a text that takes keys goes on, and
	// says that a frame is due
	const bool edits = host().version() >= kVersion5_02 && _hasActions && (_editState & 1);
	if (!redraw && rate() == 0) {
		if (edits) {
			idleEditor();
			result |= kResultDue;
		}

		return kNoErr;
	}

	if (mediaTime < 0) {
		reachedEnd = false;
		return kNoErr;
	}

	if (flags & kTaskReportOnly) {
		result |= kResultDue;
		reachedEnd = false;
		return kNoErr;
	}

	const int32 sample = sampleAt(mediaTime);
	if (sample < 0)
		return kNoErr;

	if (_state.scrollsVertically || _state.scrollsSideways)
		redraw = true;

	bool sampleChanged = false;
	const bool newSample = _state.sampleNumber != sample;
	if (_forceUpdate || newSample) {
		redraw = true;
		if (host().version() >= kVersion5_02 && !newSample && _geometryChanged) {
			// The text is where the matrix puts it now: the text itself, with what the actions did to it, stays
			_state.trackBounds = trackRect();
			relayout();
		} else {
			const ComponentResult error = prepare(mediaTime, sample);
			if (error != kNoErr) {
				reachedEnd = false;
				return error;
			}

			// A text that has actions for the frame, or links that have behaviors, is told that a new sample is on show
			if (host().version() >= kVersion5_02 && newSample && (!_sample.frameLoadedActions.empty() || _hasLinkBehaviors))
				queueEvent(kWiredEventFrame);

			sampleChanged = true;
		}
	}

	_geometryChanged = false;

	if (updateKaraoke(mediaTime))
		redraw = true;

	if (sampleChanged || redraw) {
		if (_hasSample && draw(mediaTime, target))
			result |= kResultDrew;

		_forceUpdate = false;
		_redrawRequested = false;
	}

	// The editor of a text that takes keys has its turn after the drawing, and wants the next task
	if (_hasActions && (_editState & 1) && host().version() >= kVersion5_02) {
		idleEditor();
		setCapabilities(kHandlerWantsTime, kHandlerWantsTime);
	}

	return kNoErr;
}

int TextMediaHandler::linkAt(const Common::Point &point) const {
	// The point is in the track; the text is where the scroll has put it
	const Common::Point local(point.x - (_state.textBounds.left + (int16)_state.scrollHorizontal),
			point.y - (_state.textBounds.top + (int16)_state.scrollVertical));
	for (uint i = 0; i < _sample.links.size(); i++) {
		Common::Array<Common::Rect> rects;
		linkRects(i, rects);
		for (uint r = 0; r < rects.size(); r++) {
			if (rects[r].contains(local))
				return (int)i + 1;
		}
	}

	return 0;
}

void TextMediaHandler::linkRects(uint index, Common::Array<Common::Rect> &rects) const {
	rects.clear();
	if (index >= _sample.links.size())
		return;

	_layout.rangeRects(_sample.links[index].start, _sample.links[index].end, rects);
}

MediaHandler *TextHandlerComponent::createHandler() {
	return new TextMediaHandler(_fonts);
}

TextHandlerComponent::TextHandlerComponent() : _fonts(&_defaultFonts) {
}

MediaHandlerComponent *createTextHandlerComponent(const MediaServices &services) {
	return new TextHandlerComponent();
}

} // End of namespace QuickTimeModern
