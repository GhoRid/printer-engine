#include "printer_engine.h"
#include "printer_engine_internal.h"
#include "printer/printer_backend.h"
#include "printer/printer_detect.h"
#include "printer/printer_factory.h"
#include "print/print_router.h"
#include "serial_port.h"
#include "layout_engine.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

struct PE_Printer {
    std::string printerType;    // std = C++ 표준 라이브러리 namespace, string = 문자열 클래스
    std::string port;           // 시리얼 포트 이름 (예: COM3)

    int baudRate = 0;           // 통신 속도 (예: 9600, 115200)
    int dataBits = 0;           // 데이터 비트 수 (보통 8)
    int stopBits = 0;           // 정지 비트 수 (보통 1)
    int parity = 0;             // 패리티 설정 (0: 없음, 1: 홀수, 2: 짝수 등)

    int dpi = 0;                // 프린터 해상도 (예: 203dpi)
    int printWidthDots = 0;     // 실제 인쇄 가능한 가로 폭(dot)
    int paddingLeftDots = 0;    // 콘텐츠 왼쪽 여백. 기본값 0
    int paddingRightDots = 0;   // 콘텐츠 오른쪽 여백. 기본값 0
    int asciiCharWidthDots = 12; // 영문/숫자 한 글자의 기준 폭. 0 이하면 기본값 12
    int textWidthColumns = 0;   // 한 줄 텍스트 칸 수. 0이면 dot 설정에서 자동 계산

    SerialPort serialPort;   // 실제 COM 포트 연결 담당
    std::unique_ptr<PrinterBackend> backend;

    bool initialized = false; // 프린터 초기화 완료 여부
};

namespace {

// 설정값이 정상적인지 검사
bool isValidConfig(const PE_PrinterConfig& config)
{
    if (!parsePrinterType(config.printer_type)) {
        return false;
    }

    // 프린터 출력 정보는 필수
    if (config.dpi <= 0 || config.print_width_dots <= 0 ||
        config.padding_left_dots < 0 || config.padding_right_dots < 0 ||
        config.ascii_char_width_dots < 0 || config.text_width_columns < 0) {
        return false;
    }

    if (config.padding_left_dots + config.padding_right_dots >=
        config.print_width_dots) return false;

    if (config.text_width_columns > 0 &&
        (config.padding_left_dots > 0 || config.padding_right_dots > 0)) {
        return false;
    }

    // port가 있는 경우에만 시리얼 통신 설정 검사
    if (!config.port.empty()) {
        if (config.baud_rate <= 0) {
            return false;
        }

        if (config.data_bits < 5 || config.data_bits > 8) {
            return false;
        }

        if (config.stop_bits != 1 && config.stop_bits != 2) {
            return false;
        }

        if (config.parity < 0 || config.parity > 4) {
            return false;
        }
    }

    return true;
}

// 개발 빌드에서만 프린터 설정 출력
void printDebugInfo(const PE_Printer* printer)
{
#ifndef NDEBUG
    std::cout
        << "Printer initialized\n"
        << "type: " << printer->printerType << '\n'
        << "port: " << (printer->port.empty() ? "(none)" : printer->port) << '\n'
        << "baud: " << printer->baudRate << '\n'
        << "dpi: " << printer->dpi << '\n'
        << "width: " << printer->printWidthDots << '\n';
#endif
}

} // namespace

PE_Printer* pe_create()
{
    return new (std::nothrow) PE_Printer();
}

