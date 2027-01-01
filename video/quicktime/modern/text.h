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

#ifndef VIDEO_QUICKTIME_MODERN_TEXT_H
#define VIDEO_QUICKTIME_MODERN_TEXT_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/rect.h"

#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/text_layout.h"
#include "video/quicktime/modern/text_sample.h"
#include "video/quicktime/modern/text_scroll.h"

namespace QuickTimeModern {

static const QuickTime::OSType kTextMediaType = MKTAG('t', 'e', 'x', 't');

/**
 * What the text handler knows about the text on show, for hosts and tests to
 * read.
 *
 * Everything here is a function of the time and of the sample: which sample is
 * on show, where its scroll is, which characters are highlighted. The numbers of
 * a scroll and of the sizes of the text are in pixels of the track; they depend
 * on the fonts of the host as the sizes of the text do.
 */
struct TextState {
	int32 sampleNumber;                   // The sample on show, counted from 0; -1 before the first task.
	QuickTime::TimeValue sampleTime;      // Where the text on show starts in the media: the sample, or the one that a highlight sample goes with.
	QuickTime::TimeValue sampleDuration;  // Up to the next sample that starts a text; -1 when the text does not scroll.
	QuickTime::TimeValue scrollDelay;
	uint32 displayFlags;                  // Of the description of the sample.
	bool scrollsVertically;
	bool scrollsSideways;
	bool reverse;
	bool continuous;
	int32 scrollVertical;                 // The offset of the text from the top of the box, as the last drawing had it.
	int32 scrollHorizontal;               // The offset from the left of the box.
	int32 textHeight;                     // The height of the lines.
	int32 textWidth;                      // The width of the widest line (the width of the box for a text that does not scroll sideways).
	int32 highlightStart;                 // The highlighted characters of the sample or of the karaoke step; -1 for none.
	int32 highlightEnd;
	bool hasHighlightColor;
	TextColor highlightColor;
	int32 karaokeCount;                   // The steps of the karaoke of the sample.
	int32 karaokeIndex;                   // The step at the time of the last task; -2 until one was looked at.
	int16 justification;
	TextColor background;
	Common::Rect trackBounds;             // The area of the track that the text fills, from the origin of the track.
	Common::Rect textBounds;              // The box of the text in the track.
	int16 shadowVertical;
	int16 shadowHorizontal;
	int16 shadowTranslucency;
	uint historyCount;                    // The samples before the one on show that are still scrolling out.
	uint linkCount;

	TextState();
};

/**
 * The text media handler, {'mhlr', 'text', 'appl'}: shows the text of a text
 * track.
 *
 * A sample of a text track is a text with the atoms that dress it: runs of
 * style, a box, a colour of highlight, a delay, the steps of a karaoke and in
 * 4.1.2 and later the links of a hypertext. Its description tells the colour of
 * the background, the justification and the display flags. The handler fills
 * the track with the colour of the background, writes the text in the box and
 * puts a highlight under the characters that the sample or the karaoke names.
 * Keyed text leaves the background out, a drop shadow adds a grey copy of the
 * text, and text that does not scroll is as it was at its time wherever the
 * movie is put to.
 *
 * What is exact is what depends on the time and the sample: which sample shows,
 * when a scroll is where, which characters are highlighted and when it changes,
 * the area and the colour of the fill, and whether the pictures of the track
 * hide what is below. The line breaks, the places of the characters and the
 * shapes of the glyphs are those of the fonts of ScummVM.
 *
 * A sample that is not a sync sample is a highlight sample: it holds only a
 * highlight (and maybe a karaoke) for the text of the sample before it that is.
 */
/** The kinds of input that only a text track of QuickTime 5 has. */
enum TextInputKind {
	kTextInputSource = 32,  // Sixteen bytes.
	kTextInputValue = 33    // A 16 bit number.
};

class TextMediaHandler : public GenericMediaHandler {
public:
	/**
	 * @param fonts  The source of the fonts; it must outlive the handler.
	 */
	explicit TextMediaHandler(const TextFontSource *fonts);
	~TextMediaHandler() override;

	QuickTime::OSType mediaType() const override { return kTextMediaType; }
	QuickTime::ComponentResult setInputData(int32 inputIndex, const byte *data, uint32 size) override;
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	void displayStateChanged(bool matrix, bool clip) override;
	void graphicsModeChanged() override;
	void trackEdited() override;
	void setPlayHints(uint32 hints, uint32 mask) override;
	void getTrackOpaque(bool &opaque, bool &usesComposite) const override;
	bool hasCharacteristic(QuickTime::OSType characteristic) const override;

