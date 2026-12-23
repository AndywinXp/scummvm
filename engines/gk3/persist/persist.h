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

#ifndef GK3_PERSIST_PERSIST_H
#define GK3_PERSIST_PERSIST_H

#include "common/array.h"
#include "common/list.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/vec3.h"
#include "gk3/config/string_less_no_case.h"

namespace Gk3 {

class BackgroundSheep;
class BlitFx;
class BroadcastTarget;
class Button;
class BinocsVoLoc;
class BinocsZoomLoc;
class CameraAngle;
class CameraController;
class ClassInfo;
class ColorControl;
class Control;
class ConversationData;
class CursorSpecArray;
class DrivingHotspot;
class EventHandler;
class FinderNode;
class GAutoSprite;
class GConfigFile;
class GenericTimerArray;
class GNotifyTarget;
class Layer;
class LinkWindow;
class Matrix4x3;
class ModelGroup;
class Multilink;
class NVMapKey;
class PersistLoadDb;
class PersistSaveDb;
class PersistScope;
class Plate;
class Point;
class Position;
class Primitive;
class PtrArray;
class Rect;
class ReportGraph;
class ReportStream;
class SafePtrList;
class SaveLoadReporter;
class SidneyWindow;
class StageTimer;
class StateLock;
class Subject;
class Thumbnail;
class Vec2;
class Vec3;
class Vec4;
template<class T> class StdDeque;

struct AvoidEntry;
struct Plane;
struct LaserData;
struct SearchDialogEntry;
struct SearchScoreEntry;

enum PersistError {
	kPersistWriteError = 0,
	kPersistReadError = 1,
	kPersistCannotCreate = 2,
	kPersistFileNotFound = 3,
	kPersistUnrecognizedFormat = 4,
	kPersistCorruption = 5,
	kPersistClientVersion = 6,
	kPersistCoreVersion = 7,
	kPersistUnknownError = 8
};

class Persist {
public:
	Persist(PersistSaveDb *saveDb, PersistLoadDb *loadDb, bool isSaving, bool isTextFormat);
	virtual ~Persist();

	virtual bool persistString(const char *name, Common::String *value, bool multiLine) = 0;
	virtual bool persistCString(const char *name, char **value, bool multiLine) = 0;
	virtual bool persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) = 0;
	virtual bool persistBinary(const char *name, void *data, int32 size) = 0;
	virtual void rewind() = 0;
	virtual void enterState2(const char *name);
	virtual void leaveState2();
	virtual void enterState3(int32 serial);
	virtual void leaveState3();
	virtual void enterState4(const char *name);
	virtual void leaveState4();
	virtual void beginObject(const char *name);
	virtual void endObject();
	virtual void comment(const char *format, ...);
	virtual void enterState1(const char *name);
	virtual void leaveState1();
	virtual bool persistInstanceReference(const char *name, void **instance, ClassInfo *classInfo);

	void setReporter(SaveLoadReporter *reporter);
	void reportSaveProgress(int32 stage, float fraction);
	void reportLoadProgress(int32 stage, float fraction);
	void reportLoadError(int32 errorCode, const char *format, ...);
	bool persistClassInfo(const char *name, ClassInfo **classInfo);
	bool logMember(void *owner, ClassInfo *ownerClass, void *member, ClassInfo *memberClass);

	bool isSaving() const { return _isSaving; }
	bool isTextFormat() const { return _isTextFormat; }
	PersistSaveDb *getSaveDb() const { return _saveDb; }
	PersistLoadDb *getLoadDb() const { return _loadDb; }
	int32 getState() const { return _state; }
	bool isInObject() const { return _inObject; }
	SaveLoadReporter *getReporter() const { return _reporter; }
	int32 getStreamError() const { return _streamError; }
	void setStreamError(int32 errorCode);

	static const char *getErrorText(int32 errorCode);
	static const char *getLoadErrorText(int32 errorCode);

	static bool persistBool(Persist *persist, const char *name, bool *value, const bool *defaultValue);
	static bool persistBool(Persist *persist, const char *name, bool *value);
	static bool persistInt(Persist *persist, const char *name, int32 *value, const int32 *defaultValue);
	static bool persistDouble(Persist *persist, const char *name, double *value, const double *defaultValue);
	static bool persistPointOrBytes(Persist *persist, const char *name, int32 *point, const int32 *defaultPoint);
	static bool persistBlitFx(Persist *persist, const char *name, BlitFx *value, const BlitFx *defaultValue);
	static bool persistString(Persist *persist, const char *name, Common::String *value);
	static bool persistString(Persist *persist, const char *name, Common::String *value, const Common::String *defaultValue);
	static bool persistStringFlagged(Persist *persist, const char *name, Common::String *value);

