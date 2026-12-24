#include "rx831_backend.h"

Rx831Backend::Rx831Backend(SerialPort& serialPort, int dpi, int printWidthDots,
                           int paddingLeftDots, int paddingRightDots)
    : PrinterBackend(serialPort, dpi, true), printWidthDots_(printWidthDots),
      paddingLeftDots_(paddingLeftDots), paddingRightDots_(paddingRightDots)
{
}

const char* Rx831Backend::name() const
{
    return "RX831";
}

bool Rx831Backend::initialize()
{
    if (!PrinterBackend::initialize()) return false;
    alignment_ = 0;
    return true;
}

bool Rx831Backend::alignLeft()
{
    if (!PrinterBackend::alignLeft()) return false;
    alignment_ = 0;
    return true;
}

bool Rx831Backend::alignCenter()
{
    if (!PrinterBackend::alignCenter()) return false;
    alignment_ = 1;
    return true;
}

bool Rx831Backend::alignRight()
{
    if (!PrinterBackend::alignRight()) return false;
    alignment_ = 2;
    return true;
}

bool Rx831Backend::printQr(const std::string& value, int moduleSize)
{
    if (value.empty() || value.size() > 230 || moduleSize < 1 || moduleSize > 18)
        return false;
    // RX831 accepts at most 230 bytes, matching QR version 9 at error correction L.
    constexpr int byteCapacities[] = {17, 32, 53, 78, 106, 134, 154, 192, 230};
    int version = 1;
    while (value.size() > static_cast<std::size_t>(byteCapacities[version - 1])) ++version;
    const int qrWidth = (17 + 4 * version) * moduleSize;
    const int availableWidth = printWidthDots_ - paddingLeftDots_ - paddingRightDots_ - qrWidth;
    if (availableWidth < 0 || printWidthDots_ > 0xFFFF) return false;
    const int xOffset = paddingLeftDots_ +
        (alignment_ == 1 ? availableWidth / 2 : alignment_ == 2 ? availableWidth : 0);
    std::vector<std::uint8_t> command{
        0x1D, 0x6C,
        static_cast<std::uint8_t>(xOffset & 0xFF),
        static_cast<std::uint8_t>(xOffset >> 8),
        0, static_cast<std::uint8_t>(moduleSize),
        static_cast<std::uint8_t>(value.size() & 0xFF),
        static_cast<std::uint8_t>(value.size() >> 8)
    };
    command.insert(command.end(), value.begin(), value.end());
    // GS l's x offset is already aligned; hardware ESC a would shift it a second time.
    if (alignment_ != 0 && !PrinterBackend::alignLeft()) return false;
    if (!send(command)) return false;
    if (alignment_ == 1) return PrinterBackend::alignCenter();
    if (alignment_ == 2) return PrinterBackend::alignRight();
    return true;
}
