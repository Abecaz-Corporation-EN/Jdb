#ifndef JDB_LIBSRC_H
#define JDB_LIBSRC_H

#include <windows.h>
#include <stdint.h>
#include <stddef.h>

#ifdef JDB_LIBSRC_EXPORTS
    #define JDB_API __declspec(dllexport)
#else
    #define JDB_API __declspec(dllimport)
#endif

#define JDB_CALL __cdecl

#ifdef __cplusplus
extern "C" {
#endif

// =====================================================
// RESULTADOS
// =====================================================

enum JdbResult
{
    JDB_OK = 0,
    JDB_ERROR = -1,
    JDB_INVALID_ARGUMENT = -2,
    JDB_NOT_FOUND = -3,
    JDB_ACCESS_DENIED = -4,
    JDB_NOT_INITIALIZED = -5,
    JDB_ALREADY_EXISTS = -6,
    JDB_NOT_SUPPORTED = -7,
    JDB_BUFFER_TOO_SMALL = -8,
    JDB_PROCESS_ERROR = -9
};

// =====================================================
// TIPOS
// =====================================================

enum JdbSeverity
{
    JDB_SEVERITY_INFO = 0,
    JDB_SEVERITY_WARNING = 1,
    JDB_SEVERITY_ERROR = 2
};

enum JdbTerminalType
{
    JDB_TERMINAL_POWERSHELL = 0,
    JDB_TERMINAL_PWSH = 1
};

enum JdbEncoding
{
    JDB_ENCODING_UTF8 = 0,
    JDB_ENCODING_UTF16 = 1,
    JDB_ENCODING_ASCII = 2
};

struct JdbDiagnostic
{
    int line;
    int column;
    int severity;

    wchar_t code[64];
    wchar_t message[512];
};

struct JdbFileInfo
{
    wchar_t name[MAX_PATH];
    wchar_t path[MAX_PATH];
    uint64_t size;
    int isDirectory;
};

struct JdbProjectInfo
{
    wchar_t name[MAX_PATH];
    wchar_t path[MAX_PATH];
    wchar_t language[128];
    wchar_t version[64];
};

struct JdbProcessInfo
{
    uint32_t processId;
    uint32_t exitCode;
    int running;
};

struct JdbExtensionInfo
{
    wchar_t id[128];
    wchar_t name[256];
    wchar_t version[64];
    wchar_t path[MAX_PATH];
    int enabled;
};

// =====================================================
// CORE
// =====================================================

JDB_API int JDB_CALL JdbInitialize();
JDB_API void JDB_CALL JdbShutdown();
JDB_API const wchar_t* JDB_CALL JdbGetVersion();
JDB_API const wchar_t* JDB_CALL JdbGetLastError();

// =====================================================
// 1. CODE ANALYZER
// =====================================================

JDB_API int JDB_CALL JdbAnalyzeCode(
    const wchar_t* code
);

JDB_API int JDB_CALL JdbGetDiagnosticCount();

JDB_API int JDB_CALL JdbGetDiagnostic(
    int index,
    JdbDiagnostic* diagnostic
);

JDB_API void JDB_CALL JdbClearDiagnostics();

// =====================================================
// 2. SYNTAX CHECKER
// =====================================================

JDB_API int JDB_CALL JdbCheckSyntax(
    const wchar_t* code
);

JDB_API int JDB_CALL JdbCheckBrackets(
    const wchar_t* code
);

JDB_API int JDB_CALL JdbCheckStrings(
    const wchar_t* code
);

JDB_API int JDB_CALL JdbCheckStatements(
    const wchar_t* code
);

// =====================================================
// 3. ERROR MANAGER
// =====================================================

JDB_API int JDB_CALL JdbAddError(
    int line,
    int column,
    const wchar_t* code,
    const wchar_t* message
);

JDB_API int JDB_CALL JdbGetErrorCount();

JDB_API int JDB_CALL JdbClearErrors();

// =====================================================
// 4. FILE SYSTEM
// =====================================================

JDB_API int JDB_CALL JdbFileExists(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbDirectoryExists(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbReadFile(
    const wchar_t* path,
    wchar_t* output,
    size_t capacity,
    size_t* required
);

JDB_API int JDB_CALL JdbWriteFile(
    const wchar_t* path,
    const wchar_t* content
);

JDB_API int JDB_CALL JdbCreateFile(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbDeleteFile(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbCreateDirectory(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbDeleteDirectory(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbCopyFile(
    const wchar_t* source,
    const wchar_t* destination
);

JDB_API int JDB_CALL JdbMoveFile(
    const wchar_t* source,
    const wchar_t* destination
);

// =====================================================
// 5. PROJECT MANAGER
// =====================================================

JDB_API int JDB_CALL JdbProjectCreate(
    const wchar_t* path,
    const wchar_t* name
);

JDB_API int JDB_CALL JdbProjectOpen(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbProjectClose();

JDB_API int JDB_CALL JdbProjectSave();

JDB_API int JDB_CALL JdbProjectGetInfo(
    JdbProjectInfo* info
);

JDB_API int JDB_CALL JdbProjectIsOpen();

// =====================================================
// 6. LANGUAGE MANAGER
// =====================================================

JDB_API int JDB_CALL JdbLanguageRegister(
    const wchar_t* id,
    const wchar_t* name,
    const wchar_t* extension
);

JDB_API int JDB_CALL JdbLanguageUnregister(
    const wchar_t* id
);

JDB_API int JDB_CALL JdbLanguageExists(
    const wchar_t* id
);

JDB_API int JDB_CALL JdbLanguageGetExtension(
    const wchar_t* id,
    wchar_t* output,
    size_t capacity,
    size_t* required
);

// =====================================================
// 7. EXTENSION MANAGER
// =====================================================

JDB_API int JDB_CALL JdbExtensionInstall(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbExtensionUninstall(
    const wchar_t* id
);

JDB_API int JDB_CALL JdbExtensionEnable(
    const wchar_t* id
);

JDB_API int JDB_CALL JdbExtensionDisable(
    const wchar_t* id
);

JDB_API int JDB_CALL JdbExtensionGetInfo(
    const wchar_t* id,
    JdbExtensionInfo* info
);

JDB_API int JDB_CALL JdbExtensionGetCount();

// =====================================================
// 8. RUNTIME MANAGER
// =====================================================

JDB_API int JDB_CALL JdbRuntimeRegister(
    const wchar_t* id,
    const wchar_t* executable
);

JDB_API int JDB_CALL JdbRuntimeUnregister(
    const wchar_t* id
);

JDB_API int JDB_CALL JdbRuntimeExists(
    const wchar_t* id
);

JDB_API int JDB_CALL JdbRuntimeGetPath(
    const wchar_t* id,
    wchar_t* output,
    size_t capacity,
    size_t* required
);

// =====================================================
// 9. TERMINAL MANAGER
// =====================================================

JDB_API int JDB_CALL JdbTerminalStart(
    int terminalType,
    const wchar_t* workingDirectory,
    int columns,
    int rows
);

JDB_API int JDB_CALL JdbTerminalWrite(
    const wchar_t* input
);

JDB_API int JDB_CALL JdbTerminalRead(
    wchar_t* output,
    size_t capacity,
    size_t* required
);

JDB_API int JDB_CALL JdbTerminalResize(
    int columns,
    int rows
);

JDB_API int JDB_CALL JdbTerminalIsRunning();

JDB_API void JDB_CALL JdbTerminalStop();

// =====================================================
// 10. CONFIG MANAGER
// =====================================================

JDB_API int JDB_CALL JdbConfigLoad(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbConfigSave(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbConfigSet(
    const wchar_t* key,
    const wchar_t* value
);

JDB_API int JDB_CALL JdbConfigGet(
    const wchar_t* key,
    wchar_t* output,
    size_t capacity,
    size_t* required
);

JDB_API int JDB_CALL JdbConfigReset();

// =====================================================
// 11. THEME MANAGER
// =====================================================

JDB_API int JDB_CALL JdbThemeSet(
    const wchar_t* theme
);

JDB_API int JDB_CALL JdbThemeGet(
    wchar_t* output,
    size_t capacity,
    size_t* required
);

JDB_API int JDB_CALL JdbThemeRegister(
    const wchar_t* name,
    const wchar_t* path
);

// =====================================================
// 12. DATABASE MANAGER
// =====================================================

JDB_API int JDB_CALL JdbDatabaseCreate(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbDatabaseOpen(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbDatabaseClose();

JDB_API int JDB_CALL JdbDatabaseExecute(
    const wchar_t* statement
);

JDB_API int JDB_CALL JdbDatabaseIsOpen();

// =====================================================
// 13. SEARCH MANAGER
// =====================================================

JDB_API int JDB_CALL JdbSearchText(
    const wchar_t* directory,
    const wchar_t* text
);

JDB_API int JDB_CALL JdbSearchFile(
    const wchar_t* directory,
    const wchar_t* filename
);

JDB_API int JDB_CALL JdbSearchGetResultCount();

JDB_API int JDB_CALL JdbSearchGetResult(
    int index,
    wchar_t* output,
    size_t capacity,
    size_t* required
);

// =====================================================
// 14. BUILD MANAGER
// =====================================================

JDB_API int JDB_CALL JdbBuildProject(
    const wchar_t* projectPath,
    const wchar_t* target
);

JDB_API int JDB_CALL JdbBuildFile(
    const wchar_t* filePath,
    const wchar_t* outputPath
);

JDB_API int JDB_CALL JdbBuildCancel();

JDB_API int JDB_CALL JdbBuildIsRunning();

// =====================================================
// 15. DIAGNOSTIC MANAGER
// =====================================================

JDB_API int JDB_CALL JdbDiagnosticGetCount();

JDB_API int JDB_CALL JdbDiagnosticGet(
    int index,
    JdbDiagnostic* diagnostic
);

JDB_API void JDB_CALL JdbDiagnosticClear();

// =====================================================
// 16. LOG MANAGER
// =====================================================

JDB_API int JDB_CALL JdbLogWrite(
    int severity,
    const wchar_t* message
);

JDB_API int JDB_CALL JdbLogSetFile(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbLogClear();

// =====================================================
// 17. ENCODING MANAGER
// =====================================================

JDB_API int JDB_CALL JdbEncodingRead(
    const wchar_t* path,
    int encoding,
    wchar_t* output,
    size_t capacity,
    size_t* required
);

JDB_API int JDB_CALL JdbEncodingWrite(
    const wchar_t* path,
    const wchar_t* content,
    int encoding
);

// =====================================================
// 18. PROCESS MANAGER
// =====================================================

JDB_API int JDB_CALL JdbProcessStart(
    const wchar_t* executable,
    const wchar_t* arguments,
    const wchar_t* workingDirectory,
    uint32_t* processId
);

JDB_API int JDB_CALL JdbProcessTerminate(
    uint32_t processId
);

JDB_API int JDB_CALL JdbProcessGetInfo(
    uint32_t processId,
    JdbProcessInfo* info
);

// =====================================================
// 19. ENVIRONMENT MANAGER
// =====================================================

JDB_API int JDB_CALL JdbEnvironmentGet(
    const wchar_t* name,
    wchar_t* output,
    size_t capacity,
    size_t* required
);

JDB_API int JDB_CALL JdbEnvironmentSet(
    const wchar_t* name,
    const wchar_t* value
);

JDB_API int JDB_CALL JdbEnvironmentGetVariableCount();

// =====================================================
// 20. SECURITY MANAGER
// =====================================================

JDB_API int JDB_CALL JdbSecurityValidatePath(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbSecurityValidateExtension(
    const wchar_t* path
);

JDB_API int JDB_CALL JdbSecurityValidateExecutable(
    const wchar_t* path
);

// =====================================================
// MEMORY
// =====================================================

JDB_API void JDB_CALL JdbFreeBuffer(
    void* buffer
);

#ifdef __cplusplus
}
#endif

#endif
