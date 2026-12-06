#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <objbase.h>

#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <filesystem>
#include <algorithm>
#include <cstdlib>

#include "resource.h"
#include "app_config.h"

namespace fs = std::filesystem;

// ========================================
// APPLICATION CONSTANTS
// ========================================

constexpr int WINDOW_WIDTH = 520;
constexpr int WINDOW_HEIGHT = 445;

constexpr UNIT WM_APP_STATUS = 
    WM_APP + 1;

constexpr UNIT WM_APP_PROGRESS = 
    WM_APP + 2;

constexpr UNIT WM_APP_FINISHED
    WM_APP + 3;

// ========================================
// GLOBAL APPLICATION VARIABLES
// ========================================

HWND g_window = nullptr;

HWND g_url = nullptr;
HWND g_resolution = nullptr;
HWND g_folder = nullptr;
HWND g_status = nullptr;
HWND g_progress = nullptr;
HWND g_download = nullptr;

HFONT g_font = nullptr;

std::thread g_worker;

std::atomic<bool> g_busy(false);

//========================================
// TEXT UTILITIES
//========================================

std::wstring GetControlText(HWND control)
{
    int length = GetWindowTexeLengthW(control);

    std::wstring text(length + 1, L'\0');

    GetWindowTextW(
        control,
        &text[0],
        length + 1
    );

    text.resize(length);

    return text;
}

void SetStatus(const std::wstring& text)
{
    SetWindowTextW(
        g_status, 
        text.c_str()
    );
}

void PostStatus(const std::wstring& text)
{
    if (!g_window)
        return;

    auto* message = new std::wstring(text);

    if (!PostMessageW(
        g_window,
        WM_APP_STATUS,
        0,
        reinterpret_cast<LPARAM>(message)))
    {
        delete message;
    }
}

// ========================================
// APPLICATION DIRECTORY
// ========================================

fs::path GetApplicationDirectory()
{
    wchar_t buffer[32768] = {};

    GetModuleFileNameW(
        nullptr,
        buffer,
        static_cast<DWORD>(std::size(buffer))
    );

    return fs::path(buffer).parent_path();

}

// ========================================
//WINDOWS PROCESS ARGUMENT QUOTING
// ========================================

std::wstring QuoteArgument(
    const std::wstring& argument
)
{
    std::wstring result = L"\"";

   unsigned int backslashes = 0;

    for (wchar_t character : argument)
    {
        if (character == L'\\')
        {
            ++backslashes;
        }
        else if (character == L'"')
        {
            result.append(
                backslashes * 2 + 1,
                L'\\'
            );
            result += L'"';

            backslashes = 0;
        }
        else
        {
            result.append(
                backslashes,
                L'\\'
            );
            
            backslashes = 0;

            result += character;
        }
    }

    result.append(
        backslashes * 2,
        L'\\'
    );

    result += L'"';

    return result;
}

// ========================================
//URL VALIDATION
// ========================================

bool IsYouTubeURL(const std::wstring& url)
{
    if (url.find(L'\r') != std::wstring::npos ||
        url.find(L'\n') != std::wstring::npos)
    {
        return false;
    }

    const std::wstring prefixes[] = 
    {
        L"https://www.youtube.com/",
        L"https://youtube.com/",
        L"https://m.youtube.com/",
        L"https://youtu.be/"
        L"http://www.youtube.com/",
        L"http://youtube.com/",
        L"http://youtu.be/"
    };

    for (const auto& prefix : prefixes)
    {
        if (url.rfind(prefix, 0) == 0)
            return true;
    }

    return false;
}

// ========================================
//RESOLUTION SELECTION
// ========================================

int GetSelectedResolution()
{
    int index = static_cast<int>(
        SendMessageW(
            g_resolution,
            CB_GETCURSEL,
            0,
            0
        )
    );

    const int resolutions[] =
    {
        144,
        240,
        360,
        480,
        720,
        1080,
        1440,
        2160
    };

    if (index < 0 || index >= 8)
        return 720;

    return resolutions[index];
}

