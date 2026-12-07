// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// A declaration-only stand-in for <windows.h>, used ONLY to type-check the Windows host on a non-Windows machine
// (g++ -fsyntax-only). It declares the subset iui uses with the signatures documented by the Windows SDK. It is not an
// implementation and proves nothing about the real SDK: always build the host with MSVC/clang-cl on Windows.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <cstring>

#define CALLBACK
#define WINAPI
#define __stdcall
#define TRUE 1
#define FALSE 0
#define MAKEINTRESOURCEW(i) (reinterpret_cast<const wchar_t*>(static_cast<std::uintptr_t>(static_cast<std::uint16_t>(i))))

using BOOL = int; using BYTE = unsigned char; using WORD = unsigned short; using DWORD = unsigned long; using UINT = unsigned int;
using LONG = long; using INT = int; using SHORT = short; using UINT8 = std::uint8_t; using UINT32 = std::uint32_t; using UINT64 = std::uint64_t;
using ULONG_PTR = std::uintptr_t; using UINT_PTR = std::uintptr_t; using LONG_PTR = std::intptr_t; using WPARAM = UINT_PTR; using LPARAM = LONG_PTR;
using LRESULT = LONG_PTR; using HRESULT = long; using SIZE_T = std::size_t; using COLORREF = DWORD; using ATOM = WORD; using LONGLONG = long long;
using HANDLE = void*; using HWND = struct HWND__*; using HDC = struct HDC__*; using HINSTANCE = struct HINSTANCE__*; using HMODULE = HINSTANCE;
using HICON = struct HICON__*; using HCURSOR = HICON; using HBRUSH = struct HBRUSH__*; using HRGN = struct HRGN__*; using HGLOBAL = void*;
using HMONITOR = struct HMONITOR__*; using HDROP = struct HDROP__*; using HIMC = struct HIMC__*; using HMENU = struct HMENU__*; using HGDIOBJ = void*;
using DPI_AWARENESS_CONTEXT = struct DPI_AWARENESS_CONTEXT__*; using POINTER_INPUT_TYPE = DWORD; using FARPROC = void*;
#define SUCCEEDED(hr) (static_cast<HRESULT>(hr) >= 0)
#define FAILED(hr) (static_cast<HRESULT>(hr) < 0)
#define LOWORD(l) (static_cast<WORD>(static_cast<std::uintptr_t>(l) & 0xffff))
#define HIWORD(l) (static_cast<WORD>((static_cast<std::uintptr_t>(l) >> 16) & 0xffff))
#define GET_POINTERID_WPARAM(w) (LOWORD(w))

struct POINT { LONG x, y; };
struct RECT { LONG left, top, right, bottom; };
struct LARGE_INTEGER { LONGLONG QuadPart; };
struct MSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; };
struct PAINTSTRUCT { HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore; BOOL fIncUpdate; BYTE rgbReserved[32]; };
struct CREATESTRUCTW { void* lpCreateParams; };
struct RGNDATA { DWORD dwSize; };
struct WINDOWPLACEMENT { UINT length, flags, showCmd; POINT ptMinPosition, ptMaxPosition; RECT rcNormalPosition; };
struct TRACKMOUSEEVENT { DWORD cbSize, dwFlags; HWND hwndTrack; DWORD dwHoverTime; };
struct MONITORINFO { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; };
struct LOGFONTW { LONG lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight; BYTE lfItalic, lfUnderline, lfStrikeOut, lfCharSet, lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily; wchar_t lfFaceName[32]; };
struct TEXTMETRICW { LONG tmHeight; };
struct POINTER_INFO { DWORD pointerType; UINT32 pointerId, frameId, pointerFlags; HANDLE sourceDevice; HWND hwndTarget; POINT ptPixelLocation, ptHimetricLocation; };
struct POINTER_PEN_INFO { POINTER_INFO pointerInfo; UINT32 penFlags, penMask, pressure, rotation; INT tiltX, tiltY; };
struct WNDCLASSEXW { UINT cbSize, style; LRESULT(CALLBACK* lpfnWndProc)(HWND, UINT, WPARAM, LPARAM); int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; const wchar_t* lpszMenuName; const wchar_t* lpszClassName; HICON hIconSm; };
struct OPENFILENAMEW { DWORD lStructSize; HWND hwndOwner; HINSTANCE hInstance; const wchar_t* lpstrFilter; wchar_t* lpstrCustomFilter; DWORD nMaxCustFilter, nFilterIndex; wchar_t* lpstrFile; DWORD nMaxFile; wchar_t* lpstrFileTitle; DWORD nMaxFileTitle; const wchar_t* lpstrInitialDir; const wchar_t* lpstrTitle; DWORD Flags; WORD nFileOffset, nFileExtension; const wchar_t* lpstrDefExt; };

