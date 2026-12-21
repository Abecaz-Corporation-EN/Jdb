#define JDB_LIBSRC_EXPORTS

#include "libsrc.h"

#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <mutex>
#include <algorithm>
#include <cstdint>

namespace fs = std::filesystem;

// =====================================================
// ESTADO INTERNO
// =====================================================

static bool g_initialized = false;

static std::wstring g_lastError;
static std::wstring g_projectPath;
static std::wstring g_projectName;

static std::vector<JdbDiagnostic> g_diagnostics;

static std::mutex g_mutex;

// =====================================================
// FUNÇÕES INTERNAS
// =====================================================

static void SetError(const std::wstring& message)
{
    g_lastError = message;
}

static bool IsInitialized()
{
    if (!g_initialized)
    {
        SetError(L"Jdb library is not initialized.");
        return false;
    }

    return true;
}

static void AddDiagnostic(
    int line,
    int column,
    int severity,
    const wchar_t* code,
    const wchar_t* message)
{
    JdbDiagnostic diagnostic{};

    diagnostic.line = line;
    diagnostic.column = column;
    diagnostic.severity = severity;

    wcsncpy_s(
        diagnostic.code,
        code ? code : L"JDB000",
        _TRUNCATE
    );

    wcsncpy_s(
        diagnostic.message,
        message ? message : L"Unknown diagnostic.",
        _TRUNCATE
    );

    g_diagnostics.push_back(diagnostic);
}

// =====================================================
// CORE
// =====================================================

int JDB_CALL JdbInitialize()
{
    std::lock_guard<std::mutex> lock(g_mutex);

    if (g_initialized)
        return JDB_OK;

    g_diagnostics.clear();
    g_lastError.clear();

    g_initialized = true;

    return JDB_OK;
}

void JDB_CALL JdbShutdown()
{
    std::lock_guard<std::mutex> lock(g_mutex);

    g_diagnostics.clear();

    g_projectPath.clear();
    g_projectName.clear();

    g_initialized = false;
}

const wchar_t* JDB_CALL JdbGetVersion()
{
    return L"3.11.0-database";
}

const wchar_t* JDB_CALL JdbGetLastError()
{
    return g_lastError.c_str();
}

// =====================================================
// DIAGNOSTICS
// =====================================================

int JDB_CALL JdbGetDiagnosticCount()
{
    return static_cast<int>(g_diagnostics.size());
}

int JDB_CALL JdbGetDiagnostic(
    int index,
    JdbDiagnostic* diagnostic)
{
    if (!diagnostic)
        return JDB_INVALID_ARGUMENT;

    if (index < 0 ||
        index >= static_cast<int>(g_diagnostics.size()))
    {
        return JDB_NOT_FOUND;
    }

    *diagnostic = g_diagnostics[index];

    return JDB_OK;
}

void JDB_CALL JdbClearDiagnostics()
{
    g_diagnostics.clear();
}

int JDB_CALL JdbDiagnosticGetCount()
{
    return JdbGetDiagnosticCount();
}

int JDB_CALL JdbDiagnosticGet(
    int index,
    JdbDiagnostic* diagnostic)
{
    return JdbGetDiagnostic(index, diagnostic);
}

void JDB_CALL JdbDiagnosticClear()
{
    JdbClearDiagnostics();
}

// =====================================================
// ERROR MANAGER
// =====================================================

int JDB_CALL JdbAddError(
    int line,
    int column,
    const wchar_t* code,
    const wchar_t* message)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!message)
        return JDB_INVALID_ARGUMENT;

    AddDiagnostic(
        line,
        column,
        JDB_SEVERITY_ERROR,
        code,
        message
    );

    return JDB_OK;
}

int JDB_CALL JdbGetErrorCount()
{
    int count = 0;

    for (const auto& diagnostic : g_diagnostics)
    {
        if (diagnostic.severity == JDB_SEVERITY_ERROR)
            count++;
    }

    return count;
}

int JDB_CALL JdbClearErrors()
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    g_diagnostics.erase(
        std::remove_if(
            g_diagnostics.begin(),
            g_diagnostics.end(),
            [](const JdbDiagnostic& diagnostic)
            {
                return diagnostic.severity == JDB_SEVERITY_ERROR;
            }
        ),
        g_diagnostics.end()
    );

    return JDB_OK;
}

// =====================================================
// SYNTAX CHECKER
// =====================================================

int JDB_CALL JdbCheckBrackets(const wchar_t* code)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!code)
        return JDB_INVALID_ARGUMENT;

    int balance = 0;
    int line = 1;
    int column = 0;

    bool insideString = false;
    wchar_t stringDelimiter = L'\0';

    for (const wchar_t* p = code; *p; ++p)
    {
        wchar_t c = *p;

        if (c == L'\n')
        {
            line++;
            column = 0;
            continue;
        }

        column++;

        if ((c == L'"' || c == L'\'') &&
            (!insideString || c == stringDelimiter))
        {
            insideString = !insideString;

            if (insideString)
                stringDelimiter = c;

            continue;
        }

        if (insideString)
            continue;

        if (c == L'{')
            balance++;

        if (c == L'}')
            balance--;

        if (balance < 0)
        {
            AddDiagnostic(
                line,
                column,
                JDB_SEVERITY_ERROR,
                L"JDB1001",
                L"Unexpected closing bracket."
            );

            return JDB_ERROR;
        }
    }

    if (insideString)
    {
        AddDiagnostic(
            line,
            column,
            JDB_SEVERITY_ERROR,
            L"JDB1002",
            L"Unclosed string."
        );

        return JDB_ERROR;
    }

    if (balance != 0)
    {
        AddDiagnostic(
            line,
            column,
            JDB_SEVERITY_ERROR,
            L"JDB1003",
            L"Unbalanced brackets."
        );

        return JDB_ERROR;
    }

    return JDB_OK;
}

int JDB_CALL JdbCheckStrings(const wchar_t* code)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!code)
        return JDB_INVALID_ARGUMENT;

    bool insideString = false;
    wchar_t delimiter = L'\0';

    int line = 1;
    int column = 0;

    for (const wchar_t* p = code; *p; ++p)
    {
        wchar_t c = *p;

        if (c == L'\n')
        {
            line++;
            column = 0;
            continue;
        }

        column++;

        if (c == L'"' || c == L'\'')
        {
            if (!insideString)
            {
                insideString = true;
                delimiter = c;
            }
            else if (c == delimiter)
            {
                insideString = false;
            }
        }
    }

    if (insideString)
    {
        AddDiagnostic(
            line,
            column,
            JDB_SEVERITY_ERROR,
            L"JDB1004",
            L"String was not closed."
        );

        return JDB_ERROR;
    }

    return JDB_OK;
}

