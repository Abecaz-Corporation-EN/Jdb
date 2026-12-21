#ifndef JDB_LIBSRC_H
#define JDB_LIBSRC_H

#ifdef _WIN32
    #ifdef JDB_LIBSRC_EXPORTS
        #define JDB_API __declspec(dllexport)
    #else
        #define JDB_API __declspec(dllimport)
    #endif
#else
    #define JDB_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Inicialização
JDB_API bool JdbInitialize();
JDB_API void JdbShutdown();

// Verificação de código
JDB_API bool JdbAnalyzeCode(const wchar_t* code);

// Gerenciamento de arquivos
JDB_API bool JdbReadFile(
    const wchar_t* path,
    wchar_t** output
);

JDB_API bool JdbWriteFile(
    const wchar_t* path,
    const wchar_t* content
);

// Terminal PowerShell
JDB_API bool JdbTerminalStart(
    const wchar_t* workingDirectory
);

JDB_API bool JdbTerminalExecute(
    const wchar_t* command
);

JDB_API void JdbTerminalStop();

// Gerenciamento de projetos
JDB_API bool JdbProjectOpen(const wchar_t* path);
JDB_API bool JdbProjectClose();

// Configurações
JDB_API bool JdbLoadConfig(const wchar_t* path);
JDB_API bool JdbSaveConfig(const wchar_t* path);

#ifdef __cplusplus
}
#endif

#endif
