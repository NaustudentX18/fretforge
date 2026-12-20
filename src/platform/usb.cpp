#include "usb.h"

#include "libusb.h"

#include <cstring>

namespace ff {
namespace {
bool gUsbInitialized = false;

std::string libusbError(int rc) {
    const char* s = libusb_error_name(rc);
    return s ? std::string(s) : ("libusb error " + std::to_string(rc));
}

UsbDeviceInfo classify(uint16_t vid, uint16_t pid, uint8_t bus, uint8_t addr) {
    UsbDeviceInfo d;
    d.vid = vid; d.pid = pid; d.bus = bus; d.address = addr;
    if (vid == 0x2e8a && pid == 0x000f) d.kind = UsbDeviceInfo::Kind::BootromRp2350;
    else if (vid == 0x2e8a && pid == 0x0003) d.kind = UsbDeviceInfo::Kind::BootromRp2040;
    else if (vid == 0x1209 && pid >= 0x0001 && pid <= 0x0004) d.kind = UsbDeviceInfo::Kind::Yagcc;
    else if ((vid == 0x1430 && pid == 0x4748) || (vid == 0x1bad && pid == 0x0002))
        d.kind = UsbDeviceInfo::Kind::X360;
    else if (vid == 0x2e8a && pid == 0x1178) d.kind = UsbDeviceInfo::Kind::Official3dps;
    return d;
}
} // namespace

bool usbInit(std::string& err) {
    if (gUsbInitialized) return true;
    const int rc = libusb_init(nullptr);
    if (rc != 0) {
        err = "USB init failed: " + libusbError(rc);
        return false;
    }
    gUsbInitialized = true;
    return true;
}

void usbShutdown() {
    if (gUsbInitialized) {
        libusb_exit(nullptr);
        gUsbInitialized = false;
    }
}

std::vector<UsbDeviceInfo> usbScan() {
    std::vector<UsbDeviceInfo> out;
    if (!gUsbInitialized) return out;
    libusb_device** list = nullptr;
    const ssize_t n = libusb_get_device_list(nullptr, &list);
    if (n < 0) return out;
    for (ssize_t i = 0; i < n; i++) {
        libusb_device_descriptor desc{};
        if (libusb_get_device_descriptor(list[i], &desc) != 0) continue;
        const uint8_t bus = libusb_get_bus_number(list[i]);
        const uint8_t addr = libusb_get_device_address(list[i]);
        out.push_back(classify(desc.idVendor, desc.idProduct, bus, addr));
    }
    libusb_free_device_list(list, 1);
    return out;
}

UsbHandle::~UsbHandle() { close(); }

void UsbHandle::close() {
    if (handle_) {
        if (claimed_ && iface_ >= 0) libusb_release_interface(handle_, iface_);
        libusb_close(handle_);
    }
    handle_ = nullptr;
    iface_ = -1;
    claimed_ = false;
    ep_out_ = ep_in_ = 0;
}

std::unique_ptr<UsbHandle> UsbHandle::openYagcc(uint16_t vid, uint16_t pid, std::string& err) {
    if (!gUsbInitialized) {
        err = "USB not initialized";
        return nullptr;
    }
    libusb_device** list = nullptr;
    const ssize_t n = libusb_get_device_list(nullptr, &list);
    if (n < 0) {
        err = "USB scan failed: " + libusbError(static_cast<int>(n));
        return nullptr;
    }
    libusb_device_handle* handle = nullptr;
    int rc = LIBUSB_ERROR_NO_DEVICE;
    libusb_device* found = nullptr;
    for (ssize_t i = 0; i < n; i++) {
        libusb_device_descriptor desc{};
        if (libusb_get_device_descriptor(list[i], &desc) != 0) continue;
        if (desc.idVendor == vid && desc.idProduct == pid) {
            rc = libusb_open(list[i], &handle);
            if (rc == 0) found = list[i];
            break;
        }
    }
    if (!found || !handle) {
        libusb_free_device_list(list, 1);
        err = "Cannot open controller: " + libusbError(rc);
        return nullptr;
    }
    libusb_config_descriptor* cfg = nullptr;
    if (libusb_get_active_config_descriptor(found, &cfg) != 0 || !cfg) {
        libusb_close(handle);
        libusb_free_device_list(list, 1);
        err = "Cannot read controller USB configuration";
        return nullptr;
    }
    int iface = -1;
    // YAGCC's configurator interface is vendor-specific (FF/00/00). In XInput modes
    // interface 0 is also FF but uses subclasses 0x5D/0x47 for the pad itself.
    for (int i = 0; i < cfg->bNumInterfaces; i++) {
        const libusb_interface& it = cfg->interface[i];
        if (it.num_altsetting > 0) {
            const auto& a = it.altsetting[0];
            if (a.bInterfaceClass == 0xFF && a.bInterfaceSubClass == 0x00 && a.bInterfaceProtocol == 0x00) {
                iface = a.bInterfaceNumber;
                break;
            }
        }
    }
    if (iface < 0) iface = cfg->bNumInterfaces > 1 ? 1 : 0;
    libusb_free_config_descriptor(cfg);
    libusb_free_device_list(list, 1);

    libusb_set_auto_detach_kernel_driver(handle, 1);
    rc = libusb_claim_interface(handle, iface);
    if (rc != 0) {
        err = "Cannot claim controller interface: " + libusbError(rc);
        libusb_close(handle);
        return nullptr;
    }
    auto h = std::unique_ptr<UsbHandle>(new UsbHandle());
    h->handle_ = handle;
    h->iface_ = iface;
    h->claimed_ = true;
    h->vid_ = vid;
    h->pid_ = pid;
    return h;
}

std::unique_ptr<UsbHandle> UsbHandle::openBootrom(uint16_t vid, uint16_t pid, std::string& err) {
    if (!gUsbInitialized) {
        err = "USB not initialized";
        return nullptr;
    }
    libusb_device** list = nullptr;
    const ssize_t n = libusb_get_device_list(nullptr, &list);
    if (n < 0) {
        err = "USB scan failed: " + libusbError(static_cast<int>(n));
        return nullptr;
    }
    libusb_device_handle* handle = nullptr;
    libusb_device* found = nullptr;
    int rc = LIBUSB_ERROR_NO_DEVICE;
    for (ssize_t i = 0; i < n; i++) {
        libusb_device_descriptor desc{};
        if (libusb_get_device_descriptor(list[i], &desc) != 0) continue;
        if (desc.idVendor == vid && desc.idProduct == pid) {
            rc = libusb_open(list[i], &handle);
            if (rc == 0) found = list[i];
            break;
        }
    }
    if (!found || !handle) {
        libusb_free_device_list(list, 1);
        err = "Cannot open boot ROM: " + libusbError(rc);
        return nullptr;
    }
    libusb_config_descriptor* cfg = nullptr;
    if (libusb_get_active_config_descriptor(found, &cfg) != 0 || !cfg) {
        libusb_close(handle);
        libusb_free_device_list(list, 1);
        err = "Cannot read boot ROM USB configuration";
        return nullptr;
    }
    int iface = cfg->bNumInterfaces == 1 ? 0 : 1;
    uint8_t ep_out = 0, ep_in = 0;
    const libusb_interface& it = cfg->interface[iface];
    if (it.num_altsetting > 0) {
        const libusb_interface_descriptor& alts = it.altsetting[0];
        for (int e = 0; e < alts.bNumEndpoints; e++) {
            const uint8_t addr = alts.endpoint[e].bEndpointAddress;
            if (addr & 0x80) ep_in = addr;
            else ep_out = addr;
        }
    }
    libusb_free_config_descriptor(cfg);
    libusb_free_device_list(list, 1);
    if (!ep_out || !ep_in) {
        libusb_close(handle);
        err = "PICOBOOT interface has no bulk endpoints";
        return nullptr;
    }
    libusb_set_auto_detach_kernel_driver(handle, 1);
    rc = libusb_claim_interface(handle, iface);
    if (rc != 0) {
        err = "Cannot claim PICOBOOT interface: " + libusbError(rc);
        libusb_close(handle);
        return nullptr;
    }
    auto h = std::unique_ptr<UsbHandle>(new UsbHandle());
    h->handle_ = handle;
    h->iface_ = iface;
    h->claimed_ = true;
    h->ep_out_ = ep_out;
    h->ep_in_ = ep_in;
    h->vid_ = vid;
    h->pid_ = pid;
    // PICOBOOT interface reset (0x41)
    std::string resetErr;
    h->controlOut(0x41, 0, static_cast<uint16_t>(iface), nullptr, 0, &resetErr, 1500);
    return h;
}

bool UsbHandle::controlIn(uint8_t req, uint16_t value, uint16_t index, uint8_t* data, uint16_t len,
                          uint16_t* got, std::string* err, int timeoutMs) {
    if (!handle_) {
        if (err) *err = "device not open";
        return false;
    }
    const int rc = libusb_control_transfer(handle_,
                                           LIBUSB_ENDPOINT_IN | LIBUSB_REQUEST_TYPE_VENDOR |
                                               LIBUSB_RECIPIENT_INTERFACE,
                                           req, value, index, data, len, static_cast<unsigned int>(timeoutMs));
    if (rc < 0) {
        if (err) *err = "USB control IN failed: " + libusbError(rc);
        return false;
    }
    if (got) *got = static_cast<uint16_t>(rc);
    // Short replies are normal: YAGCC INFO returns 14 of 16 requested bytes and
    // STATUS returns 64 of 96. Callers validate/parse using the got length.
    return true;
}

bool UsbHandle::controlOut(uint8_t req, uint16_t value, uint16_t index, const uint8_t* data, uint16_t len,
                           std::string* err, int timeoutMs) {
    if (!handle_) {
        if (err) *err = "device not open";
        return false;
    }
    const int rc = libusb_control_transfer(handle_,
                                           LIBUSB_ENDPOINT_OUT | LIBUSB_REQUEST_TYPE_VENDOR |
                                               LIBUSB_RECIPIENT_INTERFACE,
                                           req, value, index, const_cast<uint8_t*>(data), len,
                                           static_cast<unsigned int>(timeoutMs));
    if (rc < 0) {
        if (err) *err = "USB control OUT failed: " + libusbError(rc);
        return false;
    }
    if (rc != len) {
        if (err) *err = "USB control OUT short transfer";
        return false;
    }
    return true;
}

bool UsbHandle::bulkOut(uint8_t ep, const uint8_t* data, int len, int timeoutMs, std::string* err) {
    if (!handle_) {
        if (err) *err = "device not open";
        return false;
    }
    int sent = 0;
    const int rc = libusb_bulk_transfer(handle_, ep, const_cast<uint8_t*>(data), len, &sent,
                                         static_cast<unsigned int>(timeoutMs));
    if (rc != 0 || sent != len) {
        if (err) *err = "USB bulk OUT failed: " + (rc ? libusbError(rc) : std::string("short write"));
        return false;
    }
    return true;
}

bool UsbHandle::bulkIn(uint8_t ep, uint8_t* data, int len, int timeoutMs, int* got, std::string* err) {
    if (!handle_) {
        if (err) *err = "device not open";
        return false;
    }
    int received = 0;
    const int rc = libusb_bulk_transfer(handle_, ep, data, len, &received, static_cast<unsigned int>(timeoutMs));
    if (got) *got = received;
    if (rc != 0) {
        if (err) *err = "USB bulk IN failed: " + libusbError(rc);
        return false;
    }
    return true;
}

} // namespace ff