int JDB_CALL JdbCheckStatements(const wchar_t* code)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!code)
        return JDB_INVALID_ARGUMENT;

    std::wistringstream stream(code);
    std::wstring line;

    int lineNumber = 0;

    while (std::getline(stream, line))
    {
        lineNumber++;

        size_t first = line.find_first_not_of(L" \t\r");

        if (first == std::wstring::npos)
            continue;

        std::wstring content = line.substr(first);

        if (content[0] == L'#')
            continue;

        if (content[0] == L'=')
        {
            AddDiagnostic(
                lineNumber,
                static_cast<int>(first + 1),
                JDB_SEVERITY_ERROR,
                L"JDB1005",
                L"Invalid property declaration."
            );

            return JDB_ERROR;
        }
    }

    return JDB_OK;
}

int JDB_CALL JdbCheckSyntax(const wchar_t* code)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!code)
        return JDB_INVALID_ARGUMENT;

    JdbClearDiagnostics();

    int result = JDB_OK;

    if (JdbCheckStrings(code) != JDB_OK)
        result = JDB_ERROR;

    if (JdbCheckBrackets(code) != JDB_OK)
        result = JDB_ERROR;

    if (JdbCheckStatements(code) != JDB_OK)
        result = JDB_ERROR;

    return result;
}

// =====================================================
// CODE ANALYZER
// =====================================================

int JDB_CALL JdbAnalyzeCode(const wchar_t* code)
{
    return JdbCheckSyntax(code);
}

// =====================================================
// FILE SYSTEM
// =====================================================

int JDB_CALL JdbFileExists(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    return fs::is_regular_file(path)
        ? 1
        : 0;
}

int JDB_CALL JdbDirectoryExists(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    return fs::is_directory(path)
        ? 1
        : 0;
}

int JDB_CALL JdbReadFile(
    const wchar_t* path,
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path || !required)
        return JDB_INVALID_ARGUMENT;

    std::ifstream file(
        fs::path(path),
        std::ios::binary
    );

    if (!file)
    {
        SetError(L"Unable to open file.");
        return JDB_NOT_FOUND;
    }

    std::string data(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );

    int size = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        data.data(),
        static_cast<int>(data.size()),
        nullptr,
        0
    );

    if (size == 0 && !data.empty())
    {
        SetError(L"Invalid UTF-8 file.");
        return JDB_ERROR;
    }

    *required = static_cast<size_t>(size) + 1;

    if (!output || capacity < *required)
        return JDB_BUFFER_TOO_SMALL;

    if (size > 0)
    {
        MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            data.data(),
            static_cast<int>(data.size()),
            output,
            size
        );
    }

    output[size] = L'\0';

    return JDB_OK;
}

int JDB_CALL JdbWriteFile(
    const wchar_t* path,
    const wchar_t* content)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path || !content)
        return JDB_INVALID_ARGUMENT;

    int size = WideCharToMultiByte(
        CP_UTF8,
        0,
        content,
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (size <= 0)
        return JDB_ERROR;

    std::string data(size, '\0');

    WideCharToMultiByte(
        CP_UTF8,
        0,
        content,
        -1,
        data.data(),
        size,
        nullptr,
        nullptr
    );

    data.pop_back();

    std::ofstream file(
        fs::path(path),
        std::ios::binary
    );

    if (!file)
        return JDB_ACCESS_DENIED;

    file.write(data.data(), data.size());

    return file.good()
        ? JDB_OK
        : JDB_ERROR;
}

int JDB_CALL JdbCreateFile(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    std::ofstream file{fs::path(path)};

    return file
        ? JDB_OK
        : JDB_ERROR;
}

int JDB_CALL JdbDeleteFile(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    std::error_code error;

    bool removed = fs::remove(path, error);

    if (error)
        return JDB_ERROR;

    return removed
        ? JDB_OK
        : JDB_NOT_FOUND;
}

int JDB_CALL JdbCreateDirectory(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    std::error_code error;

    fs::create_directories(path, error);

    return error
        ? JDB_ERROR
        : JDB_OK;
}

int JDB_CALL JdbDeleteDirectory(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    std::error_code error;

    fs::remove_all(path, error);

    return error
        ? JDB_ERROR
        : JDB_OK;
}

int JDB_CALL JdbCopyFile(
    const wchar_t* source,
    const wchar_t* destination)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!source || !destination)
        return JDB_INVALID_ARGUMENT;

    std::error_code error;

    fs::copy_file(
        source,
        destination,
        fs::copy_options::overwrite_existing,
        error
    );

    return error
        ? JDB_ERROR
        : JDB_OK;
}

int JDB_CALL JdbMoveFile(
    const wchar_t* source,
    const wchar_t* destination)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!source || !destination)
        return JDB_INVALID_ARGUMENT;

    std::error_code error;

    fs::rename(source, destination, error);

    return error
        ? JDB_ERROR
        : JDB_OK;
}

// =====================================================
// PROJECT MANAGER
// =====================================================

int JDB_CALL JdbProjectCreate(
    const wchar_t* path,
    const wchar_t* name)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path || !name)
        return JDB_INVALID_ARGUMENT;

    fs::path projectPath(path);

    std::error_code error;

    fs::create_directories(projectPath, error);

    if (error)
        return JDB_ERROR;

    g_projectPath = projectPath.wstring();
    g_projectName = name;

    std::wstring config =
        L"name=\"" + g_projectName + L"\"\n"
        L"version=\"1.0.0\"\n"
        L"language=\"Jdb\"\n";

    return JdbWriteFile(
        (projectPath / L"jdb.project").c_str(),
        config.c_str()
    );
}

int JDB_CALL JdbProjectOpen(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    fs::path projectPath(path);

    if (!fs::is_directory(projectPath))
        return JDB_NOT_FOUND;

    fs::path config = projectPath / L"jdb.project";

    if (!fs::is_regular_file(config))
        return JDB_NOT_FOUND;

    g_projectPath = projectPath.wstring();
    g_projectName = projectPath.filename().wstring();

    return JDB_OK;
}

int JDB_CALL JdbProjectClose()
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    g_projectPath.clear();
    g_projectName.clear();

    return JDB_OK;
}

int JDB_CALL JdbProjectSave()
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (g_projectPath.empty())
        return JDB_NOT_FOUND;

    std::wstring config =
        L"name=\"" + g_projectName + L"\"\n"
        L"version=\"1.0.0\"\n"
        L"language=\"Jdb\"\n";

    fs::path configPath =
        fs::path(g_projectPath) / L"jdb.project";

    return JdbWriteFile(
        configPath.c_str(),
        config.c_str()
    );
}