// ---- constants
constexpr UINT WM_NCCREATE = 0x81, WM_DESTROY = 0x2, WM_SIZE = 0x5, WM_ACTIVATE = 0x6, WM_PAINT = 0xF, WM_CLOSE = 0x10, WM_ERASEBKGND = 0x14, WM_SETCURSOR = 0x20,
    WM_MOUSEACTIVATE = 0x21, WM_NCLBUTTONDOWN = 0xA1, WM_KEYFIRST = 0x100, WM_KEYDOWN = 0x100, WM_KEYUP = 0x101, WM_CHAR = 0x102, WM_SYSKEYDOWN = 0x104,
    WM_SYSKEYUP = 0x105, WM_SYSCHAR = 0x106, WM_KEYLAST = 0x109, WM_IME_COMPOSITION = 0x10F, WM_SYSCOMMAND = 0x112, WM_TIMER = 0x113, WM_MOUSEFIRST = 0x200,
    WM_MOUSEMOVE = 0x200, WM_LBUTTONDOWN = 0x201, WM_LBUTTONUP = 0x202, WM_RBUTTONDOWN = 0x204, WM_RBUTTONUP = 0x205, WM_MBUTTONDOWN = 0x207, WM_MBUTTONUP = 0x208,
    WM_MOUSEWHEEL = 0x20A, WM_XBUTTONDOWN = 0x20B, WM_XBUTTONUP = 0x20C, WM_MOUSEHWHEEL = 0x20E, WM_MOUSELAST = 0x20E, WM_SIZING = 0x214, WM_MOVING = 0x216,
    WM_CAPTURECHANGED = 0x215, WM_ENTERSIZEMOVE = 0x231, WM_EXITSIZEMOVE = 0x232, WM_DROPFILES = 0x233, WM_MOUSELEAVE = 0x2A3, WM_CANCELMODE = 0x1F,
    WM_POINTERUPDATE = 0x245, WM_POINTERDOWN = 0x246, WM_POINTERUP = 0x247, WM_POINTERCAPTURECHANGED = 0x24C, WM_DPICHANGED = 0x2E0;
