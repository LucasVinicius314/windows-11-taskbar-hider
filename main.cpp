#include <windows.h>

static bool taskbarVisible = false;
static HHOOK keyboardHook = NULL;
static HHOOK mouseHook = NULL;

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

int main()
{
  // Start with taskbar hidden
  setTaskbarVisibility(false);

  keyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, LowLevelKeyboardProc, NULL, 0);
  if (!keyboardHook)
    return 1;

  mouseHook = SetWindowsHookEx(WH_MOUSE_LL, LowLevelMouseProc, NULL, 0);
  if (!mouseHook)
  {
    UnhookWindowsHookEx(keyboardHook);
    return 1;
  }

  // Message loop required to keep the low-level hook alive
  MSG msg;
  while (GetMessage(&msg, NULL, 0, 0))
  {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }

  UnhookWindowsHookEx(keyboardHook);
  UnhookWindowsHookEx(mouseHook);
  setTaskbarVisibility(true); // restore on exit
  return 0;
}