int JDB_CALL JdbProjectGetInfo(
    JdbProjectInfo* info)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!info)
        return JDB_INVALID_ARGUMENT;

    if (g_projectPath.empty())
        return JDB_NOT_FOUND;

    ZeroMemory(info, sizeof(JdbProjectInfo));

    wcsncpy_s(
        info->name,
        g_projectName.c_str(),
        _TRUNCATE
    );

    wcsncpy_s(
        info->path,
        g_projectPath.c_str(),
        _TRUNCATE
    );

    wcsncpy_s(
        info->language,
        L"Jdb",
        _TRUNCATE
    );

    wcsncpy_s(
        info->version,
        L"3.11.0-database",
        _TRUNCATE
    );

    return JDB_OK;
}

int JDB_CALL JdbProjectIsOpen()
{
    return !g_projectPath.empty();
}

// =====================================================
// MEMORY
// =====================================================

void JDB_CALL JdbFreeBuffer(void* buffer)
{
    if (buffer)
        HeapFree(GetProcessHeap(), 0, buffer);
}
// =====================================================
// 6. LANGUAGE MANAGER
// =====================================================

struct JdbLanguageEntry
{
    std::wstring id;
    std::wstring name;
    std::wstring extension;
};

static std::vector<JdbLanguageEntry> g_languages;

int JDB_CALL JdbLanguageRegister(
    const wchar_t* id,
    const wchar_t* name,
    const wchar_t* extension)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id || !name || !extension)
        return JDB_INVALID_ARGUMENT;

    for (const auto& language : g_languages)
    {
        if (language.id == id)
            return JDB_ALREADY_EXISTS;
    }

    g_languages.push_back({
        id,
        name,
        extension
    });

    return JDB_OK;
}

int JDB_CALL JdbLanguageUnregister(const wchar_t* id)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id)
        return JDB_INVALID_ARGUMENT;

    auto it = std::remove_if(
        g_languages.begin(),
        g_languages.end(),
        [&](const JdbLanguageEntry& language)
        {
            return language.id == id;
        }
    );

    if (it == g_languages.end())
        return JDB_NOT_FOUND;

    g_languages.erase(it, g_languages.end());

    return JDB_OK;
}

int JDB_CALL JdbLanguageExists(const wchar_t* id)
{
    if (!IsInitialized() || !id)
        return 0;

    return std::any_of(
        g_languages.begin(),
        g_languages.end(),
        [&](const JdbLanguageEntry& language)
        {
            return language.id == id;
        }
    );
}

int JDB_CALL JdbLanguageGetExtension(
    const wchar_t* id,
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id || !required)
        return JDB_INVALID_ARGUMENT;

    for (const auto& language : g_languages)
    {
        if (language.id == id)
        {
            *required = language.extension.size() + 1;

            if (!output || capacity < *required)
                return JDB_BUFFER_TOO_SMALL;

            wcscpy_s(
                output,
                capacity,
                language.extension.c_str()
            );

            return JDB_OK;
        }
    }

    return JDB_NOT_FOUND;
}

// =====================================================
// 7. EXTENSION MANAGER
// =====================================================

static std::vector<JdbExtensionInfo> g_extensions;

int JDB_CALL JdbExtensionInstall(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    fs::path extensionPath(path);

    if (!fs::exists(extensionPath))
        return JDB_NOT_FOUND;

    JdbExtensionInfo extension{};

    std::wstring name = extensionPath.stem().wstring();

    wcsncpy_s(
        extension.id,
        name.c_str(),
        _TRUNCATE
    );

    wcsncpy_s(
        extension.name,
        name.c_str(),
        _TRUNCATE
    );

    wcsncpy_s(
        extension.version,
        L"1.0.0",
        _TRUNCATE
    );

    wcsncpy_s(
        extension.path,
        extensionPath.c_str(),
        _TRUNCATE
    );

    extension.enabled = 1;

    for (const auto& existing : g_extensions)
    {
        if (wcscmp(existing.id, extension.id) == 0)
            return JDB_ALREADY_EXISTS;
    }

    g_extensions.push_back(extension);

    return JDB_OK;
}

int JDB_CALL JdbExtensionUninstall(const wchar_t* id)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id)
        return JDB_INVALID_ARGUMENT;

    auto it = std::remove_if(
        g_extensions.begin(),
        g_extensions.end(),
        [&](const JdbExtensionInfo& extension)
        {
            return wcscmp(extension.id, id) == 0;
        }
    );

    if (it == g_extensions.end())
        return JDB_NOT_FOUND;

    g_extensions.erase(it, g_extensions.end());

    return JDB_OK;
}

int JDB_CALL JdbExtensionEnable(const wchar_t* id)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id)
        return JDB_INVALID_ARGUMENT;

    for (auto& extension : g_extensions)
    {
        if (wcscmp(extension.id, id) == 0)
        {
            extension.enabled = 1;
            return JDB_OK;
        }
    }

    return JDB_NOT_FOUND;
}

int JDB_CALL JdbExtensionDisable(const wchar_t* id)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id)
        return JDB_INVALID_ARGUMENT;

    for (auto& extension : g_extensions)
    {
        if (wcscmp(extension.id, id) == 0)
        {
            extension.enabled = 0;
            return JDB_OK;
        }
    }

    return JDB_NOT_FOUND;
}

int JDB_CALL JdbExtensionGetInfo(
    const wchar_t* id,
    JdbExtensionInfo* info)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id || !info)
        return JDB_INVALID_ARGUMENT;

    for (const auto& extension : g_extensions)
    {
        if (wcscmp(extension.id, id) == 0)
        {
            *info = extension;
            return JDB_OK;
        }
    }

    return JDB_NOT_FOUND;
}

int JDB_CALL JdbExtensionGetCount()
{
    return static_cast<int>(g_extensions.size());
}

// =====================================================
// 8. RUNTIME MANAGER
// =====================================================

struct JdbRuntimeEntry
{
    std::wstring id;
    std::wstring executable;
};

static std::vector<JdbRuntimeEntry> g_runtimes;

int JDB_CALL JdbRuntimeRegister(
    const wchar_t* id,
    const wchar_t* executable)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id || !executable)
        return JDB_INVALID_ARGUMENT;

    if (!fs::exists(executable))
        return JDB_NOT_FOUND;

    for (const auto& runtime : g_runtimes)
    {
        if (runtime.id == id)
            return JDB_ALREADY_EXISTS;
    }

    g_runtimes.push_back({
        id,
        executable
    });

    return JDB_OK;
}

int JDB_CALL JdbRuntimeUnregister(const wchar_t* id)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id)
        return JDB_INVALID_ARGUMENT;

    auto it = std::remove_if(
        g_runtimes.begin(),
        g_runtimes.end(),
        [&](const JdbRuntimeEntry& runtime)
        {
            return runtime.id == id;
        }
    );

    if (it == g_runtimes.end())
        return JDB_NOT_FOUND;

    g_runtimes.erase(it, g_runtimes.end());

    return JDB_OK;
}