	static bool persistValue(Persist *persist, const char *name, uint32 *value);
	static bool persistValue(Persist *persist, const char *name, uint32 *value, const uint32 *defaultValue);
	static bool persistValue(Persist *persist, const char *name, int16 *value);
	static bool persistValue(Persist *persist, const char *name, int16 *value, const int16 *defaultValue);
	static bool persistValue(Persist *persist, const char *name, uint16 *value, const uint16 *defaultValue);
	static bool persistValue(Persist *persist, const char *name, float *value);
	static bool persistValue(Persist *persist, const char *name, float *value, const float *defaultValue);
	static bool persistValue(Persist *persist, const char *name, int32 *value);
	static bool persistValue(Persist *persist, const char *name, int32 *value, const int32 *defaultValue);
	static bool persistValue(Persist *persist, const char *name, char *value, const char *defaultValue);
	static bool persistByte(Persist *persist, const char *name, uint8 *value, const uint8 *defaultValue);
	static bool persistVec2(Persist *persist, const char *name, Vec2 *value, const Vec2 *defaultValue);
	static bool persistVec3(Persist *persist, const char *name, Vec3 *value);
	static bool persistVec3(Persist *persist, const char *name, Vec3 *value, const Vec3 *defaultValue);
	static bool persistVec4(Persist *persist, const char *name, Vec4 *value, const Vec4 *defaultValue);
	static bool persistVec4Default(Persist *persist, const char *name, Vec4 *value);
	static bool persistMatrix4x3(Persist *persist, const char *name, Matrix4x3 *matrix);
	static bool persistPlane(Persist *persist, const char *name, Plane *plane);
	static bool persistTransientPtr(Persist *persist, const char *name, void **value);
	static bool persistPointWithDefault(Persist *persist, const char *name, int32 *point);
	static bool serializeRect(Persist *persist, const char *name, int32 *rect, const int32 *defaultRect);
	static bool persistRectWithDefault(Persist *persist, const char *name, int32 *rect);
	static bool persistCurrentIndex(Persist *persist, const char *name, int32 *value);
	static bool persistBlob(Persist *persist, const char *name, Common::Array<byte> *blob);
	static bool persistSystemTime(Persist *persist, const char *name, uint16 *systemTime);
	static bool persistFourCC(Persist *persist, const char *name, uint32 *value, const uint32 *defaultValue);
	static bool persistHexValue(Persist *persist, const char *name, uint32 *value, const uint32 *defaultValue);
	static bool persistFourCCValue(Persist *persist, const char *name, uint32 *value, const uint32 *defaultValue);

	bool persistBoolText(const char *name, bool *value, const bool *defaultValue);
	bool persistIntText(const char *name, int32 *value, const int32 *defaultValue);
	bool persistTextValue(const char *name, uint32 *value, const uint32 *defaultValue);
	bool persistTextValue(const char *name, int16 *value, const int16 *defaultValue);
	bool persistTextValue(const char *name, float *value, const float *defaultValue);
	bool persistTextValue(const char *name, int32 *value, const int32 *defaultValue);
	bool persistTextValue(const char *name, uint16 *value, const uint16 *defaultValue);
	bool persistDoubleText(const char *name, double *value, const double *defaultValue);
	bool persistChar(const char *name, char *value, const char *defaultValue);
	bool persistByteText(const char *name, uint8 *value, const uint8 *defaultValue);
	bool persistVec2Text(const char *name, Vec2 *value, const Vec2 *defaultValue);
	bool persistTextVec3(const char *name, Vec3 *value, const Vec3 *defaultValue);
	bool persistVec4Text(const char *name, Vec4 *value, const Vec4 *defaultValue);
	bool persistPoint(const char *name, int32 *point, const int32 *defaultPoint);
	bool serializePointAsText(const char *name, int32 *point, const int32 *defaultPoint);
	bool serializeRectAsText(const char *name, int32 *rect, const int32 *defaultRect);

