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

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/text_layout.h"
#include "video/quicktime/modern/text_properties.h"
#include "video/quicktime/modern/text_sample.h"
#include "video/quicktime/modern/text_scroll.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

static const QuickTime::OSType kTextMediaType = MKTAG('t', 'e', 'x', 't');

/**
 * The object of the whole text in the events of wired actions (5.02): the links of a text
 * are its objects from 1, and the text as a whole is this one.
 */
static const int32 kTextWholeTrackObject = -1;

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

	/**
	 * Change a property of the text on show, as the actions of a text track do. The text is the
	 * one of the sample with the changes, until another sample comes. The release 4.1.2 knows
	 * the first fourteen properties, 5.02 twenty one.
	 *
	 * @param mediaTime  The time of the sample that the change is for, in the time scale of the media.
	 */
	QuickTime::ComponentResult setTextProperty(QuickTime::TimeValue mediaTime, int32 property, const TextPropertyData &data);

	/** Read a property (5.02 only). */
	QuickTime::ComponentResult getTextProperty(int32 property, TextPropertyData &data) const;

	/**
	 * Look for a text in the samples of the track, from a time (the search is the one of the text
	 * handler of the original: it walks the samples that start a text, in the movie time of the track).
	 *
	 * @param flags        The flags of the search: 1 look at the start time first, 2 the case counts,
	 *                     4 backwards, 8 wrap around, 0x10 from the offset that foundOffset holds.
	 * @param foundTime    Receives the time of the sample, -1 when the text is not found.
	 * @param foundOffset  Receives the offset of the text in the sample, -1 when it is not found.
	 */
	QuickTime::ComponentResult findText(const Common::Array<byte> &text, int32 flags, QuickTime::TimeValue startTime, QuickTime::TimeValue &foundTime,
		int32 &foundOffset);

	/**
	 * Highlight some characters of the sample that is on show at a movie time, in a colour or in
	 * the colour of the sample.
	 */
	QuickTime::ComponentResult hiliteTextSample(QuickTime::TimeValue sampleTime, int16 start, int16 end, const TextColor *color);

	// The wired actions of the text: the events of the links and of the text as a whole
	bool hitTestTarget(const Common::Point &where, uint32 flags, int32 &objectId) override;
	bool hitTestObject(int32 objectId, const Common::Point &where, uint32 flags) override;
	QuickTime::ComponentResult actionsForEvent(const WiredEvent &event, int32 objectId, WiredActionList &list, bool &notHandled) override;

	// The focus of the keyboard (5.02): the whole text is the one object that can have it, when it takes keys
	QuickTime::ComponentResult keyFocusAccepted(int32 objectId, byte &accepted) override;
	QuickTime::ComponentResult setKeyFocus(int32 objectId, bool focused) override;
	QuickTime::ComponentResult navigateKeyFocus(bool backwards, int32 &objectId) override;
	void setWiredSink(WiredEventSink *sink) override;
	QuickTime::ComponentResult doIdleActions() override;

	/** The number of ticks between two idle events of the text, -1 for none (5.02). */
	int32 idleFrequency() const { return _idleFrequency; }

	/**
	 * Change the number of ticks between two idle events of the text, keeping the start of the
	 * period that is going on.
	 *
	 * @param now  The ticks of the clock, 60 in a second.
	 */
	void setIdleFrequency(uint32 frequency, uint32 now);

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
	bool _hasOpaqueImage;                   // The sample carries its text as a picture: the picture is drawn and the text is not.
	QuickTime::SampleDescription _pictureDescription;   // The description of that picture.
	int32 _karaokeNext;
	TextColor _defaultHighlight;
	Layer *_image;                          // The picture of the track before it is put into the movie.
	Graphics::ManagedSurface _mask;         // Where a keyed text shows: 255 for the pixels that the characters cover.

	// What the actions of a text track change and read. The text that is edited is the one of the sample (its bytes, its runs
	// of style, its box and its links), which the next sample replaces.
	int32 _selectionStart;                  // In bytes of the text of the sample.
	int32 _selectionEnd;
	uint16 _editState;                      // Bit 0: the text takes keys and clicks; bit 1: the text may be changed (5.02).
	bool _hasActions;                       // The track property that says that the text has actions (5.02).
	bool _keyEntryEnabled;                  // It has actions and takes keys.
	bool _keyFocus;                         // The editor of the text is active (5.02): the keyboard is on it, and it shows a caret or its selection.
	bool _caretVisible;                     // The caret is in the phase of its blink that shows it.
	uint32 _caretTime;                      // The tick of the last change of the caret.
	bool _geometryChanged;                  // The matrix changed (5.02): the next task places the text again and does not read it again.
	int32 _idleFrequency;                   // The ticks between two idle events, -1 for none.
	uint32 _nextIdleTime;                   // The tick of the next idle event, 0 for none scheduled.
	bool _inIdleEvent;
	bool _redrawRequested;                  // The text was changed: it is laid out and drawn again at the next task.

	// The settings that stay when the sample changes
	bool _hasOverrides;                     // A highlight or the display flags were set by a property.
	uint32 _overrideFlags;
	int32 _overrideHiliteStart;
	int32 _overrideHiliteEnd;
	TextColor _overrideHiliteColor;
	int32 _hiliteSample;                    // The sample that the highlight of hiliteTextSample() is for, -1 for none.
	int32 _hiliteStart;
	int32 _hiliteEnd;
	bool _hasHiliteColor;
	TextColor _hiliteColor;
	bool _hiliteSeed;                       // The highlight was drawn: it goes when the sample changes.

	// The behaviors of the links (5.02)
	bool _hasLinkBehaviors;
	int32 _linkBehaviorFlags;
	int32 _clickedLink;                     // The link of the last click, 0 after its end.
	int32 _activeLink;                      // The link whose behavior is on.
	int32 _activeBehaviorLink;              // The link whose behavior atom is the active one, 0 for none.
	bool _linkMouseInside;
	bool _linkMouseDown;
	QuickTime::AtomContainer _linkBehaviorActions;

	WiredEventSink *_wiredSink;             // Where the events go, 0 for nowhere; not owned.
	Common::Array<WiredEvent> _pendingEvents;
	Common::Array<Common::SharedPtr<QuickTime::AtomContainer> > _eventLists;   // The lists that actionsForEvent made, the last ones.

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
	void relayout();

	// The text being edited
	int32 textSize() const { return (int32)_sample.text.size(); }
	void setSelection(int32 start, int32 end);
	void deleteSelection();
	void insertBytes(const byte *data, uint32 size);
	void ensureStyles();
	TextStyle styleAtSelection() const;
	void splitStyles(int32 offset);
	void applyStyle(int mode, const TextStyle &style);
	void textChanged();
	QuickTime::ComponentResult setRelativeScroll(const TextPropertyData &data, bool &moved);
	QuickTime::ComponentResult setHyperTextStyle(int32 property, const TextPropertyData &data);
	QuickTime::ComponentResult getHyperTextStyle(int32 property, TextPropertyData &data) const;
	QuickTime::ComponentResult getActiveLinkText(TextPropertyData &data) const;
	bool typeKey(int16 key);
	void clickAt(const Common::Point &where);
	bool highlightRange(int32 &start, int32 &end, TextColor &color);
	bool colorHighlightRange(bool continuous, int32 &start, int32 &end, TextColor &color);
	void chooseDefaultFont(const TextSample &sample, const TextDescription &description, TextStyle &style, Common::Array<TextSample::FontName> &names) const;

	// The links and their events
	bool loadHyperText(QuickTime::AtomContainer &container) const;
	bool trackPoint(const Common::Point &where, Common::Point &local) const;
	int linkAtTrackPoint(const Common::Point &point) const;
	uint32 eventTicks() const;
	void queueEvent(QuickTime::OSType type);
	QuickTime::ComponentResult actionsForEvent412(const WiredEvent &event, int32 objectId, WiredActionList &list);
	QuickTime::ComponentResult actionsForEvent502(const WiredEvent &event, int32 objectId, WiredActionList &list);
	void keepList(QuickTime::AtomContainer *made, WiredActionList &list);
	QuickTime::ComponentResult copyEventActions(const QuickTime::AtomContainer &source, QuickTime::AtomContainer::Atom atom, WiredActionList &list);
	QuickTime::ComponentResult switchActiveLink(const QuickTime::AtomContainer &hyper, QuickTime::AtomContainer::Atom behaviorList,
		QuickTime::AtomContainer &actions, QuickTime::AtomContainer::Atom eventAtom, QuickTime::AtomContainer::Atom behaviorAtom);
	Common::Point textPoint(const Common::Point &point) const;
	void loadLinkBehaviors();
	QuickTime::ComponentResult addLinkBehaviorActions(const QuickTime::AtomContainer &hyper, int32 linkNumber, QuickTime::AtomContainer &actions,
		QuickTime::AtomContainer::Atom eventAtom, const WiredEvent &event);
	QuickTime::ComponentResult addLinkStyleActions(QuickTime::AtomContainer &actions, QuickTime::AtomContainer::Atom parent,
		const QuickTime::AtomContainer &hyper, QuickTime::AtomContainer::Atom behaviorList, int32 linkNumber, int32 styleIndex);
	QuickTime::ComponentResult idleDraw(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result, bool &reachedEnd);
	void idleEvents(uint32 &result);
	void loadTrackProperties();
	int32 scrollOffsetAt(QuickTime::TimeValue mediaTime) const;
	void loadHistory(QuickTime::TimeValue mediaTime);
	bool draw(QuickTime::TimeValue mediaTime, Layer *target);
	void render(const TextPixels &pixels, int32 offsetVertical, int32 offsetHorizontal);
	void paintSample(const TextPixels &pixels, const TextLayout &layout, const TextSample &sample, const TextDescription &description, const Common::Rect &box,
		int originX, int originY, bool primary);
	void ensureImage();
	void releaseImage();

	// The text as a picture, and the editor (5.02)
	bool preparePicture(const TextDescription &description);
	void drawPicture(const TextPixels &pixels);
	void drawPictureHighlight(const TextPixels &pixels);
	void drawEditor(const TextPixels &pixels, int originX, int originY);
	void showCaret();
	void activateEditor(bool active);
	void idleEditor();
	int editorLineEnd(uint line) const;
	void highlightEditorLine(Common::Array<Common::Rect> &rects, uint line, int rangeStart, int rangeEnd, int originX, int originY,
		const Common::Rect &view) const;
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
