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

#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/display.h"
#include "zerocomico/e3d/render.h"

namespace ZeroComico {
namespace E3d {

static const int32 kErrorInvalidArgument = -2147024809;
static const int32 kErrorCreateDevice = -2113929215;
static const int32 kErrorBindWindow = -2113929214;
static const int32 kErrorRenderObject = -2113929213;
static const int32 kErrorRenderDevice = -2113929212;
static const int32 kErrorDepthBuffer = -2113929211;
static const int32 kErrorViewport = -2113929209;
static const int32 kErrorSurfaces = -2113929208;
static const int32 kErrorDisplayMode = -2113929206;
static const int32 kErrorNoPrimary = -2113929201;
static const int32 kErrorDisplayDepth = -2113929202;
static const int32 kErrorNoDevices = -2130706430;
static const int32 kErrorNoDefaultDevice = -2130706428;
static const int32 kSurfaceLost = -2005532222;

RenderGlobals::RenderGlobals() {
	vertexBuffer = nullptr;
	vertexBufferS = nullptr;
	triangleBuffer = nullptr;
	vertexCapacity = 0;
	triangleCapacity = 0;
	vertexWriteIndex = 0;
	memset(vertexPointerTable, 0, sizeof(vertexPointerTable));
	memset(vertexPointerTableS, 0, sizeof(vertexPointerTableS));
	memset(triangleScratchVertices, 0, sizeof(triangleScratchVertices));
	memset(triangleScratchVerticesS, 0, sizeof(triangleScratchVerticesS));
	lastRenderInterface = nullptr;
	materialDefineInterface = nullptr;
	renderInterfaceCount = 0;
	memset((void *)deviceRecords, 0, sizeof(deviceRecords));
	deviceCount = 0;
	devicesEnumerated = false;
	depthScanExtent[0] = -9.9999999e36f;
	depthScanExtent[1] = -9.9999999e36f;
	depthScanReciprocal[0] = -9.9999999e36f;
	depthScanReciprocal[1] = -9.9999999e36f;
	textureWidthLimit = 0;
	textureHeightLimit = 0;
	clipFront = 9.999999747378752e-05f;
	specialClipFront = 10.0f;
	viewportInitialized = false;
	memset(triangleSortCounts, 0, sizeof(triangleSortCounts));
}

DisplayBlock::DisplayBlock() {
	magic = (uint32)-740961323;
	drawObject = nullptr;
	backSurface = nullptr;
	primarySurface = nullptr;
	flags = 0;
}

DisplayDriver::DisplayDriver(E3dApi *apiPointer, const char *driverString) {
	_api = apiPointer;
	_kind = 0;
	parseDriverString(driverString);
}

int DisplayDriver::parseDriverString(const char *driverString) {
	Tokenizer tokenizer;
	char token[1024];

	_kind = 3;

	if (!driverString) {
		driverString = "directx6";
	}

	tokenizer.openText(driverString, -1);

	while (tokenizer.getToken(0, token) >= 0) {
		if (scumm_stricmp(token, "directx") && scumm_stricmp(token, "directx5") && scumm_stricmp(token, "ddraw")) {
			if (scumm_stricmp(token, "directx6") && scumm_stricmp(token, "ddraw6")) {
				if (scumm_stricmp(token, "directx7") && scumm_stricmp(token, "ddraw7")) {
					if (scumm_stricmp(token, "glide") && scumm_stricmp(token, "3dfx")) {
						if (scumm_stricmp(token, "doublebuffer") && scumm_stricmp(token, "offscreen") && scumm_stricmp(token, "backbuffer")) {
							if (!scumm_stricmp(token, "stereo")) {
								_api->_displayFramework._frameworkFlags |= kDisplayStereo;
							}
						} else {
							_api->_displayFramework._legacyDisplayFlags |= 2;
							_api->_displayFramework._backBufferCount = 1;
						}
					} else {
						_kind = 2;
					}
				} else {
					_kind = 4;
				}
			} else {
				_kind = 3;
			}
		} else {
			_kind = 1;
		}
	}

	return (int)tokenizer.close();
}

VideoModeTable *DisplayDriver::queryModes(int width, int height, const PixelFormat *format) {
	if (_kind == 4) {
		return _api->_displayFramework.getVideoModesEx(width, height, format);
	}

	if (_kind == 1 || _kind == 3) {
		warning("DisplayDriver::queryModes(): driver kind %d is not supported", _kind);
	}

	return nullptr;
}

DisplayBase *DisplayDriver::openFullscreenFromRecord(const VideoMode *record) {
	DisplayFramework *framework = &_api->_displayFramework;

	if (_kind == 4) {
		DisplayBase *result = framework->createDisplayEx(0, 0, record->width, record->height, record->format._bitsPerPixel);

		framework->_lastOpenedDisplay = result;
		return result;
	}

	if (_kind == 1 || _kind == 3) {
		warning("DisplayDriver::openFullscreenFromRecord(): driver kind %d is not supported", _kind);
	}

	return nullptr;
}

DisplayBase *DisplayDriver::openFullscreen(int width, int height, int bits) {
	DisplayFramework *framework = &_api->_displayFramework;

	if (_kind == 4) {
		DisplayBase *result = framework->createDisplayEx(0, 0, width, height, bits);

		framework->_lastOpenedDisplay = result;
		return result;
	}

	if (_kind == 1 || _kind == 3) {
		warning("DisplayDriver::openFullscreen(): driver kind %d is not supported", _kind);
	}

	return nullptr;
}

DisplayBase *DisplayDriver::openWindowFromRecord(int x, int y, const PixelFormat *format) {
	DisplayFramework *framework = &_api->_displayFramework;

	if (_kind == 4) {
		DisplayBase *result = framework->createDisplayEx(0, 0, x, y, format->_bitsPerPixel);

		framework->_lastOpenedDisplay = result;
		return result;
	}

	if (_kind == 1 || _kind == 3) {
		warning("DisplayDriver::openWindowFromRecord(): driver kind %d is not supported", _kind);
	}

	return nullptr;
}

DisplayBase *DisplayDriver::openWindow(int x, int y, int width, int height) {
	DisplayFramework *framework = &_api->_displayFramework;

	if (_kind == 4) {
		DisplayBase *result = framework->createDisplayEx(x, y, width, height, 0);

		framework->_lastOpenedDisplay = result;
		return result;
	}

	if (_kind == 1 || _kind == 3) {
		warning("DisplayDriver::openWindow(): driver kind %d is not supported", _kind);
	}

	return nullptr;
}

int DeviceList::registerDevices(RenderInterfaceBase *renderInterface) {
	if (!renderInterface) {
		_records.clear(false);
		_registry.clear(false);
		warning("DeviceList::registerDevices(): no render interface");
		return 0;
	}

	int count = 0;
	DeviceRecord **names = renderInterface->queryDevices(&count);

	if (names) {
		for (int i = 0; i < count; i++) {
			DeviceRegistryEntry *entry = new DeviceRegistryEntry();

			entry->node._key = entry->name;
			entry->node._value = entry;
			entry->node._prev = nullptr;
			entry->node._next = nullptr;
			Common::strlcpy(entry->name, names[i]->name, sizeof(entry->name));
			entry->renderInterface = renderInterface;
			entry->deviceIndex = i;
			_registry.append(entry, 0);
		}

		free(names);
	}

	List *deviceListSource = renderInterface->getDeviceName();

	if (deviceListSource) {
		return _records.appendCopy(deviceListSource, 0, nullptr, true, 1) != nullptr;
	}

	return 0;
}

DeviceRecord *DeviceList::getRecords(int *count) {
	int32 written = 0;

	if (_records._count) {
		bool valid = false;
		ListIterator iterator;

		iterator._list = &_records;
		iterator._valid = false;

		for (int32 i = 0;; i++) {
			if (!valid) {
				iterator.init(0, nullptr, true, 1);
			}

			void **item = (iterator.*iterator._nextFunc)();

			valid = item != nullptr;
			iterator._valid = valid;

			if (!item) {
				break;
			}

			if (i >= 63) {
				warning("DeviceList::getRecords(): too many device records");
				break;
			}

			written++;
			_deviceRecordTable[i] = *(DeviceRecord *)item[1];
		}
	}

	_deviceRecordTable[written].name[0] = 0;
	*count = _records._count;
	return _deviceRecordTable;
}

char **DeviceList::getNames(int *count) {
	*count = 0;

	ListNode *head = _registry._head;

	if (!head) {
		return _deviceNames;
	}

	do {
		if (*count >= 64) {
			warning("DeviceList::getNames(): too many devices");
			break;
		}

		DeviceRegistryEntry *entry = reinterpret_cast<DeviceRegistryEntry *>(head);

		_deviceNames[(*count)++] = entry->name;
		head = head->_next;
	} while (head);

	return _deviceNames;
}

RenderInterfaceBase *DeviceList::selectByName(char *name, int flag) {
	ListNode *head = _registry._head;
	int index = 0;

	while (head) {
		DeviceRegistryEntry *entry = reinterpret_cast<DeviceRegistryEntry *>(head);
		bool found = false;

		if (flag == -1) {
			found = !scumm_stricmp(entry->name, name);
		} else if (flag >= 0 && flag == index) {
			found = true;
		}

		if (found) {
			entry->renderInterface->selectDevice(name, -1);
			_selectedRenderInterface = entry->renderInterface;
			return entry->renderInterface;
		}

		head = head->_next;
		index++;
	}

	_selectedRenderInterface = nullptr;
	return nullptr;
}

int DeviceList::enumerate() {
	if (!_deviceModeTable) {
		if (enumerateDevices(stubReturnZero) < 0) {
			_api->_debugLog.error("DX7: Can't Enumerate System Devices");
			return 0;
		}

		getDevices(&_deviceModeTable, &_deviceModeCount);
	}

	return 1;
}

char DeviceList::selectByName(char *name) {
	enumerate();

	for (int32 i = 0; i < _deviceModeCount; i++) {
		if (!scumm_stricmp(_deviceModeTable[i].name, name)) {
			_selectedDeviceIndex = i;
			return 1;
		}
	}

	_selectedDeviceIndex = 0;
	return 0;
}

DisplayModeRecord *DeviceList::findMode(int width, int height, int bits) {
	AdapterRecord *adapter = &_deviceModeTable[_selectedDeviceIndex];
	DisplayModeRecord *modes = adapter->modes;

	if (!modes) {
		return nullptr;
	}

	for (uint32 i = 0; i < adapter->modeCount; i++) {
		if ((int)modes[i].width == width && (int)modes[i].height == height && (int)modes[i].bitsPerPixel == bits) {
			return &modes[i];
		}
	}

	return nullptr;
}

int DeviceList::compareModes(const void *left, const void *right) {
	const DisplayModeRecord *first = (const DisplayModeRecord *)left;
	const DisplayModeRecord *second = (const DisplayModeRecord *)right;

	if (first->width < second->width) {
		return -1;
	}

	if (first->width > second->width) {
		return 1;
	}

	if (first->height < second->height) {
		return -1;
	}

	if (first->height > second->height) {
		return 1;
	}

	if (second->bitsPerPixel <= first->bitsPerPixel) {
		return second->bitsPerPixel < first->bitsPerPixel;
	}

	return -1;
}

int32 DeviceList::enumerateDevices(DeviceFilterFn callback) {
	HwDeviceFactory *factory = _api->_displayFramework._hwDeviceFactory;

	_enumerateCallback = callback;

	if (!factory) {
		warning("DeviceList::enumerateDevices(): no device factory");
		return kErrorNoDevices;
	}

	int32 driverCount = factory->getDriverCount();

	for (int32 i = 0; i < driverCount; i++) {
		deviceCallback(i);
	}

	if (_renderDevicesSeen) {
		return _renderDeviceCount != 0 ? 0 : (int32)0x81000003;
	}

	return kErrorNoDevices;
}

int DeviceList::deviceCallback(int driverIndex) {
	HwDeviceFactory *factory = _api->_displayFramework._hwDeviceFactory;
	HwDriverDesc driver;

	factory->getDriver(driverIndex, &driver);

	int32 deviceCount = factory->getRenderDeviceCount(driverIndex);

	if (deviceCount <= 0) {
		return 1;
	}

	DisplayModeRecord *modes = nullptr;
	uint32 modeCount = 0;
	int32 driverModes = factory->getDriverModeCount(driverIndex);

	for (int32 i = 0; i < driverModes; i++) {
		DisplayModeRecord record;

		memset((void *)&record, 0, sizeof(record));
		factory->getDriverMode(driverIndex, i, &record);
		modeCallback(&record, &modes, &modeCount);
	}

	qsort(modes, modeCount, sizeof(DisplayModeRecord), compareModes);

	for (int32 i = 0; i < deviceCount; i++) {
		HwRenderDeviceDesc device;

		factory->getRenderDevice(driverIndex, i, &device);
		renderDeviceCallback(driverIndex, i, &driver, &device, modes, modeCount);
	}

	if (modes) {
		delete[] modes;
	}

	return 1;
}

int DeviceList::modeCallback(const DisplayModeRecord *description, DisplayModeRecord **modes, uint32 *modeCount) {
	DisplayModeRecord *grown = new DisplayModeRecord[*modeCount + 1];

	for (uint32 i = 0; i < *modeCount; i++) {
		grown[i] = (*modes)[i];
	}

	if (*modes) {
		delete[] *modes;
	}

	grown[*modeCount] = *description;
	*modes = grown;
	++*modeCount;
	return 1;
}

int DeviceList::renderDeviceCallback(int driverIndex, int renderDeviceIndex, const HwDriverDesc *driver, const HwRenderDeviceDesc *device, const DisplayModeRecord *modeArray, uint32 modeArrayCount) {
	if (_renderDeviceCount >= 20) {
		warning("DeviceList::renderDeviceCallback(): too many render devices");
		return 1;
	}

	AdapterRecord *record = &_adapters[_renderDeviceCount];

	++_renderDevicesSeen;
	memset((void *)record, 0, sizeof(AdapterRecord));
	record->hardwareRaster = device->hardwareRaster ? 1 : 0;
	record->hardwareTransform = device->hardwareTransform ? 1 : 0;
	record->windowedPrimary = (driver->primary && driver->windowedCapable) ? 1 : 0;
	record->rendererKind = device->kind;
	record->driverIndex = driverIndex;
	record->renderDeviceIndex = renderDeviceIndex;
	record->renderBitDepths = device->renderBitDepths;
	record->modes = new DisplayModeRecord[modeArrayCount ? modeArrayCount : 1];
	record->primaryDriver = driver->primary;

	if (!driver->primary) {
		Common::strlcpy(record->name, driver->description, 39);
	} else {
		Common::strlcpy(record->name, device->name, 39);
	}

	if ((record->primaryDriver || record->hardwareRaster) && (!_enumerateCallback || _enumerateCallback() >= 0)) {
		for (uint32 i = 0; i < modeArrayCount; i++) {
			DisplayModeRecord mode = modeArray[i];
			uint32 bitDepths = record->renderBitDepths;
			bool accepted = false;

			if (mode.bitsPerPixel == 32) {
				accepted = (bitDepths & 0x100) != 0;
			} else if (mode.bitsPerPixel == 24) {
				accepted = (bitDepths & 0x200) != 0;
			} else if (mode.bitsPerPixel == 16 && (bitDepths & 0x400) != 0) {
				accepted = true;
			}

			if (accepted) {
				record->modes[record->modeCount] = mode;
				record->modeCount++;

				if ((mode.caps2 & 0x80000) != 0) {
					record->stereoCapable = 1;
				}
			}
		}

		if (record->modeCount) {
			for (uint32 i = 0; i < record->modeCount; i++) {
				DisplayModeRecord *mode = &record->modes[i];

				if (mode->width == 640 && mode->height == 480 && mode->bitsPerPixel == 16) {
					record->defaultMode = *mode;
					record->defaultModeIndex = i;
				}
			}

			record->isDefaultDevice = record->windowedPrimary;
			++_renderDeviceCount;
			return 1;
		}
	}

	delete[] record->modes;
	record->modes = nullptr;
	return 1;
}

int DeviceList::freeModeArrays() {
	for (int32 i = 0; i < _renderDeviceCount; i++) {
		if (_adapters[i].modes) {
			delete[] _adapters[i].modes;
			_adapters[i].modes = nullptr;
		}
	}

	return _renderDeviceCount;
}

AdapterRecord *DeviceList::getDevices(AdapterRecord **devices, int *count) {
	if (devices) {
		*devices = _adapters;
	}

	if (count) {
		*count = _renderDeviceCount;
	}

	return _adapters;
}

int DeviceList::chooseDefaultDevice(AdapterRecord **chosen, char flag) {
	if (!chosen) {
		return kErrorInvalidArgument;
	}

	AdapterRecord *devices;
	int count;

	getDevices(&devices, &count);

	AdapterRecord *reference = nullptr;
	AdapterRecord *software = nullptr;
	AdapterRecord *hardware = nullptr;
	AdapterRecord *hardwareTnl = nullptr;

	for (int i = 0; i < count; i++) {
		AdapterRecord *adapter = &devices[i];

		if (adapter->windowedPrimary) {
			if (adapter->hardwareRaster) {
				if (adapter->rendererKind == kHwRendererHardwareTnl) {
					hardwareTnl = adapter;
				} else {
					hardware = adapter;
				}
			} else if (adapter->rendererKind == kHwRendererReference) {
				reference = adapter;
			} else {
				software = adapter;
			}
		}
	}

	int result = flag & 1;

	if ((flag & 1) != 0 || !hardwareTnl) {
		if ((flag & 1) != 0 || !hardware) {
			if (software) {
				*chosen = software;
				software->isDefaultDevice = 1;
				return 0;
			}

			if (reference) {
				*chosen = reference;
				reference->isDefaultDevice = 1;
				return 0;
			}

			return kErrorNoDefaultDevice;
		}

		*chosen = hardware;
		hardware->isDefaultDevice = 1;
		return result;
	}

	*chosen = hardwareTnl;
	hardwareTnl->isDefaultDevice = 1;
	return 0;
}

int32 DeviceList::stubReturnZero() {
	return 0;
}

DeviceList::DeviceList()
	: _registry(), _records() {
	_api = nullptr;
	_renderDeviceCount = 0;
	_deviceModeCount = 0;
	_deviceModeTable = nullptr;
	_selectedDeviceIndex = 0;
	_selectedRenderInterface = nullptr;
	_renderDevicesSeen = 0;
	_enumerateCallback = nullptr;
	memset((void *)_adapters, 0, sizeof(_adapters));
	memset((void *)_deviceRecordTable, 0, sizeof(_deviceRecordTable));
	memset(_deviceNames, 0, sizeof(_deviceNames));
}

DisplayFramework::DisplayFramework() {
	_api = nullptr;
	_hwDeviceFactory = nullptr;
	_frameworkFlags = 0;
	_predefinedWindow = nullptr;
	_displayWindow = nullptr;
	displayReleaseFunction = nullptr;
	_legacyDisplayFlags = 0;
	_backBufferCount = 0;
	_activeDisplayObject = 0;
	_applicationActive = 0;
	_lastOpenedDisplay = nullptr;
	_windowMessageHook = nullptr;
}

int DisplayFramework::convertPixelFormat(const uint32 *source, PixelFormat *destination) {
	destination->_bitsPerPixel = (uint8)source[3];
	destination->_bytesPerPixel = 0;
	destination->_flags = 0;
	destination->_palette = nullptr;

	if ((source[1] & 0x20) != 0) {
		destination->_bytesPerPixel = 1;
		destination->_flags = 1;
		destination->_bitsPerPixel = 8;
	}

	if (source[3] == 15) {
		destination->_bytesPerPixel = 2;
	}

	if (source[3] == 16) {
		destination->_bytesPerPixel = 2;
	}

	if (source[3] == 24) {
		destination->_bytesPerPixel = 3;
	}

	if (source[3] == 32) {
		destination->_bytesPerPixel = 4;
	}

	destination->_mask[0] = source[4];
	destination->_mask[1] = source[5];
	destination->_mask[2] = source[6];

	if ((source[1] & 1) != 0) {
		destination->_flags |= 2;
		destination->_mask[3] = source[7];
	} else {
		destination->_mask[3] = 0;
	}

	destination->_shift[3] = 0;
	destination->_bitCount[3] = 0;

	int result = 0;

	for (int i = 0; i < 4; i++) {
		destination->_bitCount[i] = 0;

		int bit = 1;

		for (int j = 0; j < destination->_bitsPerPixel; j++) {
			if ((bit & destination->_mask[i]) != 0) {
				destination->_bitCount[i]++;
			}

			bit *= 2;
		}

		result = getLowestBitIndex((int32)destination->_mask[i]);
		destination->_shift[i] = result;
	}

	return result;
}

HwTexture *DisplayFramework::createTextureSurface(int width, int height, const uint32 *descriptor, int flag) {
	HwTexture *texture = _api->_displayDevice->_renderDevice->createTexture(width, height, descriptor, flag);

	if (!texture) {
		_api->_debugLog.error("D3D5:Error Creating Surface");
		return nullptr;
	}

	return texture;
}

uint8 *DisplayFramework::lockSurface(HwTexture *surface, int flag) {
	if (!surface) {
		return nullptr;
	}

	uint8 *pixels = surface->lock(flag != 0);

	if (!pixels) {
		_api->_debugLog.error("dx_i:Error locking texture-pixmap in D3D5 Engine");
		return nullptr;
	}

	return pixels;
}

void DisplayFramework::unlockSurface(HwTexture *surface) {
	if (surface) {
		surface->unlock();
	}
}

int DisplayFramework::getSurfaceDesc(HwTexture *surface, TexelFormat *texelFormat, int *width, int *height, int *pitch, uint32 *descriptor) {
	if (width) {
		*width = surface->_width;
	}

	if (height) {
		*height = surface->_height;
	}

	if (pitch) {
		*pitch = surface->_pitch;
	}

	if (texelFormat) {
		memcpy(texelFormat->rawFormat, surface->_pixelFormat, sizeof(texelFormat->rawFormat));
		convertPixelFormat(surface->_pixelFormat, &texelFormat->format);
	}

	if (descriptor) {
		memcpy(descriptor, surface->_pixelFormat, 8 * sizeof(uint32));
	}

	return 1;
}

int32 DisplayFramework::shutdownEx() {
	_api->_debugLog.debug("osi:_ShutDown_");
	_api->callShutdownHook();

	int32 result = _api->_debugLog.debug("osi:_ShutDown_ Done.");
	DisplayDevice *device = _api->_displayDevice;

	if (device) {
		_api->_displayDevice = nullptr;
		device->release();
		delete device;
		_frameworkFlags = 0;
		return _api->_deviceList.freeModeArrays();
	}

	return result;
}

VideoModeTable *DisplayFramework::getVideoModesEx(int width, int height, const PixelFormat *format) {
	if (!_api->_deviceList.enumerate()) {
		return nullptr;
	}

	AdapterRecord *adapter = &_api->_deviceList._deviceModeTable[_api->_deviceList._selectedDeviceIndex];
	int32 entries = adapter->modeCount + 1;
	VideoModeTable *table = new VideoModeTable();

	table->count = entries;
	table->modes = new VideoMode[entries];

	for (int32 i = 0; i < entries; i++) {
		memset((void *)&table->modes[i], 0, sizeof(VideoMode));
	}

	for (uint32 i = 0; i < adapter->modeCount; i++) {
		const DisplayModeRecord *mode = &adapter->modes[i];

		if ((!width || (int)mode->width == width) && (!height || (int)mode->height == height) && (!format || mode->bitsPerPixel == format->_bitsPerPixel)) {
			VideoMode *entry = &table->modes[i];

			entry->index = i;
			entry->valid = 1;
			entry->width = mode->width;
			entry->height = mode->height;
			entry->refreshRate = mode->refreshRate;
			convertPixelFormat(mode->pixelFormat, &entry->format);
			_api->_debugLog.debug("gi7: Mode[%d] %dx%dx%d %d", i, entry->width, entry->height, entry->format._bitsPerPixel, entry->format._bytesPerPixel);
		}
	}

	return table;
}

int DisplayFramework::getSurfaceInfoEx(void *surface, PixelFormat *format, int *width, int *height, int *pitch) {
	int32 surfaceWidth;
	int32 surfaceHeight;
	int32 surfacePitch;
	uint32 descriptor[8];

	_api->_debugLog.debug("gi7: _GetSurfaceDesc_");

	if (!surface) {
		warning("DisplayFramework::getSurfaceInfoEx(): no surface");
		return 0;
	}

	((HwDevice *)surface)->getBackBufferInfo(&surfaceWidth, &surfaceHeight, &surfacePitch, descriptor);

	if (width) {
		*width = surfaceWidth;
	}

	if (height) {
		*height = surfaceHeight;
	}

	if (pitch) {
		*pitch = surfacePitch;
	}

	if (format) {
		convertPixelFormat(descriptor, format);
		_api->_debugLog.debug("gi7: SurfaceDesc: %dx%dx%d %d %d", surfaceWidth, surfaceHeight, format->_bitsPerPixel, format->_bytesPerPixel, surfacePitch);
	}

	return 1;
}

int32 DisplayFramework::windowProc(void *window, uint32 message, int parameter, uint32 extra) {
	if (_windowMessageHook) {
		_windowMessageHook(window, message, parameter, extra);
	}

	_api->_lastChar = 0;
	_api->_lastKey = 0;
	_api->_altModifier = 0;

	if (message > kMessageKeyDown) {
		if (message > kMessageLeftUp) {
			if (message == kMessageRightDown) {
				_api->_mouseButtonRight = 1;
				return 0;
			}

			if (message == kMessageRightUp) {
				_api->_mouseButtonRight = 0;
				return 0;
			}
		} else {
			switch (message) {
			case kMessageLeftUp:
				_api->_mouseButtonLeft = 0;
				return 0;

			case kMessageChar:
				_api->_altModifier = extra & 0x20000000;
				_api->_lastChar = parameter;

				if (_api->_charHook) {
					_api->_charHook(&_api->_lastChar);
				}

				return 0;

			case kMessageMouseMove:
				_api->_mouseX = (uint16)extra;
				_api->_mouseY = (int)(extra >> 16);
				return 0;

			case kMessageLeftDown:
				_api->_mouseButtonLeft = 1;
				return 0;

			default:
				break;
			}
		}

		return 0;
	}

	if (message == kMessageKeyDown) {
		if (parameter == 123 && _api->_quitOnF12) {
			_api->_debugLog.debug("gi: VK_F12 Pressed in Window Handler!");
			_api->_quitRequested = true;
		}

		_api->_lastKey = parameter;

		if (_api->_keyHook) {
			_api->_keyHook(&_api->_lastKey);
		}

		return 0;
	}

	switch (message) {
	case kMessageCreate:
		return 0;

	case kMessageDestroy:
		_api->_debugLog.debug("gi: WM_DESTROY Message in Window Handler!");

		if (displayReleaseFunction) {
			(this->*displayReleaseFunction)();
		}

		displayReleaseFunction = nullptr;
		_api->_quitRequested = true;
		return 0;

	case kMessageMove:
		if (_api->_display && _api->_display->_windowed) {
			_api->_display->setPosition((int16)(extra & 0xFFFF), (int16)(extra >> 16));
		}

		return 0;

	case kMessageActivate:
		_api->activateHook(window, parameter);
		return 1;

	case kMessageClose:
		if (_api->_closeDeferred) {
			_api->_closePending = true;
			return 0;
		}

		if (_api->_quitCallback) {
			_api->_quitCallback();
		}

		if (displayReleaseFunction) {
			(this->*displayReleaseFunction)();
		}

		displayReleaseFunction = nullptr;
		_api->_quitRequested = true;
		return 0;

	case kMessageActivateApplication:
		_applicationActive = parameter;
		return 0;

	case kMessageSetCursor:
		return 1;

	default:
		break;
	}

	return 0;
}

int DisplayFramework::openDeviceWindow(int x, int y, int width, int height, int flag) {
	if (_api->_displayDevice) {
		return 1;
	}

	_api->_displayDevice = new DisplayDevice(_api);
	displayReleaseFunction = &DisplayFramework::shutdownEx;

	if (_predefinedWindow) {
		_api->_debugLog.error("d7: Open Window using predefinedwindow");
		_displayWindow = _predefinedWindow;
	} else if (!flag) {
		_api->_debugLog.error("d7: Open Window using framework");
		_displayWindow = &_api->_displayDevice->_primaryToken;
	} else {
		_api->_debugLog.error("d7: Open Screen using framework");
		_displayWindow = &_api->_displayDevice->_primaryToken;
	}

	_windowRect = Common::Rect(0, 0, (int16)width, (int16)height);

	int result = _api->_deviceList.enumerate();

	if (!result) {
		return result;
	}

	DisplayModeRecord *mode = nullptr;
	uint32 initFlags;

	if (flag) {
		_frameworkFlags |= 1;
		mode = _api->_deviceList.findMode(width, height, flag);

		if (!mode) {
			return _api->_debugLog.error("Can't Find %dx%dx%d", width, height, flag);
		}

		initFlags = _frameworkFlags;
	} else {
		initFlags = _frameworkFlags & 0xFFFFFFF6 | 8;
		_frameworkFlags = initFlags;
	}

	AdapterRecord *adapter = &_api->_deviceList._deviceModeTable[_api->_deviceList._selectedDeviceIndex];

	if (_api->_displayDevice->init(_displayWindow, adapter, mode, initFlags) < 0) {
		_api->_debugLog.fatalError("DirectX 7 Display System can't be activated %x  %d", _displayWindow, mode);
	}

	return 1;
}

DisplayBase *DisplayFramework::createDisplayEx(int x, int y, int width, int height, int bits) {
	DisplayEx *display = new DisplayEx();

	display->_api = _api;
	_api->_debugLog.error("dx_OpenGfx");

	if (!openDeviceWindow(x, y, width, height, bits)) {
		delete display;
		return nullptr;
	}

	DisplayDevice *device = _api->_displayDevice;

	_api->_debugLog.error("InitDX7Win Ok");
	getSurfaceInfoEx(device->_backSurface, &display->_format, &display->_width, &display->_height, &display->_pitch);

	if (!bits) {
		display->_windowed = 1;
	}

	display->_window = _displayWindow;

	if (_predefinedWindow) {
		_api->_debugLog.error("Predefined Window is present");
	} else {
		_api->_debugLog.error("Predefined Window is Zero");
	}

	display->_block.drawObject = device->_drawObject;
	display->_block.primarySurface = device->_primarySurface;
	display->_block.backSurface = device->_backSurface;

	if (display->_windowed) {
		display->_block.flags |= 1;
	}

	_api->_debugLog.error("Window corretta %x", display);
	return display;
}

DisplayBase::DisplayBase() {
	_api = nullptr;
	_width = 0;
	_height = 0;
	_pitch = 0;
	memset((void *)&_format, 0, sizeof(_format));
	_format._flags = 0;
	_format._palette = nullptr;
	_windowed = 0;
	_closeFlag = 0;
	_paletteSet = 0;
	_lockedSurface = nullptr;
	_originOffset = 0;
	_window = nullptr;
}

Graphics::PixelFormat DisplayBase::toGraphicsFormat(const PixelFormat &format) {
	return Graphics::PixelFormat(format._bytesPerPixel, (uint8)format._bitCount[0], (uint8)format._bitCount[1], (uint8)format._bitCount[2], (uint8)format._bitCount[3], (uint8)format._shift[0], (uint8)format._shift[1], (uint8)format._shift[2], (uint8)format._shift[3]);
}

DisplayBase *DisplayBase::stubReturnThis() {
	return this;
}

int DisplayBase::setPosition(int x, int y) {
	return 0;
}

int DisplayBase::present(int flag) {
	return 0;
}

int DisplayBase::blitRect(const uint8 *source, int sourcePitch, int x, int y, int rectWidth, int rectHeight) {
	uint8 *buffer = lock(0);

	if (!buffer) {
		warning("DisplayBase::blitRect(): no buffer");
		return 0;
	}

	uint8 *destination = buffer + y * _pitch + x * _format._bytesPerPixel;

	for (int i = 0; i < rectHeight; i++) {
		memcpy(destination, source, rectWidth * _format._bytesPerPixel);
		destination += _pitch;
		source += sourcePitch;
	}

	return unlock(0);
}

int DisplayBase::clear() {
	uint8 *buffer = lock(0);

	if (!buffer) {
		warning("DisplayBase::clear(): no buffer");
		return 0;
	}

	for (int i = 0; i < _height; i++) {
		memset(buffer, 0, _width * _format._bytesPerPixel);
		buffer += _pitch;
	}

	return unlock(0);
}

void *DisplayBase::getFramework(int index) {
	return nullptr;
}

uint8 *DisplayBase::lock(int flag) {
	return nullptr;
}

int DisplayBase::unlock(int flag) {
	return 0;
}

void *DisplayBase::getObject(int index) {
	return nullptr;
}

int DisplayBase::close() {
	return 0;
}

int DisplayEx::setPosition(int x, int y) {
	int result = _windowed;

	if (result) {
		_originOffset = y * _pitch + x * _format._bytesPerPixel;
		return _api->_displayDevice->setViewRect(x, y);
	}

	_originOffset = 0;
	return result;
}

uint8 *DisplayEx::lock(int flag) {
	DisplayDevice *device = _api->_displayDevice;
	bool primary = flag > 1;
	int32 surfacePitch = 0;
	uint8 *buffer = device->_renderDevice->lockSurface(primary, (flag & 1) != 0, &surfacePitch);

	if (!buffer) {
		_api->_debugLog.error("Lock: Error Locking Surface");
		return nullptr;
	}

	if (primary) {
		_lockedSurface = &device->_primaryToken;
	} else {
		_lockedSurface = device->_backSurface;
	}

	if (!_windowed) {
		return buffer;
	}

	if (_api->_displayFramework._activeDisplayObject) {
		return buffer + _originOffset;
	}

	return buffer;
}

int DisplayEx::unlock(int flag) {
	DisplayDevice *device = _api->_displayDevice;

	if (_lockedSurface) {
		device->_renderDevice->unlockSurface(_lockedSurface == &device->_primaryToken);
		_lockedSurface = nullptr;
	}

	return 1;
}

int DisplayEx::present(int flag) {
	if (_api->_displayFramework._predefinedWindow) {
		setPosition(0, 0);
	}

	if (_api->_displayDevice->present() == kSurfaceLost) {
		_api->_displayDevice->restoreAllSurfaces();
	}

	return 1;
}

int DisplayEx::close() {
	int result = _closeFlag;

	if (result) {
		_closeFlag = 0;
		unlock(0);
		_api->_displayFramework.windowProc(_window, kMessageClose, 0, 0);
		return 1;
	}

	return result;
}

void *DisplayEx::getObject(int index) {
	DisplayDevice *device = _api->_displayDevice;

	switch (index) {
	case 1:
		return &_api->_displayDevice;

	case 2:
		return &device->_primaryToken;

	case 3:
		return device->_backSurface;

	case 4:
		return _window;

	default:
		break;
	}

	return nullptr;
}

void *DisplayEx::getFramework(int index) {
	return _api->_displayDevice;
}

DisplayDevice::DisplayDevice(E3dApi *apiPointer) {
	_api = apiPointer;
	_window = nullptr;
	_fullscreen = 0;
	_stereo = 0;
	_width = 0;
	_height = 0;
	_primarySurface = nullptr;
	_backSurface = nullptr;
	_rightSurface = nullptr;
	_depthSurface = nullptr;
	_primaryToken = 0;
	_renderDevice = nullptr;
	_drawObject = nullptr;
	_renderObject = nullptr;
	_depthMemoryFlag = 0;
	_depthKind = 0;
	_textureCapsFlags = 0;
	_minTextureWidth = 0;
	_minTextureHeight = 0;
	_maxTextureWidth = 0;
	_maxTextureHeight = 0;
	_maxTextureBlendStages = 0;
	_viewportX = 0;
	_viewportY = 0;
	_viewportWidth = 0;
	_viewportHeight = 0;

	for (int i = 0; i < 16; i++) {
		_worldMatrix[i] = 0.0f;
		_viewMatrix[i] = 0.0f;
		_projectionMatrix[i] = 0.0f;
	}

	for (int i = 0; i < 4; i++) {
		_worldMatrix[5 * i] = 1.0f;
		_viewMatrix[5 * i] = 1.0f;
		_projectionMatrix[5 * i] = 1.0f;
	}
}

int DisplayDevice::release() {
	if (_drawObject) {
		_renderDevice->bindWindow(_window, false, false);
	}

	if (_renderDevice) {
		delete _renderDevice;
	}

	_renderDevice = nullptr;
	_backSurface = nullptr;
	_rightSurface = nullptr;
	_depthSurface = nullptr;
	_primarySurface = nullptr;
	_renderObject = nullptr;
	_drawObject = nullptr;
	return 0;
}

int DisplayDevice::init(void *windowHandle, const AdapterRecord *adapter, DisplayModeRecord *mode, int flag) {
	if (!windowHandle || !adapter || (!mode && (flag & 1) != 0)) {
		return kErrorInvalidArgument;
	}

	_window = windowHandle;
	_stereo = 0;
	_fullscreen = flag & 1;

	if ((flag & 2) != 0 && (flag & 1) != 0 && (mode->caps2 & 0x80000) != 0) {
		_stereo = 1;
	}

	int result = create(adapter, mode, flag);

	if (result >= 0) {
		return 0;
	}

	release();
	return result;
}

int DisplayDevice::create(const AdapterRecord *adapter, DisplayModeRecord *mode, int flag) {
	if (adapter->rendererKind == kHwRendererHardware) {
		_depthMemoryFlag = 0x4000;
	} else if (adapter->rendererKind == kHwRendererHardwareTnl) {
		_depthMemoryFlag = 0x4000;
	} else {
		_depthMemoryFlag = 2048;
	}

	int result = createDevice(adapter, (char)flag);

	if (result >= 0) {
		result = (flag & 1) != 0 ? createFullscreenSurfaces(mode) : createWindowedSurfaces();

		if (result >= 0) {
			result = createRenderDevice(adapter);

			if (result >= 0) {
				if ((flag & 4) != 0) {
					result = createDepthBuffer(adapter);
				}

				return result >= 0 ? 0 : result;
			}
		}
	}

	return result;
}

int DisplayDevice::createDevice(const AdapterRecord *adapter, char flag) {
	HwDeviceFactory *factory = _api->_displayFramework._hwDeviceFactory;

	if (!factory) {
		warning("DisplayDevice::createDevice(): no device factory");
		return kErrorCreateDevice;
	}

	_renderDevice = factory->createDevice(adapter->driverIndex, adapter->renderDeviceIndex);

	if (!_renderDevice) {
		return kErrorCreateDevice;
	}

	_drawObject = _renderDevice;

	if (!_renderDevice->bindWindow(_window, _fullscreen != 0, (flag & 8) == 0)) {
		return kErrorBindWindow;
	}

	return _renderDevice->getDisplayBits() > 8 ? 0 : kErrorDisplayDepth;
}

int DisplayDevice::createFullscreenSurfaces(DisplayModeRecord *mode) {
	_viewRect = Common::Rect(0, 0, (int16)mode->width, (int16)mode->height);
	_width = _viewRect.right - _viewRect.left;
	_height = _viewRect.bottom - _viewRect.top;

	bool standardMode = false;

	if (_width == 320 && _height == 200) {
		standardMode = mode->bitsPerPixel == 8;
	}

	if (!_renderDevice->setDisplayMode(_width, _height, mode->bitsPerPixel, mode->refreshRate, standardMode)) {
		return kErrorDisplayMode;
	}

	if (!_renderDevice->createSurfaces(_width, _height, true, _stereo != 0)) {
		return kErrorSurfaces;
	}

	_primarySurface = &_primaryToken;
	_backSurface = _renderDevice;

	if (_stereo) {
		_rightSurface = _renderDevice;
	}

	return 0;
}

int DisplayDevice::createWindowedSurfaces() {
	_viewRect = _api->_displayFramework._windowRect;
	_width = _viewRect.right - _viewRect.left;
	_height = _viewRect.bottom - _viewRect.top;

	if (!_renderDevice->createSurfaces(_width, _height, false, false)) {
		return kErrorSurfaces;
	}

	_primarySurface = &_primaryToken;
	_backSurface = _renderDevice;
	return 0;
}

int DisplayDevice::createRenderDevice(const AdapterRecord *adapter) {
	_renderObject = _renderDevice;

	if (!_renderObject) {
		return kErrorRenderObject;
	}

	if (!_renderDevice) {
		return kErrorRenderDevice;
	}

	_viewportX = 0;
	_viewportY = 0;
	_viewportWidth = _width;
	_viewportHeight = _height;

	if (_renderDevice->setViewport(0, 0, _width, _height) < 0) {
		return kErrorViewport;
	}

	HwDeviceDesc description;

	_renderDevice->getDeviceDesc(&description);
	_textureCapsFlags = description.textureAddressCaps;
	_minTextureWidth = description.minTextureWidth;
	_minTextureHeight = description.minTextureHeight;
	_maxTextureWidth = description.maxTextureWidth;
	_maxTextureHeight = description.maxTextureHeight;
	_maxTextureBlendStages = (uint16)description.maxTextureBlendStages;
	return 0;
}

int DisplayDevice::createDepthBuffer(const AdapterRecord *adapter) {
	HwDeviceDesc description;

	_renderDevice->getDeviceDesc(&description);

	if ((description.rasterCaps & 0x8000) != 0) {
		return 0;
	}

	_depthKind = 1;

	if ((description.rasterCaps & 0x40000) != 0) {
		_depthKind = 2;
	}

	int32 backWidth;
	int32 backHeight;
	int32 backPitch;
	uint32 descriptor[8];

	_renderDevice->getBackBufferInfo(&backWidth, &backHeight, &backPitch, descriptor);

	bool videoMemory = _depthMemoryFlag == 0x4000;

	if (!_renderDevice->createDepthBuffer((int32)descriptor[3], videoMemory, _stereo != 0)) {
		if (!_renderDevice->createDepthBuffer(16, videoMemory, _stereo != 0)) {
			return kErrorDepthBuffer;
		}
	}

	_depthSurface = _renderDevice;
	return 0;
}

int DisplayDevice::restoreAllSurfaces() {
	_renderDevice->restoreSurfaces();
	return 0;
}

int DisplayDevice::setViewRect(int x, int y) {
	if (_fullscreen != 1) {
		_viewRect = Common::Rect((int16)x, (int16)y, (int16)(x + _width), (int16)(y + _height));
		return 1;
	}

	return 0;
}

int DisplayDevice::resize(int newWidth, int newHeight) {
	if (!_renderDevice || _fullscreen || newWidth <= 0 || newHeight <= 0) {
		return kErrorInvalidArgument;
	}

	_api->_displayFramework._windowRect = Common::Rect(0, 0, (int16)newWidth, (int16)newHeight);

	int result = createWindowedSurfaces();
	if (result < 0) {
		return result;
	}

	_viewportX = 0;
	_viewportY = 0;
	_viewportWidth = _width;
	_viewportHeight = _height;

	if (_renderDevice->setViewport(0, 0, _width, _height) < 0) {
		return kErrorViewport;
	}

	return 0;
}

int DisplayDevice::present() {
	if (!_primarySurface) {
		return kErrorNoPrimary;
	}

	if (!_fullscreen) {
		int32 rect[4];

		rect[0] = _viewRect.left;
		rect[1] = _viewRect.top;
		rect[2] = _viewRect.right;
		rect[3] = _viewRect.bottom;
		return _renderDevice->present(rect, false, false);
	}

	return _renderDevice->present(nullptr, true, _stereo != 0);
}

void DisplayDevice::setTransform(int state, const float *matrix) {
	float *target = nullptr;

	if (state == kHwTransformWorld) {
		target = _worldMatrix;
	} else if (state == kHwTransformView) {
		target = _viewMatrix;
	} else if (state == kHwTransformProjection) {
		target = _projectionMatrix;
	}

	if (!target) {
		warning("DisplayDevice::setTransform(): unknown transform state %d", state);
		return;
	}

	for (int i = 0; i < 16; i++) {
		target[i] = matrix[i];
	}

	if (_renderDevice) {
		_renderDevice->setTransform(state, matrix);
	}
}

} // End of namespace E3d
} // End of namespace ZeroComico
