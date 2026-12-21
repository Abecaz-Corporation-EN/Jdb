#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0603

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <algorithm>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

#define ID_EDITOR       1001
#define ID_PROBLEMS     1002
#define ID_OUTPUT       1003
#define ID_STATUS       1004
#define ID_PROGRESS     1005
#define ID_OPEN         2001
#define ID_SAVE         2002
#define ID_SAVE_AS      2003
#define ID_RUN          2004
#define ID_ANALYZE      2005
#define ID_EXIT         2006
#define ID_CLEAR        2007
#define ID_ABOUT        2008

struct JdbError {
    int line;
    std::wstring type;
    std::wstring message;
};

HINSTANCE g_instance = nullptr;
HWND g_window = nullptr;
HWND g_editor = nullptr;
HWND g_problems = nullptr;
HWND g_output = nullptr;
HWND g_status = nullptr;
HWND g_progress = nullptr;

HFONT g_editorFont = nullptr;
HFONT g_uiFont = nullptr;

std::wstring g_currentFile;
std::vector<JdbError> g_errors;

bool g_running = false;

const wchar_t* APP_NAME = L"Jdb IDE";
const wchar_t* APP_VERSION = L"3.11.0-database";

// --------------------------------------------------
// UTILIDADES
// --------------------------------------------------

void SetStatus(const std::wstring& text) {
    SetWindowTextW(g_status, text.c_str());
}

void AppendText(HWND control, const std::wstring& text) {
    int length = GetWindowTextLengthW(control);

    SendMessageW(
        control,
        EM_SETSEL,
        length,
        length
    );

    SendMessageW(
        control,
        EM_REPLACESEL,
        FALSE,
        reinterpret_cast<LPARAM>(text.c_str())
    );
}

std::wstring GetEditorText() {
    int length = GetWindowTextLengthW(g_editor);

    std::vector<wchar_t> buffer(length + 1);

    GetWindowTextW(
        g_editor,
        buffer.data(),
        length + 1
    );

    return std::wstring(buffer.data());
}

void SetOutput(const std::wstring& text) {
    SetWindowTextW(g_output, text.c_str());
}

void SetProblems(const std::wstring& text) {
    SetWindowTextW(g_problems, text.c_str());
}

void ShowError(const std::wstring& message) {
    MessageBoxW(
        g_window,
        message.c_str(),
        L"Jdb - Erro",
        MB_OK | MB_ICONERROR
    );
}

void ShowInformation(const std::wstring& message) {
    MessageBoxW(
        g_window,
        message.c_str(),
        APP_NAME,
        MB_OK | MB_ICONINFORMATION
    );
}

// --------------------------------------------------
// ARQUIVOS UTF-8
// --------------------------------------------------

bool ReadUTF8File(
    const std::wstring& path,
    std::wstring& result
) {
    HANDLE file = CreateFileW(
        path.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (file == INVALID_HANDLE_VALUE)
        return false;

    LARGE_INTEGER size{};

    if (!GetFileSizeEx(file, &size) ||
        size.QuadPart > 10 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }

    std::string content(
        static_cast<size_t>(size.QuadPart),
        '\0'
    );

    DWORD bytesRead = 0;

    bool success = ReadFile(
        file,
        content.data(),
        static_cast<DWORD>(content.size()),
        &bytesRead,
        nullptr
    );

    CloseHandle(file);

    if (!success)
        return false;

    content.resize(bytesRead);

    if (content.empty()) {
        result.clear();
        return true;
    }

    int required = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        content.data(),
        static_cast<int>(content.size()),
        nullptr,
        0
    );

    if (required <= 0)
        return false;

    result.resize(required);

    return MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        content.data(),
        static_cast<int>(content.size()),
        result.data(),
        required
    ) > 0;
}