int JDB_CALL JdbRuntimeExists(const wchar_t* id)
{
    if (!IsInitialized() || !id)
        return 0;

    return std::any_of(
        g_runtimes.begin(),
        g_runtimes.end(),
        [&](const JdbRuntimeEntry& runtime)
        {
            return runtime.id == id;
        }
    );
}

int JDB_CALL JdbRuntimeGetPath(
    const wchar_t* id,
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!id || !required)
        return JDB_INVALID_ARGUMENT;

    for (const auto& runtime : g_runtimes)
    {
        if (runtime.id == id)
        {
            *required = runtime.executable.size() + 1;

            if (!output || capacity < *required)
                return JDB_BUFFER_TOO_SMALL;

            wcscpy_s(
                output,
                capacity,
                runtime.executable.c_str()
            );

            return JDB_OK;
        }
    }

    return JDB_NOT_FOUND;
}
// =====================================================
// 9. TERMINAL MANAGER - CONPTY
// =====================================================

#include <thread>
#include <atomic>

static HPCON g_hPseudoConsole = nullptr;
static HANDLE g_hTerminalInput = INVALID_HANDLE_VALUE;
static HANDLE g_hTerminalOutput = INVALID_HANDLE_VALUE;
static HANDLE g_hTerminalProcess = INVALID_HANDLE_VALUE;
static HANDLE g_hTerminalThread = INVALID_HANDLE_VALUE;

static std::atomic<bool> g_terminalRunning{ false };

static std::wstring g_terminalOutput;
static std::mutex g_terminalMutex;

static std::wstring GetTerminalExecutable(int terminalType)
{
    wchar_t buffer[MAX_PATH]{};

    if (terminalType == JDB_TERMINAL_PWSH)
    {
        DWORD size = SearchPathW(
            nullptr,
            L"pwsh.exe",
            nullptr,
            MAX_PATH,
            buffer,
            nullptr
        );

        if (size > 0 && size < MAX_PATH)
            return buffer;

        return L"pwsh.exe";
    }

    DWORD size = SearchPathW(
        nullptr,
        L"powershell.exe",
        nullptr,
        MAX_PATH,
        buffer,
        nullptr
    );

    if (size > 0 && size < MAX_PATH)
        return buffer;

    return L"powershell.exe";
}

int JDB_CALL JdbTerminalStart(
    int terminalType,
    const wchar_t* workingDirectory,
    int columns,
    int rows)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (terminalType != JDB_TERMINAL_POWERSHELL &&
        terminalType != JDB_TERMINAL_PWSH)
        return JDB_INVALID_ARGUMENT;

    if (g_terminalRunning)
        return JDB_ALREADY_EXISTS;

    if (columns <= 0 || rows <= 0)
        return JDB_INVALID_ARGUMENT;

    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    HANDLE inputRead = nullptr;
    HANDLE outputWrite = nullptr;

    if (!CreatePipe(
        &inputRead,
        &g_hTerminalInput,
        &security,
        0))
    {
        return JDB_PROCESS_ERROR;
    }

    if (!CreatePipe(
        &g_hTerminalOutput,
        &outputWrite,
        &security,
        0))
    {
        CloseHandle(inputRead);
        CloseHandle(g_hTerminalInput);

        g_hTerminalInput = INVALID_HANDLE_VALUE;

        return JDB_PROCESS_ERROR;
    }

    COORD size{};
    size.X = static_cast<SHORT>(columns);
    size.Y = static_cast<SHORT>(rows);

    HRESULT result = CreatePseudoConsole(
        size,
        inputRead,
        outputWrite,
        0,
        &g_hPseudoConsole
    );

    CloseHandle(inputRead);
    CloseHandle(outputWrite);

    if (FAILED(result))
    {
        CloseHandle(g_hTerminalInput);
        CloseHandle(g_hTerminalOutput);

        g_hTerminalInput = INVALID_HANDLE_VALUE;
        g_hTerminalOutput = INVALID_HANDLE_VALUE;

        return JDB_PROCESS_ERROR;
    }

    SIZE_T attributeSize = 0;

    InitializeProcThreadAttributeList(
        nullptr,
        1,
        0,
        &attributeSize
    );

    auto attributes = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(
        HeapAlloc(
            GetProcessHeap(),
            0,
            attributeSize
        )
    );

    if (!attributes)
    {
        ClosePseudoConsole(g_hPseudoConsole);
        g_hPseudoConsole = nullptr;

        CloseHandle(g_hTerminalInput);
        CloseHandle(g_hTerminalOutput);

        return JDB_ERROR;
    }

    if (!InitializeProcThreadAttributeList(
        attributes,
        1,
        0,
        &attributeSize))
    {
        HeapFree(GetProcessHeap(), 0, attributes);

        ClosePseudoConsole(g_hPseudoConsole);
        g_hPseudoConsole = nullptr;

        CloseHandle(g_hTerminalInput);
        CloseHandle(g_hTerminalOutput);

        return JDB_ERROR;
    }

    if (!UpdateProcThreadAttribute(
        attributes,
        0,
        PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
        g_hPseudoConsole,
        sizeof(HPCON),
        nullptr,
        nullptr))
    {
        DeleteProcThreadAttributeList(attributes);
        HeapFree(GetProcessHeap(), 0, attributes);

        ClosePseudoConsole(g_hPseudoConsole);
        g_hPseudoConsole = nullptr;

        CloseHandle(g_hTerminalInput);
        CloseHandle(g_hTerminalOutput);

        return JDB_ERROR;
    }

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.lpAttributeList = attributes;

    PROCESS_INFORMATION process{};

    std::wstring executable = GetTerminalExecutable(terminalType);

    std::wstring command =
        L"\"" + executable + L"\" -NoLogo -NoProfile";

    if (terminalType == JDB_TERMINAL_PWSH)
        command += L" -NoExit";

    if (terminalType == JDB_TERMINAL_POWERSHELL)
        command += L" -NoExit";

    BOOL created = CreateProcessW(
        executable.c_str(),
        command.data(),
        nullptr,
        nullptr,
        FALSE,
        EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT,
        nullptr,
        workingDirectory,
        &startup.StartupInfo,
        &process
    );

    DeleteProcThreadAttributeList(attributes);
    HeapFree(GetProcessHeap(), 0, attributes);

    if (!created)
    {
        ClosePseudoConsole(g_hPseudoConsole);
        g_hPseudoConsole = nullptr;

        CloseHandle(g_hTerminalInput);
        CloseHandle(g_hTerminalOutput);

        return JDB_PROCESS_ERROR;
    }

    g_hTerminalProcess = process.hProcess;
    g_hTerminalThread = process.hThread;

    CloseHandle(process.hThread);

    g_terminalRunning = true;

    return JDB_OK;
}