	bool persistBinaryInt(const char *name, int32 *value, const int32 *defaultValue);
	bool persistBinaryBool(const char *name, bool *value, const bool *defaultValue);
	bool persistBinaryUInt(const char *name, uint32 *value, const uint32 *defaultValue);
	bool persistBinaryDword(const char *name, uint32 *value, const uint32 *defaultValue);
	bool persistBinaryPoint(const char *name, Point *point, const Point *defaultPoint);
	bool persistBinaryPoint(const char *name, int32 *point, const int32 *defaultPoint);
	bool persistBinaryByte(const char *name, uint8 *value, const uint8 *defaultValue);
	bool persistBinaryFloat(const char *name, float *value, const float *defaultValue);
	bool persistBinaryVec3(const char *name, float *value, const float *defaultValue);
	bool persistBinaryVec2(const char *name, float *value, const float *defaultValue);

	bool persistPlaneArray(const char *name, Plane *begin, Plane *end, int32 fixedCount);
	bool persistVec2Range(const char *name, Vec2 *first, Vec2 *last, int32 kind);
	bool persistVec2Range(Vec2 *first, Vec2 *last, const PersistScope *scope);
	bool persistVec3Range(Vec3 *first, Vec3 *last, const PersistScope *scope);
	bool persistVec3ListNodes(Common::List<Vec3>::iterator first, Common::List<Vec3>::iterator last, const PersistScope *scope);
	bool persistFloatRange(const char *name, float *first, float *last, int32 kind);
	bool persistFloatRange(float *first, float *last, const PersistScope *scope);
	bool persistUIntRange(uint32 *first, uint32 *last, const PersistScope *scope);
	bool persistBoolRange(const char *name, bool *first, bool *last, int32 kind);
	bool persistBoolRangeElements(bool *first, bool *last, const PersistScope *scope);
	bool persistPointRange(const char *name, int32 *first, int32 *last, int32 kind);
	bool persistPointRangeElements(int32 *first, int32 *last, const PersistScope *scope);
	bool persistIntArray(const char *name, PtrArray *array, bool memberScope);
	bool persistIntArrayCount(PtrArray *array, const PersistScope *scope);
	bool persistIntArrayElements(int32 *first, int32 *last, const PersistScope *scope);
	bool persistSpriteHandleVector(const char *name, Common::Array<int> *vector, bool memberScope);
	bool persistSpriteHandleVectorCount(Common::Array<int> *vector, const PersistScope *scope);
	bool persistSpriteHandleVectorElements(int *first, int *last, const PersistScope *scope);
	bool persistModelHandleRange(const char *name, int *first, int *last, int32 kind);
	bool persistModelHandleRange(int *first, int *last, const PersistScope *scope);
	bool persistVectorElements(int *first, int *last, const PersistScope *scope);
	bool persistContainerCount(PtrArray *container, const PersistScope *scope);
	bool persistPtrArray(const char *name, PtrArray *array, int32 kind);
	bool persistPtrArrayElements(PtrArray *array, ClassInfo *classInfo);
	bool persistPtrArrayCount(PtrArray *array, const PersistScope *scope);
	bool persistPtrList(const char *name, PtrArray *array, bool asObject);
	bool persistPtrListHeader(PtrArray *array, const PersistScope *scope);
	bool persistPtrListCount(PtrArray *array, const PersistScope *scope);

	bool serializeStringVector(const char *name, Common::Array<Common::String> *vector, int32 kind);
	bool serializeStringVectorCount(Common::Array<Common::String> *vector, const PersistScope *scope);
	bool serializeStringVectorElements(Common::String *first, Common::String *last, const PersistScope *scope);
	bool serializeIntVectorRange(const char *name, int32 *first, int32 *last, int32 kind);
	bool persistStringRange(const char *name, Common::String *first, Common::String *last, int32 kind);
	bool serializeMapStringToString(const char *name, Common::StableMap<Common::String, Common::String, StringLessNoCase> *map, int32 kind);
	bool serializeMapStringToFloatString(const char *name, Common::StableMap<Common::String, Common::Pair<float, Common::String> > *map, int32 kind);
	static bool serializePairFloatString(Persist *persist, const char *name, Common::Pair<float, Common::String> *pair);
	bool persistMapStringVec4(const char *name, Common::StableMap<Common::String, Vec4, StringLessNoCase> *map, int32 kind);
	bool persistIntIntMap(const char *name, Common::StableMap<int32, int32> *map, int32 kind);
	bool persistIntStringMap(const char *name, Common::StableMap<int32, Common::String> *map, int32 kind);
	bool persistIntVector(const char *name, Common::Array<int32> *vector, int32 kind);
	bool persistIntRectMap(const char *name, Common::StableMap<int32, Rect> *map, int32 kind);