bool WriteUTF8File(
    const std::wstring& path,
    const std::wstring& content
) {
    int required = WideCharToMultiByte(
        CP_UTF8,
        0,
        content.data(),
        static_cast<int>(content.size()),
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (required < 0)
        return false;

    std::string utf8(required, '\0');

    if (required > 0) {
        if (!WideCharToMultiByte(
            CP_UTF8,
            0,
            content.data(),
            static_cast<int>(content.size()),
            utf8.data(),
            required,
            nullptr,
            nullptr
        )) {
            return false;
        }
    }

    HANDLE file = CreateFileW(
        path.c_str(),
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (file == INVALID_HANDLE_VALUE)
        return false;

    DWORD written = 0;

    bool success = WriteFile(
        file,
        utf8.data(),
        static_cast<DWORD>(utf8.size()),
        &written,
        nullptr
    );

    CloseHandle(file);

    return success &&
           written == utf8.size();
}

// --------------------------------------------------
// DIAGNÓSTICOS
// --------------------------------------------------

void AddError(
    int line,
    const std::wstring& type,
    const std::wstring& message
) {
    g_errors.push_back({
        line,
        type,
        message
    });
}

void DisplayErrors() {
    SetProblems(L"");

    if (g_errors.empty()) {
        AppendText(
            g_problems,
            L"Nenhum problema encontrado.\r\n"
        );

        return;
    }

    for (const auto& error : g_errors) {
        std::wstringstream text;

        text
            << L"[ERRO] "
            << error.type
            << L" | Linha "
            << error.line
            << L"\r\n"
            << L"  "
            << error.message
            << L"\r\n\r\n";

        AppendText(g_problems, text.str());
    }
}

// --------------------------------------------------
// ANÁLISE ESTRUTURAL
// --------------------------------------------------

void AnalyzeCode() {
    g_errors.clear();

    SetProblems(L"");
    SetStatus(L"Analisando código...");

    SendMessageW(
        g_progress,
        PBM_SETPOS,
        0,
        0
    );

    std::wstring code = GetEditorText();

    std::wistringstream stream(code);
    std::wstring line;

    int lineNumber = 0;
    int openedTables = 0;

    bool insideTable = false;

    while (std::getline(stream, line)) {
        lineNumber++;

        SendMessageW(
            g_progress,
            PBM_SETPOS,
            (lineNumber % 100),
            0
        );

        size_t first = line.find_first_not_of(L" \t\r");

        if (first == std::wstring::npos)
            continue;

        std::wstring trimmed = line.substr(first);

        if (trimmed[0] == L'#')
            continue;

        if (trimmed.find(L"$") == 0) {
            if (insideTable) {
                AddError(
                    lineNumber,
                    L"Estrutura",
                    L"Uma nova tabela foi encontrada antes "
                    L"do fechamento da tabela anterior."
                );
            }

            insideTable = true;
        }

        if (trimmed.find(L"{") != std::wstring::npos) {
            openedTables++;
        }

        if (trimmed.find(L"}") != std::wstring::npos) {
            if (openedTables <= 0) {
                AddError(
                    lineNumber,
                    L"Estrutura",
                    L"Fechamento sem abertura correspondente."
                );
            } else {
                openedTables--;
                insideTable = false;
            }
        }

        if (trimmed.find(L"=") != std::wstring::npos) {
            size_t separator = trimmed.find(L'=');

            std::wstring left =
                trimmed.substr(0, separator);

            std::wstring right =
                trimmed.substr(separator + 1);

            if (left.find(L'"') == std::wstring::npos) {
                AddError(
                    lineNumber,
                    L"Propriedade",
                    L"O nome da propriedade deve estar "
                    L"entre aspas duplas."
                );
            }

            if (right.find(L'"') == std::wstring::npos) {
                AddError(
                    lineNumber,
                    L"Valor",
                    L"O valor deve estar entre aspas duplas."
                );
            }
        }
    }

    if (openedTables > 0) {
        AddError(
            lineNumber,
            L"Estrutura",
            L"Esperado o fechamento da estrutura da tabela."
        );
    }

    DisplayErrors();

    SendMessageW(
        g_progress,
        PBM_SETPOS,
        100,
        0
    );

    if (g_errors.empty()) {
        SetStatus(L"Análise concluída: 0 erros.");

        AppendText(
            g_output,
            L"[Jdb] Análise concluída. Nenhum erro detectado.\r\n"
        );
    } else {
        std::wstringstream message;

        message
            << L"Análise concluída. "
            << g_errors.size()
            << L" erro(s) encontrado(s).";

        SetStatus(message.str());

        AppendText(
            g_output,
            L"[Jdb] Foram encontrados problemas no código.\r\n"
        );
    }
}

// --------------------------------------------------
// INTEGRAÇÃO COM PYTHON
// --------------------------------------------------

std::wstring QuoteArgument(const std::wstring& value) {
    std::wstring result = L"\"";

    for (wchar_t character : value) {
        if (character == L'"')
            result += L'\\';

        result += character;
    }

    result += L'"';

    return result;
}

bool ExecuteInterpreter() {
    if (g_currentFile.empty()) {
        ShowError(
            L"Salve o arquivo antes de executar."
        );

        return false;
    }

    wchar_t pythonPath[MAX_PATH]{};

    DWORD size = GetEnvironmentVariableW(
        L"JDB_PYTHON",
        pythonPath,
        MAX_PATH
    );

    std::wstring interpreter =
        size > 0 && size < MAX_PATH
        ? pythonPath
        : L"python";

    std::wstring command =
        QuoteArgument(interpreter) +
        L" -m main " +
        QuoteArgument(g_currentFile);

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);

    PROCESS_INFORMATION process{};

    std::vector<wchar_t> mutableCommand(
        command.begin(),
        command.end()
    );

    mutableCommand.push_back(L'\0');

    BOOL success = CreateProcessW(
        nullptr,
        mutableCommand.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NO_WINDOW,
        nullptr,
        nullptr,
        &startup,
        &process
    );

    if (!success) {
        ShowError(
            L"Não foi possível iniciar o interpretador Python "
            L"da Jdb.\r\n\r\n"
            L"Verifique se ele está instalado e configurado."
        );

        return false;
    }

    WaitForSingleObject(
        process.hProcess,
        INFINITE
    );

    DWORD exitCode = 1;

    GetExitCodeProcess(
        process.hProcess,
        &exitCode
    );

    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);

    if (exitCode == 0) {
        AppendText(
            g_output,
            L"[Jdb] Processo finalizado com sucesso.\r\n"
        );
        SetStatus(L"Execução concluída.");
        return true;
    }

    AppendText(
        g_output,
        L"[Jdb] O interpretador retornou um erro.\r\n"
    );

    SetStatus(L"Execução finalizada com erro.");

    return false;
}

