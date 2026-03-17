#include <windows.h>
#include <shellapi.h>

#define WM_TRAYICON (WM_USER + 1)
#define ID_TRAY_EXIT 1001
#define IDI_TRAY_ICON 1

static bool taskbarVisible = false;
static HHOOK keyboardHook = NULL;
static HHOOK mouseHook = NULL;
static NOTIFYICONDATA nid = {};
static HWND hWnd = NULL;

HWND getTaskbar()
{
  return FindWindowA("Shell_TrayWnd", NULL);
}

void setTaskbarVisibility(bool visible)
{
  HWND taskbar = getTaskbar();
  if (taskbar)
  {
    if (visible)
    {
      ShowWindow(taskbar, SW_SHOW);
      SetWindowPos(taskbar, HWND_TOP, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    else
    {
      ShowWindow(taskbar, SW_HIDE);
      SetWindowPos(taskbar, HWND_BOTTOM, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_HIDEWINDOW);
    }
  }

  // also handle secondary taskbars (multi-monitor)
  HWND secondary = FindWindowExA(NULL, NULL, "Shell_SecondaryTrayWnd", NULL);
  while (secondary)
  {
    if (visible)
    {
      ShowWindow(secondary, SW_SHOW);
      SetWindowPos(secondary, HWND_TOP, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    else
    {
      ShowWindow(secondary, SW_HIDE);
      SetWindowPos(secondary, HWND_BOTTOM, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_HIDEWINDOW);
    }
    secondary = FindWindowExA(NULL, secondary, "Shell_SecondaryTrayWnd", NULL);
  }
}

bool isPointOnTaskbar(POINT pt)
{
  HWND taskbar = getTaskbar();
  if (taskbar && IsWindowVisible(taskbar))
  {
    RECT r;
    if (GetWindowRect(taskbar, &r) && PtInRect(&r, pt))
      return true;
  }

  HWND secondary = FindWindowExA(NULL, NULL, "Shell_SecondaryTrayWnd", NULL);
  while (secondary)
  {
    if (IsWindowVisible(secondary))
    {
      RECT r;
      if (GetWindowRect(secondary, &r) && PtInRect(&r, pt))
        return true;
    }
    secondary = FindWindowExA(NULL, secondary, "Shell_SecondaryTrayWnd", NULL);
  }

  return false;
}

LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam)
{
  if (nCode == HC_ACTION && taskbarVisible &&
      (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN))
  {
    MSLLHOOKSTRUCT *ms = (MSLLHOOKSTRUCT *)lParam;
    if (!isPointOnTaskbar(ms->pt))
    {
      taskbarVisible = false;
      setTaskbarVisibility(false);
    }
  }

  return CallNextHookEx(mouseHook, nCode, wParam, lParam);
}

LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
{
  if (nCode == HC_ACTION)
  {
    KBDLLHOOKSTRUCT *kbd = (KBDLLHOOKSTRUCT *)lParam;
    bool isWinKey = (kbd->vkCode == VK_LWIN || kbd->vkCode == VK_RWIN);

    if (isWinKey && wParam == WM_KEYDOWN)
    {
      HWND taskbar = getTaskbar();
      taskbarVisible = taskbar && IsWindowVisible(taskbar);
      taskbarVisible = !taskbarVisible;
      setTaskbarVisibility(taskbarVisible);

      return CallNextHookEx(keyboardHook, nCode, wParam, lParam);
    }
  }

  return CallNextHookEx(keyboardHook, nCode, wParam, lParam);
}

void addTrayIcon(HINSTANCE hInstance)
{
  nid.cbSize = sizeof(nid);
  nid.hWnd = hWnd;
  nid.uID = 1;
  nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  nid.uCallbackMessage = WM_TRAYICON;
  nid.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_TRAY_ICON));
  if (!nid.hIcon)
    nid.hIcon = LoadIcon(NULL, IDI_APPLICATION);
  lstrcpy(nid.szTip, TEXT("Taskbar Hider"));
  Shell_NotifyIcon(NIM_ADD, &nid);
}

void removeTrayIcon()
{
  Shell_NotifyIcon(NIM_DELETE, &nid);
}

void showTrayMenu()
{
  HMENU menu = CreatePopupMenu();
  AppendMenuA(menu, MF_STRING, ID_TRAY_EXIT, "Exit");

  POINT pt;
  GetCursorPos(&pt);
  SetForegroundWindow(hWnd);
  TrackPopupMenu(menu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, hWnd, NULL);
  DestroyMenu(menu);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
  switch (msg)
  {
  case WM_TRAYICON:
    if (lParam == WM_RBUTTONUP)
      showTrayMenu();
    return 0;

  case WM_COMMAND:
    if (LOWORD(wParam) == ID_TRAY_EXIT)
      PostQuitMessage(0);
    return 0;

  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;
  }

  return DefWindowProc(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int)
{
  // Register a hidden window class for message handling
  WNDCLASSA wc = {};
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = "TaskbarHiderClass";
  RegisterClassA(&wc);

  hWnd = CreateWindowA("TaskbarHiderClass", "Taskbar Hider",
                       0, 0, 0, 0, 0, HWND_MESSAGE, NULL, hInstance, NULL);
  if (!hWnd)
    return 1;

  addTrayIcon(hInstance);

  // Start with taskbar hidden
  setTaskbarVisibility(false);

  keyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, LowLevelKeyboardProc, NULL, 0);
  if (!keyboardHook)
  {
    removeTrayIcon();
    return 1;
  }

  mouseHook = SetWindowsHookEx(WH_MOUSE_LL, LowLevelMouseProc, NULL, 0);
  if (!mouseHook)
  {
    UnhookWindowsHookEx(keyboardHook);
    removeTrayIcon();
    return 1;
  }

  MSG msg;
  while (GetMessage(&msg, NULL, 0, 0))
  {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }

  UnhookWindowsHookEx(keyboardHook);
  UnhookWindowsHookEx(mouseHook);
  removeTrayIcon();
  setTaskbarVisibility(true); // restore on exit
  return 0;
}
