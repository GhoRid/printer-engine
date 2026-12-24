#pragma once

#include "printer/printer_backend.h"

class Rx831Backend final : public PrinterBackend
{
public:
    Rx831Backend(SerialPort& serialPort, int dpi, int printWidthDots,
                 int paddingLeftDots, int paddingRightDots);

    const char* name() const override;
    bool initialize() override;
    bool alignLeft() override;
    bool alignCenter() override;
    bool alignRight() override;
    bool printQr(const std::string& value, int moduleSize = 8) override;

private:
    int printWidthDots_;
    int paddingLeftDots_;
    int paddingRightDots_;
    int alignment_ = 0;
};
