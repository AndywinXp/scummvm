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

#ifndef ZEROCOMICO_E3D_MATERIAL_H
#define ZEROCOMICO_E3D_MATERIAL_H

#include "common/scummsys.h"

#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/scene.h"
#include "zerocomico/e3d/tokenizer.h"

namespace Common {
class SeekableReadStream;
}

namespace Video {
class FlicDecoder;
}

namespace ZeroComico {
namespace E3d {

class Camera;
class FlcPlayer;
class Font;
class FontContext;
class Material;
class Mesh;
class Pixmap;
class PixelFormatEntry;
class PixelFormatList;
class Property;
class RenderInterface;
class RenderInterfaceBase;
class RenderMaterial;
class RenderTexture;
class SubTextures;
class Texture;

typedef bool (*PixmapBlitFn)(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
typedef int (*MaterialDrawFn)(Mesh *mesh, Material *material, int first, int count);
typedef void (*TextureEffectFn)(Texture *texture, int argument);

enum MaterialRenderState {
	kMaterialStateWrapU = 5,
	kMaterialStateWrapV = 6
};

class PixelFormat {
public:
	uint16 _flags = 0;
	uint8 _bitsPerPixel = 0;
	uint8 _bytesPerPixel = 0;
	int _bitCount[4] = {};
	uint32 _mask[4] = {};
	int _shift[4] = {};
	float *_palette = nullptr;

	uint8 *packColor(uint8 *destination, float *color);
	void unpackColor(float *color, uint8 *source);
	void init(int16 formatFlags, char bits, char bytes, int redBits, int greenBits, int blueBits, int alphaBits, int redMask, int greenMask, int blueMask, int alphaMask, int redShift, int greenShift, int blueShift, int alphaShift, float *paletteData);
	void freePalette();
	int nearestPaletteIndex(float *color, float limit);
	bool sameFormat(const PixelFormat *other) const;
	bool isArgb32() const;

	static int initDefaultFormats(E3dApi *api);
};

class BlitTables {
public:
	void *_channelTable[4] = {};
	const PixmapBlitFn *_blitFunction = nullptr;

	void init(PixelFormatList *list, PixelFormat *source, PixelFormat *destination);
};

class PixelFormatEntry {
public:
	int _index = 0;
	char _name[32] = {};
	PixelFormat _format;
	BlitTables _blitTables[8];
	const PixmapBlitFn *_defaultBlitTable = nullptr;

	PixelFormatEntry *init(PixelFormatList *list, const PixelFormat *entryFormat, const char *formatName);
};

class TexelConversion {
public:
	PixelFormat _format;
	uint32 _redTable[256] = {};
	uint32 _greenTable[256] = {};
	uint32 _blueTable[256] = {};
	uint32 _alphaTable[256] = {};

	void stretchToWord(void *source, int sourceWidth, int sourceHeight, int sourcePitch, uint16 *destination, int destinationPitch, int destinationWidth, int destinationHeight);
	void copyToDword(void *source, int sourcePitch, void *destination, int destinationPitch, int width, int height);
	void stretchToDword(void *source, int sourceWidth, int sourceHeight, int sourcePitch, int *destination, int destinationPitch, int destinationWidth, int destinationHeight);
};

class PixelFormatList {
public:
	ListNode *_entryHead;
	ListNode *_entryTail;
	int32 _entryCount;
	TexelConversion *_convertFlag;
	bool _colorTablesInitialized;
	uint8 _multiplyTable[65536];

	PixelFormatList();
	~PixelFormatList();

	PixelFormatEntry *find(PixelFormat *format, Pixmap *pixmap);
	void selectBlitTable();
	char initColorTables();
	TexelConversion *setConvertFlag(TexelConversion *conversion);
	char *copyOrStretch(char *source, int sourceWidth, int sourceHeight, int sourcePitch, char *destination, int destinationWidth, int destinationHeight, int destinationPitch, TexelConversion *conversion);
	char *convert(uint8 *source, int sourceWidth, int sourceHeight, PixelFormat *sourceFormat, int sourcePitch, char *destination, int destinationWidth, int destinationHeight, PixelFormat *destinationFormat, int destinationPitch, int bilinear);
};

TexelConversion *createChannelTables(PixelFormat *format);

class ImageLoader {
public:
	static bool probe(E3dApi *api, const char *path, int32 *width, int32 *height, PixelFormat *format);
	static void *loadConverted(E3dApi *api, const char *path, int width, int height, PixelFormat *destinationFormat, void *block, int pitch);
	static bool saveTga(E3dApi *api, const char *path, int width, int height, PixelFormat *format, uint8 *pixels, int pitch, int bits);
};

struct RenderStateCache {
	Material *lastAppliedMaterial;
	int lastFillMode;
	int lastZWriteState;
	int lastZFuncMode;
	int zModeEnabled;
	int zFuncEnabled;
	Texture *currentTextureFrameData;

	RenderStateCache();
};

struct FontGlyph {
	float offsetY = 0.0f;
	float width = 0.0f;
	float height = 0.0f;
};

class FontContext {
public:
	uint32 _flags;
	float _lineStartX;
	float _lineStartY;
	float _x;
	float _y;
	float _scaleX;
	float _scaleY;
	float _interCharMult;
	float _interLineMult;
	float _interSpaceMult;
	Vector4 _limits;
	uint32 _spacesPerTab;
	Font *_font;
	Pixmap *_target;
	void *_userData;
	Color4 _color;
	Color4 _masterColor;

	FontContext();

	bool readProperties(Scene *scene, Tokenizer *tokenizer);
};

class Font : public ObjectNode {
public:
	Pixmap *_pixmap;
	FontGlyph _glyphs[95];
	float _maxGlyphWidth;
	float _maxGlyphHeight;
	float _textWidth;
	float _textHeight;
	FontContext _defaultContext;
	void *_userData;

	Font(E3dApi *owner, const char *fontName);

	static Font *find(E3dApi *owner, const char *fontName);
	static bool add(E3dApi *owner, Font *font);

	bool buildGlyphs(Pixmap *atlas);
	bool load(char *path);
	int32 getUiScale(const FontContext *context) const;
	int drawChar(FontContext *context, int character, char draw);
	int drawText(FontContext *context, char *text, char draw);
	bool readProperties(Scene *scene, Tokenizer *tokenizer);
};

struct PixmapLayer {
	Vector4 rectA;
	Vector4 rectB;
	Pixmap *pixmap;
	int32 padding;
	RenderInterfaceBase *renderInterface;
	int mode;
};

class Pixmap : public ObjectNode {
public:
	uint32 _flags;
	RenderInterfaceBase *_renderInterface;
	Color4 _masterColor;
	Color4 _color;
	Color4 _colorKey;
	PixelFormatEntry *_format;
	uint32 _width;
	uint32 _height;
	uint32 _pitch;
	uint32 _subPixmapCount;
	int _currentSubPixmap;
	FontContext *_fontContext;
	Pixmap *_target;
	uint8 *_buffer;
	void *_userData;
	uint32 _blitMode;
	const PixmapBlitFn *_blitTable;
	float _widthFactor;
	float _heightFactor;
	bool _displayRelative;
	union {
		char pipeline[1024];
		PixmapLayer layer;
	};

	Pixmap(E3dApi *owner);
	Pixmap(E3dApi *owner, char pixmapFlags, PixelFormat *pixelFormat, int pixmapWidth, int pixmapHeight);
	~Pixmap() override;

	virtual bool resizeToDisplay(int displayWidth, int displayHeight, int displayPitch);
	virtual bool run(Scene *scene);
	virtual void *getBuffer(int mode, int subPixmap);
	virtual bool unlock(int mode, int subPixmap);
	virtual int create(PixelFormat *pixelFormat, int pixmapWidth, int pixmapHeight, int pixmapPitch, const float *fillColor, uint8 *data, char pixmapFlags, int frames, int extra);

	int reset(char pixmapFlags);
	uint8 *getPixelAddress(int x, int y, int mode, int subPixmap);
	bool loadImage(char *path, int subPixmap);
	bool loadNumberedImage(char *path, int number, int subPixmap, int extra);
	bool saveImage(char *path);
	uint8 *getRectPointer(float x0, float y0, float x1, float y1, uint8 *data, uint32 *rectWidth, uint32 *rectHeight);
	int blitNaturalSize(Pixmap *source, float x, float y, float w, float h);
	int blitNaturalSizeRect(Pixmap *source, float x, float y, float w, float h, float sourceW, float sourceH);
	void blitStretched(Pixmap *source, float x0, float y0, float x1, float y1, float u0, float v0);
	int blitFitted(Pixmap *source, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1);
	void blit(Pixmap *destination, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1);
	int fillRect(float *fillColor, float x0, float y0, float x1, float y1);
	bool readProperties(Scene *scene, Tokenizer *tokenizer);
	bool setFontContext(Font *font);
	bool setTextState(Font *font, int xBits, int yBits, float scaleX, float scaleY, const float *limits, int wrap, int align);
	bool readBlitMode(Scene *scene, Tokenizer *tokenizer, char *word);
	int convertTo16Bit(Pixmap *destination);

	static bool blitConvert(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitCopy4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitColorKey4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitCopyMaster4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitColorKeyMaster4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitCopy4to2(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitColorKey4to2(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitCopy2to2(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
	static bool blitColorKey2to2(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1);
};

class TexturePixmap : public Pixmap {
public:
	Texture *_texture;
	bool _sharedTextureBuffer;

	TexturePixmap(E3dApi *owner);

	bool run(Scene *scene) override;
	void *getBuffer(int mode, int subPixmap) override;
	bool unlock(int mode, int subPixmap) override;
};

struct SubTextureImage {
	Texture *texture = nullptr;
	Pixmap *pixmap = nullptr;
};

struct SubTextureFrame {
	SubTextureImage *image = nullptr;
	float u = 0.0f;
	float v = 0.0f;
};

class SubTextures {
public:
	char _name[32];
	int32 _subWidth;
	int32 _subHeight;
	int32 _columns;
	int32 _rows;
	int32 _currentFrame;
	int32 _frameCount;
	int32 _imageCount;
	float _uStep;
	float _vStep;
	SubTextureFrame *_frames;
	SubTextureImage *_images;

	SubTextures();

	void freeSubTextures();
	int createSubTextures(RenderInterfaceBase *renderInterface, Scene *scene, RenderMaterial *material, Texture *target);
	int setFrame(int frame);
	Texture *getFrameData();
	Texture *getFrameInfo(float *u, float *v);
};

class Texture : public ObjectNode {
public:
	uint32 _flags;
	const char *_path;
	int32 _width;
	int32 _height;
	int32 _pitch;
	Color4 _color;
	float _offsetU;
	float _offsetIncU;
	float _offsetV;
	float _offsetIncV;
	float _rotationAngle;
	float _pivotU;
	float _pivotV;
	float _rotationInc;
	Color3 _colorKeyLow;
	Color3 _colorKeyHigh;
	PixelFormat _pixelFormat;
	Pixmap *_pixmap;
	float _alphaCompare;
	int _userEffectState;
	int _userEffectIndex;
	char _userEffectArgs[64];
	SubTextures *_subTextures;
	Texture *_sharedTexture;
	char **_userData;
	int _minFilter;
	int _magFilter;
	int _addressMode;
	int _stageOps[6];
	float _uScale;
	float _vScale;
	void *_surface;

	Texture();

	virtual int readProperties(Scene *scene, Tokenizer *tokenizer);
	virtual void *lock(int flag);
	virtual void unlock(int flag);
	virtual void release();
	virtual Texture *clone(int flag);
	virtual void *copyHeader(void *destination);
	virtual int writePixels(uint8 *source, int sourceWidth, int sourceHeight, PixelFormat *sourceFormat, int sourcePitch);
	virtual int readPixels(char *destination, int destinationWidth, int destinationHeight, PixelFormat *destinationFormat, int destinationPitch);
	virtual Pixmap *createPixmap(Scene *scene, char *name, char flag);
};

struct SubMaterial {
	char name[32] = {};
	int index = 0;
	SubMaterial *prev = nullptr;
	SubMaterial *next = nullptr;
};

class Material : public ObjectNode {
public:
	uint16 _flagsA;
	uint16 _flagsB;
	uint16 _flagsC;
	uint16 _flagsD;
	int _fillModeIndex;
	MaterialDrawFn _drawFunctionAlt;
	MaterialDrawFn _drawFunction;
	Color3 _ambient;
	Color3 _diffuse;
	Color3 _specular;
	float _specularPower;
	float _specularLevel;
	int _transparencyMode;
	float _opacity;
	float _distanceNear;
	float _distanceFar;
	float _particleParamA;
	float _particleParamB;
	Texture *_texture;
	Texture *_lightMap;
	Texture *_bumpMap;
	int32 _subMaterialCount;
	SubMaterial *_subMaterialHead;
	SubMaterial *_subMaterialTail;
	SubMaterial **_subMaterialTable;
	List _propertyList;
	char **_userData;

	Material();

	virtual int16 prepareFlags();
	virtual int refresh();
	virtual int buildColorTable();
	virtual RenderTexture *createTexture(const char *name, const char *path);
	virtual int update(Scene *scene, int flag);
	virtual int release();
	virtual int copyTo(RenderMaterial *destination);

	int readProperties(Scene *scene, Tokenizer *tokenizer);
	uint32 *readBinary(Scene *scene, uint32 *data);
	Property *findProperty(const char *name);
	void *initProperties();
	int applyRenderStates(int mode);
};

class TextureEffect : public ObjectNode {
public:
	TextureEffectFn _callback;

	TextureEffect();

	static TextureEffect *registerEffect(E3dApi *owner, const char *effectName, TextureEffectFn effectCallback);
};

struct FilmState {
	char path[1024] = {};
	char arguments[64] = {};
	int32 width = 0;
	int32 height = 0;
	PixelFormat format;
	FlcPlayer *player = nullptr;
};

class FlcPlayer {
public:
	uint32 _flags = 0;
	PixelFormat _format;
	int _destWidth = 0;
	int _destHeight = 0;
	int _destPitch = 0;
	int _frameWidth = 0;
	int _frameHeight = 0;
	int _rowBytes = 0;
	int _frameCount = 0;
	int _currentFrame = 0;
	int _frameDelay = 0;
	int _delayCounter = 0;
	int32 _dataSize = 0;
	int32 _cursor = 0;
	int _firstFrame = 0;
	uint32 _palette[256] = {};
	Common::SeekableReadStream *_stream = nullptr;
	Video::FlicDecoder *_decoder = nullptr;

	static FlcPlayer *create(E3dApi *api, int flags, const char *path, PixelFormat *destinationFormat, int width, int height, int pitch, int delay);
	static FlcPlayer *rewind(FlcPlayer *player);
	static void destroy(FlcPlayer *player);
	static int decodeFrame(FlcPlayer *player, uint8 *buffer);
	static void filmTextureEffect(Texture *texture, int argument);
};

int invokeMaterialCallbacks(Mesh *mesh, Material *material, int first, int count);
int printfAt(Pixmap *pixmap, Font *font, float x, float y, const char *format, ...);
int printfAtDefault(Pixmap *pixmap, float x, float y, const char *format, ...);
int printfDefault(Pixmap *pixmap, const char *format, ...);

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
