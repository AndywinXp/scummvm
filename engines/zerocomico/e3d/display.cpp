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

namespace {

const int32 kErrorInvalidArgument = -2147024809;
const int32 kErrorCreateDevice = -2113929215;
const int32 kErrorBindWindow = -2113929214;
const int32 kErrorRenderObject = -2113929213;
const int32 kErrorRenderDevice = -2113929212;
const int32 kErrorDepthBuffer = -2113929211;
const int32 kErrorViewport = -2113929209;
const int32 kErrorSurfaces = -2113929208;
const int32 kErrorDisplayMode = -2113929206;
const int32 kErrorNoPrimary = -2113929201;
const int32 kErrorDisplayDepth = -2113929202;
const int32 kErrorNoDevices = -2130706430;
const int32 kErrorNoDefaultDevice = -2130706428;
const int32 kSurfaceLost = -2005532222;

} // End of anonymous namespace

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
	memset(deviceRecords, 0, sizeof(deviceRecords));
	deviceCount = 0;
	devicesEnumerated = false;
	depthScanExtent[0] = 0.0f;
	depthScanExtent[1] = 0.0f;
	depthScanReciprocal[0] = 0.0f;
	depthScanReciprocal[1] = 0.0f;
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
	field14 = 0;
	field18 = 0;
	flags = 0;
}

DisplayDriver::DisplayDriver(E3dApi *apiPointer, const char *driverString) {
	api = apiPointer;
	kind = 0;
	parseDriverString(driverString);
}

int DisplayDriver::parseDriverString(const char *driverString) {
	Tokenizer tokenizer;
	char token[1024];

	kind = 3;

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
								api->displayFramework.frameworkFlags |= kDisplayStereo;
							}
						} else {
							api->displayFramework.legacyDisplayFlags |= 2;
							api->displayFramework.backBufferCount = 1;
						}
					} else {
						kind = 2;
					}
				} else {
					kind = 4;
				}
			} else {
				kind = 3;
			}
		} else {
			kind = 1;
		}
	}

	return (int)tokenizer.close();
}

VideoModeTable *DisplayDriver::queryModes(int width, int height, const PixelFormat *format) {
	if (kind == 4) {
		return api->displayFramework.getVideoModesEx(width, height, format);
	}

	if (kind == 1 || kind == 3) {
		::warning("DisplayDriver::queryModes(): driver kind %d is not supported", kind);
	}

	return nullptr;
}

DisplayBase *DisplayDriver::openFullscreenFromRecord(const VideoMode *record) {
	DisplayFramework *framework = &api->displayFramework;

	if (kind == 4) {
		DisplayBase *result = framework->createDisplayEx(0, 0, record->width, record->height, record->format.bitsPerPixel);

		framework->lastOpenedDisplay = result;
		return result;
	}

	if (kind == 1 || kind == 3) {
		::warning("DisplayDriver::openFullscreenFromRecord(): driver kind %d is not supported", kind);
	}

	return nullptr;
}

DisplayBase *DisplayDriver::openFullscreen(int width, int height, int bits) {
	DisplayFramework *framework = &api->displayFramework;

	if (kind == 4) {
		DisplayBase *result = framework->createDisplayEx(0, 0, width, height, bits);

		framework->lastOpenedDisplay = result;
		return result;
	}

	if (kind == 1 || kind == 3) {
		::warning("DisplayDriver::openFullscreen(): driver kind %d is not supported", kind);
	}

	return nullptr;
}

DisplayBase *DisplayDriver::openWindowFromRecord(int x, int y, const PixelFormat *format) {
	DisplayFramework *framework = &api->displayFramework;

	if (kind == 4) {
		DisplayBase *result = framework->createDisplayEx(0, 0, x, y, format->bitsPerPixel);

		framework->lastOpenedDisplay = result;
		return result;
	}

	if (kind == 1 || kind == 3) {
		::warning("DisplayDriver::openWindowFromRecord(): driver kind %d is not supported", kind);
	}

	return nullptr;
}

DisplayBase *DisplayDriver::openWindow(int x, int y, int width, int height) {
	DisplayFramework *framework = &api->displayFramework;

	if (kind == 4) {
		DisplayBase *result = framework->createDisplayEx(x, y, width, height, 0);

		framework->lastOpenedDisplay = result;
		return result;
	}

	if (kind == 1 || kind == 3) {
		::warning("DisplayDriver::openWindow(): driver kind %d is not supported", kind);
	}

	return nullptr;
}