// --------------------------------------------------
// EXECUÇÃO
// --------------------------------------------------

void RunCode() {
    if (g_running)
        return;

    g_running = true;

    SetOutput(L"");
    SetStatus(L"Verificando código...");

    AnalyzeCode();

    if (!g_errors.empty()) {
        ShowError(
            L"A execução foi cancelada porque foram "
            L"encontrados erros.\r\n\r\n"
            L"Consulte o painel Problems."
        );

        g_running = false;
        return;
    }

    SetStatus(L"Executando Jdb...");

    AppendText(
        g_output,
        L"[Jdb] Iniciando interpretador...\r\n"
    );

    ExecuteInterpreter();

    g_running = false;
}

// --------------------------------------------------
// DIÁLOGOS DE ARQUIVOS
// --------------------------------------------------

void OpenFile() {
    wchar_t filename[MAX_PATH]{};

    OPENFILENAMEW dialog{};

    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = g_window;

    dialog.lpstrFilter =
        L"Jdb Files (*.db-j)\0*.db-j\0"
        L"All Files (*.*)\0*.*\0";

    dialog.lpstrFile = filename;
    dialog.nMaxFile = MAX_PATH;

    dialog.Flags =
        OFN_FILEMUSTEXIST |
        OFN_PATHMUSTEXIST;

    if (!GetOpenFileNameW(&dialog))
        return;

    std::wstring content;

    if (!ReadUTF8File(filename, content)) {
        ShowError(
            L"Não foi possível ler o arquivo."
        );

        return;
    }

    SetWindowTextW(
        g_editor,
        content.c_str()
    );

    g_currentFile = filename;

    SetStatus(L"Arquivo aberto.");

    SetOutput(
        L"[Jdb] Arquivo carregado.\r\n"
    );

    AnalyzeCode();
}

void SaveAs() {
    wchar_t filename[MAX_PATH]{};

    OPENFILENAMEW dialog{};

    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = g_window;

    dialog.lpstrFilter =
        L"Jdb Files (*.db-j)\0*.db-j\0";

    dialog.lpstrFile = filename;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrDefExt = L"db-j";

    dialog.Flags =
        OFN_OVERWRITEPROMPT |
        OFN_PATHMUSTEXIST;

    if (!GetSaveFileNameW(&dialog))
        return;

    g_currentFile = filename;

    SaveFile:
    if (!WriteUTF8File(
        g_currentFile,
        GetEditorText()
    )) {
        ShowError(L"Não foi possível salvar o arquivo.");
        return;
    }

    SetStatus(L"Arquivo salvo.");
}