// ========================================
//DOWNLOAD PROGRESS
// ========================================

void ParseProgress(const std::string& line)
{
    size_t position = line.find('%');

    if (position == std::string::npos)
        return;
    
    size_t start = position;

    while (start > 0)
    {
        char character = line[start - 1];

        if ((character >= '0' && character <= '9') || character == '.')
        {
            --start;
        }
        else
        {
            break;
        }
    }

    if (start == position)
        return;

    try
    {
        double percentage = std::stod(
            line.substr(start, position - start)
        );

        int value = static_cast<int>(percentage);

        value = std::max(
            0,
            std::min(100, value)
        );

        if (g_window)
        {
            PostMessageW(
                g_window,
                WM_APP_PROGRESS,
                static_cast<WPARAM>(value),
                0
            );
        }
    }
    catch (...)
    {
        //Ignore invalid progress data.
    }
}

// ========================================
// PROGRESS EXECUTION
// ========================================

bool RunDownloader(
    const std::wstring& url,
    const std::wstring& outputFolder,
    int resolution
)
{
    fs::path applicationDirectory = 
        GetApplicationDirectory();

    fs::path toolsDirectory = 
        applicationDirectory / L"tools";
    
    fs::path downloader = 
        toolsDirectory / L"yt-dlp.exe";

    fs::path ffmpeg = 
        toolsDirectory / L"ffmpeg.exe";
    
    
    // -----------------------------------------------------------------------
    // Check dependencies
    // -----------------------------------------------------------------------

    if (!fs::exists(downloader)
    {
        PostStatus(
            L"Error: yt-dlp.exe was not found."
        );

        return false;
    }

    if (!fs::exists(ffmpeg))
    {
        PostStatus(
            L"Error: ffmpeg.exe was not found."
        );

        return false;
    }

    if (!fs::exists(outputFolder))
    {
        PostStatus(
            L"Error: Invalid download directory."
        );

        return false;
    }

    // -----------------------------------------------------------------------
    // Format selection
    // -----------------------------------------------------------------------

    std::wstring format = 
        L"bestvideo[height<=" + 
        std::to_wstring(resolution) +
        L"][ext=mp4]+bestaudio[ext=m4a]/"
        L"best[height<=" +
        std::to_wstring(resolution) +
        L"]";

    // -----------------------------------------------------------------------
    // Command arguments
    // -----------------------------------------------------------------------

    std::vector<std::wstring> arguments;
    {
        downloader.wstring(),

        L"--no-playlist",
        L"--newline",
        L"--no-colors",
        L"--progress",
        L"--windows-filenames",

        L"--ffmpeg-location",
        toolsDirectory.wstring(),

        L"-f",
        format,

        L"--merge-output-format",
        L"mp4",

        L"-p",
        outputFolder,

        L"-o",
        L"%(title).180B [%(id)s].%(ext)s",

        url
    };

    std::wstring commandLine;

    for (const auto& argument : arguments)
    {
        if (!commandLine.empty())
            commandLine += L" ";

        commandLine += QuoteArgument(argument);
    }

    // -----------------------------------------------------------------------
    // Create output pipe
    // -----------------------------------------------------------------------

    SECURITY_ATTRIBUTES security = {};

    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    HANDLE readPipe = nullptr;
    HANDLE writePipe = nullptr;

    if (!CreatePipe(
        &readPipe,
        &writePipe,
        &security,
        0))
    {
        PostStatus(
            L"Error: Could not create output pipe."
        );

        return false;
    }

    SetHandleInformation(
        readPipe,
        HANDLE_FLAG_INHERIT,
        0
    );

    // -----------------------------------------------------------------------
    // Configure child process
    // -----------------------------------------------------------------------

    STARTUPINFOW startup = {};

    startup.cb = sizeof(startup);

    startup.dwFlags = STARTF_USESTDHANDLES;

    startup.hStdOutput = writePipe;
    startup.hStdError = writePipe;

    startup.hStdInput = GetStdHandle(
        STD_INPUT_HANDLE
    );

    PROCESS_INFORMATION process = {};

    BOOL created = CreateProcessW(
        downloader.c_str(),
        &commandLine[0],
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW,
        nullptr,
        applicationDirectory.c_str(),
        &startup,
        &process
    );

    CloseHandle(writePipe);

    if (!created)
    {
        PostStatus(
         L"Error: Could not start yt-dlp.exe."
        );

        return false;
    }

    PostStatus(
        L"Downloading video from YouTube..."
    );

    // -----------------------------------------------------------------------
    // Read process output
    // -----------------------------------------------------------------------

    std::string pending;

    char buffer[4096];

    DWORD bytesRead = 0;

    while (ReadFile(
        readPipe,
        buffer,
        sizeof(buffer),
        &bytesRead,
        nullptr) && bytesRead > 0)
    {
        pending.append(
            buffer,
            bytesRead
        );
    size_t newline;

    while ((newline = pending.find('\n'))
        != std::string::npos)
        {
            std::string line = 
                pending.substr(0, newline);

            pending.erase(
                0,
                newline + 1
            );

            ParseProgress(line);
        }
    }

    if (!pending.empty())
    {
        ParseProgress(pending);
    }

    CloseHandle(readPipe);

    // -----------------------------------------------------------------------
    // Wait for completion
    // -----------------------------------------------------------------------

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

    return exitCode == 0;
}

// ========================================
// DOWNLOAD WORKER
// ========================================

void DownloadWorker(
    std::wstring url,
    std::wstring folder,
    int resolution
)
{
    bool success = RunDownloader(
        url,
        folder,
        resolution
    );

    if (g_window)
    {
        PostMessageW(
            g_window,
            WM_APP_FINISHED,
            success ? 1 : 0,
            0
        );
    }
}

// ========================================
//FOLDER BROWSE DIALOG
// ========================================

void BrowseFolder()
{
    BROWSEINFOW browse = {};

    browse.hwndOwner = g_window;

    browse.lpszTitle = 
        L"Select YouKeep Download Folder";

    browse.ulFlags = 
        BIF_RETURNONLYFSDIRS | 
        BIF_NEWDIALOGSTYLE;

    PIDLIST_ABSOLUTE selected =
        SHBrowseForFolderW(&browse);

    if (selected)
    {
        wchar_t path[MAX_PATH] = {};

        if (SHGetPathFromIDListW(
            selected,
            path))
        {
            SetWindowTextW(
                g_folder,
                path
            );
        }

        CoTaskMemFree(selected);
    }
}

// ========================================
// GUI CONTROL CREATION
// ========================================

HWND CreateControl(
    const wchar_t* className,
    const wchar_t* text,
    DWORD style,
    int x,
    int y,
    int width,
    int height,
    int id
)
{
    HWND control = CreateWindowExW(
        0,
        className,
        text,
        WS_CHILD | WS_VISIBLE | style,
        x,
        y,
        width,
        height,
        g_window,
        reinterpret_cast<HMENU>(
            static_cast<INT_PTR>(id)
        ),
        GetModuleHandleW(nullptr),
        nullptr
    );

    if (control && g_font)
    {
        SendMessageW(
            control,
            WM_SETFONT,
            reinterpret_cast<WPARAM>(g_font),
            TRUE
        );
    }

    return control;
}

// ========================================
// MAIN APPLICATION INTERFACE
// ========================================

void CreateInterface(HWND window)
{
    g_window = window;

    g_font = static_cast<HFONT>(
        GetStockObject(DEFAULT_GUI_FONT)
    );

    // URL label

    CreateControl(
        L"STATIC",
        L"YouTube Video URL:",
        0,
        20, 20, 460, 22, 0
    );

    // URL input

    g_url = CreateControl(
        L"EDIT",
        L"",
        WS_BORDER | ES_AUTOHSCROLL,
        20, 45, 460, 27,
        ID_URL
    );

    // Resolution label

    CreateControl(
        L"STATIC",
        L"Video Resolution:",
        0,
        20, 88, 200, 22, 0
    );

    // Resolution selector

    g_resolution = CreateControl(
        WC_COMBOBOXW,
        L"",
        CBS_DROPDOWNLIST | WS_VSCROLL,
        20, 113, 180, 240,
        ID_RESOLUTION
    );

    const wchar_t* resolutions[] =
    {
        L"144p",
        L"240p",
        L"360p",
        L"480p",
        L"720p",
        L"1080p Full HD",
        L"1440p Quad HD",
        L"2160p 4K Ultra HD"
    };

    for (const auto& resolution : resolutions)
    {
        SendMessageW(
            g_resolution,
            CB_ADDSTRING,
            0,
            reinterpret_cast<LPARAM>(resolution)
        );
    }
    SendMessageW(
        g_resolution,
        CB_SETCURSEL,
        4,
        0
    );

    // Folder label

    CreateControl(
        L"STATIC",
        L"Download location:",
        0,
        20, 160, 200, 22, 0
    );

    // Folder input

    g_folder = CreateControl(
        L"EDIT",
        L"",
        WS_BORDER | ES_AUTOHSCROLL,
        20, 185, 350, 27,
        ID_FOLDER
    );

    //Browse button

    CreateControl(
        L"BUTTON",
        L"Browse...",
        BS_PUSHBUTTON,
        380, 185, 100, 27,
        ID_BROWSE
    );

    // Download button

    g_download = CreateControl(
        L"BUTTON"
        L"Download MP4"
        BS_PUSHBUTTON,
        20, 235, 460, 38,
        ID_DOWNLOAD
    );

    // Progress bar

    g_progress = CreateControl(
        PROGRESS_CLASSW,
        L""
        0,
        20, 290, 460, 22,
        ID_PROGRESS
    );

    SendMessageW(
        g_progress,
        PBM_SETRANGE,
        0,
        MAKELPARAM(0, 100)
    );

    //Status label

    CreateControl(
        L"STATUS",
        L"Status:",
        0,
        20, 325, 460, 20, 0
    );

    g_status = CreateControl(
        L"STATIC",
        L"Ready.",
        0,
        20, 350, 460, 40,
        ID_STATUS
    );

    //Default Downloads folder

    wchar_t profile[MAX_PATH] = {};

    if (GetEnvironmentVariableW(
        L"USERPROFILE",
        profile,
        MAX_PATH))
    {
        fs::path defaultFolder(profile);

        defaultFolder /= L"Downloads";

        SetWindowTextW(
            g_folder,
            defaultFolder.c_str()
        ):
    }
}

// ===========================================
// WINDOW PROCEDURE
// ===========================================

LRESULT CALLBACK WindowProcedure(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
)
{
    switch (message)
    {
        case WM_CREATE:
        {
            CreateInterface(window);

            return 0;
        }

        case WM_COMMAND:
        {
            switch (LOWORD(wParam))
            {
                case ID_BROWSE:
                {
                    BrowseFolder();

                    return 0;
                }

                case ID_DOWNLOAD:
                {
                    if (g_busy)
                        return 0;

                    std::wstring url =
                        GetControlText(g_url);
                    

                    std:: wstring folder =
                        GetControlText(g_folder);
                    
                    if (!IsYouTubeURL(url))
                    {
                        MessageBoxW(
                            window,
                            L"Please enter a valid YouTube URL.",
                            YOUKEEP_NAME,
                            MB_OK | MB_ICONWARNING
                        );

                        return 0;
                    }

                    if (folder.empty() ||
                        !fs::is_directory(folder))
                    {
                        MessageBoxW(
                            window,
                            L"Please select an existing download folder.",
                            YOUKEEP_NAME,
                            MB_OK | MB_ICONWARNING
                        );

                        return 0;
                    }

                    if (g_worker.joinable())
                        g_worker.join();

                    int resolution =
                        GetSelectedResolution();
                    
                    g_busy = true;

                    EnableWindow(
                        g_download,
                        FALSE
                    );

                    SendMessageW(
                        g_progress,
                        PBM_SETPOS,
                        0,
                        0
                    );

                    SetStatus(
                        L"Starting YouKeep..."
                    );

                    g_worker = std::thread(
                        DownloadWorker,
                        url,
                        folder,
                        resolution
                    );

                    return 0;
                }
            }

            break;
        }

        case WM_APP_STATUS:
        {
            auto* messageText =
                reinterpret_cast<std::wstring*>(lParam);

            if (messageText)
            {
                SetStatus(*messageText)

                delete messageText;
            }

            return 0;
        }

        case WM_APP_PROGRESS:
        {
            SendMessageW(
                g_progress,
                PBM_SETPOS,
                wParam,
                0
            );

            return 0;
        }

        case WM_APP_FINISHED:
        {
            if (g_worker.joinable())
                g_worker.join();
            
            g_busy = false

            EnableWindow(
                g_download,
                TRUE
            );

            if (wParam)
            {
                SendMessageW(
                    g_progress,
                    PBM_SETPOS,
                    100,
                    0
                );

                SetStatus(
                    L"Download completed successfully!"
                );

                MessageBoxW(
                    window,
                    L"Your MP4 download has finished.",
                    YOUKEEP_NAME,
                    MB_OK | MB_ICONINFORMATION
                );
            }
            else
            {
                SetStatus(
                    L"Download failed."
                );

                MessageBoxW(
                    window,
                    L"The download failed. Check the tools, "
                    L"network connection, and video permissions."
                    YOUKEEP_NAME,
                    MB_OK | MB_ICONERROR
                );
            }

            return 0;
        }

        case WM_CLOSE:
        {
            if (g_busy)
            {
                MessageBoxW(
                    window,
                    L"Please wait for the current download to finish."
                    YOUKEEP_NAME
                    MB_OK | MB_ICONINFORMATION
                );

                return 0;
            }

            DestroyWindow(window);

            return 0;
        }

        case WM_DESTROY:
        {
            if (g_worker.joinable())
                g_worker.join();

            PostQuitMessage(0);

            return 0
        }
    }

    return DefWindowProcW(
        window,
        message,
        wParam,
        lParam
    );
}

// ============================================
// APPLICATION ENTRY POINT
// ============================================

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int showCommand
)
{
    CoInitializeEx(
        nullptr,
        COINIT_APARTMENTTHREADED
    );

    INITCOMMONCONTROLSEX controls = {};

    controls.dwSize = sizeof(controls);

    controls.deICC = ICC_PROGRESS_CLASS;

    InitCommonControlsEx(&controls);

    WNDCLASSEXW windowClass = {};

    windowClass.cbSize = sizeof(windowClass);

    windowClass.lpfnWndProc =
        WindowProcedure;

    windowClass.hInstance = instance;
    
    windowClass.hCursor = LoadCursorW(
        nullptr,
        IDC_ARROW
    );

    windowClass.hIcon = LoadIconW(
        nullptr,
        IDI_APPLICATION
    );

    windowClass.hbrBackground =
        reinterpret_cast<HBRUSH>(
            COLOR_WINDOW + 1
        );
    
    if (!RegisterClassExW(&windowClass))
    {
        CoUninitialize();

        return 1;
    }

    HWND window = CreateWindowExW(
        0,
        YOUKEEP_WINDOW_CLASS,
        YOUKEEP_NAME,
        WS_OVERLAPPED |
        WS_CAPTION |
        WS_SYSMENU |
        WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (!window)
    {
        CoUninitialize();

        return 1;
    }

    ShowWindow(
        window,
        showCommand
    );

    UpdateWindow(window);

    MSG message = {};

    while (GetMessageW(
        &message,
        nullptr,
        0,
        0) > 0)
    {
        TranslateMessage(&message);

        DispatchMessageW(&message);
    }

    CoUninitialize();

    return static_cast<int>(message.wParam);
}