PE_Result pe_initialize(
    PE_Printer* printer,
    const PE_PrinterConfig& config
)
{
    if (!printer) {
        return PE_Result::PE_ERROR_INVALID_ARGUMENT;
    }

    if (!isValidConfig(config)) {
        return PE_Result::PE_ERROR_INVALID_ARGUMENT;
    }

    // 이미 초기화되어 있다면 기존 연결부터 종료
    if (printer->initialized) {
        pe_shutdown(printer);
    }

    printer->port = config.port;

    printer->baudRate = config.baud_rate;
    printer->dataBits = config.data_bits;
    printer->stopBits = config.stop_bits;
    printer->parity = config.parity;

    printer->dpi = config.dpi;
    printer->printWidthDots = config.print_width_dots;
    printer->paddingLeftDots = config.padding_left_dots;
    printer->paddingRightDots = config.padding_right_dots;
    printer->asciiCharWidthDots = config.ascii_char_width_dots > 0
        ? config.ascii_char_width_dots : 12;
    printer->textWidthColumns = config.text_width_columns;

    // COM 포트가 지정되어 있으면 실제 시리얼 포트 연결
    if (!printer->port.empty()) {
        const bool opened = printer->serialPort.open(
            printer->port,
            printer->baudRate,
            printer->dataBits,
            printer->stopBits,
            printer->parity
        );

        if (!opened) {
#ifndef NDEBUG
            std::cerr
                << "Failed to open serial port: "
                << printer->port
                << '\n';
#endif

            printer->initialized = false;

            return PE_Result::PE_ERROR_CONNECTION;
        }
    }

    const PrinterType requestedType = *parsePrinterType(config.printer_type);
    const PrinterType actualType = requestedType == PrinterType::Auto &&
            printer->serialPort.isOpen()
        ? detectPrinterType(printer->serialPort)
        : (requestedType == PrinterType::Auto ? PrinterType::Bixolon : requestedType);

    printer->backend = createPrinterBackend(
        actualType,
        printer->serialPort,
        printer->dpi,
        printer->printWidthDots,
        printer->paddingLeftDots,
        printer->paddingRightDots
    );

    if (!printer->backend) {
        printer->serialPort.close();
        return PE_Result::PE_ERROR_NOT_INITIALIZED;
    }

    printer->printerType = actualType == PrinterType::Bixolon
        ? "BIXOLON" : printer->backend->name();

    // port가 없는 경우에는 내장 방식 / 다른 전송 방식으로 사용할 수 있도록
    // 정상 초기화 상태로 처리
    printer->initialized = true;

    printDebugInfo(printer);

    return PE_Result::PE_OK;
}

PE_Result pe_print_test(PE_Printer* printer)
{
    return pe_print_test_text(printer, "");
}

PE_Result pe_print_test_text(PE_Printer* printer, const std::string& customText)
{
    PrinterBackend* backend = pe_backend(printer);

    if (!backend) {
        return PE_Result::PE_ERROR_NOT_INITIALIZED;
    }

    pe::layout::LayoutConfig layout;
    layout.printWidthDots = printer->printWidthDots;
    layout.paddingLeftDots = printer->paddingLeftDots;
    layout.paddingRightDots = printer->paddingRightDots;
    layout.asciiCharWidthDots = printer->asciiCharWidthDots;
    layout.textWidthColumns = printer->textWidthColumns > 0
        ? printer->textWidthColumns
        : std::max(1, layout.contentWidthDots() / layout.asciiCharWidthDots);

    const int contentWidthColumns = layout.textWidthColumns;
    std::string widthGuide(static_cast<std::size_t>(contentWidthColumns), '-');
    if (contentWidthColumns == 1) {
        widthGuide[0] = '|';
    }
    else {
        widthGuide.front() = '|';
        widthGuide.back() = '|';
    }

    const auto printLine = [&](const std::string& value) {
        return backend->setAbsolutePosition(layout.paddingLeftDots) &&
            backend->printText(value) && backend->lineFeed();
    };
    const auto numberLine = [](const char* label, int value) {
        return std::string(label) + std::to_string(value);
    };

    if (!backend->initialize() || !backend->alignLeft() ||
        !printLine("Printer Engine Test") ||
        !printLine("------------------------------") ||
        !printLine("Type       : " + printer->printerType) ||
        !printLine("Port       : " + printer->port) ||
        !printLine(numberLine("Baud rate  : ", printer->baudRate)) ||
        !printLine(numberLine("Data bits  : ", printer->dataBits)) ||
        !printLine(numberLine("Stop bits  : ", printer->stopBits)) ||
        !printLine(numberLine("Parity     : ", printer->parity)) ||
        !printLine(numberLine("DPI        : ", printer->dpi)) ||
        !printLine(numberLine("Width(dot) : ", printer->printWidthDots)) ||
        !printLine(numberLine("Padding(L) : ", printer->paddingLeftDots)) ||
        !printLine(numberLine("Padding(R) : ", printer->paddingRightDots)) ||
        !printLine(numberLine("Content col: ", contentWidthColumns)) ||
        !printLine(widthGuide)) {
        return PE_Result::PE_ERROR_PRINT;
    }

    if (!customText.empty()) {
        if (!printLine("------------------------------")) return PE_Result::PE_ERROR_PRINT;
        const auto lines = pe::layout::alignedText(
            customText,
            pe::layout::TextAlignment::Left,
            layout
        );
        for (const auto& line : lines) {
            for (const auto& part : line) {
                if (!backend->setAbsolutePosition(
                        layout.paddingLeftDots + part.xDots
                    ) || !backend->printText(part.text)) {
                    return PE_Result::PE_ERROR_PRINT;
                }
            }
            if (!backend->lineFeed()) return PE_Result::PE_ERROR_PRINT;
        }
    }

    return backend->lineFeed(2) && backend->cut()
        ? PE_Result::PE_OK
        : PE_Result::PE_ERROR_PRINT;
}

