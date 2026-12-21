#define UNICODE
#define _UNICODE

#include <windows.h>
#include <shellapi.h>
#include <wininet.h>
#include <commctrl.h>
#include <filesystem>
#include <string>
#include <shlobj.h>

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")

namespace fs = std::filesystem;

const wchar_t* INSTALL_DIR = L"C:\\Jdb";
const wchar_t* DLL_DIR = L"C:\\Jdb\\setup";
const wchar_t* DLL_PATH = L"C:\\Jdb\\setup\\libsrc.dll";
const wchar_t* IDE_PATH = L"C:\\Jdb\\JdbIDE.exe";

const wchar_t* IDE_SOURCE =
    L"JdbIDE_windows_x86-64_ide-development.exe";

const wchar_t* DLL_URL =
    L"https://raw.githubusercontent.com/Abecaz-Corporation-EN/Jdb/main/desktop/libsrcs/libsrc.dll";

HWND hWindow;
HWND hTitle;
HWND hDescription;
HWND hStatus;
HWND hProgress;
HWND hNext;
HWND hInstall;

HFONT hFont;

bool FileExists(const wchar_t* path)
{
    return fs::exists(path);
}

bool DownloadDLL()
{
    HINTERNET internet = InternetOpenW(
        L"JdbSetup",
        INTERNET_OPEN_TYPE_PRECONFIG,
        nullptr,
        nullptr,
        0
    );

    if (!internet)
        return false;

    HINTERNET connection = InternetOpenUrlW(
        internet,
        DLL_URL,
        nullptr,
        0,
        INTERNET_FLAG_RELOAD |
        INTERNET_FLAG_SECURE |
        INTERNET_FLAG_NO_CACHE_WRITE,
        0
    );

    if (!connection)
    {
        InternetCloseHandle(internet);
        return false;
    }

    HANDLE file = CreateFileW(
        DLL_PATH,
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (file == INVALID_HANDLE_VALUE)
    {
        InternetCloseHandle(connection);
        InternetCloseHandle(internet);
        return false;
    }

    char buffer[8192];
    DWORD bytesRead;
    DWORD bytesWritten;

    bool success = true;

    while (InternetReadFile(
        connection,
        buffer,
        sizeof(buffer),
        &bytesRead
    ) && bytesRead > 0)
    {
        if (!WriteFile(
            file,
            buffer,
            bytesRead,
            &bytesWritten,
            nullptr
        ) || bytesWritten != bytesRead)
        {
            success = false;
            break;
        }
    }

    CloseHandle(file);
    InternetCloseHandle(connection);
    InternetCloseHandle(internet);

    if (!success)
        DeleteFileW(DLL_PATH);

    return success;
}

void SetStatus(const wchar_t* message)
{
    SetWindowTextW(hStatus, message);
    UpdateWindow(hStatus);
}

void ShowWelcome()
{
    SetWindowTextW(hTitle, L"Welcome to Jdb Setup");

    SetWindowTextW(
        hDescription,
        L"This wizard will install Jdb IDE on your computer.\n\n"
        L"Installation directory:\n"
        L"C:\\Jdb\n\n"
        L"Click Next to continue."
    );

    ShowWindow(hNext, SW_SHOW);
    ShowWindow(hInstall, SW_HIDE);
    ShowWindow(hProgress, SW_HIDE);

    SetStatus(L"Welcome");
}

void ShowInstall()
{
    SetWindowTextW(hTitle, L"Install SetupDLL");

    SetWindowTextW(
        hDescription,
        L"Jdb SetupDLL installation\n\n"
        L"Destination:\n"
        L"C:\\Jdb\\setup\\libsrc.dll\n\n"
        L"The installer will check whether SetupDLL is already installed."
    );

    ShowWindow(hNext, SW_HIDE);
    ShowWindow(hInstall, SW_SHOW);
    ShowWindow(hProgress, SW_HIDE);

    SetStatus(L"Ready to install");
}

bool InstallJdb()
{
    try
    {
        fs::create_directories(INSTALL_DIR);
        fs::create_directories(DLL_DIR);

        wchar_t currentDirectory[MAX_PATH];

        GetModuleFileNameW(
            nullptr,
            currentDirectory,
            MAX_PATH
        );

        fs::path sourcePath(currentDirectory);

        sourcePath = sourcePath.parent_path() / IDE_SOURCE;

        if (!fs::exists(sourcePath))
        {
            MessageBoxW(
                hWindow,
                L"Jdb IDE executable was not found next to setup.exe.",
                L"Jdb Setup Error",
                MB_ICONERROR
            );

            return false;
        }

        SetStatus(L"Installing Jdb IDE...");

        fs::copy_file(
            sourcePath,
            IDE_PATH,
            fs::copy_options::overwrite_existing
        );

        if (FileExists(DLL_PATH))
        {
            SetStatus(L"SetupDLL is already installed.");
        }
        else
        {
            SetStatus(L"Downloading SetupDLL...");

            ShowWindow(hProgress, SW_SHOW);

            SendMessageW(
                hProgress,
                PBM_SETMARQUEE,
                TRUE,
                30
            );

            if (!DownloadDLL())
            {
                SendMessageW(
                    hProgress,
                    PBM_SETMARQUEE,
                    FALSE,
                    0
                );

                MessageBoxW(
                    hWindow,
                    L"Failed to download SetupDLL.",
                    L"Jdb Setup Error",
                    MB_ICONERROR
                );

                return false;
            }

            SendMessageW(
                hProgress,
                PBM_SETMARQUEE,
                FALSE,
                0
            );
        }

        SetStatus(L"Installation completed!");

        return true;
    }
    catch (...)
    {
        MessageBoxW(
            hWindow,
            L"An error occurred during installation.",
            L"Jdb Setup Error",
            MB_ICONERROR
        );

        return false;
    }
}

void OpenIDE()
{
    ShellExecuteW(
        nullptr,
        L"open",
        IDE_PATH,
        nullptr,
        INSTALL_DIR,
        SW_SHOWNORMAL
    );
}

LRESULT CALLBACK WindowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
)
{
    switch (message)
    {
        case WM_CREATE:
        {
            hFont = CreateFontW(
                18, 0, 0, 0,
                FW_NORMAL,
                FALSE, FALSE, FALSE,
                DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY,
                DEFAULT_PITCH,
                L"Segoe UI"
            );

            hTitle = CreateWindowW(
                L"STATIC",
                L"Welcome to Jdb Setup",
                WS_CHILD | WS_VISIBLE,
                30, 25, 500, 35,
                hwnd,
                nullptr,
                nullptr,
                nullptr
            );

            hDescription = CreateWindowW(
                L"STATIC",
                L"",
                WS_CHILD | WS_VISIBLE,
                30, 85, 500, 180,
                hwnd,
                nullptr,
                nullptr,
                nullptr
            );

            hStatus = CreateWindowW(
                L"STATIC",
                L"Welcome",
                WS_CHILD | WS_VISIBLE,
                30, 310, 500, 25,
                hwnd,
                nullptr,
                nullptr,
                nullptr
            );

            hProgress = CreateWindowExW(
                0,
                PROGRESS_CLASSW,
                nullptr,
                WS_CHILD | PBS_MARQUEE,
                30, 345, 500, 20,
                hwnd,
                nullptr,
                nullptr,
                nullptr
            );

            hNext = CreateWindowW(
                L"BUTTON",
                L"Next",
                WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                390, 390, 140, 35,
                hwnd,
                (HMENU)1,
                nullptr,
                nullptr
            );

            hInstall = CreateWindowW(
                L"BUTTON",
                L"Install",
                WS_CHILD | BS_DEFPUSHBUTTON,
                390, 390, 140, 35,
                hwnd,
                (HMENU)2,
                nullptr,
                nullptr
            );

            HWND controls[] = {
                hTitle,
                hDescription,
                hStatus,
                hNext,
                hInstall
            };

            for (HWND control : controls)
                SendMessageW(control, WM_SETFONT, (WPARAM)hFont, TRUE);

            ShowWelcome();

            return 0;
        }

        case WM_COMMAND:
        {
            switch (LOWORD(wParam))
            {
                case 1:
                    ShowInstall();
                    break;

                case 2:
                    EnableWindow(hInstall, FALSE);

                    if (InstallJdb())
                    {
                        MessageBoxW(
                            hwnd,
                            L"Jdb was successfully installed!",
                            L"Jdb Setup",
                            MB_ICONINFORMATION
                        );

                        OpenIDE();

                        DestroyWindow(hwnd);
                    }
                    else
                    {
                        EnableWindow(hInstall, TRUE);
                    }

                    break;
            }

            return 0;
        }

        case WM_DESTROY:
            if (hFont)
                DeleteObject(hFont);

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

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int showCommand
)
{
    if (!IsUserAnAdmin())
    {
        wchar_t executable[MAX_PATH];

        GetModuleFileNameW(
            nullptr,
            executable,
            MAX_PATH
        );

        HINSTANCE result = ShellExecuteW(
            nullptr,
            L"runas",
            executable,
            nullptr,
            nullptr,
            SW_SHOWNORMAL
        );

        if ((INT_PTR)result <= 32)
            return 1;

        return 0;
    }

    INITCOMMONCONTROLSEX controls = {
        sizeof(INITCOMMONCONTROLSEX),
        ICC_PROGRESS_CLASS
    };

    InitCommonControlsEx(&controls);

    WNDCLASSW windowClass = {};

    windowClass.lpfnWndProc = WindowProcedure;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = L"JdbSetupWindow";
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    RegisterClassW(&windowClass);

    hWindow = CreateWindowExW(
        0,
        L"JdbSetupWindow",
        L"Jdb Setup",
        WS_OVERLAPPED | WS_CAPTION |
        WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        590,
        490,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (!hWindow)
        return 1;

    ShowWindow(hWindow, showCommand);
    UpdateWindow(hWindow);

    MSG message;

    while (GetMessageW(&message, nullptr, 0, 0))
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return (int)message.wParam;
}