int JDB_CALL JdbTerminalWrite(const wchar_t* input)
{
    if (!g_terminalRunning)
        return JDB_NOT_INITIALIZED;

    if (!input || g_hTerminalInput == INVALID_HANDLE_VALUE)
        return JDB_INVALID_ARGUMENT;

    int byteCount = WideCharToMultiByte(
        CP_UTF8,
        0,
        input,
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (byteCount <= 1)
        return JDB_ERROR;

    std::string data(byteCount, '\0');

    WideCharToMultiByte(
        CP_UTF8,
        0,
        input,
        -1,
        data.data(),
        byteCount,
        nullptr,
        nullptr
    );

    DWORD written = 0;

    if (!WriteFile(
        g_hTerminalInput,
        data.data(),
        static_cast<DWORD>(byteCount - 1),
        &written,
        nullptr))
    {
        return JDB_PROCESS_ERROR;
    }

    return JDB_OK;
}

int JDB_CALL JdbTerminalRead(
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!output || !required)
        return JDB_INVALID_ARGUMENT;

    std::lock_guard<std::mutex> lock(g_terminalMutex);

    *required = g_terminalOutput.size() + 1;

    if (capacity < *required)
        return JDB_BUFFER_TOO_SMALL;

    wcscpy_s(
        output,
        capacity,
        g_terminalOutput.c_str()
    );

    g_terminalOutput.clear();

    return JDB_OK;
}

int JDB_CALL JdbTerminalResize(int columns, int rows)
{
    if (!g_terminalRunning || !g_hPseudoConsole)
        return JDB_NOT_INITIALIZED;

    if (columns <= 0 || rows <= 0)
        return JDB_INVALID_ARGUMENT;

    COORD size{};
    size.X = static_cast<SHORT>(columns);
    size.Y = static_cast<SHORT>(rows);

    HRESULT result = ResizePseudoConsole(
        g_hPseudoConsole,
        size
    );

    return SUCCEEDED(result)
        ? JDB_OK
        : JDB_ERROR;
}

int JDB_CALL JdbTerminalIsRunning()
{
    return g_terminalRunning ? 1 : 0;
}

void JDB_CALL JdbTerminalStop()
{
    if (!g_terminalRunning)
        return;

    g_terminalRunning = false;

    if (g_hTerminalProcess)
    {
        DWORD exitCode = 0;

        if (GetExitCodeProcess(
            g_hTerminalProcess,
            &exitCode) &&
            exitCode == STILL_ACTIVE)
        {
            TerminateProcess(g_hTerminalProcess, 0);
        }

        WaitForSingleObject(g_hTerminalProcess, 3000);

        CloseHandle(g_hTerminalProcess);
        g_hTerminalProcess = nullptr;
    }

    if (g_hTerminalThread)
    {
        CloseHandle(g_hTerminalThread);
        g_hTerminalThread = nullptr;
    }

    if (g_hPseudoConsole)
    {
        ClosePseudoConsole(g_hPseudoConsole);
        g_hPseudoConsole = nullptr;
    }

    if (g_hTerminalInput != INVALID_HANDLE_VALUE)
    {
        CloseHandle(g_hTerminalInput);
        g_hTerminalInput = INVALID_HANDLE_VALUE;
    }

    if (g_hTerminalOutput != INVALID_HANDLE_VALUE)
    {
        CloseHandle(g_hTerminalOutput);
        g_hTerminalOutput = INVALID_HANDLE_VALUE;
    }
}

// =====================================================
// 10. CONFIG MANAGER
// =====================================================

static std::map<std::wstring, std::wstring> g_config;

int JDB_CALL JdbConfigLoad(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    std::wifstream file{fs::path(path)};

    if (!file)
        return JDB_NOT_FOUND;

    g_config.clear();

    std::wstring line;

    while (std::getline(file, line))
    {
        size_t separator = line.find(L'=');

        if (separator == std::wstring::npos)
            continue;

        std::wstring key = line.substr(0, separator);
        std::wstring value = line.substr(separator + 1);

        if (key.empty())
            continue;

        g_config[key] = value;
    }

    return JDB_OK;
}

int JDB_CALL JdbConfigSave(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    std::wofstream file{fs::path(path)};

    if (!file)
        return JDB_ACCESS_DENIED;

    for (const auto& item : g_config)
        file << item.first << L"=" << item.second << L"\n";

    return file.good()
        ? JDB_OK
        : JDB_ERROR;
}

int JDB_CALL JdbConfigSet(
    const wchar_t* key,
    const wchar_t* value)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!key || !value || !*key)
        return JDB_INVALID_ARGUMENT;

    g_config[key] = value;

    return JDB_OK;
}

int JDB_CALL JdbConfigGet(
    const wchar_t* key,
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!key || !required)
        return JDB_INVALID_ARGUMENT;

    auto it = g_config.find(key);

    if (it == g_config.end())
        return JDB_NOT_FOUND;

    *required = it->second.size() + 1;

    if (!output || capacity < *required)
        return JDB_BUFFER_TOO_SMALL;

    wcscpy_s(
        output,
        capacity,
        it->second.c_str()
    );

    return JDB_OK;
}

int JDB_CALL JdbConfigReset()
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    g_config.clear();

    return JDB_OK;
}

// =====================================================
// 11. THEME MANAGER
// =====================================================

static std::wstring g_currentTheme = L"light";

static std::map<std::wstring, std::wstring> g_themes;

int JDB_CALL JdbThemeSet(const wchar_t* theme)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!theme || !*theme)
        return JDB_INVALID_ARGUMENT;

    g_currentTheme = theme;

    return JDB_OK;
}

int JDB_CALL JdbThemeGet(
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!required)
        return JDB_INVALID_ARGUMENT;

    *required = g_currentTheme.size() + 1;

    if (!output || capacity < *required)
        return JDB_BUFFER_TOO_SMALL;

    wcscpy_s(
        output,
        capacity,
        g_currentTheme.c_str()
    );

    return JDB_OK;
}

int JDB_CALL JdbThemeRegister(
    const wchar_t* name,
    const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!name || !path)
        return JDB_INVALID_ARGUMENT;

    if (!fs::exists(path))
        return JDB_NOT_FOUND;

    g_themes[name] = path;

    return JDB_OK;
}
// =====================================================
// 12. DATABASE MANAGER
// =====================================================

#include <sqlite3.h>

static sqlite3* g_database = nullptr;

int JDB_CALL JdbDatabaseCreate(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    sqlite3* database = nullptr;

    int result = sqlite3_open16(path, &database);

    if (result != SQLITE_OK)
    {
        if (database)
            sqlite3_close(database);

        return JDB_ERROR;
    }

    sqlite3_close(database);

    return JDB_OK;
}

int JDB_CALL JdbDatabaseOpen(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    if (g_database)
        sqlite3_close(g_database);

    int result = sqlite3_open16(path, &g_database);

    if (result != SQLITE_OK)
    {
        if (g_database)
            sqlite3_close(g_database);

        g_database = nullptr;

        return JDB_ERROR;
    }

    return JDB_OK;
}