PE_Result pe_print_json(PE_Printer* printer, const std::string& form, const std::string& json)
{
    if (!printer || form.empty() || json.empty()) {
        return PE_Result::PE_ERROR_INVALID_ARGUMENT;
    }

    const std::string path = std::string("/print/") + form;
    const PrintRouteResult result = routePrintRequest(path, json, printer);

    if (result.statusCode == 200) return PE_Result::PE_OK;
    if (result.statusCode == 400 || result.statusCode == 404) {
        return PE_Result::PE_ERROR_INVALID_ARGUMENT;
    }
    return result.statusCode == 503
        ? PE_Result::PE_ERROR_PRINT
        : PE_Result::PE_ERROR_NOT_INITIALIZED;
}

PE_Result pe_print_commands(
    PE_Printer* printer,
    std::span<const PE_PrintCommand> commands
)
{
    PrinterBackend* backend = pe_backend(printer);
    if (!backend) return PE_Result::PE_ERROR_NOT_INITIALIZED;
    if (commands.empty()) return PE_Result::PE_ERROR_INVALID_ARGUMENT;
    if (!backend->initialize()) return PE_Result::PE_ERROR_PRINT;

    pe::layout::LayoutConfig layout;
    layout.printWidthDots = printer->printWidthDots;
    layout.paddingLeftDots = printer->paddingLeftDots;
    layout.paddingRightDots = printer->paddingRightDots;
    layout.asciiCharWidthDots = printer->asciiCharWidthDots;
    layout.textWidthColumns = printer->textWidthColumns > 0
        ? printer->textWidthColumns
        : std::max(1, layout.contentWidthDots() / layout.asciiCharWidthDots);
    pe::layout::TextAlignment textAlignment = pe::layout::TextAlignment::Left;

    const auto applyNativeAlignment = [&]() {
        switch (textAlignment) {
            case pe::layout::TextAlignment::Left: return backend->alignLeft();
            case pe::layout::TextAlignment::Center: return backend->alignCenter();
            case pe::layout::TextAlignment::Right: return backend->alignRight();
        }
        return false;
    };

    const auto printLayoutLines = [&](const std::vector<pe::layout::LayoutLine>& lines) {
        if (!backend->alignLeft()) return false;
        for (std::size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
            for (const auto& part : lines[lineIndex]) {
                const int targetX = layout.paddingLeftDots + part.xDots;
                if (!backend->setAbsolutePosition(targetX) ||
                    !backend->printText(part.text)) return false;
            }
            if (lineIndex + 1 < lines.size() && !backend->lineFeed()) return false;
        }
        return true;
    };

    for (const PE_PrintCommand& command : commands) {
        bool ok = false;

        switch (command.type) {
            case PE_CommandType::PE_COMMAND_TEXT:
                ok = printLayoutLines(pe::layout::alignedText(
                    command.text,
                    textAlignment,
                    layout
                )) && backend->lineFeed();
                break;
            case PE_CommandType::PE_COMMAND_ALIGN_LEFT:
                textAlignment = pe::layout::TextAlignment::Left;
                ok = applyNativeAlignment();
                break;
            case PE_CommandType::PE_COMMAND_ALIGN_CENTER:
                textAlignment = pe::layout::TextAlignment::Center;
                ok = applyNativeAlignment();
                break;
            case PE_CommandType::PE_COMMAND_ALIGN_RIGHT:
                textAlignment = pe::layout::TextAlignment::Right;
                ok = applyNativeAlignment();
                break;
            case PE_CommandType::PE_COMMAND_FEED:
                if (command.value < 1) return PE_Result::PE_ERROR_INVALID_ARGUMENT;
                ok = backend->lineFeed(command.value);
                break;
            case PE_CommandType::PE_COMMAND_QR:
                if (command.text.empty()) {
                    return PE_Result::PE_ERROR_INVALID_ARGUMENT;
                }
                ok = applyNativeAlignment() && backend->printQr(command.text);
                break;
            case PE_CommandType::PE_COMMAND_IMAGE:
                ok = applyNativeAlignment() && backend->printImage(
                    command.data.data(),
                    command.data.size(),
                    command.width,
                    command.height
                );
                break;
            case PE_CommandType::PE_COMMAND_CUT: ok = backend->cut(); break;
            case PE_CommandType::PE_COMMAND_COLUMNS:
                ok = printLayoutLines(pe::layout::twoColumns(
                    command.text,
                    command.secondary_text,
                    layout
                )) && backend->lineFeed();
                break;
            default: return PE_Result::PE_ERROR_INVALID_ARGUMENT;
        }

        if (!ok) return PE_Result::PE_ERROR_PRINT;
    }

    return PE_Result::PE_OK;
}