	// Scene data containers (persist/persist_scene_containers.cpp, persist/persist_deque.h)
	template<class T>
	bool persistDeque(const char *name, StdDeque<T> *deque, int32 kind);
	template<class T>
	bool persistPointerDeque(const char *name, StdDeque<T *> *deque, bool asObject, const char *className);
	bool persistIntDeque(const char *name, Common::Array<int32> *deque, int32 kind);
	bool persistBoolDeque(const char *name, Common::Array<bool> *deque, int32 kind);
	bool persistModelHandleArray(const char *name, PtrArray *array, int32 kind);
	bool persistMapStringModelGroup(const char *name, Common::StableMap<Common::String, ModelGroup, StringLessNoCase> *map, int32 kind);
	bool persistMapStringPosition(const char *name, Common::StableMap<Common::String, Position *, StringLessNoCase> *map, int32 kind);
	bool persistMapStringCameraAngle(const char *name, Common::StableMap<Common::String, CameraAngle *, StringLessNoCase> *map, int32 kind);
	bool persistZoomLocMap(const char *name, Common::StableMap<Common::String, BinocsZoomLoc, StringLessNoCase> *map, int32 kind);
	bool persistVoLocMap(const char *name, Common::StableMap<Common::String, BinocsVoLoc, StringLessNoCase> *map, int32 kind);
	bool persistNounVerbMap(const char *name, Common::StableMap<NVMapKey, uint8> *map, int32 kind);

	bool persistNotifyQueueCount(Common::Array<Common::Pair<int, int> > *queue, const PersistScope *scope);
	bool persistNotifyQueueElements(Common::Pair<int, int> *first, Common::Pair<int, int> *last, const PersistScope *scope);

	bool persistVectorCount(Common::Array<Common::Pair<Common::String, bool> > *vector, const PersistScope *scope);
	bool persistPairStringBoolRange(Common::Pair<Common::String, bool> *first, Common::Pair<Common::String, bool> *last, const PersistScope *scope);
	bool persistDequeCount(Common::Array<Common::Pair<Common::String, Common::String> > *deque, const PersistScope *scope);
	bool persistDequeElements(Common::Pair<Common::String, Common::String> *first, Common::Pair<Common::String, Common::String> *last, const PersistScope *scope);