int DeviceList::registerDevices(RenderInterfaceBase *renderInterface) {
	if (!renderInterface) {
		records.clear(false);
		registry.clear(false);
		::warning("DeviceList::registerDevices(): no render interface");
		return 0;
	}

	int count = 0;
	DeviceRecord **names = renderInterface->queryDevices(&count);

	if (names) {
		for (int i = 0; i < count; i++) {
			DeviceRegistryEntry *entry = new DeviceRegistryEntry();

			entry->node.key = entry->name;
			entry->node.value = entry;
			entry->node.prev = nullptr;
			entry->node.next = nullptr;
			Common::strlcpy(entry->name, names[i]->name, sizeof(entry->name));
			entry->renderInterface = renderInterface;
			entry->deviceIndex = i;
			registry.append(entry, 0);
		}

		free(names);
	}

	List *deviceListSource = renderInterface->getDeviceName();

	if (deviceListSource) {
		return records.appendCopy(deviceListSource, 0, nullptr, true, 1) != nullptr;
	}

	return 0;
}

DeviceRecord *DeviceList::getRecords(int *count) {
	int32 written = 0;

	if (records.count) {
		bool valid = false;
		ListIterator iterator;

		iterator.list = &records;
		iterator.valid = false;

		for (int32 i = 0;; i++) {
			if (!valid) {
				iterator.init(0, nullptr, true, 1);
			}

			void **item = (iterator.*iterator.nextFunc)();

			valid = item != nullptr;
			iterator.valid = valid;

			if (!item) {
				break;
			}

			if (i >= 63) {
				::warning("DeviceList::getRecords(): too many device records");
				break;
			}

			written++;
			deviceRecordTable[i] = *static_cast<DeviceRecord *>(item[1]);
		}
	}

	deviceRecordTable[written].name[0] = 0;
	*count = records.count;
	return deviceRecordTable;
}

char **DeviceList::getNames(int *count) {
	*count = 0;

	ListNode *head = registry.head;

	if (!head) {
		return deviceNames;
	}

	do {
		if (*count >= 64) {
			::warning("DeviceList::getNames(): too many devices");
			break;
		}

		DeviceRegistryEntry *entry = reinterpret_cast<DeviceRegistryEntry *>(head);

		deviceNames[(*count)++] = entry->name;
		head = head->next;
	} while (head);

	return deviceNames;
}

RenderInterfaceBase *DeviceList::selectByName(char *name, int flag) {
	ListNode *head = registry.head;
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
			selectedRenderInterface = entry->renderInterface;
			return entry->renderInterface;
		}

		head = head->next;
		index++;
	}

	selectedRenderInterface = nullptr;
	return nullptr;
}

int DeviceList::enumerate() {
	if (!deviceModeTable) {
		if (enumerateDevices(stubReturnZero) < 0) {
			api->debugLog.error("DX7: Can't Enumerate System Devices");
			return 0;
		}

		getDevices(&deviceModeTable, &deviceModeCount);
	}

	return 1;
}

char DeviceList::selectByName(char *name) {
	enumerate();

	for (int32 i = 0; i < deviceModeCount; i++) {
		if (!scumm_stricmp(deviceModeTable[i].name, name)) {
			selectedDeviceIndex = i;
			return 1;
		}
	}

	selectedDeviceIndex = 0;
	return 0;
}

