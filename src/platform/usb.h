#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct libusb_device_handle;

namespace ff {

struct UsbDeviceInfo {
    uint16_t vid = 0, pid = 0;
    uint8_t bus = 0, address = 0;
    enum class Kind { Other, BootromRp2040, BootromRp2350, Yagcc, X360, Official3dps } kind = Kind::Other;
};

bool usbInit(std::string& err);
void usbShutdown();
std::vector<UsbDeviceInfo> usbScan();

class UsbHandle {
public:
    UsbHandle() = default;
    ~UsbHandle();
    UsbHandle(const UsbHandle&) = delete;
    UsbHandle& operator=(const UsbHandle&) = delete;

    static std::unique_ptr<UsbHandle> openYagcc(uint16_t vid, uint16_t pid, std::string& err);
    static std::unique_ptr<UsbHandle> openBootrom(uint16_t vid, uint16_t pid, std::string& err);

    bool controlIn(uint8_t req, uint16_t value, uint16_t index, uint8_t* data, uint16_t len,
                   uint16_t* got, std::string* err = nullptr, int timeoutMs = 1500);
    bool controlOut(uint8_t req, uint16_t value, uint16_t index, const uint8_t* data, uint16_t len,
                    std::string* err = nullptr, int timeoutMs = 1500);
    bool bulkOut(uint8_t ep, const uint8_t* data, int len, int timeoutMs, std::string* err = nullptr);
    bool bulkIn(uint8_t ep, uint8_t* data, int len, int timeoutMs, int* got, std::string* err = nullptr);
    int interfaceNumber() const { return iface_; }
    uint8_t epOut() const { return ep_out_; }
    uint8_t epIn() const { return ep_in_; }
    uint16_t vid() const { return vid_; }
    uint16_t pid() const { return pid_; }

    void close();

private:
    libusb_device_handle* handle_ = nullptr;
    int iface_ = -1;
    uint8_t ep_out_ = 0, ep_in_ = 0;
    uint16_t vid_ = 0, pid_ = 0;
    bool claimed_ = false;
    friend class UsbHandleAccess;
};

} // namespace ff