	bool persistApproachText(const char *name, int *value, const int *defaultValue);
	bool persistCaseText(const char *name, int *value, const int *defaultValue);
	bool persistNounText(const char *name, int *value, const int *defaultValue);
	bool persistVerbText(const char *name, int *value, const int *defaultValue);
	bool persistModelRefText(const char *name, void **value, void *const *defaultValue);
	bool persistAnimRefText(const char *name, void **value, void *const *defaultValue);
	bool persistAnimHandle(const char *name, int *value, const int *defaultValue);
	bool persistAnimHandleVector(const char *name, Common::Array<int> *vector, int32 kind);
	bool persistSpriteHandle(const char *name, int *value, const int *defaultValue);
	bool persistSceneHandle(const char *name, uint32 *value, const uint32 *defaultValue);
	bool persistModelHandle(const char *name, int *value, const int *defaultValue);
	bool persistCameraAngleType(const char *name, int *value, const int *defaultValue);
	bool persistSwingText(const char *name, int *value, const int *defaultValue);
	bool persistGabeStateText(const char *name, int *value, const int *defaultValue);
	bool persistItemText(const char *name, int *value, const int *defaultValue);
	bool persistCenterMethod(const char *name, int *value, const int *defaultValue);
	bool persistCycleModeText(const char *name, int *value, const int *defaultValue);
	bool persistDebugFlagText(const char *name, int *value, const int *defaultValue);
	bool persistTimeBlockText(const char *name, int *value, const int *defaultValue);
	bool persistInventoryStatusText(const char *name, int *value, const int *defaultValue);
	bool persistIntVariableText(const char *name, int *value, const int *defaultValue);
	bool persistActorText(const char *name, int *value, const int *defaultValue);
	bool persistChannelDisableFlagsText(const char *name, uint32 *value, const uint32 *defaultValue);
	bool persistGameStateTypeText(const char *name, int *value, const int *defaultValue);
	bool persistLayerTypeText(const char *name, int *value, const int *defaultValue);
	bool persistBoolTextInt(const char *name, int *value, const int *defaultValue);
	bool persistInsetType(const char *name, int *value, const int *defaultValue);
	bool persistModelObjectType(const char *name, int *value, const int *defaultValue);
	bool persistSpecType(const char *name, int *value, const int *defaultValue);
	bool persistUIKeyType(const char *name, int *value, const int *defaultValue);
	bool persistReportAction(const char *name, int *value, const int *defaultValue);
	bool persistReportOutput(const char *name, uint32 *value, const uint32 *defaultValue);
	bool persistReportContent(const char *name, uint32 *value, const uint32 *defaultValue);
	bool persistScoreName(const char *name, int *value, const int *defaultValue);
	bool persistSceneType(const char *name, int *value, const int *defaultValue);
	bool persistShadowType(const char *name, int *value, const int *defaultValue);
	bool persistTextureHandle(const char *name, int *value, const int *defaultValue);
	bool persistHandleText(const char *name, int *value, const int *defaultValue);
	bool persistQuality(const char *name, int *value, const int *defaultValue);
	bool persistTexture(const char *name, void **value, void *const *defaultValue);
	bool persistBlitFunction(const char *name, int *value, const int *defaultValue);
	bool persistNoneOld(const char *name, int *value, const int *defaultValue);
	bool persistBitmap8Text(const char *name, int *value, const int *defaultValue);
	bool persistExecutableMode(const char *name, int *value, const int *defaultValue);
	bool persistCompileMode(const char *name, int *value, const int *defaultValue);
	bool persistFunctionSet(const char *name, int *value, const int *defaultValue);
	bool persistLocationName(const char *name, int *value, const int *defaultValue);
	bool persistFlagName(const char *name, int *value, const int *defaultValue);

	bool persistAnimRefRange(void **first, void **last, const PersistScope *scope);
	bool persistModelRefRange(void **first, void **last, const PersistScope *scope);
	bool persistFlagRange(int *first, int *last, const PersistScope *scope);