DisplayModeRecord *DeviceList::findMode(int width, int height, int bits) {
	AdapterRecord *adapter = &deviceModeTable[selectedDeviceIndex];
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

int DeviceList::compareModes(const void *a, const void *b) {
	const DisplayModeRecord *first = static_cast<const DisplayModeRecord *>(a);
	const DisplayModeRecord *second = static_cast<const DisplayModeRecord *>(b);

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
	HwDeviceFactory *factory = api->displayFramework.hwDeviceFactory;

	enumerateCallback = callback;

	if (!factory) {
		::warning("DeviceList::enumerateDevices(): no device factory");
		return kErrorNoDevices;
	}

	int32 driverCount = factory->getDriverCount();

	for (int32 i = 0; i < driverCount; i++) {
		deviceCallback(i);
	}

	if (renderDevicesSeen) {
		return renderDeviceCount != 0 ? 0 : (int32)0x81000003;
	}

	return kErrorNoDevices;
}

int DeviceList::deviceCallback(int driverIndex) {
	HwDeviceFactory *factory = api->displayFramework.hwDeviceFactory;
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

		memset(&record, 0, sizeof(record));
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
	if (renderDeviceCount >= 20) {
		::warning("DeviceList::renderDeviceCallback(): too many render devices");
		return 1;
	}

	AdapterRecord *record = &adapters[renderDeviceCount];

	++renderDevicesSeen;
	memset(record, 0, sizeof(AdapterRecord));
	record->hardwareRaster = device->hardwareRaster ? 1 : 0;
	record->hardwareTransform = device->hardwareTransform ? 1 : 0;
	record->field4CC = (driver->primary && driver->windowedCapable) ? 1 : 0;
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

	if ((record->primaryDriver || record->hardwareRaster) && (!enumerateCallback || enumerateCallback() >= 0)) {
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

			record->field498 = record->field4CC;
			++renderDeviceCount;
			return 1;
		}
	}

	delete[] record->modes;
	record->modes = nullptr;
	return 1;
}

int DeviceList::freeModeArrays() {
	for (int32 i = 0; i < renderDeviceCount; i++) {
		if (adapters[i].modes) {
			delete[] adapters[i].modes;
			adapters[i].modes = nullptr;
		}
	}

	return renderDeviceCount;
}

AdapterRecord *DeviceList::getDevices(AdapterRecord **devices, int *count) {
	if (devices) {
		*devices = adapters;
	}

	if (count) {
		*count = renderDeviceCount;
	}

	return adapters;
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

		if (adapter->field4CC) {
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
				software->field498 = 1;
				return 0;
			}

			if (reference) {
				*chosen = reference;
				reference->field498 = 1;
				return 0;
			}

			return kErrorNoDefaultDevice;
		}

		*chosen = hardware;
		hardware->field498 = 1;
		return result;
	}

	*chosen = hardwareTnl;
	hardwareTnl->field498 = 1;
	return 0;
}

int32 DeviceList::stubReturnZero() {
	return 0;
}

DeviceList::DeviceList()
	: registry(), records() {
	api = nullptr;
	renderDeviceCount = 0;
	deviceModeCount = 0;
	deviceModeTable = nullptr;
	selectedDeviceIndex = 0;
	selectedRenderInterface = nullptr;
	renderDevicesSeen = 0;
	enumerateCallback = nullptr;
	memset(adapters, 0, sizeof(adapters));
	memset(deviceRecordTable, 0, sizeof(deviceRecordTable));
	memset(deviceNames, 0, sizeof(deviceNames));
}

DisplayFramework::DisplayFramework() {
	api = nullptr;
	hwDeviceFactory = nullptr;
	frameworkFlags = 0;
	predefinedWindow = nullptr;
	displayWindow = nullptr;
	displayReleaseFunction = nullptr;
	legacyDisplayFlags = 0;
	backBufferCount = 0;
	activeDisplayObject = 0;
	applicationActive = 0;
	lastOpenedDisplay = nullptr;
	windowMessageHook = nullptr;
}

int DisplayFramework::convertPixelFormat(const uint32 *source, PixelFormat *destination) {
	destination->bitsPerPixel = (uint8)source[3];
	destination->bytesPerPixel = 0;
	destination->flags = 0;
	destination->palette = nullptr;

	if ((source[1] & 0x20) != 0) {
		destination->bytesPerPixel = 1;
		destination->flags = 1;
		destination->bitsPerPixel = 8;
	}

	if (source[3] == 15) {
		destination->bytesPerPixel = 2;
	}

	if (source[3] == 16) {
		destination->bytesPerPixel = 2;
	}

	if (source[3] == 24) {
		destination->bytesPerPixel = 3;
	}

	if (source[3] == 32) {
		destination->bytesPerPixel = 4;
	}

	destination->mask[0] = source[4];
	destination->mask[1] = source[5];
	destination->mask[2] = source[6];

	if ((source[1] & 1) != 0) {
		destination->flags |= 2;
		destination->mask[3] = source[7];
	} else {
		destination->mask[3] = 0;
	}

	destination->shift[3] = 0;
	destination->bitCount[3] = 0;

	int result = 0;

	for (int i = 0; i < 4; i++) {
		destination->bitCount[i] = 0;

		int bit = 1;

		for (int j = 0; j < destination->bitsPerPixel; j++) {
			if ((bit & destination->mask[i]) != 0) {
				destination->bitCount[i]++;
			}

			bit *= 2;
		}

		result = getLowestBitIndex((int32)destination->mask[i]);
		destination->shift[i] = result;
	}

	return result;
}

