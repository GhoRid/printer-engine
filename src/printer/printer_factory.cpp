#include "printer_factory.h"

#include "bixolon/bixolon_backend.h"
#include "epson/epson_backend.h"
#include "rx831/rx831_backend.h"

#include <new>

std::optional<PrinterType> parsePrinterType(std::string_view value)
{
    if (value == "AUTO") return PrinterType::Auto;
    if (value == "BIXOLON") return PrinterType::Bixolon;
    if (value == "BIXOLON_SRP") return PrinterType::BixolonSrp;
    if (value == "BIXOLON_BK" || value == "BK3-31") return PrinterType::BixolonBk;
    if (value == "EPSON") return PrinterType::Epson;
    if (value == "RX831") return PrinterType::Rx831;
    return std::nullopt;
}

std::unique_ptr<PrinterBackend> createPrinterBackend(
    PrinterType type,
    SerialPort& serialPort,
    int dpi,
    int printWidthDots,
    int paddingLeftDots,
    int paddingRightDots
)
{
    if (type == PrinterType::Epson) {
        return std::unique_ptr<PrinterBackend>(
            new (std::nothrow) EpsonBackend(serialPort, dpi)
        );
    }

    if (type == PrinterType::Rx831) {
        return std::unique_ptr<PrinterBackend>(
            new (std::nothrow) Rx831Backend(
                serialPort, dpi, printWidthDots, paddingLeftDots, paddingRightDots
            )
        );
    }

    return std::unique_ptr<PrinterBackend>(
        new (std::nothrow) BixolonBackend(
            serialPort, dpi, type == PrinterType::BixolonBk
        )
    );
}