	bool persistPlatePtrArray(const char *name, Plate **first, Plate **last, bool asObject);
	bool persistPlatePtrElements(Plate **first, Plate **last);
	bool persistPointerArray(const char *name, FinderNode **first, FinderNode **last, bool asObject);
	bool persistPointerArrayElements(FinderNode **first, FinderNode **last);
	bool persistPointerArray(const char *name, DrivingHotspot **first, DrivingHotspot **last, bool asObject);
	bool persistPointerArrayElements(DrivingHotspot **first, DrivingHotspot **last);
	bool persistPointerArray(const char *name, ColorControl **first, ColorControl **last, bool asObject);
	bool persistPointerElements(ColorControl **first, ColorControl **last);
	bool persistPointerVector(const char *name, Common::Array<ColorControl *> *vector, bool asObject);
	bool persistVectorCount(Common::Array<ColorControl *> *vector, const char *name);
	static bool persistOwnedPtr(Persist *persist, const char *name, StateLock **lock);
	bool persistVectorElements(Primitive **first, Primitive **last);
	bool persistVector(const char *name, Common::Array<Primitive *> *vector, bool asObject);
	bool persistVectorCount(Common::Array<Primitive *> *vector, const char *name);
	bool persistVector(const char *name, Common::Array<uint32> *vector, int32 kind);
	bool persistVectorCount(Common::Array<uint32> *vector, const PersistScope *scope);
	bool persistVector(const char *name, Common::Array<float> *vector, int32 kind);
	bool persistVectorCount(Common::Array<float> *vector, const PersistScope *scope);
	bool persistVector(const char *name, Common::Array<Subject *> *vector, bool asObject);
	bool persistVectorCount(Common::Array<Subject *> *vector, const PersistScope *scope);
	bool persistVector(const char *name, Common::Array<GNotifyTarget *> *vector, bool asObject);
	bool persistList(const char *name, Common::List<Multilink *> *list, int32 kind);
	bool persistVectorElements(Subject **first, Subject **last);
	bool persistVectorElements(ReportStream **first, ReportStream **last);
	bool persistVectorElements(ReportGraph **first, ReportGraph **last);
	bool persistVectorElements(GConfigFile **first, GConfigFile **last);
	bool persistVectorElements(StageTimer **first, StageTimer **last);
	bool persistLayerPtrRange(const char *name, Layer **first, Layer **last, bool asObject);
	bool persistLayerPtrRangeElements(Layer **first, Layer **last);
	bool persistButtonRefRange(Button **first, Button **last, const PersistScope *scope);
	bool persistButtonVector(const char *name, Common::Array<Button *> *vector, bool asObject);
	bool persistButtonPtrArray(const char *name, PtrArray *array, bool asObject);
	bool persistPtrArray(const char *name, Thumbnail **first, Thumbnail **last, int32 kind);
	bool persistPtrArrayElements(Thumbnail **first, Thumbnail **last);
	bool persistParentControlPtrArray(const char *name, void **first, void **last, bool asObject);
	bool persistParentControlPtrArrayElements(void **first, void **last);
	bool persistLinkWindowArray(const char *name, LinkWindow **first, LinkWindow **last, bool asObject);
	bool persistLinkWindowRange(LinkWindow **first, LinkWindow **last);
	bool persistSidneyWindowArray(const char *name, SidneyWindow **first, SidneyWindow **last, bool asObject);
	bool persistSidneyWindowRange(SidneyWindow **first, SidneyWindow **last);
	bool persistPointer(const char *name, CameraController **pointer);
	bool persistPointer(const char *name, CameraAngle **pointer);
	bool persistPosition(const char *name, Position **position);
	bool persistConversationDataPtr(const char *name, ConversationData **pointer);
	bool persistControlList(const char *name, SafePtrList *list, bool asObject);
	bool persistEventHandlerList(const char *name, SafePtrList *list, bool asObject);
	bool persistBroadcastTargetList(const char *name, SafePtrList *list, bool asObject);
	bool persistControlListCount(SafePtrList *list, const PersistScope *scope);
	bool persistControlListElements(Control **first, Control **last);
	bool persistEventHandlerListCount(SafePtrList *list, const PersistScope *scope);
	bool persistEventHandlerListElements(EventHandler **first, EventHandler **last);
	bool persistBroadcastTargetListCount(SafePtrList *list, const PersistScope *scope);
	bool persistBroadcastTargetListElements(BroadcastTarget **first, BroadcastTarget **last);
	bool persistPtrArray(const char *name, CursorSpecArray *array, bool asObject);
	bool persistPtrArrayAutoDelete(CursorSpecArray *array, const PersistScope *scope);
	bool persistPtrArrayCount(CursorSpecArray *array, const PersistScope *scope);
	bool persistTimerArray(const char *name, GenericTimerArray *array, bool asObject);
	bool persistTimerArrayHeader(GenericTimerArray *array, const PersistScope *scope);
	bool persistPtrArrayCount(PtrArray *array, const Common::String *baseName);
	bool persistAvoidEntryRange(AvoidEntry *first, AvoidEntry *last, const PersistScope *scope);
	bool persistLaserDataRange(const char *name, LaserData *first, LaserData *last, int32 kind);
	bool persistLaserDataElements(LaserData *first, LaserData *last, const PersistScope *scope);
	bool persistVectorElements(BackgroundSheep *first, BackgroundSheep *last, const PersistScope *scope);
	bool persistAutoSpriteArray(const char *name, GAutoSprite *first, GAutoSprite *last, int32 kind);
	bool persistAutoSpriteElements(GAutoSprite *first, GAutoSprite *last, const PersistScope *scope);
	bool persistSearchDialogEntryRange(SearchDialogEntry *first, SearchDialogEntry *last, const PersistScope *scope);
	bool persistSearchScoreEntryRange(SearchScoreEntry *first, SearchScoreEntry *last, const PersistScope *scope);

private:
	static const char *const kPersistErrorTexts[9];
	static const char *const kPersistLoadErrorTexts[10];

	bool _isSaving;
	bool _isTextFormat;
	PersistSaveDb *_saveDb;
	PersistLoadDb *_loadDb;
	int32 _state;
	bool _inObject;
	SaveLoadReporter *_reporter;
	int32 _streamError;
};

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_H