constexpr int WA_INACTIVE = 0, MA_NOACTIVATE = 3, SC_KEYMENU = 0xF100, HTCLIENT = 1, HTCAPTION = 2, GCS_COMPSTR = 0x8, NULLREGION = 1;
constexpr int VK_LBUTTON = 1, VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_MENU = 0x12;
constexpr int SW_SHOW = 5, SW_SHOWNOACTIVATE = 4, SW_SHOWMAXIMIZED = 3;
constexpr UINT SWP_NOZORDER = 0x4, SWP_NOACTIVATE = 0x10, CS_HREDRAW = 0x2, CS_VREDRAW = 0x1, TME_LEAVE = 0x2;
constexpr int GWLP_USERDATA = -21, SM_CXICON = 11, SM_CYICON = 12, SM_CXSMICON = 49, SM_CYSMICON = 50, SM_CXDOUBLECLK = 36;
constexpr UINT CP_UTF8 = 65001, IMAGE_ICON = 1, LR_LOADFROMFILE = 0x10, DEFAULT_CHARSET = 1, TRANSPARENT = 1;
constexpr UINT CF_BITMAP = 2, CF_DIB = 8, CF_UNICODETEXT = 13, CF_HDROP = 15, CF_DIBV5 = 17, GMEM_MOVEABLE = 0x2;
constexpr UINT MB_OK = 0, MB_YESNO = 4, MB_YESNOCANCEL = 3, MB_ICONERROR = 0x10, MB_ICONWARNING = 0x30;
constexpr int IDYES = 6, IDNO = 7, IDCANCEL = 2;
constexpr UINT MONITOR_DEFAULTTONULL = 0, MONITOR_DEFAULTTOPRIMARY = 1, MONITOR_DEFAULTTONEAREST = 2;
constexpr DWORD OFN_EXPLORER = 0x80000, OFN_NOCHANGEDIR = 0x8, OFN_PATHMUSTEXIST = 0x800, OFN_OVERWRITEPROMPT = 0x2, OFN_FILEMUSTEXIST = 0x1000, OFN_ALLOWMULTISELECT = 0x200;
constexpr DWORD DT_LEFT = 0, DT_TOP = 0, DT_NOPREFIX = 0x800, DT_SINGLELINE = 0x20, PT_PEN = 3;
constexpr DWORD MAX_PATH = 260, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR = 0x100, LOAD_LIBRARY_SEARCH_SYSTEM32 = 0x800;
constexpr UINT32 POINTER_FLAG_INCONTACT = 0x4;
#define IDC_ARROW (reinterpret_cast<const wchar_t*>(32512))
#define IDI_APPLICATION (reinterpret_cast<const wchar_t*>(32512))
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 (reinterpret_cast<DPI_AWARENESS_CONTEXT>(-4))