HwTexture *DisplayFramework::createTextureSurface(int width, int height, const uint32 *descriptor, int flag) {
	HwTexture *texture = api->displayDevice->renderDevice->createTexture(width, height, descriptor, flag);

	if (!texture) {
		api->debugLog.error("D3D5:Error Creating Surface");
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
		api->debugLog.error("dx_i:Error locking texture-pixmap in D3D5 Engine");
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
		*width = surface->width;
	}

	if (height) {
		*height = surface->height;
	}

	if (pitch) {
		*pitch = surface->pitch;
	}

	if (texelFormat) {
		memcpy(texelFormat->rawFormat, surface->pixelFormat, sizeof(texelFormat->rawFormat));
		convertPixelFormat(surface->pixelFormat, &texelFormat->format);
	}

	if (descriptor) {
		memcpy(descriptor, surface->pixelFormat, 8 * sizeof(uint32));
	}

	return 1;
}

int32 DisplayFramework::shutdownEx() {
	api->debugLog.debug("osi:_ShutDown_");
	api->callShutdownHook();

	int32 result = api->debugLog.debug("osi:_ShutDown_ Done.");
	DisplayDevice *device = api->displayDevice;

	if (device) {
		api->displayDevice = nullptr;
		device->release();
		delete device;
		frameworkFlags = 0;
		return api->deviceList.freeModeArrays();
	}

	return result;
}

VideoModeTable *DisplayFramework::getVideoModesEx(int width, int height, const PixelFormat *format) {
	if (!api->deviceList.enumerate()) {
		return nullptr;
	}

	AdapterRecord *adapter = &api->deviceList.deviceModeTable[api->deviceList.selectedDeviceIndex];
	int32 entries = adapter->modeCount + 1;
	VideoModeTable *table = new VideoModeTable();

	table->count = entries;
	table->modes = new VideoMode[entries];

	for (int32 i = 0; i < entries; i++) {
		memset(&table->modes[i], 0, sizeof(VideoMode));
	}

	for (uint32 i = 0; i < adapter->modeCount; i++) {
		const DisplayModeRecord *mode = &adapter->modes[i];

		if ((!width || (int)mode->width == width) && (!height || (int)mode->height == height) && (!format || mode->bitsPerPixel == format->bitsPerPixel)) {
			VideoMode *entry = &table->modes[i];

			entry->index = i;
			entry->valid = 1;
			entry->width = mode->width;
			entry->height = mode->height;
			entry->refreshRate = mode->refreshRate;
			convertPixelFormat(mode->pixelFormat, &entry->format);
			api->debugLog.debug("gi7: Mode[%d] %dx%dx%d %d", i, entry->width, entry->height, entry->format.bitsPerPixel, entry->format.bytesPerPixel);
		}
	}

	return table;
}

int DisplayFramework::getSurfaceInfoEx(void *surface, PixelFormat *format, int *width, int *height, int *pitch) {
	int32 surfaceWidth;
	int32 surfaceHeight;
	int32 surfacePitch;
	uint32 descriptor[8];

	api->debugLog.debug("gi7: _GetSurfaceDesc_");

	if (!surface) {
		::warning("DisplayFramework::getSurfaceInfoEx(): no surface");
		return 0;
	}

	static_cast<HwDevice *>(surface)->getBackBufferInfo(&surfaceWidth, &surfaceHeight, &surfacePitch, descriptor);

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
		api->debugLog.debug("gi7: SurfaceDesc: %dx%dx%d %d %d", surfaceWidth, surfaceHeight, format->bitsPerPixel, format->bytesPerPixel, surfacePitch);
	}

	return 1;
}