	const TextState &state() const { return _state; }

	/**
	 * The sixteen bytes that a modifier gave a text track of QuickTime 5 as
	 * its first extra kind of input; 0 until it does.
	 */
	const byte *extraSource() const { return _hasExtraSource ? _extraSource : nullptr; }

	/** The number that a modifier gave as the second extra kind of input. */
	int16 extraValue() const { return _extraValue; }

	/**
	 * The link at a point of the track, the number of the link counted from 1,
	 * 0 for none.
	 */
	int linkAt(const Common::Point &point) const;

	const Common::Array<TextLink> &links() const { return _sample.links; }

	/**
	 * The area that a link covers, in the track, one rectangle for each line it
	 * touches.
	 */
	void linkRects(uint index, Common::Array<Common::Rect> &rects) const;

	Common::U32String text() const { return _sample.textUnicode(); }

	const TextLayout &layout() const { return _layout; }

	/** The colour that a highlight has when the sample gives none. */
	void setDefaultHighlightColor(const TextColor &color) { _defaultHighlight = color; }

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	const TextFontSource *_fonts;
	TextState _state;
	TextDescription _description;
	TextSample _sample;
	TextLayout _layout;
	Common::Array<TextStyle> _styles;       // The runs of style that the layout uses: the sample's or the default one, with the styles of the links.
	Common::Array<TextSample::FontName> _fontNames;
	MediaInit _media;
	int32 _width;                           // The size of the track in pixels.
	int32 _height;
	bool _forceUpdate;
	bool _hasExtraSource;                   // A modifier gave the sixteen bytes of _extraSource.
	byte _extraSource[16];
	int16 _extraValue;
	bool _hasSample;                        // A sample was read and laid out.
	bool _keyed;
	bool _hasOpaqueImage;
	int32 _karaokeNext;
	TextColor _defaultHighlight;
	Layer *_image;                          // The picture of the track before it is put into the movie.
	Graphics::ManagedSurface _mask;         // Where a keyed text shows: 255 for the pixels that the characters cover.

	/** The fields of the layout of the sample before it scrolled in. */
	struct History {
		TextSample sample;
		TextDescription description;
		TextLayout layout;
		Common::Array<TextStyle> styles;
		Common::Array<TextSample::FontName> names;
		int32 extent;
	};
	Common::Array<Common::SharedPtr<History> > _history;

	QuickTime::ComponentResult prepare(QuickTime::TimeValue mediaTime, int32 sample);
	bool loadSample(int32 sample, TextSample &parsed, TextDescription &description, bool withHyper);
	uint32 displayFlagsNow() const;
	void buildStyles(const TextSample &sample, const TextDescription &description, Common::Array<TextStyle> &styles,
			Common::Array<TextSample::FontName> &names) const;
	void applyLinkStyles(const TextSample &sample, Common::Array<TextStyle> &styles) const;
	void lay(const TextSample &sample, const TextDescription &description, const Common::Array<TextStyle> &styles,
		const Common::Array<TextSample::FontName> &names, TextLayout &layout, Common::Rect &box) const;
	Common::Rect textBoxOf(const TextSample &sample, const TextDescription &description) const;
	bool updateKaraoke(QuickTime::TimeValue mediaTime);
	int32 scrollOffsetAt(QuickTime::TimeValue mediaTime) const;
	void loadHistory(QuickTime::TimeValue mediaTime);
	bool draw(QuickTime::TimeValue mediaTime, Layer *target);
	void render(const TextPixels &pixels, int32 offsetVertical, int32 offsetHorizontal);
	void paintSample(const TextPixels &pixels, const TextLayout &layout, const TextSample &sample, const TextDescription &description, const Common::Rect &box,
		int originX, int originY, bool primary);
	void ensureImage();
	void releaseImage();
	Common::Rect trackRect() const { return Common::Rect(0, 0, _width, _height); }
};

/**
 * The component of the text handler.
 *
 * It makes the handlers of the movies and gives them the fonts of its source.
 */
class TextHandlerComponent : public MediaHandlerComponent {
public:
	TextHandlerComponent();

	MediaHandler *createHandler() override;

	/**
	 * Use the fonts of another source for the handlers that are made from now
	 * on; 0 goes back to the fonts that ScummVM has.
	 */
	void setFontSource(const TextFontSource *source) { _fonts = source ? source : &_defaultFonts; }

private:
	DefaultTextFontSource _defaultFonts;
	const TextFontSource *_fonts;
};

/**
 * The component of the text handler for a release.
 *
 * @return the component; the caller registers it
 */
MediaHandlerComponent *createTextHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
