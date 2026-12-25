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
	uint16 flags;
	uint8 bitsPerPixel;
	uint8 bytesPerPixel;
	int bitCount[4];
	uint32 mask[4];
	int shift[4];
	float *palette;

	uint8 *packColor(uint8 *destination, float *color);
	void unpackColor(float *color, uint8 *source);
	void init(int16 formatFlags, char bits, char bytes, int redBits, int greenBits, int blueBits, int alphaBits, int redMask, int greenMask, int blueMask, int alphaMask, int redShift, int greenShift, int blueShift, int alphaShift, float *paletteData);
	void freePalette();
	int nearestPaletteIndex(float *color, float limit);

	static int initDefaultFormats(E3dApi *api);
};

class BlitTables {
public:
	void *channelTable[4];
	const PixmapBlitFn *blitFunction;

	void init(PixelFormatList *list, PixelFormat *source, PixelFormat *destination);
};

class PixelFormatEntry {
public:
	int index;
	char name[32];
	PixelFormat format;
	BlitTables blitTables[8];
	const PixmapBlitFn *defaultBlitTable;

	PixelFormatEntry *init(PixelFormatList *list, const PixelFormat *entryFormat, const char *formatName);
};

class TexelConversion {
public:
	PixelFormat format;
	uint32 redTable[256];
	uint32 greenTable[256];
	uint32 blueTable[256];
	uint32 alphaTable[256];

	void stretchToWord(void *source, int sourceWidth, int sourceHeight, int sourcePitch, uint16 *destination, int destinationPitch, int destinationWidth, int destinationHeight);
	void copyToDword(void *source, int sourcePitch, void *destination, int destinationPitch, int width, int height);
	void stretchToDword(void *source, int sourceWidth, int sourceHeight, int sourcePitch, int *destination, int destinationPitch, int destinationWidth, int destinationHeight);
};

class PixelFormatList {
public:
	ListNode *entryHead;
	ListNode *entryTail;
	int32 entryCount;
	void *spareBlock;
	TexelConversion *convertFlag;
	bool colorTablesInitialized;
	uint8 multiplyTable[65536];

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
	float offsetY;
	float width;
	float height;
};

class FontContext {
public:
	uint32 flags;
	float lineStartX;
	float lineStartY;
	float x;
	float y;
	float scaleX;
	float scaleY;
	float interCharMult;
	float interLineMult;
	float interSpaceMult;
	Vector4 limits;
	uint32 spacesPerTab;
	Font *font;
	Pixmap *target;
	void *userData;
	Color4 color;
	Color4 masterColor;

	FontContext();

	bool readProperties(Scene *scene, Tokenizer *tokenizer);
};

class Font : public ObjectNode {
public:
	Pixmap *pixmap;
	FontGlyph glyphs[95];
	float maxGlyphWidth;
	float maxGlyphHeight;
	float textWidth;
	float textHeight;
	FontContext defaultContext;
	void *userData;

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
	int32 unk00C0;
	RenderInterfaceBase *renderInterface;
	int mode;
};

class Pixmap : public ObjectNode {
public:
	uint32 flags;
	RenderInterfaceBase *renderInterface;
	Color4 masterColor;
	Color4 color;
	Color4 colorKey;
	PixelFormatEntry *format;
	uint32 width;
	uint32 height;
	uint32 pitch;
	uint32 subPixmapCount;
	int currentSubPixmap;
	FontContext *fontContext;
	Pixmap *target;
	uint8 *buffer;
	void *userData;
	uint32 blitMode;
	const PixmapBlitFn *blitTable;
	int field98;
	float widthFactor;
	float heightFactor;
	bool displayRelative;
	union {
		char pipeline[1024];
		PixmapLayer layer;
	};

	Pixmap(E3dApi *owner);
	Pixmap(E3dApi *owner, char pixmapFlags, PixelFormat *pixelFormat, int pixmapWidth, int pixmapHeight);
	virtual ~Pixmap();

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
	Texture *texture;
	bool sharedTextureBuffer;

	TexturePixmap(E3dApi *owner);

	virtual bool run(Scene *scene);
	virtual void *getBuffer(int mode, int subPixmap);
	virtual bool unlock(int mode, int subPixmap);
};

struct SubTextureImage {
	Texture *texture;
	Pixmap *pixmap;
};

