#ifndef PRINTER_ENGINE_H
#define PRINTER_ENGINE_H

#include <span>
#include <string>

struct PE_Printer;

enum class PE_Result {
    PE_OK = 0,
    PE_ERROR_INVALID_ARGUMENT,
    PE_ERROR_NOT_INITIALIZED,
    PE_ERROR_CONNECTION,
    PE_ERROR_PRINT
};  //PE_Result 의 결과가 PE_OK 인 경우 정상, 그 외의 경우 에러로 판단

struct PE_PrinterConfig {
    std::string printer_type;  // 프린터 종류를 나타내는 문자열
    std::string port;          // 연결할 COM/시리얼 포트 이름 또는 경로

    int baud_rate = 0;             // 통신 속도 (예: 9600, 115200)
    int data_bits = 0;             // 한 번에 전송하는 데이터 비트 수 (보통 8)
    int stop_bits = 0;             // 데이터 전송 종료를 알리는 비트 수 (보통 1)
    int parity = 0;                // 통신 오류 검사용 패리티 설정

    int dpi = 0;                   // 프린터 해상도 (1인치당 dot 개수)
    int print_width_dots = 0;      // 인쇄 가능한 가로 폭을 dot 단위로 저장
    int padding_left_dots = 0;     // 콘텐츠 왼쪽 여백. 기본값 0
    int padding_right_dots = 0;    // 콘텐츠 오른쪽 여백. 기본값 0
    int ascii_char_width_dots = 0; // 영문/숫자 한 글자의 기준 폭. 0 이하면 기본값 12
    int text_width_columns = 0;    // 한 줄 텍스트 칸 수. 0이면 dot 설정에서 자동 계산
};

enum class PE_CommandType {
    PE_COMMAND_TEXT = 0,
    PE_COMMAND_ALIGN_LEFT,
    PE_COMMAND_ALIGN_CENTER,
    PE_COMMAND_ALIGN_RIGHT,
    PE_COMMAND_FEED,
    PE_COMMAND_QR,
    PE_COMMAND_IMAGE,
    PE_COMMAND_CUT,
    PE_COMMAND_COLUMNS
};

struct PE_PrintCommand {
    PE_CommandType type = PE_CommandType::PE_COMMAND_TEXT;
    std::string text;
    int value = 0;
    std::span<const unsigned char> data;
    int width = 0;
    int height = 0;
    std::string secondary_text; // PE_COMMAND_COLUMNS의 오른쪽 내용
};


PE_Printer* pe_create();

PE_Result pe_initialize(
    PE_Printer* printer,
    const PE_PrinterConfig& config
);

PE_Result pe_print_test(PE_Printer* printer);

PE_Result pe_print_test_text(
    PE_Printer* printer,
    const std::string& text
);

PE_Result pe_print_json(
    PE_Printer* printer,
    const std::string& form,
    const std::string& json
);

PE_Result pe_print_commands(
    PE_Printer* printer,
    std::span<const PE_PrintCommand> commands
);

// 초기화되지 않은 프린터는 빈 문자열을 반환합니다.
std::string pe_get_printer_type(const PE_Printer* printer);

void pe_shutdown(
    PE_Printer* printer
);

void pe_destroy(
    PE_Printer* printer
);

#endif