std::string pe_get_printer_type(const PE_Printer* printer)
{
    return printer && printer->initialized
        ? printer->printerType
        : std::string{};
}

void pe_shutdown(PE_Printer* printer)
{
    if (!printer) {
        return;
    }

    if (!printer->initialized) {
        return;
    }

    // 시리얼 포트를 사용하는 프린터라면 실제 COM 연결 종료
    if (!printer->port.empty()) {
        printer->serialPort.close();
    }

    printer->backend.reset();
    printer->initialized = false;

#ifndef NDEBUG
    std::cout << "Printer shutdown\n";
#endif
}

void pe_destroy(PE_Printer* printer)
{
    if (!printer) {
        return;
    }

    // shutdown을 직접 호출하지 않았어도 안전하게 정리
    pe_shutdown(printer);

    delete printer;
}

PrinterBackend* pe_backend(PE_Printer* printer)
{
    if (!printer || !printer->initialized ||
        !printer->serialPort.isOpen() || !printer->backend) {
        return nullptr;
    }

    return printer->backend.get();
}

int pe_print_width_dots(const PE_Printer* printer)
{
    return printer ? printer->printWidthDots : 0;
}

int pe_padding_left_dots(const PE_Printer* printer)
{
    return printer ? printer->paddingLeftDots : 0;
}

int pe_padding_right_dots(const PE_Printer* printer)
{
    return printer ? printer->paddingRightDots : 0;
}

int pe_ascii_char_width_dots(const PE_Printer* printer)
{
    return printer ? printer->asciiCharWidthDots : 0;
}