struct SubTextureFrame {
	SubTextureImage *image;
	float u;
	float v;
};

class SubTextures {
public:
	char name[32];
	int32 subWidth;
	int32 subHeight;
	int32 columns;
	int32 rows;
	int32 currentFrame;
	int32 frameCount;
	int32 imageCount;
	int32 unk003C;
	float uStep;
	float vStep;
	SubTextureFrame *frames;
	SubTextureImage *images;
	int32 unk0050;

	SubTextures();

	void freeSubTextures();
	int createSubTextures(RenderInterfaceBase *renderInterface, Scene *scene, RenderMaterial *material, Texture *target);
	int setFrame(int frame);
	Texture *getFrameData();
	Texture *getFrameInfo(float *u, float *v);
};

class Texture : public ObjectNode {
public:
	uint32 flags;
	const char *path;
	int32 width;
	int32 height;
	int32 pitch;
	Color4 color;
	float offsetU;
	float offsetIncU;
	float offsetV;
	float offsetIncV;
	float rotationAngle;
	float pivotU;
	float pivotV;
	float rotationInc;
	Color3 colorKeyLow;
	Color3 colorKeyHigh;
	PixelFormat pixelFormat;
	Pixmap *pixmap;
	float alphaCompare;
	int userEffectState;
	int userEffectIndex;
	char userEffectArgs[64];
	SubTextures *subTextures;
	Texture *sharedTexture;
	char **userData;
	int minFilter;
	int magFilter;
	int field128;
	int field12C;
	int addressMode;
	int stageOps[6];
	float uScale;
	float vScale;
	void *surface;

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
	char name[32];
	int index;
	SubMaterial *prev;
	SubMaterial *next;
};

class Material : public ObjectNode {
public:
	uint16 flagsA;
	uint16 flagsB;
	uint16 flagsC;
	uint16 flagsD;
	int fillModeIndex;
	int32 unk003C;
	MaterialDrawFn drawFunctionAlt;
	MaterialDrawFn drawFunction;
	Color3 ambient;
	Color3 diffuse;
	Color3 specular;
	Color3 field6C;
	float specularPower;
	float specularLevel;
	int field80;
	float opacity;
	float distanceNear;
	float distanceFar;
	float particleParamA;
	float particleParamB;
	void *field98;
	Texture *texture;
	Texture *lightMap;
	Texture *bumpMap;
	int32 subMaterialCount;
	int fieldAC;
	SubMaterial *subMaterialHead;
	SubMaterial *subMaterialTail;
	SubMaterial **subMaterialTable;
	List propertyList;
	char **userData;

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
	int applyRenderStates(int mode, int b, int c);
};

class TextureEffect : public ObjectNode {
public:
	TextureEffectFn callback;

	TextureEffect();

	static TextureEffect *registerEffect(E3dApi *owner, const char *effectName, TextureEffectFn effectCallback);
};

struct FilmState {
	char path[1024];
	char arguments[64];
	int32 width;
	int32 height;
	PixelFormat format;
	FlcPlayer *player;
};

class FlcPlayer {
public:
	uint32 flags;
	PixelFormat format;
	int destWidth;
	int destHeight;
	int destPitch;
	int frameWidth;
	int frameHeight;
	int rowBytes;
	int frameCount;
	int currentFrame;
	int frameDelay;
	int delayCounter;
	int32 dataSize;
	int32 cursor;
	int firstFrame;
	uint32 palette[256];
	Common::SeekableReadStream *stream;
	Video::FlicDecoder *decoder;

	static FlcPlayer *create(E3dApi *api, int flags, const char *path, PixelFormat *destinationFormat, int width, int height, int pitch, int delay);
	static FlcPlayer *rewind(FlcPlayer *player);
	static void destroy(FlcPlayer *player);
	static int decodeFrame(FlcPlayer *player, uint8 *buffer);
	static void filmTextureEffect(Texture *texture, int argument);
};

int invokeMaterialCallbacks(Mesh *mesh, Material *material, int first, int count);
int invokeMaterialCallbacksSlot40(Mesh *mesh, Material *material, int first, int count);
int printfAt(Pixmap *pixmap, Font *font, float x, float y, const char *format, ...);
int printfAtDefault(Pixmap *pixmap, float x, float y, const char *format, ...);
int printfDefault(Pixmap *pixmap, const char *format, ...);

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