int JDB_CALL JdbDatabaseClose()
{
    if (!g_database)
        return JDB_NOT_INITIALIZED;

    int result = sqlite3_close(g_database);

    if (result != SQLITE_OK)
        return JDB_ERROR;

    g_database = nullptr;

    return JDB_OK;
}

int JDB_CALL JdbDatabaseExecute(const wchar_t* statement)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!g_database)
        return JDB_NOT_INITIALIZED;

    if (!statement)
        return JDB_INVALID_ARGUMENT;

    int required = WideCharToMultiByte(
        CP_UTF8,
        0,
        statement,
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (required <= 0)
        return JDB_ERROR;

    std::string utf8Statement(
        static_cast<size_t>(required),
        '\0'
    );

    if (WideCharToMultiByte(
        CP_UTF8,
        0,
        statement,
        -1,
        utf8Statement.data(),
        required,
        nullptr,
        nullptr
    ) <= 0)
    {
        return JDB_ERROR;
    }

    char* errorMessage = nullptr;

    int result = sqlite3_exec(
        g_database,
        utf8Statement.c_str(),
        nullptr,
        nullptr,
        &errorMessage
    );

    if (result != SQLITE_OK)
    {
        if (errorMessage)
            sqlite3_free(errorMessage);

        return JDB_ERROR;
    }

    return JDB_OK;
}

int JDB_CALL JdbDatabaseIsOpen()
{
    return g_database != nullptr;
}

// =====================================================
// 13. SEARCH MANAGER
// =====================================================

static std::vector<std::wstring> g_searchResults;

int JDB_CALL JdbSearchText(
    const wchar_t* directory,
    const wchar_t* text)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!directory || !text)
        return JDB_INVALID_ARGUMENT;

    g_searchResults.clear();

    if (!fs::is_directory(directory))
        return JDB_NOT_FOUND;

    std::error_code error;

    for (fs::recursive_directory_iterator it(
        directory,
        fs::directory_options::skip_permission_denied,
        error),
        end;
        it != end;
        it.increment(error))
    {
        if (error)
        {
            error.clear();
            continue;
        }

        if (!it->is_regular_file(error))
            continue;

        std::ifstream file(it->path(), std::ios::binary);

        if (!file)
            continue;

        std::string content(
            (std::istreambuf_iterator<char>(file)),
            std::istreambuf_iterator<char>()
        );

        int required = MultiByteToWideChar(
            CP_UTF8,
            0,
            content.data(),
            static_cast<int>(content.size()),
            nullptr,
            0
        );

        if (required <= 0)
            continue;

        std::wstring wideContent(required, L'\0');

        MultiByteToWideChar(
            CP_UTF8,
            0,
            content.data(),
            static_cast<int>(content.size()),
            wideContent.data(),
            required
        );

        if (wideContent.find(text) != std::wstring::npos)
            g_searchResults.push_back(it->path().wstring());
    }

    return JDB_OK;
}

int JDB_CALL JdbSearchFile(
    const wchar_t* directory,
    const wchar_t* filename)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!directory || !filename)
        return JDB_INVALID_ARGUMENT;

    g_searchResults.clear();

    if (!fs::is_directory(directory))
        return JDB_NOT_FOUND;

    std::error_code error;

    for (fs::recursive_directory_iterator it(
        directory,
        fs::directory_options::skip_permission_denied,
        error),
        end;
        it != end;
        it.increment(error))
    {
        if (error)
        {
            error.clear();
            continue;
        }

        if (it->is_regular_file(error) &&
            it->path().filename() == filename)
        {
            g_searchResults.push_back(it->path().wstring());
        }
    }

    return JDB_OK;
}

int JDB_CALL JdbSearchGetResultCount()
{
    return static_cast<int>(g_searchResults.size());
}

int JDB_CALL JdbSearchGetResult(
    int index,
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!required || !output)
        return JDB_INVALID_ARGUMENT;

    if (index < 0 ||
        index >= static_cast<int>(g_searchResults.size()))
        return JDB_NOT_FOUND;

    const auto& result = g_searchResults[index];

    *required = result.size() + 1;

    if (capacity < *required)
        return JDB_BUFFER_TOO_SMALL;

    wcscpy_s(output, capacity, result.c_str());

    return JDB_OK;
}

// =====================================================
// 14. BUILD MANAGER
// =====================================================

static PROCESS_INFORMATION g_buildProcess{};
static bool g_buildRunning = false;

int JDB_CALL JdbBuildProject(
    const wchar_t* projectPath,
    const wchar_t* target)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!projectPath || !target)
        return JDB_INVALID_ARGUMENT;

    if (g_buildRunning)
        return JDB_ALREADY_EXISTS;

    fs::path project(projectPath);

    if (!fs::is_directory(project))
        return JDB_NOT_FOUND;

    // O target será resolvido pelo sistema de build
    // configurado pelo projeto Jdb.
    fs::path buildConfig = project / L"jdb.build";

    if (!fs::exists(buildConfig))
        return JDB_NOT_FOUND;

    std::wstring command =
        L"cmd.exe /C \"jdb-build.exe --project \"" +
        project.wstring() +
        L"\" --target \"" +
        std::wstring(target) +
        L"\"\"";

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);

    ZeroMemory(&g_buildProcess, sizeof(g_buildProcess));

    if (!CreateProcessW(
        nullptr,
        command.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NO_WINDOW,
        nullptr,
        projectPath,
        &startup,
        &g_buildProcess))
    {
        return JDB_PROCESS_ERROR;
    }

    g_buildRunning = true;

    return JDB_OK;
}

int JDB_CALL JdbBuildFile(
    const wchar_t* filePath,
    const wchar_t* outputPath)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!filePath || !outputPath)
        return JDB_INVALID_ARGUMENT;

    if (!fs::is_regular_file(filePath))
        return JDB_NOT_FOUND;

    // A compilação efetiva depende do compilador
    // registrado para a linguagem do arquivo.
    return JDB_NOT_SUPPORTED;
}

int JDB_CALL JdbBuildCancel()
{
    if (!g_buildRunning)
        return JDB_NOT_INITIALIZED;

    TerminateProcess(g_buildProcess.hProcess, 1);

    WaitForSingleObject(g_buildProcess.hProcess, 3000);

    CloseHandle(g_buildProcess.hProcess);
    CloseHandle(g_buildProcess.hThread);

    ZeroMemory(&g_buildProcess, sizeof(g_buildProcess));

    g_buildRunning = false;

    return JDB_OK;
}