void SaveFile() {
    if (g_currentFile.empty()) {
        SaveAs();
        return;
    }

    if (!WriteUTF8File(
        g_currentFile,
        GetEditorText()
    )) {
        ShowError(L"Não foi possível salvar o arquivo.");
        return;
    }

    SetStatus(L"Arquivo salvo.");
}

// --------------------------------------------------
// MENUS
// --------------------------------------------------

void CreateApplicationMenu(HWND hwnd) {
    HMENU menu = CreateMenu();

    HMENU file = CreatePopupMenu();
    HMENU execution = CreatePopupMenu();
    HMENU help = CreatePopupMenu();

    AppendMenuW(file, MF_STRING, ID_OPEN, L"Abrir...");
    AppendMenuW(file, MF_STRING, ID_SAVE, L"Salvar");
    AppendMenuW(file, MF_STRING, ID_SAVE_AS, L"Salvar como...");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, ID_EXIT, L"Sair");

    AppendMenuW(execution, MF_STRING, ID_ANALYZE, L"Analisar código");
    AppendMenuW(execution, MF_STRING, ID_RUN, L"Executar");
    AppendMenuW(execution, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(execution, MF_STRING, ID_CLEAR, L"Limpar saída");

    AppendMenuW(help, MF_STRING, ID_ABOUT, L"Sobre a Jdb IDE");

    AppendMenuW(menu, MF_POPUP, (UINT_PTR)file, L"Arquivo");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)execution, L"Executar");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)help, L"Ajuda");

    SetMenu(hwnd, menu);
}

// --------------------------------------------------
// INTERFACE
// --------------------------------------------------

void ApplyFont(HWND control, HFONT font) {
    SendMessageW(
        control,
        WM_SETFONT,
        reinterpret_cast<WPARAM>(font),
        TRUE
    );
}

void CreateInterface(HWND hwnd) {
    CreateApplicationMenu(hwnd);

    g_uiFont = CreateFontW(
        16, 0, 0, 0,
        FW_NORMAL,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH,
        L"Segoe UI"
    );

    g_editorFont = CreateFontW(
        17, 0, 0, 0,
        FW_NORMAL,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        FIXED_PITCH,
        L"JetBrains Mono"
    );

    g_editor = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        L"EDIT",
        L"",
        WS_CHILD |
        WS_VISIBLE |
        WS_VSCROLL |
        WS_HSCROLL |
        ES_MULTILINE |
        ES_AUTOVSCROLL |
        ES_AUTOHSCROLL |
        ES_WANTRETURN,
        10, 10, 900, 450,
        hwnd,
        (HMENU)ID_EDITOR,
        g_instance,
        nullptr
    );

    ApplyFont(g_editor, g_editorFont);

    g_problems = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        L"EDIT",
        L"",
        WS_CHILD |
        WS_VISIBLE |
        WS_VSCROLL |
        ES_MULTILINE |
        ES_READONLY,
        10, 470, 900, 110,
        hwnd,
        (HMENU)ID_PROBLEMS,
        g_instance,
        nullptr
    );

    ApplyFont(g_problems, g_uiFont);

    g_output = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        L"EDIT",
        L"",
        WS_CHILD |
        WS_VISIBLE |
        WS_VSCROLL |
        ES_MULTILINE |
        ES_READONLY,
        10, 590, 900, 80,
        hwnd,
        (HMENU)ID_OUTPUT,
        g_instance,
        nullptr
    );

    ApplyFont(g_output, g_uiFont);

    g_progress = CreateWindowExW(
        0,
        PROGRESS_CLASSW,
        nullptr,
        WS_CHILD |
        WS_VISIBLE |
        PBS_SMOOTH,
        10, 680, 900, 18,
        hwnd,
        (HMENU)ID_PROGRESS,
        g_instance,
        nullptr
    );

    SendMessageW(
        g_progress,
        PBM_SETRANGE,
        0,
        MAKELPARAM(0, 100)
    );

    SendMessageW(
        g_progress,
        PBM_SETBARCOLOR,
        0,
        RGB(0, 220, 70)
    );

    SendMessageW(
        g_progress,
        PBM_SETBKCOLOR,
        0,
        RGB(235, 235, 235)
    );

    g_status = CreateWindowExW(
        0,
        L"STATIC",
        L"Jdb IDE - Pronto",
        WS_CHILD |
        WS_VISIBLE |
        SS_LEFT,
        10, 705, 900, 25,
        hwnd,
        (HMENU)ID_STATUS,
        g_instance,
        nullptr
    );

    ApplyFont(g_status, g_uiFont);
}