// ---- functions
extern "C++" {
HMODULE LoadLibraryW(const wchar_t*); HMODULE LoadLibraryExW(const wchar_t*, HANDLE, DWORD); DWORD GetModuleFileNameW(HMODULE, wchar_t*, DWORD); FARPROC GetProcAddress(HMODULE, const char*); HMODULE GetModuleHandleW(const wchar_t*);
int MultiByteToWideChar(UINT, DWORD, const char*, int, wchar_t*, int); int WideCharToMultiByte(UINT, DWORD, const wchar_t*, int, char*, int, const char*, BOOL*);
ATOM RegisterClassExW(const WNDCLASSEXW*);
HWND CreateWindowExW(DWORD, const wchar_t*, const wchar_t*, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, void*);
BOOL DestroyWindow(HWND); BOOL ShowWindow(HWND, int); BOOL UpdateWindow(HWND); BOOL EnableWindow(HWND, BOOL); BOOL IsWindow(HWND); HWND SetActiveWindow(HWND);
LRESULT DefWindowProcW(HWND, UINT, WPARAM, LPARAM); LRESULT SendMessageW(HWND, UINT, WPARAM, LPARAM); BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM);
BOOL GetMessageW(MSG*, HWND, UINT, UINT); BOOL TranslateMessage(const MSG*); LRESULT DispatchMessageW(const MSG*); void PostQuitMessage(int); LONG GetMessageTime();
LONG_PTR SetWindowLongPtrW(HWND, int, LONG_PTR); LONG_PTR GetWindowLongPtrW(HWND, int);
BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT); BOOL GetWindowRect(HWND, RECT*); BOOL GetClientRect(HWND, RECT*); BOOL SetWindowTextW(HWND, const wchar_t*);
BOOL GetWindowPlacement(HWND, WINDOWPLACEMENT*); BOOL ClientToScreen(HWND, POINT*); BOOL ScreenToClient(HWND, POINT*); BOOL GetCursorPos(POINT*);
BOOL InvalidateRect(HWND, const RECT*, BOOL); UINT_PTR SetTimer(HWND, UINT_PTR, UINT, void*); BOOL KillTimer(HWND, UINT_PTR);
HDC BeginPaint(HWND, PAINTSTRUCT*); BOOL EndPaint(HWND, const PAINTSTRUCT*); int FillRect(HDC, const RECT*, HBRUSH); int FrameRect(HDC, const RECT*, HBRUSH);
HBRUSH CreateSolidBrush(COLORREF); BOOL DeleteObject(HGDIOBJ); int SetBkMode(HDC, int); COLORREF SetTextColor(HDC, COLORREF); int DrawTextW(HDC, const wchar_t*, int, RECT*, UINT);
HRGN CreateRectRgn(int, int, int, int); int GetUpdateRgn(HWND, HRGN, BOOL); DWORD GetRegionData(HRGN, DWORD, RGNDATA*);
HDC GetDC(HWND); int ReleaseDC(HWND, HDC);
HCURSOR LoadCursorW(HINSTANCE, const wchar_t*); HCURSOR SetCursor(HCURSOR); HICON LoadIconW(HINSTANCE, const wchar_t*); HANDLE LoadImageW(HINSTANCE, const wchar_t*, UINT, int, int, UINT);
int GetSystemMetrics(int); UINT GetDoubleClickTime(); short GetKeyState(int); short GetAsyncKeyState(int);
HWND SetCapture(HWND); BOOL ReleaseCapture(); HWND GetCapture(); BOOL TrackMouseEvent(TRACKMOUSEEVENT*);
UINT GetDpiForWindow(HWND); UINT GetDpiForSystem(); BOOL SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT);
HIMC ImmGetContext(HWND); LONG ImmGetCompositionStringW(HIMC, DWORD, void*, DWORD); BOOL ImmReleaseContext(HWND, HIMC);
BOOL GetPointerType(UINT32, POINTER_INPUT_TYPE*); BOOL GetPointerPenInfo(UINT32, POINTER_PEN_INFO*); BOOL GetPointerDeviceRects(HANDLE, RECT*, RECT*);
BOOL QueryPerformanceCounter(LARGE_INTEGER*); BOOL QueryPerformanceFrequency(LARGE_INTEGER*); void Sleep(DWORD);
DWORD GetEnvironmentVariableA(const char*, char*, DWORD);
void DragAcceptFiles(HWND, BOOL); UINT DragQueryFileW(HDROP, UINT, wchar_t*, UINT); BOOL DragQueryPoint(HDROP, POINT*); void DragFinish(HDROP);
BOOL OpenClipboard(HWND); BOOL CloseClipboard(); BOOL EmptyClipboard(); BOOL IsClipboardFormatAvailable(UINT); HANDLE GetClipboardData(UINT); HANDLE SetClipboardData(UINT, HANDLE);
UINT RegisterClipboardFormatW(const wchar_t*);
HGLOBAL GlobalAlloc(UINT, SIZE_T); HGLOBAL GlobalFree(HGLOBAL); void* GlobalLock(HGLOBAL); BOOL GlobalUnlock(HGLOBAL); SIZE_T GlobalSize(HGLOBAL);
int MessageBoxW(HWND, const wchar_t*, const wchar_t*, UINT);
HMONITOR MonitorFromRect(const RECT*, DWORD); HMONITOR MonitorFromWindow(HWND, DWORD); HMONITOR MonitorFromPoint(POINT, DWORD); BOOL GetMonitorInfoW(HMONITOR, MONITORINFO*);
int EnumFontFamiliesExW(HDC, LOGFONTW*, int(CALLBACK*)(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM), LPARAM, DWORD);
BOOL GetOpenFileNameW(OPENFILENAMEW*); BOOL GetSaveFileNameW(OPENFILENAMEW*);
}