int32 DisplayFramework::windowProc(void *window, uint32 message, int parameter, uint32 extra) {
	if (windowMessageHook) {
		windowMessageHook(window, message, parameter, extra);
	}

	api->lastChar = 0;
	api->lastKey = 0;
	api->altModifier = 0;

	if (message > kMessageKeyDown) {
		if (message > kMessageLeftUp) {
			if (message == kMessageRightDown) {
				api->mouseButtonRight = 1;
				return 0;
			}

			if (message == kMessageRightUp) {
				api->mouseButtonRight = 0;
				return 0;
			}
		} else {
			switch (message) {
			case kMessageLeftUp:
				api->mouseButtonLeft = 0;
				return 0;

			case kMessageChar:
				api->altModifier = extra & 0x20000000;
				api->lastChar = parameter;

				if (api->charHook) {
					api->charHook(&api->lastChar);
				}

				return 0;

			case kMessageMouseMove:
				api->mouseX = (uint16)extra;
				api->mouseY = (int)(extra >> 16);
				return 0;

			case kMessageLeftDown:
				api->mouseButtonLeft = 1;
				return 0;

			default:
				break;
			}
		}

		return 0;
	}

	if (message == kMessageKeyDown) {
		if (parameter == 123 && api->quitOnF12) {
			api->debugLog.debug("gi: VK_F12 Pressed in Window Handler!");
			api->quitRequested = true;
		}

		api->lastKey = parameter;

		if (api->keyHook) {
			api->keyHook(&api->lastKey);
		}

		return 0;
	}

	switch (message) {
	case kMessageCreate:
		return 0;

	case kMessageDestroy:
		api->debugLog.debug("gi: WM_DESTROY Message in Window Handler!");

		if (displayReleaseFunction) {
			(this->*displayReleaseFunction)();
		}

		displayReleaseFunction = nullptr;
		api->quitRequested = true;
		return 0;

	case kMessageMove:
		if (api->display && api->display->windowed) {
			api->display->setPosition((int16)(extra & 0xFFFF), (int16)(extra >> 16));
		}

		return 0;

	case kMessageActivate:
		api->activateHook(window, parameter);
		return 1;

	case kMessageClose:
		if (api->quitCallback) {
			api->quitCallback();
		}

		if (displayReleaseFunction) {
			(this->*displayReleaseFunction)();
		}

		displayReleaseFunction = nullptr;
		api->quitRequested = true;
		return 0;

	case kMessageActivateApplication:
		applicationActive = parameter;
		return 0;

	case kMessageSetCursor:
		return 1;

	default:
		break;
	}

	return 0;
}

int DisplayFramework::openDeviceWindow(int x, int y, int width, int height, int flag) {
	if (api->displayDevice) {
		return 1;
	}

	api->displayDevice = new DisplayDevice(api);
	displayReleaseFunction = &DisplayFramework::shutdownEx;

	if (predefinedWindow) {
		api->debugLog.error("d7: Open Window using predefinedwindow");
		displayWindow = predefinedWindow;
	} else if (!flag) {
		api->debugLog.error("d7: Open Window using framework");
		displayWindow = &api->displayDevice->primaryToken;
	} else {
		api->debugLog.error("d7: Open Screen using framework");
		displayWindow = &api->displayDevice->primaryToken;
	}

	windowRect = Common::Rect(0, 0, (int16)width, (int16)height);

	int result = api->deviceList.enumerate();

	if (!result) {
		return result;
	}

	DisplayModeRecord *mode = nullptr;
	uint32 initFlags;

	if (flag) {
		frameworkFlags |= 1;
		mode = api->deviceList.findMode(width, height, flag);

		if (!mode) {
			return api->debugLog.error("Can't Find %dx%dx%d", width, height, flag);
		}

		initFlags = frameworkFlags;
	} else {
		initFlags = frameworkFlags & 0xFFFFFFF6 | 8;
		frameworkFlags = initFlags;
	}

	AdapterRecord *adapter = &api->deviceList.deviceModeTable[api->deviceList.selectedDeviceIndex];

	if (api->displayDevice->init(displayWindow, adapter, mode, initFlags) < 0) {
		api->debugLog.fatalError("DirectX 7 Display System can't be activated %x  %d", displayWindow, mode);
	}

	return 1;
}

