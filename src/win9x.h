/* Minimal ANSI Win32 declarations. No Windows SDK or C runtime is required. */
#ifndef WIN9X_H
#define WIN9X_H
#ifdef DRIVERBKP_HOST_TEST
#define WIN
#define API
typedef unsigned int DWORD;
typedef int LONG;
#else
#ifdef GNU_PE_BUILD
#define WIN __attribute__((stdcall))
#define API
#else
#define WIN __stdcall
#define API __declspec(dllimport)
#endif
typedef unsigned long DWORD;
typedef long LONG;
#endif
typedef unsigned int UINT;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef int BOOL;
typedef __UINTPTR_TYPE__ WPARAM;
typedef __INTPTR_TYPE__ LPARAM;
typedef __INTPTR_TYPE__ LRESULT;
typedef void *HANDLE;
typedef HANDLE HWND;
typedef HANDLE HINSTANCE;
typedef HANDLE HICON;
typedef HANDLE HCURSOR;
typedef HANDLE HBRUSH;
typedef HANDLE HMENU;
typedef HANDLE HKEY;
typedef HANDLE HGDIOBJ;
typedef long HRESULT;
typedef struct { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct { WORD wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds; } SYSTEMTIME;
typedef struct { LONG x,y; } POINT;
typedef struct { LONG left,top,right,bottom; } RECT;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
typedef LRESULT (WIN *WNDPROC)(HWND,UINT,WPARAM,LPARAM);
typedef DWORD (WIN *THREADPROC)(void *);
typedef struct {
 UINT style; WNDPROC lpfnWndProc; int cbClsExtra,cbWndExtra; HINSTANCE hInstance;
 HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; const char *lpszMenuName,*lpszClassName;
} WNDCLASSA;
typedef struct {
 DWORD dwFileAttributes; FILETIME ftCreationTime,ftLastAccessTime,ftLastWriteTime;
 DWORD nFileSizeHigh,nFileSizeLow,dwReserved0,dwReserved1;
 char cFileName[260],cAlternateFileName[14];
} WIN32_FIND_DATAA;
typedef struct { DWORD dwOSVersionInfoSize,dwMajorVersion,dwMinorVersion,dwBuildNumber,dwPlatformId; char szCSDVersion[128]; } OSVERSIONINFOA;
typedef int (WIN *BFFCALLBACK)(HWND,UINT,LPARAM,LPARAM);
typedef struct {
 HWND hwndOwner; const void *pidlRoot; char *pszDisplayName; const char *lpszTitle;
 UINT ulFlags; BFFCALLBACK lpfn; LPARAM lParam; int iImage;
} BROWSEINFOA;
#ifndef NULL
#define NULL ((void *)0)
#endif
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define INVALID_FILE_ATTRIBUTES 0xffffffffUL
#define MAX_PATH 260
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define CREATE_NEW 1
#define OPEN_EXISTING 3
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_DEVICE 0x40
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400
#define HEAP_ZERO_MEMORY 8
#define HKEY_LOCAL_MACHINE ((HKEY)0x80000002UL)
#define KEY_READ 0x20019
#define REG_SZ 1
#define REG_EXPAND_SZ 2
#define REG_MULTI_SZ 7
#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_BAD_NETPATH 53
#define ERROR_NO_MORE_FILES 18
#define ERROR_ALREADY_EXISTS 183
#define ERROR_MORE_DATA 234
#define ERROR_NO_MORE_ITEMS 259
#define WM_CREATE 1
#define WM_DESTROY 2
#define WM_CLOSE 0x10
#define WM_SETFONT 0x30
#define WM_COMMAND 0x111
#define WM_USER 0x400
#define WM_APP 0x8000
#define WS_OVERLAPPEDWINDOW 0x00cf0000UL
#define WS_CAPTION 0x00c00000UL
#define WS_SYSMENU 0x00080000UL
#define WS_MINIMIZEBOX 0x00020000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_TABSTOP 0x00010000UL
#define WS_BORDER 0x00800000UL
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define WS_EX_CLIENTEDGE 0x200
#define WS_EX_CONTROLPARENT 0x10000
#define ES_AUTOHSCROLL 0x80
#define ES_AUTOVSCROLL 0x40
#define ES_MULTILINE 4
#define ES_READONLY 0x800
#define BS_DEFPUSHBUTTON 1
#define BS_AUTOCHECKBOX 3
#define BM_GETCHECK 0xf0
#define BM_SETCHECK 0xf1
#define EM_SETSEL 0xb1
#define EM_REPLACESEL 0xc2
#define EM_LIMITTEXT 0xc5
#define SW_SHOW 5
#define SW_SHOWNORMAL 1
#define CW_USEDEFAULT ((int)0x80000000)
#define COLOR_BTNFACE 15
#define DEFAULT_GUI_FONT 17
#define IDC_ARROW ((const char *)32512)
#define IDI_APPLICATION ((const char *)32512)
#define MB_OK 0
#define MB_ICONERROR 0x10
#define MB_ICONQUESTION 0x20
#define MB_ICONWARNING 0x30
#define MB_ICONINFORMATION 0x40
#define MB_YESNO 4
#define MB_DEFBUTTON2 0x100
#define IDYES 6
#define BIF_RETURNONLYFSDIRS 1
#define BFFM_INITIALIZED 1
#define BFFM_SETSELECTIONA (WM_USER+102)
#define LOWORD(v) ((WORD)((DWORD)(v)&0xffff))
API HANDLE WIN GetProcessHeap(void);
API void *WIN HeapAlloc(HANDLE,DWORD,DWORD);
API BOOL WIN HeapFree(HANDLE,DWORD,void *);
API void WIN ExitProcess(UINT);
API HINSTANCE WIN GetModuleHandleA(const char *);
API DWORD WIN GetLastError(void);
API UINT WIN SetErrorMode(UINT);
API BOOL WIN GetVersionExA(OSVERSIONINFOA *);
API UINT WIN GetWindowsDirectoryA(char *,UINT);
API UINT WIN GetSystemDirectoryA(char *,UINT);
API DWORD WIN GetFullPathNameA(const char *,DWORD,char *,char **);
API DWORD WIN GetShortPathNameA(const char *,char *,DWORD);
API DWORD WIN GetFileAttributesA(const char *);
API BOOL WIN CreateDirectoryA(const char *,void *);
API HANDLE WIN CreateFileA(const char *,DWORD,DWORD,void *,DWORD,DWORD,HANDLE);
API BOOL WIN ReadFile(HANDLE,void *,DWORD,DWORD *,void *);
API BOOL WIN WriteFile(HANDLE,const void *,DWORD,DWORD *,void *);
API DWORD WIN GetFileSize(HANDLE,DWORD *);
API BOOL WIN GetFileTime(HANDLE,FILETIME *,FILETIME *,FILETIME *);
API BOOL WIN SetFileTime(HANDLE,const FILETIME *,const FILETIME *,const FILETIME *);
API BOOL WIN CloseHandle(HANDLE);
API BOOL WIN DeleteFileA(const char *);
API BOOL WIN MoveFileA(const char *,const char *);
API BOOL WIN FlushFileBuffers(HANDLE);
API DWORD WIN SetFilePointer(HANDLE,LONG,LONG *,DWORD);
API char *WIN GetCommandLineA(void);
API HANDLE WIN FindFirstFileA(const char *,WIN32_FIND_DATAA *);
API BOOL WIN FindNextFileA(HANDLE,WIN32_FIND_DATAA *);
API BOOL WIN FindClose(HANDLE);
API void WIN GetLocalTime(SYSTEMTIME *);
API HANDLE WIN CreateThread(void *,DWORD,THREADPROC,void *,DWORD,DWORD *);
API LONG WIN InterlockedExchange(volatile LONG *,LONG);
API LONG WIN RegOpenKeyExA(HKEY,const char *,DWORD,DWORD,HKEY *);
API LONG WIN RegCloseKey(HKEY);
API LONG WIN RegEnumKeyA(HKEY,DWORD,char *,DWORD);
API LONG WIN RegQueryValueExA(HKEY,const char *,DWORD *,DWORD *,BYTE *,DWORD *);
API WORD WIN RegisterClassA(const WNDCLASSA *);
API HWND WIN CreateWindowExA(DWORD,const char *,const char *,DWORD,int,int,int,int,HWND,HMENU,HINSTANCE,void *);
API LRESULT WIN DefWindowProcA(HWND,UINT,WPARAM,LPARAM);
API BOOL WIN DestroyWindow(HWND);
API BOOL WIN ShowWindow(HWND,int);
API BOOL WIN UpdateWindow(HWND);
API BOOL WIN EnableWindow(HWND,BOOL);
API BOOL WIN SetWindowTextA(HWND,const char *);
API int WIN GetWindowTextA(HWND,char *,int);
API int WIN GetWindowTextLengthA(HWND);
API LRESULT WIN SendMessageA(HWND,UINT,WPARAM,LPARAM);
API BOOL WIN PostMessageA(HWND,UINT,WPARAM,LPARAM);
API BOOL WIN GetMessageA(MSG *,HWND,UINT,UINT);
API BOOL WIN TranslateMessage(const MSG *);
API LRESULT WIN DispatchMessageA(const MSG *);
API BOOL WIN IsDialogMessageA(HWND,MSG *);
API void WIN PostQuitMessage(int);
API int WIN MessageBoxA(HWND,const char *,const char *,UINT);
API HCURSOR WIN LoadCursorA(HINSTANCE,const char *);
API HICON WIN LoadIconA(HINSTANCE,const char *);
API BOOL WIN AdjustWindowRect(RECT *,DWORD,BOOL);
API HGDIOBJ WIN GetStockObject(int);
API HRESULT WIN CoInitialize(void *);
API void WIN CoUninitialize(void);
API void WIN CoTaskMemFree(void *);
API void *WIN SHBrowseForFolderA(BROWSEINFOA *);
API BOOL WIN SHGetPathFromIDListA(const void *,char *);
#endif