int JDB_CALL JdbBuildIsRunning()
{
    if (!g_buildRunning)
        return 0;

    DWORD exitCode = 0;

    if (!GetExitCodeProcess(
        g_buildProcess.hProcess,
        &exitCode))
        return 0;

    if (exitCode != STILL_ACTIVE)
    {
        CloseHandle(g_buildProcess.hProcess);
        CloseHandle(g_buildProcess.hThread);

        ZeroMemory(&g_buildProcess, sizeof(g_buildProcess));

        g_buildRunning = false;

        return 0;
    }

    return 1;
}
// =====================================================
// 16. LOG MANAGER
// =====================================================

static std::wstring g_logFile;

int JDB_CALL JdbLogWrite(
    int severity,
    const wchar_t* message)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!message)
        return JDB_INVALID_ARGUMENT;

    if (severity < JDB_SEVERITY_INFO ||
        severity > JDB_SEVERITY_ERROR)
        return JDB_INVALID_ARGUMENT;

    SYSTEMTIME time{};
    GetLocalTime(&time);

    const wchar_t* level = L"INFO";

    if (severity == JDB_SEVERITY_WARNING)
        level = L"WARNING";
    else if (severity == JDB_SEVERITY_ERROR)
        level = L"ERROR";

    wchar_t timestamp[64]{};

    swprintf_s(
        timestamp,
        L"[%04u-%02u-%02u %02u:%02u:%02u]",
        time.wYear,
        time.wMonth,
        time.wDay,
        time.wHour,
        time.wMinute,
        time.wSecond
    );

    std::wstring entry =
        timestamp + std::wstring(L" [") +
        level + L"] " + message + L"\n";

    if (!g_logFile.empty())
    {
        std::wofstream file(
            fs::path(g_logFile),
            std::ios::app
        );

        if (!file)
            return JDB_ACCESS_DENIED;

        file << entry;

        if (!file.good())
            return JDB_ERROR;
    }

    OutputDebugStringW(entry.c_str());

    return JDB_OK;
}

int JDB_CALL JdbLogSetFile(const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path)
        return JDB_INVALID_ARGUMENT;

    g_logFile = path;

    return JDB_OK;
}

int JDB_CALL JdbLogClear()
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (g_logFile.empty())
        return JDB_NOT_FOUND;

    std::wofstream file(
        fs::path(g_logFile),
        std::ios::trunc
    );

    return file
        ? JDB_OK
        : JDB_ACCESS_DENIED;
}

// =====================================================
// 17. ENCODING MANAGER
// =====================================================

static UINT GetWindowsEncoding(int encoding)
{
    switch (encoding)
    {
        case JDB_ENCODING_UTF8:
            return CP_UTF8;

        case JDB_ENCODING_UTF16:
            return 1200;

        case JDB_ENCODING_ASCII:
            return 20127;

        default:
            return 0;
    }
}

int JDB_CALL JdbEncodingRead(
    const wchar_t* path,
    int encoding,
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path || !required)
        return JDB_INVALID_ARGUMENT;

    UINT codePage = GetWindowsEncoding(encoding);

    if (codePage == 0)
        return JDB_INVALID_ARGUMENT;

    std::ifstream file(
        fs::path(path),
        std::ios::binary
    );

    if (!file)
        return JDB_NOT_FOUND;

    std::string data(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );

    if (codePage == 1200)
    {
        if (data.size() % 2 != 0)
            return JDB_ERROR;

        size_t count = data.size() / 2;

        *required = count + 1;

        if (!output || capacity < *required)
            return JDB_BUFFER_TOO_SMALL;

        if (count > 0)
            memcpy(output, data.data(), count * 2);

        output[count] = L'\0';

        return JDB_OK;
    }

    int count = MultiByteToWideChar(
        codePage,
        MB_ERR_INVALID_CHARS,
        data.data(),
        static_cast<int>(data.size()),
        nullptr,
        0
    );

    if (count == 0 && !data.empty())
        return JDB_ERROR;

    *required = static_cast<size_t>(count) + 1;

    if (!output || capacity < *required)
        return JDB_BUFFER_TOO_SMALL;

    if (count > 0)
    {
        MultiByteToWideChar(
            codePage,
            MB_ERR_INVALID_CHARS,
            data.data(),
            static_cast<int>(data.size()),
            output,
            count
        );
    }

    output[count] = L'\0';

    return JDB_OK;
}

int JDB_CALL JdbEncodingWrite(
    const wchar_t* path,
    const wchar_t* content,
    int encoding)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path || !content)
        return JDB_INVALID_ARGUMENT;

    UINT codePage = GetWindowsEncoding(encoding);

    if (codePage == 0)
        return JDB_INVALID_ARGUMENT;

    std::string data;

    if (codePage == 1200)
    {
        size_t length = wcslen(content);

        data.resize(length * 2);

        if (length > 0)
            memcpy(data.data(), content, length * 2);
    }
    else
    {
        BOOL usedDefault = FALSE;

        int size = WideCharToMultiByte(
            codePage,
            WC_NO_BEST_FIT_CHARS,
            content,
            -1,
            nullptr,
            0,
            nullptr,
            &usedDefault
        );

        if (size <= 0)
            return JDB_ERROR;

        data.resize(size);

        WideCharToMultiByte(
            codePage,
            WC_NO_BEST_FIT_CHARS,
            content,
            -1,
            data.data(),
            size,
            nullptr,
            &usedDefault
        );

        data.pop_back();

        if (usedDefault)
            return JDB_ERROR;
    }

    std::ofstream file(
        fs::path(path),
        std::ios::binary
    );

    if (!file)
        return JDB_ACCESS_DENIED;

    file.write(data.data(), data.size());

    return file.good()
        ? JDB_OK
        : JDB_ERROR;
}

// =====================================================
// 18. PROCESS MANAGER
// =====================================================

int JDB_CALL JdbProcessStart(
    const wchar_t* executable,
    const wchar_t* arguments,
    const wchar_t* workingDirectory,
    uint32_t* processId)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!executable || !processId)
        return JDB_INVALID_ARGUMENT;

    if (!fs::exists(executable))
        return JDB_NOT_FOUND;

    std::wstring command =
        L"\"" + std::wstring(executable) + L"\"";

    if (arguments && *arguments)
    {
        command += L" ";
        command += arguments;
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);

    PROCESS_INFORMATION process{};

    BOOL created = CreateProcessW(
        executable,
        command.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_UNICODE_ENVIRONMENT,
        nullptr,
        workingDirectory,
        &startup,
        &process
    );

    if (!created)
    {
        SetError(L"Unable to start process.");
        return JDB_PROCESS_ERROR;
    }

    *processId = process.dwProcessId;

    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return JDB_OK;
}

int JDB_CALL JdbProcessTerminate(uint32_t processId)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (processId == 0)
        return JDB_INVALID_ARGUMENT;

    HANDLE process = OpenProcess(
        PROCESS_TERMINATE | SYNCHRONIZE,
        FALSE,
        processId
    );

    if (!process)
        return JDB_ACCESS_DENIED;

    BOOL terminated = TerminateProcess(process, 1);

    if (terminated)
        WaitForSingleObject(process, 3000);

    CloseHandle(process);

    return terminated
        ? JDB_OK
        : JDB_PROCESS_ERROR;
}