DisplayBase *DisplayFramework::createDisplayEx(int x, int y, int width, int height, int bits) {
	DisplayEx *display = new DisplayEx();

	display->api = api;
	api->debugLog.error("dx_OpenGfx");

	if (!openDeviceWindow(x, y, width, height, bits)) {
		delete display;
		return nullptr;
	}

	DisplayDevice *device = api->displayDevice;

	api->debugLog.error("InitDX7Win Ok");
	getSurfaceInfoEx(device->backSurface, &display->format, &display->width, &display->height, &display->pitch);

	if (!bits) {
		display->windowed = 1;
	}

	display->window = displayWindow;

	if (predefinedWindow) {
		api->debugLog.error("Predefined Window is present");
	} else {
		api->debugLog.error("Predefined Window is Zero");
	}

	display->block.drawObject = device->drawObject;
	display->block.primarySurface = device->primarySurface;
	display->block.backSurface = device->backSurface;
	display->block.field14 = 0;
	display->block.field18 = 0;

	if (display->windowed) {
		display->block.flags |= 1;
	}

	api->debugLog.error("Window corretta %x", display);
	return display;
}

DisplayBase::DisplayBase() {
	api = nullptr;
	field04 = 0;
	unk0008 = 0;
	width = 0;
	height = 0;
	pitch = 0;
	memset(&format, 0, sizeof(format));
	format.flags = 0;
	format.palette = nullptr;
	windowed = 0;
	unk0054 = 0;
	closeFlag = 0;
	paletteSet = 0;
	lockedSurface = nullptr;
	originOffset = 0;
	window = nullptr;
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

void DisplayBase::slot3(int a, int b, int c, int d, int e) {
}

int DisplayBase::blitRect(const uint8 *source, int sourcePitch, int x, int y, int rectWidth, int rectHeight) {
	uint8 *buffer = lock(0);

	if (!buffer) {
		::warning("DisplayBase::blitRect(): no buffer");
		return 0;
	}

	uint8 *destination = buffer + y * pitch + x * format.bytesPerPixel;

	for (int i = 0; i < rectHeight; i++) {
		memcpy(destination, source, rectWidth * format.bytesPerPixel);
		destination += pitch;
		source += sourcePitch;
	}

	return unlock(0);
}

int DisplayBase::clear() {
	uint8 *buffer = lock(0);

	if (!buffer) {
		::warning("DisplayBase::clear(): no buffer");
		return 0;
	}

	for (int i = 0; i < height; i++) {
		memset(buffer, 0, width * format.bytesPerPixel);
		buffer += pitch;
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
	int result = windowed;

	if (result) {
		originOffset = y * pitch + x * format.bytesPerPixel;
		return api->displayDevice->setViewRect(x, y);
	}

	originOffset = 0;
	return result;
}

uint8 *DisplayEx::lock(int flag) {
	DisplayDevice *device = api->displayDevice;
	bool primary = flag > 1;
	int32 surfacePitch = 0;
	uint8 *buffer = device->renderDevice->lockSurface(primary, (flag & 1) != 0, &surfacePitch);

	if (!buffer) {
		api->debugLog.error("Lock: Error Locking Surface");
		return nullptr;
	}

	if (primary) {
		lockedSurface = &device->primaryToken;
	} else {
		lockedSurface = device->backSurface;
	}

	if (!windowed) {
		return buffer;
	}

	if (api->displayFramework.activeDisplayObject) {
		return buffer + originOffset;
	}

	return buffer;
}

int DisplayEx::unlock(int flag) {
	DisplayDevice *device = api->displayDevice;

	if (lockedSurface) {
		device->renderDevice->unlockSurface(lockedSurface == &device->primaryToken);
		lockedSurface = nullptr;
	}

	return 1;
}

int DisplayEx::present(int flag) {
	if (api->displayFramework.predefinedWindow) {
		setPosition(0, 0);
	}

	if (api->displayDevice->present() == kSurfaceLost) {
		api->displayDevice->restoreAllSurfaces();
	}

	return 1;
}

int DisplayEx::close() {
	int result = closeFlag;

	if (result) {
		closeFlag = 0;
		unlock(0);
		api->displayFramework.windowProc(window, kMessageClose, 0, 0);
		return 1;
	}

	return result;
}

void *DisplayEx::getObject(int index) {
	DisplayDevice *device = api->displayDevice;

	switch (index) {
	case 1:
		return &api->displayDevice;

	case 2:
		return &device->primaryToken;

	case 3:
		return device->backSurface;

	case 4:
		return window;

	default:
		break;
	}

	return nullptr;
}

void *DisplayEx::getFramework(int index) {
	return api->displayDevice;
}

DisplayDevice::DisplayDevice(E3dApi *apiPointer) {
	api = apiPointer;
	window = nullptr;
	fullscreen = 0;
	stereo = 0;
	width = 0;
	height = 0;
	primarySurface = nullptr;
	backSurface = nullptr;
	rightSurface = nullptr;
	depthSurface = nullptr;
	primaryToken = 0;
	renderDevice = nullptr;
	drawObject = nullptr;
	renderObject = nullptr;
	depthMemoryFlag = 0;
	depthKind = 0;
	textureCapsFlags = 0;
	minTextureWidth = 0;
	minTextureHeight = 0;
	maxTextureWidth = 0;
	maxTextureHeight = 0;
	field100 = 0;
	viewportX = 0;
	viewportY = 0;
	viewportWidth = 0;
	viewportHeight = 0;

	for (int i = 0; i < 16; i++) {
		worldMatrix[i] = 0.0f;
		viewMatrix[i] = 0.0f;
		projectionMatrix[i] = 0.0f;
	}

	for (int i = 0; i < 4; i++) {
		worldMatrix[5 * i] = 1.0f;
		viewMatrix[5 * i] = 1.0f;
		projectionMatrix[5 * i] = 1.0f;
	}
}

int DisplayDevice::release() {
	if (drawObject) {
		renderDevice->bindWindow(window, false, false);
	}

	if (renderDevice) {
		delete renderDevice;
	}

	renderDevice = nullptr;
	backSurface = nullptr;
	rightSurface = nullptr;
	depthSurface = nullptr;
	primarySurface = nullptr;
	renderObject = nullptr;
	drawObject = nullptr;
	return 0;
}

int DisplayDevice::init(void *windowHandle, const AdapterRecord *adapter, DisplayModeRecord *mode, int flag) {
	if (!windowHandle || !adapter || (!mode && (flag & 1) != 0)) {
		return kErrorInvalidArgument;
	}

	window = windowHandle;
	stereo = 0;
	fullscreen = flag & 1;

	if ((flag & 2) != 0 && (flag & 1) != 0 && (mode->caps2 & 0x80000) != 0) {
		stereo = 1;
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
		depthMemoryFlag = 0x4000;
	} else if (adapter->rendererKind == kHwRendererHardwareTnl) {
		depthMemoryFlag = 0x4000;
	} else {
		depthMemoryFlag = 2048;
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
	HwDeviceFactory *factory = api->displayFramework.hwDeviceFactory;

	if (!factory) {
		::warning("DisplayDevice::createDevice(): no device factory");
		return kErrorCreateDevice;
	}

	renderDevice = factory->createDevice(adapter->driverIndex, adapter->renderDeviceIndex);

	if (!renderDevice) {
		return kErrorCreateDevice;
	}

	drawObject = renderDevice;

	if (!renderDevice->bindWindow(window, fullscreen != 0, (flag & 8) == 0)) {
		return kErrorBindWindow;
	}

	return renderDevice->getDisplayBits() > 8 ? 0 : kErrorDisplayDepth;
}

int DisplayDevice::createFullscreenSurfaces(DisplayModeRecord *mode) {
	viewRect = Common::Rect(0, 0, (int16)mode->width, (int16)mode->height);
	width = viewRect.right - viewRect.left;
	height = viewRect.bottom - viewRect.top;

	bool standardMode = false;

	if (width == 320 && height == 200) {
		standardMode = mode->bitsPerPixel == 8;
	}

	if (!renderDevice->setDisplayMode(width, height, mode->bitsPerPixel, mode->refreshRate, standardMode)) {
		return kErrorDisplayMode;
	}

	if (!renderDevice->createSurfaces(width, height, true, stereo != 0)) {
		return kErrorSurfaces;
	}

	primarySurface = &primaryToken;
	backSurface = renderDevice;

	if (stereo) {
		rightSurface = renderDevice;
	}

	return 0;
}

int DisplayDevice::createWindowedSurfaces() {
	viewRect = api->displayFramework.windowRect;
	width = viewRect.right - viewRect.left;
	height = viewRect.bottom - viewRect.top;

	if (!renderDevice->createSurfaces(width, height, false, false)) {
		return kErrorSurfaces;
	}

	primarySurface = &primaryToken;
	backSurface = renderDevice;
	return 0;
}

int DisplayDevice::createRenderDevice(const AdapterRecord *adapter) {
	renderObject = renderDevice;

	if (!renderObject) {
		return kErrorRenderObject;
	}

	if (!renderDevice) {
		return kErrorRenderDevice;
	}

	viewportX = 0;
	viewportY = 0;
	viewportWidth = width;
	viewportHeight = height;

	if (renderDevice->setViewport(0, 0, width, height) < 0) {
		return kErrorViewport;
	}

	HwDeviceDesc description;

	renderDevice->getDeviceDesc(&description);
	textureCapsFlags = description.textureAddressCaps;
	minTextureWidth = description.minTextureWidth;
	minTextureHeight = description.minTextureHeight;
	maxTextureWidth = description.maxTextureWidth;
	maxTextureHeight = description.maxTextureHeight;
	field100 = (uint16)description.maxTextureBlendStages;
	return 0;
}

int DisplayDevice::createDepthBuffer(const AdapterRecord *adapter) {
	HwDeviceDesc description;

	renderDevice->getDeviceDesc(&description);

	if ((description.rasterCaps & 0x8000) != 0) {
		return 0;
	}

	depthKind = 1;

	if ((description.rasterCaps & 0x40000) != 0) {
		depthKind = 2;
	}

	int32 backWidth;
	int32 backHeight;
	int32 backPitch;
	uint32 descriptor[8];

	renderDevice->getBackBufferInfo(&backWidth, &backHeight, &backPitch, descriptor);

	bool videoMemory = depthMemoryFlag == 0x4000;

	if (!renderDevice->createDepthBuffer((int32)descriptor[3], videoMemory, stereo != 0)) {
		if (!renderDevice->createDepthBuffer(16, videoMemory, stereo != 0)) {
			return kErrorDepthBuffer;
		}
	}

	depthSurface = renderDevice;
	return 0;
}

int DisplayDevice::restoreAllSurfaces() {
	renderDevice->restoreSurfaces();
	return 0;
}

int DisplayDevice::setViewRect(int x, int y) {
	if (fullscreen != 1) {
		viewRect = Common::Rect((int16)x, (int16)y, (int16)(x + width), (int16)(y + height));
		return 1;
	}

	return 0;
}

int DisplayDevice::resize(int newWidth, int newHeight) {
	if (!renderDevice || fullscreen || newWidth <= 0 || newHeight <= 0) {
		return kErrorInvalidArgument;
	}

	api->displayFramework.windowRect = Common::Rect(0, 0, (int16)newWidth, (int16)newHeight);

	int result = createWindowedSurfaces();
	if (result < 0) {
		return result;
	}

	viewportX = 0;
	viewportY = 0;
	viewportWidth = width;
	viewportHeight = height;

	if (renderDevice->setViewport(0, 0, width, height) < 0) {
		return kErrorViewport;
	}

	return 0;
}

int DisplayDevice::present() {
	if (!primarySurface) {
		return kErrorNoPrimary;
	}

	if (!fullscreen) {
		int32 rect[4];

		rect[0] = viewRect.left;
		rect[1] = viewRect.top;
		rect[2] = viewRect.right;
		rect[3] = viewRect.bottom;
		return renderDevice->present(rect, false, false);
	}

	return renderDevice->present(nullptr, true, stereo != 0);
}

void DisplayDevice::setTransform(int state, const float *matrix) {
	float *target = nullptr;

	if (state == kHwTransformWorld) {
		target = worldMatrix;
	} else if (state == kHwTransformView) {
		target = viewMatrix;
	} else if (state == kHwTransformProjection) {
		target = projectionMatrix;
	}

	if (!target) {
		::warning("DisplayDevice::setTransform(): unknown transform state %d", state);
		return;
	}

	for (int i = 0; i < 16; i++) {
		target[i] = matrix[i];
	}

	if (renderDevice) {
		renderDevice->setTransform(state, matrix);
	}
}

} // End of namespace E3d
} // End of namespace ZeroComico