// --------------------------------------------------
// REDIMENSIONAMENTO
// --------------------------------------------------

void ResizeInterface(HWND hwnd) {
    RECT rect{};

    GetClientRect(hwnd, &rect);

    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;

    int editorHeight = height * 55 / 100;
    int problemsHeight = height * 20 / 100;
    int outputHeight = height * 15 / 100;

    MoveWindow(
        g_editor,
        10, 10,
        width - 20,
        editorHeight - 10,
        TRUE
    );

    MoveWindow(
        g_problems,
        10,
        editorHeight + 10,
        width - 20,
        problemsHeight - 10,
        TRUE
    );

    MoveWindow(
        g_output,
        10,
        editorHeight + problemsHeight + 10,
        width - 20,
        outputHeight - 10,
        TRUE
    );

    MoveWindow(
        g_progress,
        10,
        height - 45,
        width - 20,
        16,
        TRUE
    );

    MoveWindow(
        g_status,
        10,
        height - 25,
        width - 20,
        20,
        TRUE
    );
}

// --------------------------------------------------
// EVENTOS
// --------------------------------------------------

LRESULT CALLBACK WindowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    switch (message) {
        case WM_CREATE:
            CreateInterface(hwnd);
            return 0;

        case WM_SIZE:
            ResizeInterface(hwnd);
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ID_OPEN:
                    OpenFile();
                    return 0;

                case ID_SAVE:
                    SaveFile();
                    return 0;

                case ID_SAVE_AS:
                    SaveAs();
                    return 0;

                case ID_ANALYZE:
                    AnalyzeCode();
                    return 0;

                case ID_RUN:
                    RunCode();
                    return 0;

                case ID_CLEAR:
                    SetOutput(L"");
                    return 0;

                case ID_EXIT:
                    DestroyWindow(hwnd);
                    return 0;

                case ID_ABOUT:
                    ShowInformation(
                        L"Jdb IDE\r\n"
                        L"Version 3.11.0-database\r\n\r\n"
                        L"Abecáz Corporation EN\r\n"
                        L"MIT License"
                    );
                    return 0;
            }
            break;

        case WM_CLOSE:
            if (MessageBoxW(
                hwnd,
                L"Deseja fechar a Jdb IDE?",
                L"Jdb IDE",
                MB_YESNO | MB_ICONQUESTION
            ) == IDYES) {
                DestroyWindow(hwnd);
            }

            return 0;

        case WM_DESTROY:
            if (g_editorFont)
                DeleteObject(g_editorFont);

            if (g_uiFont)
                DeleteObject(g_uiFont);

            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(
        hwnd,
        message,
        wParam,
        lParam
    );
}

// --------------------------------------------------
// INICIALIZAÇÃO
// --------------------------------------------------

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int showCommand
) {
    g_instance = instance;

    INITCOMMONCONTROLSEX controls{};

    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_PROGRESS_CLASS;

    InitCommonControlsEx(&controls);

    const wchar_t CLASS_NAME[] = L"JdbIDEWindow";

    WNDCLASSW windowClass{};

    windowClass.lpfnWndProc = WindowProcedure;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = CLASS_NAME;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground =
        reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);

    if (!RegisterClassW(&windowClass))
        return 1;

    g_window = CreateWindowExW(
        0,
        CLASS_NAME,
        L"Jdb IDE - 3.11.0-database",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1200,
        850,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (!g_window)
        return 1;

    ShowWindow(g_window, showCommand);
    UpdateWindow(g_window);

    MSG message{};

    while (GetMessageW(
        &message,
        nullptr,
        0,
        0
    ) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return static_cast<int>(message.wParam);
}