int JDB_CALL JdbProcessGetInfo(
    uint32_t processId,
    JdbProcessInfo* info)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!info || processId == 0)
        return JDB_INVALID_ARGUMENT;

    HANDLE process = OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE,
        FALSE,
        processId
    );

    if (!process)
        return JDB_NOT_FOUND;

    DWORD exitCode = 0;

    if (!GetExitCodeProcess(process, &exitCode))
    {
        CloseHandle(process);
        return JDB_PROCESS_ERROR;
    }

    info->processId = processId;
    info->running = (exitCode == STILL_ACTIVE) ? 1 : 0;
    info->exitCode = info->running ? 0 : exitCode;

    CloseHandle(process);

    return JDB_OK;
}
// =====================================================
// 19. ENVIRONMENT MANAGER
// =====================================================

int JDB_CALL JdbEnvironmentGet(
    const wchar_t* name,
    wchar_t* output,
    size_t capacity,
    size_t* required)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!name || !*name || !required)
        return JDB_INVALID_ARGUMENT;

    SetLastError(ERROR_SUCCESS);

    DWORD length = GetEnvironmentVariableW(
        name,
        nullptr,
        0
    );

    if (length == 0)
    {
        if (GetLastError() != ERROR_SUCCESS)
            return JDB_NOT_FOUND;

        *required = 1;

        if (!output || capacity < 1)
            return JDB_BUFFER_TOO_SMALL;

        output[0] = L'\0';
        return JDB_OK;
    }

    *required = static_cast<size_t>(length);

    if (!output || capacity < *required)
        return JDB_BUFFER_TOO_SMALL;

    DWORD written = GetEnvironmentVariableW(
        name,
        output,
        static_cast<DWORD>(capacity)
    );

    if (written == 0 || written >= capacity)
        return JDB_ERROR;

    return JDB_OK;
}

int JDB_CALL JdbEnvironmentSet(
    const wchar_t* name,
    const wchar_t* value)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!name || !*name || !value)
        return JDB_INVALID_ARGUMENT;

    if (wcschr(name, L'='))
        return JDB_INVALID_ARGUMENT;

    return SetEnvironmentVariableW(name, value)
        ? JDB_OK
        : JDB_ERROR;
}

int JDB_CALL JdbEnvironmentGetVariableCount()
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    LPWCH environment = GetEnvironmentStringsW();

    if (!environment)
        return JDB_ERROR;

    int count = 0;

    for (LPWCH current = environment; *current;)
    {
        ++count;
        current += wcslen(current) + 1;
    }

    FreeEnvironmentStringsW(environment);

    return count;
}

// =====================================================
// 20. SECURITY MANAGER
// =====================================================

static bool IsSafeWindowsPath(const wchar_t* path)
{
    if (!path || !*path)
        return false;

    std::wstring value(path);

    // Impede caminhos de dispositivos especiais.
    if (value.rfind(L"\\\\.\\", 0) == 0)
        return false;

    if (value.rfind(L"\\\\?\\GLOBALROOT", 0) == 0)
        return false;

    if (value.rfind(L"\\\\?\\Device", 0) == 0)
        return false;

    // Verifica caracteres inválidos.
    for (wchar_t character : value)
    {
        if (character < 32)
            return false;

        if (character == L'*' ||
            character == L'?' ||
            character == L'"' ||
            character == L'<' ||
            character == L'>' ||
            character == L'|')
        {
            return false;
        }
    }

    // Permite somente o ":" da unidade (C:).
    for (size_t i = 0; i < value.size(); ++i)
    {
        if (value[i] == L':' && i != 1)
            return false;
    }

    // Impede componentes de caminho "..".
    size_t start = 0;

    while (start < value.size())
    {
        size_t end = value.find_first_of(L"\\/", start);

        if (end == std::wstring::npos)
            end = value.size();

        if (value.substr(start, end - start) == L"..")
            return false;

        start = end + 1;
    }

    // Confirma que o Windows consegue resolver o caminho.
    std::vector<wchar_t> buffer(32768);

    DWORD result = GetFullPathNameW(
        value.c_str(),
        static_cast<DWORD>(buffer.size()),
        buffer.data(),
        nullptr
    );

    return result != 0 && result < buffer.size();
}

int JDB_CALL JdbSecurityValidatePath(
    const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path || !*path)
        return JDB_INVALID_ARGUMENT;

    return IsSafeWindowsPath(path)
        ? JDB_OK
        : JDB_ACCESS_DENIED;
}

int JDB_CALL JdbSecurityValidateExtension(
    const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path || !*path)
        return JDB_INVALID_ARGUMENT;

    if (!IsSafeWindowsPath(path))
        return JDB_ACCESS_DENIED;

    std::error_code error;

    if (!fs::is_regular_file(fs::path(path), error))
        return JDB_NOT_FOUND;

    return JDB_OK;
}

int JDB_CALL JdbSecurityValidateExecutable(
    const wchar_t* path)
{
    if (!IsInitialized())
        return JDB_NOT_INITIALIZED;

    if (!path || !*path)
        return JDB_INVALID_ARGUMENT;

    if (!IsSafeWindowsPath(path))
        return JDB_ACCESS_DENIED;

    std::error_code error;

    if (!fs::is_regular_file(fs::path(path), error))
        return JDB_NOT_FOUND;

    std::ifstream file(
        fs::path(path),
        std::ios::binary
    );

    if (!file)
        return JDB_ACCESS_DENIED;

    IMAGE_DOS_HEADER dosHeader{};

    file.read(
        reinterpret_cast<char*>(&dosHeader),
        sizeof(dosHeader)
    );

    if (!file || dosHeader.e_magic != IMAGE_DOS_SIGNATURE)
        return JDB_ERROR;

    if (dosHeader.e_lfanew <= 0 ||
        dosHeader.e_lfanew > 16 * 1024 * 1024)
    {
        return JDB_ERROR;
    }

    file.seekg(dosHeader.e_lfanew);

    DWORD signature = 0;
    IMAGE_FILE_HEADER fileHeader{};

    file.read(
        reinterpret_cast<char*>(&signature),
        sizeof(signature)
    );

    if (!file || signature != IMAGE_NT_SIGNATURE)
        return JDB_ERROR;

    file.read(
        reinterpret_cast<char*>(&fileHeader),
        sizeof(fileHeader)
    );

    if (!file)
        return JDB_ERROR;

    if (!(fileHeader.Characteristics & IMAGE_FILE_EXECUTABLE_IMAGE))
        return JDB_ERROR;

    if (fileHeader.Characteristics & IMAGE_FILE_DLL)
        return JDB_ERROR;

    return JDB_OK;
}
